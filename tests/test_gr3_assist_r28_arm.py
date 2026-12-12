"""R28 diagnostics: execute the exported firmware against bounded RAM and SD doubles."""
import hashlib, json, os, struct, subprocess, unittest, zlib
from pathlib import Path
from tests import test_gr3_companion_ui_owner_arm as native, test_companion_server as http
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_ARM, UC_HOOK_CODE
from unicorn.arm_const import (UC_ARM_REG_R0, UC_ARM_REG_SP, UC_ARM_REG_LR,
                               UC_ARM_REG_PC, UC_ARM_REG_CPSR)

ROOT = Path(__file__).resolve().parents[1]
OWNER, STACK, END = 0x55860000, 0x55f00000, 0x55fff000
DNG = OWNER + 0x76c0
PREFIX = 'm10v_dng_filter_camera_'
DECODE = """import{readFileSync}from'node:fs';import{decodeFrameMap}from'./node/gr3-frames.mjs';
const b=readFileSync(process.argv[1]),d=decodeFrameMap(b,b.readUInt32LE(b.length-8)).decoded;
process.stdout.write(d.subarray(0x10870,0x10870+d.readUInt32LE(0x1086c)));"""

class R28Server(http.Server):
    extra_flags=['-DM10V_R28=1']

    def test_32_fields_and_signed_http_write_readback(self):
        url='/m10v/v1/extensions/'
        contract=json.loads((ROOT/'contracts/extensions-r28.json').read_text())
        status,caps=self.request('GET',url+'capabilities')
        self.assertEqual(status,200)
        self.assertEqual([{k:v for k,v in f.items() if k!='supported'} for f in caps['fields']],
            [{k:f[k] for k in ('key','min','max','persistence')} for f in contract['fields']])
        self.assertEqual(caps['contractHash'],hashlib.sha256(json.dumps(contract,sort_keys=True,separators=(',',':')).encode()).hexdigest())
        for seq,(name,value) in enumerate([('filmAdjustments',0x5ce00002),('dngFilter',1),('shootingAssist',3)]):
            status,s=self.request('GET',url+'state')
            self.assertEqual(status,200)
            self.assertEqual(s['activeFilmId'],34)
            self.assertEqual(len(s['values']),32)
            ident=('%02x'%(seq+1))*16
            patch=dict(requestId=ident,bootId=self.boot,contractHash=caps['contractHash'],
                       baseRevision=s['revision'],field=name,value=value)
            self.assertEqual(self.request('POST',url+'operations',patch)[0],202)
            for _ in range(8):
                _,receipt=self.request('GET',url+'operations/'+ident)
                if receipt['status']=='committed':break
            self.assertEqual(receipt['status'],'committed')
            self.assertEqual(receipt['snapshot']['values'][name],value)
            self.assertEqual(self.request('GET',url+'state')[1],receipt['snapshot'])

for case in http.Server.__dict__:
    if case.startswith('test_'):setattr(R28Server,case,None)

