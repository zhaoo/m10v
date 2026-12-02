"""Production prepare executes native capacity ABI and reads captured crop/scale."""
from pathlib import Path
import struct
import unittest
from unicorn import UC_HOOK_CODE,UC_HOOK_MEM_READ,arm_const as A
from tests.test_gr3_isp_base import StockISP
from tests import test_gr3_dng_capture_arm as capture_tests
class DngCapacityAbiArmTests(unittest.TestCase):
 @classmethod
 def setUpClass(cls):capture_tests.DngCaptureArmTests.setUpClass.__func__(cls)
 def test_prepare_executes_original_calculator_with_real_si_in_r1(self):
  e=StockISP(self.rom);r=e.alloc(0x6000);si=e.alloc(0x74340);q=e.alloc(0x40)
  e.w32(r,0x53d0fc90);e.w32(r+0x4778,0x31545653);e.w32(r+0x18,1)
  e.w32(r+0x44c8,si);e.w32(r+0x5c,q);e.w32(q,0x53d0fe60)
  e.u.mem_write(q+12,b'\1\1');e.w32(r+0x370,0x52840);e.u.mem_write(r+0x2e0,b'\1')
  e.u.mem_write(si+0x76c,bytes((3,12,16)));e.u.mem_write(si+0x77c,b'\x19');e.u.mem_write(si+0x794,b'\4')
  manager=e.alloc(0x218);e.w32(manager+0x20,0x74340);e.w32(manager+0x88,si);e.w32(0x55345328,manager)
  plans=e.alloc(0x4000);e.call(0x53511418,plans,1);original=plans+0x408
  # Earlier native53510800/53510cec already initialized this singleton in the
  # real reservation path. Its initialized scalar branch has no heap/FS call.
  manager=e.alloc(0x218);e.w32(0x55345328,manager)
  e.w32(manager+0x20,0x74340);e.w32(manager+0x88,si)
  e.w32(0x55363bb4,1);calls=[];reads=[]
  def word(p):return struct.unpack('<I',e.u.mem_read(p,4))[0]
  def hook(u,at,size,_):
   if at==0x53664b54:
    calculator=u.reg_read(A.UC_ARM_REG_R0);actual=u.reg_read(A.UC_ARM_REG_R1)
    self.assertNotEqual(calculator,si);self.assertEqual(actual,si)
    self.assertEqual(word(calculator),0x53d53f58);calls.append(actual);return
   if at in(0x536af2a8,0x536a27e8,0x53852374,0x535964c4):self.fail('scalar capacity query allocated or accessed FS')
   if at in(0x540bb000,0x540bb020):
    u.reg_write(A.UC_ARM_REG_R0,0);u.reg_write(A.UC_ARM_REG_PC,u.reg_read(A.UC_ARM_REG_LR))
  def read(u,access,address,size,value,_):
   if address<=si+0x7b6<address+size or address<=si+0x7b8<address+size:reads.append(address)
  e.u.hook_add(UC_HOOK_CODE,hook);e.u.hook_add(UC_HOOK_MEM_READ,read)
  reserved=[]
  for crop,scale in((0,1.0),(1,1.25)):
   e.u.mem_write(r+0x57f8,bytes(0x600));e.w32(r+0x1c,original)
   e.u.mem_write(si+0x7b6,bytes([crop]));e.u.mem_write(si+0x7b8,struct.pack('<f',scale))
   e.call(self.symbols['m10v_dng_capture_prepare'],r)
   self.assertEqual(e.u.reg_read(A.UC_ARM_REG_R0),1)
   reserved.append(word(r+0x57f8+32))
  self.assertEqual(calls,[si,si]);self.assertIn(si+0x7b6,reads);self.assertIn(si+0x7b8,reads)
  self.assertNotEqual(*reserved);self.assertEqual(e.assertions,[])
if __name__=='__main__':unittest.main()
