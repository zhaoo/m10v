"""R29 exported firmware and MN10 menu. Device filesystem and keys are simulated."""
import json
import struct
import unittest
import zlib

from unicorn import UC_HOOK_CODE
from unicorn import arm_const as A
from tests import test_gr3_menu_hub_final as hub
from tests import test_gr3_assist_r28_arm as assist
from unicorn.arm_const import UC_ARM_REG_R0, UC_ARM_REG_PC, UC_ARM_REG_LR
from tests.test_gr3_film_pipeline_current import ROOT


@unittest.skipUnless(assist.os.getenv('M10V_R28_CANDIDATE'), 'requires diagnostic candidate')
class SeriesJournal(unittest.TestCase):
    setUpClass=classmethod(assist.Assist.setUpClass.__func__)
    setUp=assist.Assist.setUp
    put=assist.Assist.put
    call=assist.Assist.call

    def test_expiry_preserves_adjustments_and_stamp_and_roundtrips_journal(self):
        state=bytearray(184)
        struct.pack_into('<IHHI',state,0,0x5630314d,5,184,17)
        for i in range(10):
            struct.pack_into('<HBBBBBB',state,12+8*i,335+i,0,0,0,3,5,6)
        struct.pack_into('<I',state,176,1)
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

        failing=False
        address=0x55910000
        self.u.mem_write(address,bytes(state))
        self.put(assist.OWNER+0x213c,0x3856504d,2)
        self.u.mem_write(assist.OWNER+0x2144,bytes(state))
        for index,level in enumerate((1,2,3,0,2242,3264,(2048|3|12|96|384),0)):
            self.assertEqual(self.call('m10v_camera_library_mutation_begin'),1)
            self.assertEqual(self.call('m10v_camera_library_expiry',address,level),0)
            self.call('m10v_camera_library_mutation_end',address)
            page=files[b'M10VT0A.BIN' if index%2==0 else b'M10VT0B.BIN']
            self.assertEqual(struct.unpack_from('<II',page,192),(1,2))
            self.assertEqual(zlib.crc32(page[:-4]),struct.unpack_from('<I',page,232)[0])
            self.assertEqual(struct.unpack_from('<I',page,184)[0],1|(level<<9))
            self.assertEqual(bytes(self.u.mem_read(address,184)),page[8:192])
            self.assertEqual(page[20:184],state[12:176])
        self.assertNotEqual(self.call('m10v_camera_library_expiry',address,4),0)


