"""Native pool/plan/metadata isolation; synthetic codec bytes, no ISP pixel claim."""
import os
from pathlib import Path
import struct
import subprocess
import tempfile
import unittest
from unicorn import UC_HOOK_CODE
from unicorn import arm_const as A
from tests.test_gr3_isp_base import StockISP

ROOT=Path(__file__).resolve().parents[1]
BASE=0x540bc000

class DngCaptureArmTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        source=ROOT/'native/gr3/m10v_dng_capture.c'
        if not source.exists():raise AssertionError('DNG capture isolation is missing')
        from scripts.build_gr3_m10v_library import FLAGS,link_object
        from scripts.build_gr3_menu_patches import branch
        cls.tmp=tempfile.TemporaryDirectory();cls.addClassCleanup(cls.tmp.cleanup)
        folder=Path(cls.tmp.name)
        symbols={'__aeabi_memclr8':BASE,'__aeabi_memclr4':BASE,'__aeabi_memclr':BASE,
            '__aeabi_memcpy':0x5313fd80,'__aeabi_memcpy4':0x5313fd80,
            'm10v_dng_filter_camera_value':0x540bb000,'m10v_save_trace_recipe_mark':0x540bb020}
        code=bytearray(struct.pack('<4I',0xe1a02001,0xe3a01000,branch(BASE+8,0x531403a8),0xe1a00000))
        for name,prefix in (('dng_filter_policy','m10v_dng_filter_'),('dng_plan','m10v_dng_plan_'),
                            ('dng_capture','m10v_dng_capture_')):
            obj=folder/(name+'.o')
            subprocess.run(['/opt/homebrew/opt/llvm/bin/clang',*FLAGS,'-Oz',
                '-DM10V_FILM_ADJUST=1','-DM10V_PURE_ISP_EFFECTS=1','-DM10V_TORN_ENABLED=1',
                '-DM10V_DNG_CAPTURE=1','-DM10V_DNG_CAPTURE_OFFSET=0x57f8','-DM10V_DEBUG_MODE=0',
                '-I',str(ROOT/'native/gr3'),'-c',str(ROOT/f'native/gr3/m10v_{name}.c'),'-o',str(obj)],
                check=True,capture_output=True)
            block,exports=link_object(obj.read_bytes(),BASE+len(code),symbols,prefix)
            code.extend(block);symbols.update(exports)
        cls.symbols=symbols
        rom=bytearray((ROOT/'builds/gr3-extension-validation/official-rtos.bin').read_bytes())
        rom.extend(bytes(BASE-0x53000000+len(code)-len(rom)))
        rom[BASE-0x53000000:]=code;cls.rom=bytes(rom)

    def setUp(self):
        self.e=e=StockISP(self.rom);self.r=e.alloc(0x6000);self.si=e.alloc(0x74340)
        self.req=e.alloc(0x40);self.owner=e.alloc(0x100);self.policy=0;self.allocations=[];self.frees=[]
        self.fail_alloc=False
        e.w32(self.r,0x53d0fc90);e.w32(self.r+0x4778,0x31545653)
        e.w32(self.r+0x18,1);e.w32(self.r+0x44c8,self.si);e.w32(self.r+0x5c,self.req)
        e.w32(self.r+0x370,0x52840);e.u.mem_write(self.r+0x2d8+8,b'\1')
        e.w32(self.r+0x150,0xfc00);e.w32(self.r+0x180,0x4000);e.w32(self.r+0x1a4,57600)
        e.w32(self.req,0x53d0fe60);e.u.mem_write(self.req+12,b'\1\1')
        e.u.mem_write(self.si+0x76c,bytes((3,12,16)));e.u.mem_write(self.si+0x77c,b'\x19')
        e.u.mem_write(self.si+0x794,b'\4')
        manager=e.alloc(0x218);e.w32(manager+0x20,0x74340);e.w32(manager+0x88,self.si)
        e.w32(0x55345328,manager);e.w32(self.si+0x74274,7)
        plans=e.alloc(0x4000);e.call(0x53511418,plans,1)
        self.original_plan=plans+0x404+4;e.w32(self.r+0x1c,self.original_plan)
        self.original_bytes=bytes(e.u.mem_read(self.original_plan,0x404))
        e.w32(0x53d0fc90+0x80,self.symbols['m10v_dng_capture_resource_size'])
        def services(u,at,size,unused):
            if at==0x540bb000:result=self.policy
            elif at==0x540bb020:result=0
            elif at==0x536a2424:result=self.owner
            elif at==0x536a27e8:
                n=u.reg_read(A.UC_ARM_REG_R1);self.allocations.append(n)
                result=0 if self.fail_alloc else e.alloc(n)
            elif at==0x536a248c:self.frees.append(u.reg_read(A.UC_ARM_REG_R1));result=0
            elif at==0x536bbc30:result=self.owner
            elif at==0x536bbcc0:result=0 # Physical cache operation is a leaf.
            elif at==0x53664758:result=0xfc00
            elif at==0x53664b54:result=0x4000
            else:return
            u.reg_write(A.UC_ARM_REG_R0,result);u.reg_write(A.UC_ARM_REG_PC,u.reg_read(A.UC_ARM_REG_LR))
        e.u.hook_add(UC_HOOK_CODE,services)
        e.services.add(0x536b9f1c)

    def call(self,name,*args):
        self.e.call(self.symbols['m10v_dng_capture_'+name],*args)
        return self.e.u.reg_read(A.UC_ARM_REG_R0)

    def word(self,p):return struct.unpack('<I',self.e.u.mem_read(p,4))[0]

    def allocate(self):
        self.e.call(0x5352125c,self.owner,self.r)
        return self.word(self.r+0x310)

    def attach(self):
        e=self.e
        e.w32(self.si+0x74274,8)
        self.adjust=(0x31535441,8,0x1234,0x5678)
        e.u.mem_write(self.si+0x74330,struct.pack('<4I',*self.adjust))
        e.u.mem_write(self.si+0x76d,bytes((0,28)));e.u.mem_write(self.si+0x794,b'\x08')
        self.call('attach',self.r)

    def previews(self,raw_only=False):
        e=self.e;self.payloads=[b'THUMB-'+bytes(range(251)),b'PREVIEW-'+bytes(range(255))*3]
        for i,(offset,capacity) in enumerate(((0x148,0xfc00),(0x178,0x4000))):
            p=0x76000000+i*0x10000 if raw_only else e.alloc(len(self.payloads[i]))
            if not raw_only:e.u.mem_write(p,self.payloads[i])
            e.u.mem_write(self.r+offset,struct.pack('<6I',p,0,capacity,len(self.payloads[i]),1,0))
            e.u.mem_write(self.r+offset+17,b'\xa5\xa5\xa5') # Native byte enum padding.
        self.rgb=0x77000000 if raw_only else e.alloc(57600)
        if not raw_only:e.u.mem_write(self.rgb,b'RGB'*19200)
        e.w32(self.r+0x954,self.rgb);e.w32(self.r+0x1a4,57600)
        for offset in (0x70,0xb0,0xd0,0xf0,0x110):
            e.u.mem_write(self.r+offset,struct.pack('<4I6H4B',1,0x73000000,0x74000000,0,
                160,120,160,120,0,0,2,0,0,0))
        e.w32(self.r+0x60,0x70000000)
        dimensions=e.alloc(4);e.w32(self.r+0x230,dimensions)
        e.u.mem_write(dimensions,struct.pack('<HH',6000,4000))
        e.call(0x5350e624,self.r,6)

    def test_policy_frozen_before_reservation_and_native_pool_owns_extra_extent(self):
        self.assertEqual(self.call('prepare',self.r),1)
        self.policy=1;self.assertEqual(self.call('prepare',self.r),1)
        bank=self.allocate();self.assertTrue(bank)
        self.assertGreater(self.allocations[-1],0x52840+0x74270)
        self.assertEqual(self.word(self.r+0x370),0x52840)
        self.attach();self.assertEqual(self.call('stock',self.r),1)
        self.assertEqual(bytes(self.e.u.mem_read(self.si+0x76d,2)),bytes((12,16)))
        self.assertEqual(self.word(self.si+0x74330),0)
        self.assertEqual(bytes(self.e.u.mem_read(self.original_plan,0x404)),self.original_bytes)
        self.assertNotEqual(self.word(self.r+0x1c),self.original_plan)
        self.e.call(0x53521d14,self.owner,self.r,8)
        self.assertEqual(self.frees,[bank]);self.assertEqual(self.word(self.r+0x310),0)

    def test_stock_previews_and_body_wb_survive_filtered_pass_and_dng_only_repointing(self):
        self.call('prepare',self.r);self.allocate();self.attach();self.previews()
        self.assertEqual(self.call('encoded',self.r+0x9b8),1)
        self.assertEqual(self.call('stock',self.r),0)
        self.assertEqual(bytes(self.e.u.mem_read(self.si+0x76d,2)),bytes((0,28)))
        self.assertEqual(tuple(struct.unpack('<4I',self.e.u.mem_read(self.si+0x74330,16))),self.adjust)
        self.assertEqual(bytes(self.e.u.mem_read(self.req+12,2)),b'\1\1')
        e=self.e;e.call(0x5350e624,self.r,7);c=self.r+0xb4c
        e.services.update((0x536a2f50,0x536a3008))
        for kind,index in ((1,0),(3,1)):
            output=e.alloc(0x50);self.call('select',0,output,c,kind)
            p=self.word(output+0x34);n=self.word(output+0x28)
            self.assertEqual(bytes(e.u.mem_read(p,n)),self.payloads[index])
            e.u.mem_write(self.word(self.r+(0x148 if index==0 else 0x178)),b'X'*n)
            self.assertEqual(bytes(e.u.mem_read(p,n)),self.payloads[index])
        output=e.alloc(0x50);self.call('select',0,output,c,4)
        self.assertEqual(bytes(e.u.mem_read(self.word(output+0x34),57600)),b'RGB'*19200)
        descriptor=e.alloc(0x600);e.w32(descriptor+0x134,self.si)
        self.call('metadata',c,descriptor)
        clone=self.word(descriptor+0x134)
        self.assertNotEqual(clone,self.si)
        self.assertEqual(bytes(e.u.mem_read(clone+0x76d,2)),bytes((12,16)))
        self.assertEqual(bytes(e.u.mem_read(clone+0x77c,1)),b'\x0b')
        group=e.alloc(0x365c);e.call(0x5350e278,self.r,7,self.owner)
        e.w32(group+0x3648,self.r+0x5f0+32*7)
        self.assertEqual(self.call('canonical',group,clone),self.si)
        self.assertEqual(self.call('canonical',group,clone+4),clone+4)
        e.call(0x53521d14,self.owner,self.r,8)
        self.assertEqual(self.call('canonical',group,clone),clone)

    def test_raw_only_keeps_single_plan_and_never_cpu_reads_preview_planes(self):
        self.e.u.mem_write(self.req+12,b'\0\1')
        self.call('prepare',self.r);self.allocate();self.attach();self.previews(raw_only=True)
        self.assertEqual(self.call('encoded',self.r+0x9b8),1)
        self.assertEqual(self.word(self.r+0x1c),self.original_plan)
        self.assertEqual(self.call('stock',self.r),1)

    def test_second_develop_restores_full_input_after_native_center_crop(self):
        # Original BackResize mode0 copies its cropped scratch descriptor back
        # over the Develop source. A second Develop must start from full banks.
        for width,height in ((6000,4000),(4800,3200),(3360,2240)):
            with self.subTest(width=width,height=height):
                self.setUp()
                e=self.e;r=self.r
                self.call('prepare',r);self.allocate();self.previews()
                for index in range(5):
                    e.u.mem_write(r+0x70+32*index,struct.pack('<4I6H4B',
                        1,0x73000000+index*0x100000,0x74000000+index*0x100000,0,
                        6000,4000,6016,4000,0,0,2,0,0,0))
                original=bytes(e.u.mem_read(r+0x70,160))
                self.attach()
                module=e.alloc(0x8b00)
                e.w32(module+0x8a44,self.si)
                e.u.mem_write(self.si+0xb38,struct.pack('<HH',width,height))
                e.call(0x534fec98,module,r+0x70,0)
                # The actual mode0 continuation at534ff494..49c copies this
                # native scratch into source; bind main as the alias branch.
                e.call(0x536a3d84,r+0x70,module+0x8a48)
                e.call(0x536a3d84,r+0xb0,module+0x8a48)
                cropped=bytes(e.u.mem_read(r+0x70,32))
                self.assertEqual(struct.unpack_from('<HH',cropped,16),(width,height))
                displacement=((4000-height)//2)*6016+(6000-width)//2
                self.assertEqual(self.word(r+0x74),0x73000000+displacement)
                self.assertEqual(self.call('encoded',r+0x9b8),1)
                self.assertEqual(bytes(e.u.mem_read(r+0x70,160)),original)
                e.call(0x5350e624,r,4)
                self.assertEqual(self.word(r+0x984),0x73000000)
                self.assertEqual(self.word(r+0x988),0x74000000)
                self.assertEqual(e.assertions,[])

    def test_failed_retention_restores_input_for_the_stock_second_pass(self):
        self.call('prepare',self.r);self.allocate();self.previews()
        original=bytes(self.e.u.mem_read(self.r+0x70,160))
        self.attach()
        self.e.w32(self.r+0x74,0x73001234)
        self.e.w32(self.r+0x178+12,0x5000)  # Native encoded size exceeds capacity.
        self.assertEqual(self.call('encoded',self.r+0x9b8),0xfffffffd)  # ARM r0: -3.
        self.assertEqual(bytes(self.e.u.mem_read(self.r+0x70,160)),original)

    def test_on_and_jpeg_only_keep_original_size_plan_and_processing(self):
        for enabled,jpeg,raw in ((1,1,1),(0,1,0)):
            with self.subTest(enabled=enabled,jpeg=jpeg,raw=raw):
                self.setUp();self.policy=enabled;self.e.u.mem_write(self.req+12,bytes((jpeg,raw)))
                self.assertEqual(self.call('prepare',self.r),0)
                self.assertEqual(self.call('resource_size',self.r,8),0x52840)
                self.assertEqual(self.word(self.r+0x1c),self.original_plan)

    def test_native_pool_allocation_failure_never_binds_and_can_retry_without_retarget(self):
        self.assertEqual(self.call('prepare',self.r),1)
        self.fail_alloc=True
        self.e.call(0x5352125c,self.owner,self.r)
        self.assertEqual(self.e.u.reg_read(A.UC_ARM_REG_R0),0)
        self.assertEqual(self.word(self.r+0x310),0)
        self.policy=1;self.fail_alloc=False
        self.assertEqual(self.call('prepare',self.r),1)
        self.assertTrue(self.allocate())
        self.attach();self.assertEqual(self.call('stock',self.r),1)

    def test_retention_failure_restores_native_dual_outputs_without_partial_metadata(self):
        self.call('prepare',self.r);self.allocate();self.attach();self.previews()
        e=self.e;generation=self.word(self.si+0x74274)
        e.w32(self.si+0x74280,0x3252434d)
        e.w32(self.r+0x178+12,0x5000) # Beyond original capacity: no unsafe copy.
        self.assertEqual(self.call('encoded',self.r+0x9b8),0xfffffffd)
        self.assertEqual(self.call('stock',self.r),1)
        self.assertEqual(self.word(self.r+0x57f8+16),5)
        self.assertEqual(self.word(self.r+0x57f8+40),0)
        self.assertEqual(bytes(e.u.mem_read(self.req+12,2)),b'\1\1')
        for si in (self.si,self.si+0x71248):
            self.assertEqual(bytes(e.u.mem_read(si+0x76c,3)),bytes((3,12,16)))
            self.assertEqual(bytes(e.u.mem_read(si+0x77c,1)),b'\x0b')
        self.assertEqual(self.word(self.si+0x74274),generation)
        self.assertEqual(self.word(self.si+0x74270),0)
        self.assertEqual(self.word(self.si+0x74280),0)
        self.assertEqual(self.word(self.si+0x74330),0)
        self.assertEqual(self.call('encoded',self.r+0x9b8),0,'failed stock path never publishes partial retention')
        e.call(0x5350e624,self.r,7);descriptor=e.alloc(0x600);e.w32(descriptor+0x134,self.si)
        self.call('metadata',self.r+0xb4c,descriptor)
        self.assertEqual(self.word(descriptor+0x134),self.si)
        bank=self.word(self.r+0x310);e.call(0x53521d14,self.owner,self.r,8)
        self.assertEqual(self.frees,[bank])

    def test_missing_bank_shares_preview_and_reports_once_at_safe_codec_boundary(self):
        self.assertEqual(self.call('prepare',self.r),1)
        self.assertNotEqual(self.word(self.r+0x1c),self.original_plan)
        self.call('attach',self.r) # Native producer invariant fault: no resource bound.
        self.assertEqual(self.word(self.r+0x1c),self.original_plan,
                         'pre-Develop fallback must not leave the duplicate Develop in the schedule')
        self.assertEqual(self.call('prepare',self.r),1)
        self.assertEqual(self.word(self.r+0x1c),self.original_plan,
                         'retry must not reinstall the abandoned two-pass schedule')
        self.assertEqual(self.call('stock',self.r),0)
        self.assertEqual(self.word(self.r+0x57f8+16),7)
        self.previews()
        self.assertEqual(self.call('encoded',self.r+0x9b8),0xfffffff8)
        self.assertEqual(self.call('encoded',self.r+0x9b8),0)
        self.assertEqual(bytes(self.e.u.mem_read(self.req+12,2)),b'\1\1')