class R28Owner(native.ProductionOwner):
    feature_flags=['-DM10V_COMPANION_EXT_WB=1','-DM10V_R28=1']
    native_sources=['native/companion/extensions_json.c']
    extra_roots=['m10v_extensions_parse']
    extra_ports=['m10v_camera_library_remote_read','m10v_camera_library_remote_adjust',
        'm10v_camera_library_box_id','m10v_debug_log']+[PREFIX+key for key in
        ('assist','assist_generation','set_assist','generation','save','value','status')]

    def extra_port(self,m,pc,args):
        name=next(k for k in self.extra_ports if self.ports[k]==pc)
        if name=='m10v_camera_library_remote_read':
            m.set(args[2],m.tuning)
            return 1
        if name==PREFIX+'value':return m.dng
        if name==PREFIX+'assist':return m.mode
        if name==PREFIX+'assist_generation':return m.generation
        if name=='m10v_debug_log':
            self.assertEqual(args[0],434)
            m.trace.append(args[1:])
        if name in (PREFIX+'save',PREFIX+'set_assist','m10v_camera_library_remote_adjust'):
            self.assertEqual(m.mutation,1)
            if name==PREFIX+'save':m.dng=args[0]
            elif name==PREFIX+'set_assist':
                m.mode=args[0]
                m.generation+=1
            else:m.tuning=args[1]
        return 0

    def test_r28_json_owner_cas_readback_switch_conflict_and_duplicate(self):
        m=self.machine()
        m.trace=[];m.tuning=m.dng=m.generation=0;m.mode=3
        m.run(self.symbols['m10v_companion_ui_init'],OWNER)
        wire=m.word(OWNER+0x6400+16)
        m.run(self.symbols['m10v_companion_ui_start'],OWNER)
        self.assertEqual(self.exchange(m,wire,2,1,bytes([7]*16))[0],0)
        code,state=self.exchange(m,wire,4,5)
        self.assertEqual(code,0)
        self.assertEqual(struct.unpack_from('<I',state,12)[0]>>29,7)
        self.assertTrue(34<=struct.unpack_from('<I',state,148)[0]<44)
        contract=json.loads((ROOT/'contracts/extensions-r28.json').read_text())
        digest=hashlib.sha256(json.dumps(contract,sort_keys=True,separators=(',',':')).encode()).hexdigest()
        def patch(seq,field,v):
            raw=json.dumps(dict(requestId=bytes([seq]*16).hex(),bootId='07'*16,contractHash=digest,
                baseRevision=state[-32:].hex(),field=field,value=v)).encode()
            m.u.mem_write(0x558e0000,raw)
            self.assertEqual(m.run(self.symbols['m10v_extensions_parse'],0x558e0000,len(raw),0x558e1000,0x558e3000),0)
            return bytes(m.u.mem_read(0x558e3000,104))
        for i,(name,value) in enumerate([('filmAdjustments',0x5ce00002),('dngFilter',1),('shootingAssist',2)]):
            seq=6+4*i
            data=patch(seq,name,value)
            code,state=self.exchange(m,wire,seq,6,data)
            self.assertEqual(code,0)
            self.assertEqual(struct.unpack_from('<I',state,20+4*(29+i))[0],value)
            self.assertEqual(self.exchange(m,wire,seq+2,6,data)[0],0)
            self.assertEqual(len(m.trace),i+1)
        old=m.tone
        m.tone=26
        self.assertEqual(self.exchange(m,wire,18,6,patch(18,'filmAdjustments',1))[0],7)
        m.tone=old;m.generation+=2
        self.assertEqual(self.exchange(m,wire,20,6,patch(20,'shootingAssist',3))[0],7)
        self.assertEqual(len(m.trace),3)

for case in native.ProductionOwner.__dict__:
    if case.startswith('test_'):setattr(R28Owner,case,None)

