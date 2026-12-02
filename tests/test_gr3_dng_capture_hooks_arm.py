"""Execute every arbitrary-site DNG shim with hostile caller-clobbering helpers."""
from pathlib import Path
import struct,unittest
from unicorn import Uc,UC_ARCH_ARM,UC_MODE_ARM,UC_HOOK_CODE
from unicorn import arm_const as A
from scripts.build_gr3_dng_capture import build
ROOT=Path(__file__).resolve().parents[1]
class DngHookArmTests(unittest.TestCase):
 @classmethod
 def setUpClass(cls):
  cls.rom=(ROOT/'builds/gr3-extension-validation/official-rtos.bin').read_bytes()
  cls.exports={f'm10v_dng_capture_{n}':0x54100000+i*0x100 for i,n in enumerate(('prepare','resource_size','encoded','metadata','select'))}
  cls.exports['m10v_lifecycle_phase']=0x54100500
  cls.code,cls.report=build(cls.rom,0x54110000,cls.exports)
 def run_shim(self,index,negative=False):
  q=self.report['patches'][index];u=Uc(UC_ARCH_ARM,UC_MODE_ARM)
  u.mem_map(0x53000000,0x1200000);u.mem_map(0x60000000,0x20000)
  u.mem_write(0x53000000,self.rom);u.mem_write(self.report['base'],self.code)
  u.reg_write(A.UC_ARM_REG_C1_C0_2,0xf00000);u.reg_write(A.UC_ARM_REG_FPEXC,0x40000000)
  initial=[0x60000100+i*0x100 for i in range(13)]
  for i,v in enumerate(initial):u.reg_write(getattr(A,f'UC_ARM_REG_R{i}'),v)
  u.reg_write(A.UC_ARM_REG_SP,0x6001ff00);u.reg_write(A.UC_ARM_REG_LR,0x53000100)
  u.reg_write(A.UC_ARM_REG_CPSR,0xa0000013);u.reg_write(A.UC_ARM_REG_FPSCR,0x00400000)
  for i in range(32):u.reg_write(getattr(A,f'UC_ARM_REG_D{i}'),0x1122334455000000+i)
  u.mem_write(initial[11]-0x30,struct.pack('<I',0x12345678))
  calls=[]
  def helper(u,at,size,d):
   if at not in self.exports.values():return
   calls.append((at,u.reg_read(A.UC_ARM_REG_R0),u.reg_read(A.UC_ARM_REG_R1)))
   lr=u.reg_read(A.UC_ARM_REG_LR)
   for i in range(13):u.reg_write(getattr(A,f'UC_ARM_REG_R{i}'),0xcafe0000+i)
   for i in range(32):u.reg_write(getattr(A,f'UC_ARM_REG_D{i}'),i)
   u.reg_write(A.UC_ARM_REG_CPSR,0x60000013);u.reg_write(A.UC_ARM_REG_FPSCR,0)
   u.reg_write(A.UC_ARM_REG_R0,0xffffffff if negative else 1);u.reg_write(A.UC_ARM_REG_PC,lr)
  u.hook_add(UC_HOOK_CODE,helper)
  end=0x53000100 if negative else q['address']+4
  u.emu_start(q['entry'],end,count=1000)
  self.assertEqual(u.reg_read(A.UC_ARM_REG_PC),end)
  expected=initial[:]
  if index==0:
   if negative:expected[0]=0
   else:expected[12]=0x6001ff00
  if index==2:expected[2]=0x12345678
  for i,v in enumerate(expected):self.assertEqual(u.reg_read(getattr(A,f'UC_ARM_REG_R{i}')),v,(index,i))
  self.assertEqual(u.reg_read(A.UC_ARM_REG_SP),0x6001ff00)
  self.assertEqual(u.reg_read(A.UC_ARM_REG_LR),0x53000100)
  self.assertEqual(u.reg_read(A.UC_ARM_REG_CPSR)&0xf0000000,0xa0000000)
  self.assertEqual(u.reg_read(A.UC_ARM_REG_FPSCR),0x00400000)
  for i in range(32):self.assertEqual(u.reg_read(getattr(A,f'UC_ARM_REG_D{i}')),0x1122334455000000+i)
  if index==3:self.assertEqual(struct.unpack('<I',u.mem_read(initial[9]+0x134,4))[0],0x53000100)
  self.assertEqual(len(calls),2 if index==2 else 1)
 def test_prepare_success_preserves_state_and_replays_prologue(self):self.run_shim(0)
 def test_prepare_failure_uses_original_return_and_preserves_other_state(self):self.run_shim(0,True)
 def test_codec_completion_preserves_full_context(self):self.run_shim(2)
 def test_metadata_replays_store_before_helper_and_preserves_lr(self):self.run_shim(3)
 def test_wrong_official_rom_is_rejected(self):
  with self.assertRaises(ValueError):build(bytes(len(self.rom)),0x54110000,self.exports)
