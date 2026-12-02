"""Post-cache DNG diagnostics run only for a completed transition; preserve ABI."""
from pathlib import Path
import struct,unittest
from unicorn import UC_HOOK_CODE,arm_const as A
from tests.test_gr3_isp_base import StockISP
from scripts.build_gr3_dng_capture import build
ROOT=Path(__file__).resolve().parents[1]
class DngCompletionBoundaryArmTests(unittest.TestCase):
 @classmethod
 def setUpClass(cls):
  stock=(ROOT/'builds/gr3-extension-validation/official-rtos.bin').read_bytes()
  cls.exports={f'm10v_dng_capture_{n}':0x54100000+i*0x100 for i,n in enumerate(('prepare','resource_size','encoded','metadata','select'))}
  cls.exports['m10v_lifecycle_phase']=0x54100500
  code,report=build(stock,0x54110000,cls.exports);cls.entry=report['patches'][2]['entry']
  rom=bytearray(stock);rom.extend(bytes(0x1110000+len(code)-len(rom)));rom[0x1110000:]=code;cls.rom=bytes(rom)
 def check(self,result):
  e=StockISP(self.rom);u=e.u;frame=e.alloc(0x100)+0x80;context=e.alloc(0x60)
  initial=[0x60000100+i*0x100 for i in range(13)];initial[4]=context;initial[11]=frame
  for i,v in enumerate(initial):u.reg_write(getattr(A,f'UC_ARM_REG_R{i}'),v)
  e.w32(frame-0x30,0x12345678);u.reg_write(A.UC_ARM_REG_SP,0x5effff00)
  u.reg_write(A.UC_ARM_REG_LR,0x53000100);u.reg_write(A.UC_ARM_REG_CPSR,0xa0000013)
  u.reg_write(A.UC_ARM_REG_FPSCR,0x00400000)
  for i in range(32):u.reg_write(getattr(A,f'UC_ARM_REG_D{i}'),0x1122334455000000+i)
  events=[]
  def helper(u,at,n,d):
   if at not in(self.exports['m10v_dng_capture_encoded'],self.exports['m10v_lifecycle_phase']):return
   args=tuple(u.reg_read(r)for r in(A.UC_ARM_REG_R0,A.UC_ARM_REG_R1,A.UC_ARM_REG_R2))
   events.append((at,args));lr=u.reg_read(A.UC_ARM_REG_LR)
   self.assertEqual(u.reg_read(A.UC_ARM_REG_SP),0x5effff00-320)
   # Helpers obey AAPCS callee-saved r4-r11 while destroying all caller
   # registers. The shim intentionally uses r4 between its two C calls.
   for i in(0,1,2,3,12):u.reg_write(getattr(A,f'UC_ARM_REG_R{i}'),0xcafe0000+i)
   for i in range(32):u.reg_write(getattr(A,f'UC_ARM_REG_D{i}'),i)
   u.reg_write(A.UC_ARM_REG_CPSR,0x60000013);u.reg_write(A.UC_ARM_REG_FPSCR,0)
   u.reg_write(A.UC_ARM_REG_R0,(result if at==self.exports['m10v_dng_capture_encoded'] else 0xdead)&0xffffffff)
   u.reg_write(A.UC_ARM_REG_PC,lr)
  u.hook_add(UC_HOOK_CODE,helper);u.emu_start(self.entry,0x53504974,count=1000)
  self.assertEqual(len(events),2 if result else 1)
  if result:self.assertEqual(events[1],(self.exports['m10v_lifecycle_phase'],(context,190,result&0xffffffff)))
  expected=initial[:];expected[2]=0x12345678
  self.assertEqual([u.reg_read(getattr(A,f'UC_ARM_REG_R{i}'))for i in range(13)],expected)
  self.assertEqual(u.reg_read(A.UC_ARM_REG_SP),0x5effff00)
  self.assertEqual(u.reg_read(A.UC_ARM_REG_LR),0x53000100)
  self.assertEqual(u.reg_read(A.UC_ARM_REG_CPSR)&0xf0000000,0xa0000000)
  self.assertEqual(u.reg_read(A.UC_ARM_REG_FPSCR),0x00400000)
  self.assertEqual([u.reg_read(getattr(A,f'UC_ARM_REG_D{i}'))for i in range(32)],[0x1122334455000000+i for i in range(32)])
 def test_zero_result_does_not_log(self):self.check(0)
 def test_retained_transition_logs_once_and_preserves_state(self):self.check(1)
 def test_failed_transition_logs_signed_reason_once_and_preserves_state(self):self.check(-3)
if __name__=='__main__':unittest.main()