@unittest.skipUnless(os.getenv('M10V_R28_CANDIDATE'), 'requires R28 diagnostic firmware')
class Assist(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        folder = Path(os.environ['M10V_R28_CANDIDATE'])
        cls.manifest = json.loads((folder/'M10V-runtime-manifest.json').read_text())
        cls.symbol = cls.manifest['symbols']
        cls.rom = subprocess.check_output(['node','--input-type=module','-e',DECODE,
                                           str(folder/'fwdc239b.bin')],cwd=ROOT)
        receipt = json.loads((folder/'M10V-build-receipt.json').read_text())
        assert hashlib.sha256((folder/'fwdc239b.bin').read_bytes()).hexdigest() == receipt['candidate_sha256']
        assert cls.manifest['companion']['extensions']['features']['r28']

    def setUp(self):
        self.u = Uc(UC_ARCH_ARM, UC_MODE_ARM)
        self.u.mem_map(0x53000000,0x3000000)
        self.u.mem_write(0x53000000,self.rom)
        self.put(0x55063910,1)
        self.put(0x55063988,OWNER)
        self.put(DNG,0x444e4700,7,0,0,0,OWNER,0x31434744,3)

    def put(self,address,*values):
        self.u.mem_write(address,struct.pack('<%dI'%len(values),*values))

    def call(self,name,*args):
        for i,v in enumerate(args):
            self.u.reg_write(UC_ARM_REG_R0+i,v)
        self.u.reg_write(UC_ARM_REG_SP,STACK)
        self.u.reg_write(UC_ARM_REG_LR,END)
        self.u.emu_start(self.symbol[name],END,count=2000000)
        self.assertEqual(self.u.reg_read(UC_ARM_REG_PC),END)
        return self.u.reg_read(UC_ARM_REG_R0)

    def test_stock_and_dim_drive_at_actual_patch_site(self):
        for mode in [0,1,2,3,4]:
            if mode == 4:
                self.put(0x55063910,0)
            else:
                self.assertEqual(self.call(PREFIX+'set_assist',mode),0)
            for value in [7,8,9,0xffffffff]:
                args=[0x120+i for i in range(13)]+[STACK,END]
                args[3],args[5],args[6]=value,0x55900000,8
                for i,v in enumerate(args):
                    self.u.reg_write((UC_ARM_REG_R0+i if i<13 else [UC_ARM_REG_SP,UC_ARM_REG_LR][i-13]),v)
                self.put(args[5]+32,0xffffffff)
                end=0x533f4aa8 if value>8 else 0x533f4b1c
                self.u.emu_start(0x533f4b0c,end,count=250)
                self.assertEqual(self.u.reg_read(UC_ARM_REG_PC),end)
                if value>8:
                    args[3]=2 if mode in (1,3) else 3
                self.assertEqual(self.u.mem_read(args[5]+34,1)[0],args[3] if value>8 else 255)
                self.assertEqual([self.u.reg_read(i) for i in
                    [*range(UC_ARM_REG_R0,UC_ARM_REG_R0+13),UC_ARM_REG_SP,UC_ARM_REG_LR]],args)
                self.assertEqual(self.u.reg_read(UC_ARM_REG_CPSR)>>28,{7:8,8:6,9:2,0xffffffff:10}[value])

    def test_assist_session_generation_without_dng_change(self):
        original=self.u.mem_read(DNG,28)
        for i,mode in enumerate([0,2,3,1,3],1):
            self.assertEqual(self.call(PREFIX+'set_assist',mode),0)
            self.assertEqual(self.call(PREFIX+'assist'),mode)
            self.assertEqual(self.call(PREFIX+'assist_generation'),i)
        self.assertNotEqual(self.call(PREFIX+'set_assist',4),0)
        self.assertEqual(self.u.mem_read(DNG,28),original)

    def test_charge_sources_busy_warning_and_invalid_percent(self):
        p,b=0x55900000,0x55910000
        self.put(0x55348f70,p)
        self.put(p+0x5c,b,b+16)
        self.put(b+4,(67<<24)|(3<<16)|1)
        self.assertEqual(self.call(PREFIX+'charge'),0)
        self.put(0x55349090,1)
        self.assertEqual(self.call(PREFIX+'charge'),67)
        for src,level,pct,index,expected in [(1,4,100,1,100),(1,2,1,1,1),(1,1,15,1,0),
                (1,3,101,1,0),(2,3,55,1,0),(1,4,55,0x8001,0),(1,4,0,1,0)]:
            self.put(p+0xac,index)
            self.put(b+20,(pct<<24)|(level<<16)|src)
            self.assertEqual(self.call(PREFIX+'charge'),expected)
        self.put(0x55348f70,0x7ffffff0)
        self.assertEqual(self.call(PREFIX+'charge'),0)

    def test_pixels_do_not_touch_row_padding(self):
        p=0x55900004
        for scale in (1,2):
            stride=360*scale+8
            for percent in (0,1,20,57,100,101):
                length=4*stride*11*scale
                self.u.mem_write(p-4,b'\x55'*(length+8))
                self.call(PREFIX+'digits',p,stride,scale,percent)
                data=self.u.mem_read(p-4,length+8)
                self.assertEqual(data[:4]+data[-4:],b'\x55'*8)
                for j in range(11*scale):
                    row=data[4+j*4*stride:4+(j+1)*4*stride]
                    start=31*scale*4 if 1<=percent<=100 else 0
                    self.assertEqual(row[start:],b'\x55'*(len(row)-start))
                    self.assertNotIn(b'\x55',row[:start])

    def test_live_overlay_without_custom_grid_invalidates_and_retires(self):
        live,canvas,bitmap,grid,pixels=0x55900000,0x55910000,0x55920000,0x55930000,0x55a00000
        p,b=0x55940000,0x55950000
        self.put(0x55348f70,p)
        self.put(0x55349090,1)
        self.put(p+0x5c,b)
        self.put(b+4,(67<<24)|(3<<16)|1)
        self.put(live+4,canvas)
        self.put(live+0x15c,canvas,grid)
        self.put(canvas+0xec,bitmap)
        self.u.mem_write(canvas+0x9e,b'\1')
        self.u.mem_write(bitmap+2,b'\5')
        self.u.mem_write(0x533ad308,bytes.fromhex('1eff2fe1'))
        guide='m10v_guides_camera_'
        for scale in (1,2):
            self.call(PREFIX+'set_assist',3)
            self.call(guide+'init',OWNER)
            self.put(OWNER+0x6608,live)
            width,height=360*scale,240*scale
            self.put(canvas+0x28,width,height)
            self.put(bitmap+4,width*height*4,pixels)
            self.u.mem_write(bitmap+0x18,struct.pack('<4H',width,height,width,height))
            self.call(guide+'update',live)
            self.call(guide+'prepare',canvas)
            self.assertEqual(self.u.mem_read(canvas+0xa0,1),b'\1')
            self.call(guide+'paint',canvas,bitmap)
            pos=pixels+scale*4*(19*width+318)
            self.assertEqual(self.u.mem_read(pos,4),bytes.fromhex('202020d0'))
            self.assertEqual(self.call(guide+'suppress_grid',grid,bitmap),0)
            self.call(PREFIX+'set_assist',1)
            self.call(guide+'update',live)
            self.u.mem_write(canvas+0xa0,b'\0')
            self.call(guide+'prepare',canvas)
            self.assertEqual(self.u.mem_read(canvas+0xa0,1),b'\1')
            self.put(pos,0)
            self.call(guide+'paint',canvas,bitmap)
            self.assertEqual(self.u.mem_read(pos,4),bytes(4))

    def test_contract_and_native_field_guards(self):
        contract=json.loads((ROOT/'contracts/extensions-r28.json').read_text())
        digest=hashlib.sha256(json.dumps(contract,sort_keys=True,separators=(',',':')).encode()).hexdigest()
        self.assertIn(digest.encode(),self.rom)
        self.assertEqual(contract['fields'][:29],json.loads((ROOT/'contracts/extensions-v1.json').read_text())['fields'])
        for field,value,ok in [(29,0,1),(29,0x5ce00000,1),(29,0x40000000,1),
                (29,8,0),(29,1<<20,0),(29,0x7fffffff,0),(30,2,0),(31,3,1),(31,4,0),(32,0,0)]:
            self.assertEqual(self.call('m10v_extensions_writable',field,value),ok)

    def test_journal_read_failure_preserves_other_films(self):
        state=bytearray(184)
        struct.pack_into('<IHHI',state,0,0x5630314d,5,184,17)
        for i in range(10):
            struct.pack_into('<HBBBBBB',state,12+8*i,34+i,0,0,0,3,5,6)
        struct.pack_into('<I',state,180,zlib.crc32(state[:180]))
        record=struct.pack('<II',0x3141544d,2)+state+struct.pack('<10I',1,2,*([0]*8))
        files={b'M10VT0B.BIN':record+struct.pack('<I',zlib.crc32(record))}
        fs=0x558f0000
        self.put(fs+8,fs+64)
        self.put(fs+64,fs+128)
        self.put(fs+160,1)
        reads=[]
        def hook(u,pc,size,ctx):
            args=[u.reg_read(UC_ARM_REG_R0+i) for i in range(4)]
            result=1
            if pc==0x53828014:
                result=fs
            elif pc in (0x53825648,0x53825fa8):
                _,s,n,ptr=args
                key=bytes(u.mem_read(s,11))
                if pc==0x53825648:
                    reads.append(key)
                    result=int(key in files and (not failing or len(reads)<=2))
                    if result:
                        u.mem_write(ptr,files[key])
                else:
                    files[key]=bytes(u.mem_read(ptr,n))
            u.reg_write(UC_ARM_REG_R0,result)
            u.reg_write(UC_ARM_REG_PC,u.reg_read(UC_ARM_REG_LR))
        for pc in (0x53828014,0x53825648,0x53825fa8,self.symbol['m10v_companion_ui_storage_enter'],
                   self.symbol['m10v_companion_ui_storage_leave']):
            self.u.hook_add(UC_HOOK_CODE,hook,begin=pc,end=pc)
        for failing in (True,False):
            reads.clear()
            result=self.call('m10v_camera_library_remote_adjust',0,0x5ce00000)
            if failing:
                self.assertNotEqual(result,0)
                self.assertEqual(len(files),1)
            else:
                self.assertEqual(result,0)
                page=files[b'M10VT0A.BIN']
                self.assertEqual(struct.unpack_from('<II',page,192),(0x5ce00000,2))
                self.assertEqual(zlib.crc32(page[:-4]),struct.unpack_from('<I',page,232)[0])
