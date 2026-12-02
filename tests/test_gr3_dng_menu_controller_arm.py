"""Native DNG menu: matching artwork, cancel semantics and verified-save result."""
import struct
import unittest
from unicorn import UC_HOOK_CODE
from unicorn import arm_const as A
from tests import test_gr3_menu_hub_final as hub
OWNER,PAGE,RAM=hub.OWNER,hub.PAGE,hub.RAM

class DngMenuControllerTests(unittest.TestCase):
    setUpClass=classmethod(hub.FinalMenuHub.setUpClass.__func__)
    call=hub.FinalMenuHub.call
    call_symbol=hub.FinalMenuHub.call_symbol
    touch=hub.FinalMenuHub.touch
    tap=hub.FinalMenuHub.tap
    art=hub.FinalMenuHub.art

    def setUp(self):
        self.saved=[];self.dng=0;self.save_error=0
        hub.FinalMenuHub.setUp(self)
        def policy(arm,at,size,unused):
            result=None
            for name in ('value','status','refresh','save'):
                if at!=self.symbols.get('m10v_dng_filter_camera_'+name):continue
                result=self.dng if name=='value' else self.save_error if name=='status' else 0
                if name=='save':
                    value=arm.reg_read(A.UC_ARM_REG_R0)
                    if self.save_error:result=self.save_error
                    else:self.saved.append(value);self.dng=value
            if result is not None:
                arm.reg_write(A.UC_ARM_REG_R0,result&0xffffffff)
                arm.reg_write(A.UC_ARM_REG_PC,arm.reg_read(A.UC_ARM_REG_LR))
        self.arm.hook_add(UC_HOOK_CODE,policy)
        self.arm.mem_write(PAGE+0x158+54*4,struct.pack('<I',9))
        self.arm.mem_write(PAGE+0x158+56*4,struct.pack('<I',6))

    def test_native_loader_accepts_mnu9_and_new_title_patch(self):
        self.assertEqual(self.art(8),1,'native loader must accept matching MNU9 resources')
        self.assertEqual(self.call_symbol('m10v_settings_view_hub_artwork',self.view),9)
        self.assertEqual(self.art(13,507),1)

    def test_cancel_does_not_save_and_ok_returns_to_settings_with_committed_value(self):
        self.tap(143,250);self.tap(100,430)
        self.assertEqual(self.draws[-1][0:3],(13,0,507))
        self.tap(100,160)
        self.assertEqual(self.saved,[])
        self.tap(507,439)
        self.assertEqual(self.draws[-1][0],9);self.assertEqual(self.dng,0)
        self.tap(100,430);self.tap(100,160);self.tap(632,439)
        self.assertEqual(self.saved,[1]);self.assertEqual(self.draws[-1][0],9)
        self.assertIn(510,self.draws[-1]);self.assertEqual(self.routes,[])

    def test_uncertain_save_stays_on_picker_and_keeps_committed_state(self):
        self.tap(143,250);self.tap(100,430);self.tap(100,160)
        self.save_error=-5;self.tap(632,439)
        self.assertEqual(self.draws[-1][0],13)
        self.assertEqual((self.dng,self.saved),(0,[]))

    def test_legacy_artwork_does_not_expose_dng_row(self):
        self.arm.mem_write(PAGE+0x158+54*4,struct.pack('<I',8))
        self.tap(143,250);before=len(self.draws);self.tap(100,430)
        self.assertEqual(len(self.draws),before)
