"""Final-BIN failure isolation and same-SI reuse; no codec/DMA durability claim."""
import os,struct,unittest
from unicorn import UC_HOOK_CODE,arm_const as A
from tests import test_gr3_dng_pipeline_current as pipeline
class DngRecoveryCurrentTests(unittest.TestCase):
 @classmethod
 def setUpClass(cls):
  if not os.environ.get('M10V_CURRENT_PIPELINE_CANDIDATE'):
   raise unittest.SkipTest('explicit completed final-BIN candidate required; never build implicitly')
  pipeline.DngPipelineCurrentTests.setUpClass.__func__(cls)
 call=pipeline.DngPipelineCurrentTests.call
 fixture=pipeline.DngPipelineCurrentTests.fixture
 publish_owner=pipeline.DngPipelineCurrentTests.publish_owner
 adjusted_fixture=pipeline.DngPipelineCurrentTests.adjusted_fixture
 make=pipeline.DngPipelineCurrentTests.make
 word=pipeline.DngPipelineCurrentTests.word
 ready=pipeline.DngPipelineCurrentTests.ready
 producer=pipeline.DngPipelineCurrentTests.producer
 encoded=pipeline.DngPipelineCurrentTests.encoded
 def fail_retention(self):
  e,r,o,f,si,q,data,owner=self.ready()
  self.exposure_si=bytes(e.u.mem_read(si,0x74270))
  self.exposure_request=bytes(e.u.mem_read(q,0x40))
  self.producer(e,r,19)
  def corrupt(u,at,n,d):
   if at==self.manifest['symbols']['m10v_dng_capture_encoded']:e.w32(r+0x178+12,0x5000)
  h=e.u.hook_add(UC_HOOK_CODE,corrupt)
  try:self.encoded(e,r)
  finally:e.u.hook_del(h)
  self.assertEqual(self.word(e,r+0x57f8+16),5)
  return e,r,o,f,si,q,data,owner
 def test_later_native_producers_never_republish_failed_film_metadata(self):
  e,r,o,f,si,q,data,owner=self.fail_retention();g=self.word(e,si+0x74274)
  self.assertEqual(bytes(e.u.mem_read(q+12,2)),b'\1\1')
  for module in(4,10,11,5,6,7):
   self.producer(e,r,module)
   self.assertEqual(self.word(e,si+0x74270),0)
   self.assertEqual(self.word(e,si+0x74280),0)
   self.assertEqual(self.word(e,si+0x74330),0)
   self.assertEqual(self.word(e,si+0x74274),g)
  self.make(e,r,o,f)
  self.assertEqual(self.call(e,'m10v_isp_frame_recipe_completed',r,si,25,data),0)
  self.assertEqual(self.call(e,'m10v_dng_capture_encoded',r+0x9b8),0)
  self.assertEqual(bytes(e.u.mem_read(q+12,2)),b'\1\1')
  bank=self.word(e,r+0x310);e.call(0x53521d14,self.pool_owner,r,8)
  self.assertEqual(self.frees,[bank]);self.assertEqual(e.assertions,[])
 def test_native_store_builder_uses_actual_dng_hooks_and_leaves_jpeg_si_original(self):
  e,r,o,f,si,q,data,owner=self.ready();self.producer(e,r,19)
  self.encoded(e,r);self.make(e,r,o,f)
  self.assertEqual(self.call(e,'m10v_isp_frame_recipe_completed',r,si,25,data),1)
  e.call(0x5350e624,r,7);c=r+0xb4c
  module=e.alloc(0x8b00);group=e.alloc(0x365c);manager=e.alloc(0x10)
  e.w32(module+0x89f8,group);e.w32(manager+4,0x60030000);e.w32(c+0x78,0)
  def service(u,at,n,d):
   if at==0x53693f28:
    u.reg_write(A.UC_ARM_REG_R0,manager);u.reg_write(A.UC_ARM_REG_PC,u.reg_read(A.UC_ARM_REG_LR))
  h=e.u.hook_add(UC_HOOK_CODE,service)
  try:
   e.u.reg_write(A.UC_ARM_REG_R0,module);e.u.reg_write(A.UC_ARM_REG_R1,c)
   e.u.reg_write(A.UC_ARM_REG_SP,0x5efff000);e.u.reg_write(A.UC_ARM_REG_LR,0x5e000000)
   e.u.emu_start(0x5350bfb0,0x5350c358,count=1000000)
  finally:e.u.hook_del(h)
  self.assertEqual(e.u.reg_read(A.UC_ARM_REG_PC),0x5350c358)
  self.assertEqual(bytes(e.u.mem_read(group,6)),b'\1\0\0\1\0\0')
  clone=self.word(e,r+0x57f8+40)
  self.assertNotEqual(clone,si);self.assertEqual(self.word(e,group+0x1178+0x134),clone)
  self.assertEqual(self.word(e,group+0x14+0x134),si)
  for descriptor,index in((group+0x117c,1),(group+0x11c8,0)):
   pointer=self.word(e,descriptor+0x34);n=self.word(e,descriptor+0x28)
   self.assertEqual(bytes(e.u.mem_read(pointer,n)),self.payloads[index])
   self.assertNotEqual(pointer,self.word(e,r+(0x178 if index else 0x148)))
  rgb=self.word(e,group+0x1214+0x34)
  self.assertEqual(bytes(e.u.mem_read(rgb,57600)),b'RGB'*19200)
  self.assertNotEqual(rgb,self.rgb);self.assertEqual(e.assertions,[])
 def test_factory_reuse_of_same_recipe_and_si_clears_failure_and_rearms_film(self):
  e,r,o,f,si,q,data,owner=self.fail_retention();g=self.word(e,si+0x74274)
  bank=self.word(e,r+0x310);e.call(0x53521d14,self.pool_owner,r,8)
  allocated=[]
  def pool(u,at,n,d):
   if at==0x5351091c:
    allocated.append(u.reg_read(A.UC_ARM_REG_R0));u.reg_write(A.UC_ARM_REG_R0,r)
    u.reg_write(A.UC_ARM_REG_PC,u.reg_read(A.UC_ARM_REG_LR))
  h=e.u.hook_add(UC_HOOK_CODE,pool)
  try:self.assertEqual(self.call(e,'m10v_save_trace_recipe_alloc',0x4778),r)
  finally:e.u.hook_del(h)
  self.assertEqual(allocated,[self.manifest['capture_lifecycle']['owner']['storage']['extended_recipe_bytes']])
  self.assertEqual(bytes(e.u.mem_read(r+0x57f8,0x600)),bytes(0x600))
  # A new exposure replaces the complete stock SI body, including its
  # embedded stage1 view. Original53510800 uses5313fd80 for this exact copy;
  # keeping the previous failed exposure's embedded tone11 is not a new shot.
  fresh=e.alloc(0x74270);e.u.mem_write(fresh,self.exposure_si)
  e.call(0x5313fd80,si,fresh,0x74270);e.u.mem_write(q,self.exposure_request)
  plans=e.alloc(0x4000);e.call(0x53511418,plans,1);e.w32(r+0x1c,plans+0x408)
  e.u.mem_write(si+0x77c,b'\x19');e.u.mem_write(q+12,b'\1\1')
  e.u.mem_write(si+0x76c,bytes((3,12,16)));e.u.mem_write(si+0x794,b'\4')
  e.call(0x5352125c,self.pool_owner,r);self.assertEqual(e.u.reg_read(A.UC_ARM_REG_R0),1)
  self.producer(e,r,19);self.assertGreater(self.word(e,si+0x74274),g)
  self.assertEqual(self.call(e,'m10v_dng_capture_stock',r),1)
  self.waits.clear()
  self.encoded(e,r);self.assertEqual(self.word(e,r+0x57f8+16),3)
  self.make(e,r,o,f)
  self.assertEqual(self.call(e,'m10v_isp_frame_recipe_completed',r,si,25,data),1)
  self.assertEqual(self.frees,[bank]);self.assertEqual(e.assertions,[])
if __name__=='__main__':unittest.main()
