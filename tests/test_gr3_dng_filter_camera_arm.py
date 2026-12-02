"""DNG setting adapter with actual ARM cache/journal and native SD ABI leaves."""
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
import unittest
from unicorn import UC_HOOK_CODE
from unicorn import arm_const as A
from tests.test_gr3_isp_base import StockISP

ROOT=Path(__file__).resolve().parents[1]
BASE=0x540bc000

class DngFilterCameraTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        source=ROOT/'native/gr3/m10v_dng_filter_camera.c'
        if not source.is_file():raise AssertionError('DNG native camera adapter is missing')
        from scripts.build_gr3_m10v_library import FLAGS,link_object
        from scripts.build_gr3_menu_patches import branch
        compiler=os.environ.get('M10V_LLVM_CLANG') or '/opt/homebrew/opt/llvm/bin/clang'
        cls.tmp=tempfile.TemporaryDirectory();cls.addClassCleanup(cls.tmp.cleanup)
        folder=Path(cls.tmp.name)
        # Runtime libc has equivalent ABI helpers. Keep stock memset/copy
        # instructions in this isolated fixture instead of linking the UI.
        symbols={'__aeabi_memclr8':BASE,'__aeabi_memclr4':BASE,'__aeabi_memclr':BASE,
                 '__aeabi_memcpy':0x5313fd80,'__aeabi_memcpy4':0x5313fd80}
        code=bytearray(struct.pack('<4I',0xe1a02001,0xe3a01000,
                                  branch(BASE+8,0x531403a8),0xe1a00000))
        for name,prefix in (('policy','m10v_dng_filter_'),('store','m10v_dng_filter_store_'),
                            ('camera','m10v_dng_filter_camera_')):
            obj=folder/(name+'.o')
            subprocess.run([compiler,*FLAGS,'-DM10V_DEBUG_MODE=0','-I',str(ROOT/'native/gr3'),
                '-c',str(ROOT/f'native/gr3/m10v_dng_filter_{name}.c'),'-o',str(obj)],check=True,capture_output=True)
            module,exports=link_object(obj.read_bytes(),BASE+len(code),symbols,prefix)
            code.extend(module);symbols.update(exports)
        cls.symbols=symbols
        rom=bytearray((ROOT/'builds/gr3-extension-validation/official-rtos.bin').read_bytes())
        rom.extend(bytes(BASE-0x53000000+len(code)-len(rom)))
        rom[BASE-0x53000000:]=code;cls.rom=bytes(rom)

    def setUp(self):
        e=self.e=StockISP(self.rom);self.owner=e.alloc(0x76e0)
        e.w32(0x55063910,1);e.w32(0x55063988,self.owner)
        self.files={};self.opened={};self.io=[];self.fail_read=False;self.during_write=None
        manager,fs,volumes,drivers,locks,driver,lock=[e.alloc(n) for n in (24,32,36,104,104,40,20)]
        e.w32(manager+20,fs);e.w32(fs,0x53d252d0);e.w32(fs+8,volumes)
        e.w32(fs+24,drivers);e.w32(fs+28,locks);e.w32(drivers,driver);e.w32(locks,lock)
        e.w32(driver,0x53d24f34)
        def service(u,at,size,unused):
            r=[u.reg_read(getattr(A,f'UC_ARM_REG_R{i}')) for i in range(4)]
            def put(p,v):e.w32(p,v)
            def path(p):return bytes(u.mem_read(p,20)).split(b'\0',1)[0]
            if at==0x535847d8:result=manager
            elif at==0x535964c4:result=0
            elif at in (0x536ae71c,0x536ae870):result=1
            elif at==0x5358e924:result=1
            elif at==0x5358ed2c:
                self.io.append(('stat',path(r[1])))
                result=7 if self.fail_read else 0 if path(r[1]) in self.files else 5
            elif at==0x53593e90:
                name=path(r[1]);error=struct.unpack('<I',u.mem_read(u.reg_read(A.UC_ARM_REG_SP),4))[0]
                self.io.append(('open',name,r[2]))
                if self.fail_read or r[2]==1 and name not in self.files:
                    put(error,7);result=0
                else:
                    if r[2]==0:self.files[name]=b''
                    self.opened[42]=[name,0];put(r[3],42);put(error,0);result=1
            elif at in (0x535948c4,0x53592a60):
                name,cursor=self.opened[r[1]]
                put(r[2],len(self.files[name]) if at==0x535948c4 else cursor);put(r[3],0);result=1
            elif at in (0x5359279c,0x53592888):
                name,cursor=self.opened[r[1]]
                if at==0x5359279c:u.mem_write(r[2],self.files[name][cursor:cursor+r[3]])
                else:
                    if self.during_write:self.during_write(u)
                    self.files[name]=bytes(u.mem_read(r[2],r[3]))
                self.opened[r[1]][1]+=r[3]
                put(struct.unpack('<I',u.mem_read(u.reg_read(A.UC_ARM_REG_SP),4))[0],0);result=1
            elif at==0x53593cec:
                self.opened.pop(r[1]);put(r[2],0);result=1
            else:return
            u.reg_write(A.UC_ARM_REG_R0,result);u.reg_write(A.UC_ARM_REG_PC,u.reg_read(A.UC_ARM_REG_LR))
        e.u.hook_add(UC_HOOK_CODE,service)

    def call(self,name,*args):
        self.e.call(self.symbols['m10v_dng_filter_camera_'+name],*args)
        v=self.e.u.reg_read(A.UC_ARM_REG_R0)
        return v if v<0x80000000 else v-0x100000000

    def test_missing_defaults_off_capture_reads_no_sd_and_global_save_survives_reinit(self):
        self.call('init',self.owner)
        self.assertEqual(self.call('status'),0);self.io.clear()
        for _ in range(10):self.assertEqual(self.call('value'),0)
        self.assertEqual(self.io,[])
        self.assertEqual(self.call('save',1),0)
        self.assertIn(b'C:\\DNGFLT1.BIN',self.files)
        self.assertEqual(self.call('value'),1)
        self.call('init',self.owner)
        self.assertEqual(self.call('value'),1)
        self.assertEqual(self.call('save',0),0)
        self.assertEqual(self.call('value'),0)
        self.assertEqual(self.opened,{})

    def test_unreadable_card_is_not_missing_and_cannot_overwrite_unknown_settings(self):
        self.fail_read=True;self.call('init',self.owner)
        self.assertLess(self.call('status'),0)
        self.assertLess(self.call('save',1),0)
        self.assertEqual(self.files,{})
        self.fail_read=False
        self.assertEqual(self.call('refresh',self.owner),0)
        self.assertEqual(self.call('save',1),0)