class SeriesMenu(unittest.TestCase):
    setUpClass = classmethod(hub.FinalMenuHub.setUpClass.__func__)
    call = hub.FinalMenuHub.call
    call_symbol = hub.FinalMenuHub.call_symbol
    touch = hub.FinalMenuHub.touch
    tap = hub.FinalMenuHub.tap
    art = hub.FinalMenuHub.art

    def setUp(self):
        hub.FinalMenuHub.setUp(self)
        self.file = (ROOT/'web/gr3/MENU-R10.M10').read_bytes()

    def test_menu_uses_new_version_and_keeps_dng(self):
        self.assertEqual(self.art(7),1)
        self.assertEqual(self.call_symbol('m10v_settings_view_hub_artwork',self.view),10)
        for level in range(1,4):
            self.assertEqual(self.art(7,64+3*48+43+level),1)
        self.assertEqual(self.art(13,507),1)

    def test_canister_identity_in_both_versions(self):
        for data in (self.pack,self.file):
            self.file = data
            for film in (33,331,334,335,342,344,0x10016):
                self.assertEqual(self.art(386,film=film),1,film)

    def test_expiry_tap_cycles_only_last_row(self):
        state = hub.RAM+0x5000
        self.call_symbol('m10v_library_init',state)
        self.library_state = bytes(self.arm.mem_read(state,184))
        levels = []
        def boundary(arm,address,size,context):
            if address == self.symbols['m10v_camera_library_expiry']:
                level = arm.reg_read(A.UC_ARM_REG_R1)
                levels.append(level)
                updated = bytearray(self.library_state)
                struct.pack_into('<I',updated,176,level<<9)
                struct.pack_into('<I',updated,180,zlib.crc32(updated[:180]))
                self.library_state = bytes(updated)
                arm.mem_write(arm.reg_read(A.UC_ARM_REG_R0),self.library_state)
                result = 0
            elif address == self.symbols['m10v_camera_library_mutation_begin']:
                result = 1
            elif address == self.symbols['m10v_camera_library_mutation_end']:
                result = 0
            else:
                return
            arm.reg_write(A.UC_ARM_REG_R0,result)
            arm.reg_write(A.UC_ARM_REG_PC,arm.reg_read(A.UC_ARM_REG_LR))
        self.arm.hook_add(UC_HOOK_CODE,boundary)
        self.arm.mem_write(hub.PAGE+0x158+54*4,struct.pack('<I',10))
        self.arm.mem_write(hub.PAGE+0x158+56*4,struct.pack('<I',6))
        self.tap(560,250)
        self.tap(300,450)
        self.assertFalse(levels)
        for _ in range(4):
            self.tap(300,425)
        self.assertEqual(levels,[1,2,3,0])
        self.assertFalse(self.routes)

    def test_r11_switch_year_cast_fade_fog_and_reset(self):
        self.file=(ROOT/'web/gr3/MENU-R11.M10').read_bytes()
        state=hub.RAM+0x5000
        self.call_symbol('m10v_library_init',state)
        self.library_state=bytes(self.arm.mem_read(state,184))
        def boundary(arm,address,size,unused):
            if address==self.symbols['m10v_camera_library_expiry']:
                raw=bytearray(self.library_state)
                struct.pack_into('<I',raw,176,arm.reg_read(A.UC_ARM_REG_R1)<<9)
                struct.pack_into('<I',raw,180,zlib.crc32(raw[:180]))
                self.library_state=bytes(raw)
                arm.mem_write(arm.reg_read(A.UC_ARM_REG_R0),self.library_state)
                result=0
            elif address==self.symbols['m10v_camera_library_mutation_begin']:result=1
            elif address==self.symbols['m10v_camera_library_mutation_end']:result=0
            else:return
            arm.reg_write(A.UC_ARM_REG_R0,result)
            arm.reg_write(A.UC_ARM_REG_PC,arm.reg_read(A.UC_ARM_REG_LR))
        self.arm.hook_add(UC_HOOK_CODE,boundary)
        self.arm.mem_write(hub.PAGE+0x158+54*4,struct.pack('<I',11))
        self.arm.mem_write(hub.PAGE+0x158+56*4,struct.pack('<I',6))
        def key(code):
            self.arm.mem_write(hub.EVENT,struct.pack('<I',code))
            self.call('key',hub.PAGE,hub.EVENT)
        self.tap(560,250)
        self.tap(300,425)
        self.assertEqual(self.draws[-1][:6],(49,0,51,53,60,63))
        self.tap(620,165)
        self.assertEqual(self.draws[-1][0],49)
        key(0xd8)
        self.assertEqual(self.draws[-1][:6],(15,0,51,53,60,63))
        key(0xd1);key(0xcf)
        self.assertEqual(self.draws[-1][2],52)
        self.tap(530,218);self.tap(630,271);self.tap(630,324)
        self.assertEqual(self.draws[-1][2:6],(52,57,61,69))
        self.tap(640,112)
        self.assertEqual(self.draws[-1][:6],(49,0,52,57,61,69))
        key(0xd1)
        self.assertEqual(self.draws[-1][1],5)
        self.tap(640,112)
        self.assertEqual(self.draws[-1][:6],(15,0,52,57,61,69))
        self.tap(600,377)
        self.assertEqual(self.draws[-1][:6],(15,5,51,53,60,63))
        key(0xda)
        self.assertEqual(self.draws[-1][:2],(7,8))
        key(0xd8)
        self.assertEqual(self.draws[-1][:6],(15,0,51,53,60,63))

    def test_r11_artwork_and_captions(self):
        self.file=(ROOT/'web/gr3/MENU-R11.M10').read_bytes()
        self.assertEqual(self.manifest['resources']['texts'][-2:],['Bubblegum','Apollo'])
        for frame in (15,49):
            self.assertEqual(self.art(frame,51),1)
            self.assertEqual(self.call_symbol('m10v_settings_view_hub_artwork',self.view),11)
        self.assertEqual(self.art(7,64+3*48+44),1)

    def test_reserved_bits_and_crc_guard(self):
        state = hub.RAM+0x5000
        self.call_symbol('m10v_library_init',state)
        for word in (0,1,513,1024,1537,2048):
            data = bytearray(self.arm.mem_read(state,184))
            struct.pack_into('<I',data,176,word)
            struct.pack_into('<I',data,180,zlib.crc32(data[:180]))
            self.arm.mem_write(state,bytes(data))
            self.assertEqual(self.call_symbol('m10v_library_valid',state),int(word<2048))

    def test_every_series_film_has_its_own_menu_art(self):
        data = self.file
        catalog = json.loads((ROOT/'web/gr3/film-directory.json').read_text())
        films = [f['id'] for group in catalog['groups'] for f in group['films']]
        self.assertEqual(len(films),74)
        for i,film in enumerate(films,512):
            offset, = struct.unpack_from('<I',data,16+i*16)
            self.assertEqual(struct.unpack_from('<I',data,offset)[0],film)
