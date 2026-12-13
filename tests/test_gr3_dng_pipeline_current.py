"""Final BIN reservation -> genuine producer -> stock/film Still Make -> DNG routing.

OS allocation, hardware codec wait and encoded bytes are explicit leaves;
no fabricated film snapshot or native completion mask. No hardware quality claim.
"""
import struct,unittest,zlib
from unicorn import UC_HOOK_CODE
from unicorn import arm_const as A
from tests import test_gr3_five_controls_arm as five
from tests import test_gr3_dng_capture_arm as core
from tests.test_gr3_isp_base import StockISP

class DngPipelineCurrentTests(unittest.TestCase):
 setUpClass=classmethod(five.FiveControlsPipelineTests.setUpClass.__func__)
 call=five.FiveControlsPipelineTests.call
 fixture=five.FiveControlsPipelineTests.fixture
 publish_owner=five.FiveControlsPipelineTests.publish_owner
 adjusted_fixture=five.FiveControlsPipelineTests.adjusted_fixture
 make=five.FiveControlsPipelineTests.make
 def word(self,e,p):return struct.unpack('<I',e.u.mem_read(p,4))[0]
 def ready(self,jpeg=1,stage=1,raw=1,policy=0,input_views=None,film=66):
  self.assertTrue(self.manifest.get('dng_filter',{}).get('capture'))
  e,r,o,f,si,q,data,owner=self.adjusted_fixture([0,2,6,8,1],stage,film,white_balance=(0,28))
  e.w32(q,0x53d0fe60);e.u.mem_write(q+12,bytes((jpeg,raw)))
  e.u.mem_write(si+0x76c,bytes((3,12,16)));e.u.mem_write(si+0x794,b'\4')
  e.u.mem_write(si+0x71248+0x76c,bytes((5,28,0)));e.u.mem_write(si+0x71248+0x794,b'\0')
  e.w32(r+0x18,1);e.w32(r+0x370,0x52840);e.u.mem_write(r+0x2d8+8,b'\1')
  plans=e.alloc(0x4000);e.call(0x53511418,plans,1);e.w32(r+0x1c,plans+0x404+4)
  self.pool_owner=e.alloc(0x100);self.allocs=[];self.frees=[];self.waits=[];self.debug=[]
  def services(u,at,n,d):
   if at==self.manifest['symbols']['m10v_dng_filter_camera_value']:result=policy
   elif at==0x536a2424:result=self.pool_owner
   elif at==0x536a27e8:
    size=u.reg_read(A.UC_ARM_REG_R1);self.allocs.append(size);result=e.alloc(size)
   elif at==0x536a248c:self.frees.append(u.reg_read(A.UC_ARM_REG_R1));result=0
   elif at==0x53664758:result=0xfc00
   elif at==0x53664b54:
    self.assertEqual(u.reg_read(A.UC_ARM_REG_R1),si);result=0x4000
   elif at==0x536bbc30:result=self.pool_owner
   elif at==0x536bbcc0:result=0
   elif at==0x536a9e8c:self.waits.append(at);result=0
   elif at==self.manifest['symbols'].get('m10v_debug_batch'):
    count=u.reg_read(A.UC_ARM_REG_R1);ptr=u.reg_read(A.UC_ARM_REG_R0)
    self.debug.extend(struct.unpack('<5I',u.mem_read(ptr+20*i,20)) for i in range(count));result=0
   elif at==self.manifest['symbols'].get('m10v_debug_log'):result=0
   else:return
   u.reg_write(A.UC_ARM_REG_R0,result);u.reg_write(A.UC_ARM_REG_PC,u.reg_read(A.UC_ARM_REG_LR))
  e.u.hook_add(UC_HOOK_CODE,services)
  # Native resource3 binds these views before reservation/producer attach.
  # This fixture substitutes that allocation; do not snapshot zero headers
  # and only invent descriptors after the first pass has already started.
  self.e=e;self.r=r;core.DngCaptureArmTests.previews(self)
  if input_views is not None:e.u.mem_write(r+0x70,input_views)
  e.call(0x5352125c,self.pool_owner,r)
  self.assertEqual(e.u.reg_read(A.UC_ARM_REG_R0),1)
  return e,r,o,f,si,q,data,owner
 def test_delivered_second_pass_restores_centered_crop_source_before_setup4(self):
  for w,h in ((4800,3200),(3360,2240)):
   with self.subTest(width=w,height=h):
    views=b''.join(struct.pack('<4I6H4B',1,0x73000000+i*0x100000,
      0x74000000+i*0x100000,0,6000,4000,6016,4000,0,0,2,0,0,0) for i in range(5))
    e,r,o,f,si,q,data,owner=self.ready(input_views=views)
    self.producer(e,r,19)  # Genuine installed producer performs attach/freeze.
    self.make(e,r,o,f)
    self.e=e;self.r=r;core.DngCaptureArmTests.previews(self)
    e.u.mem_write(r+0x70,views)
    module=e.alloc(0x8b00);e.w32(module+0x8a44,si)
    e.u.mem_write(si+0xb38,struct.pack('<HH',w,h))
    e.call(0x534fec98,module,r+0x70,0)
    # Execute the exact original mode0 continuation, including its copy call.
    e.u.reg_write(A.UC_ARM_REG_R5,r+0x70)
    e.u.reg_write(A.UC_ARM_REG_R9,module+0x8a48)
    e.u.emu_start(0x534ff494,0x534ff4a0,count=10000)
    self.assertEqual(e.u.reg_read(A.UC_ARM_REG_PC),0x534ff4a0)
    self.assertEqual(self.word(e,r+0x74),0x73000000+((4000-h)//2)*6016+(6000-w)//2)
    self.assertEqual(self.call(e,'m10v_dng_capture_encoded',r+0x9b8),1)
    self.assertEqual(bytes(e.u.mem_read(r+0x70,160)),views)
    e.call(0x5350e624,r,4)
    self.assertEqual(self.word(e,r+0x984),0x73000000)
    self.assertEqual(self.word(e,r+0x988),0x74000000)
    self.assertEqual(e.assertions,[])
 def test_expiry_reaches_jpeg_after_raw_bank_failure_and_normal_two_pass(self):
  # Reproduce the old R29 -7 branch with an unavailable preview bank,
  # compare against successful split, DNG-on and JPEG-only routes.
  for route in ('missing','split','enabled','jpeg'):
   outputs=[]
   for word in (0,3):
    with self.subTest(route=route,age=word):
     e,r,o,f,si,q,data,owner=self.ready(film=344,raw=int(route!='jpeg'),policy=int(route=='enabled'))
     state=bytearray(e.u.mem_read(data,184))
     struct.pack_into('<I',state,176,word<<9)
     struct.pack_into('<I',state,180,zlib.crc32(state[:180]))
     e.u.mem_write(data,bytes(state));e.u.mem_write(owner+0x2144,bytes(state))
     if route=='missing':e.w32(r+0x310,0)
     self.producer(e,r,19,expect_plan_change=route=='missing')
     if route=='split':
      self.make(e,r,o,f)
      self.assertEqual(self.call(e,'m10v_isp_frame_recipe_completed',r,si,25,data),0)
      self.encoded(e,r)
     self.make(e,r,o,f)
     self.assertEqual(self.call(e,'m10v_isp_frame_recipe_completed',r,si,25,data),1)
     outputs.append(bytes(e.u.mem_read(f+0x4888,2048)))
     if route=='missing':self.encoded(e,r)
     self.assertFalse(e.assertions)
   self.assertEqual(len(outputs),2)
   self.assertNotEqual(outputs[0],outputs[1],route)

 def test_series_keeps_isp_in_single_pass_when_bank_unavailable(self):
  for film in range(335,345):
   with self.subTest(film=film):
    e,r,o,f,si,q,data,owner=self.ready(film=film)
    e.w32(r+0x310,0 if film%2 else 0x7ffffffc)
    self.producer(e,r,19,expect_plan_change=True)
    self.assertEqual(self.call(e,'m10v_dng_capture_stock',r),0)
    self.make(e,r,o,f)
    self.assertEqual(self.call(e,'m10v_isp_frame_recipe_completed',r,si,25,data),1)
    self.encoded(e,r)
    self.assertEqual(bytes(e.u.mem_read(q+12,2)),bytes([1,1]))
    if self.manifest['debug_mode']:
     self.assertIn((431,r,0,7,self.word(e,r+0x57f8+20)),self.debug)
     self.assertIn((431,r,2,0xfffffff8 if film%2 else 0xfffffff7,0),self.debug)
    else:self.assertFalse(any(row[0]==431 for row in self.debug))
    self.assertFalse(e.assertions)

 def test_delivered_attach_failure_uses_original_single_pass_before_first_develop(self):
  e,r,o,f,si,q,data,owner=self.ready()
  # The reservation fixture exercises allocation. Remove its bank binding
  # at producer entry to reproduce the observed attach rejection.
  native_plan=e.alloc(0x4000);e.call(0x53511418,native_plan,1)
  bank=self.word(e,r+0x310);self.assertNotEqual(bank,0)
  self.assertNotEqual(self.word(e,r+0x1c),native_plan+0x408)
  e.w32(r+0x310,0)
  self.producer(e,r,19,expect_plan_change=True)
  restored=self.word(e,r+0x1c)
  self.assertEqual(bytes(e.u.mem_read(restored,0x404)),
                   bytes(e.u.mem_read(native_plan+0x408,0x404)))
  e.w32(r+0x310,bank)
  self.encoded(e,r)
  self.assertEqual(bytes(e.u.mem_read(q+12,2)),b'\1\1')
  self.assertEqual(self.word(e,r+0x1c),restored)
  self.assertEqual(e.assertions,[])
 def producer(self,e,r,kind,expect_plan_change=False):
  plan=self.word(e,r+0x1c)
  indexes=[i for i in range(128) if self.word(e,plan+4+4*i)==1 and struct.unpack('<H',e.u.mem_read(plan+0x204+2*i,2))[0]==kind]
  self.assertTrue(indexes);e.w32(r+0x14,indexes[0])
  owner=e.alloc(0xb00);e.w32(owner+0x9b4+4*kind,0x60030000);seen=[]
  def services(u,at,n,d):
   if at in (0x5351e888,0x5350e624):result=0
   elif at==0x536abd28:seen.append(u.reg_read(A.UC_ARM_REG_R1));result=0
   else:return
   u.reg_write(A.UC_ARM_REG_R0,result);u.reg_write(A.UC_ARM_REG_PC,u.reg_read(A.UC_ARM_REG_LR))
  h=e.u.hook_add(UC_HOOK_CODE,services)
  try:e.call(0x5351ea9c,owner,r)
  finally:e.u.hook_del(h)
  self.assertEqual(seen,[r+0x3b0+24*kind])
  self.assertEqual(self.word(e,r+0x1c)!=plan,expect_plan_change)
 def encoded(self,e,r):
  self.e=e;self.r=r
  core.DngCaptureArmTests.previews(self)
  # Actual native wait and both native cache boundaries precede the new hook.
  fp=e.alloc(0x100)+0x80;e.w32(fp-0x30,0x1234)
  e.u.reg_write(A.UC_ARM_REG_R4,r+0x9b8);e.u.reg_write(A.UC_ARM_REG_R11,fp)
  e.u.reg_write(A.UC_ARM_REG_SP,0x5effff00)
  e.u.emu_start(0x53504944,0x53504974,count=2000000)
  self.assertEqual(e.u.reg_read(A.UC_ARM_REG_PC),0x53504974)
  self.assertEqual(self.waits,[0x536a9e8c])
 def test_off_raw_jpeg_real_producer_keeps_stock_dng_and_native_filtered_jpeg(self):
  e,r,o,f,si,q,data,owner=self.ready()
  self.producer(e,r,19)
  self.assertEqual(self.call(e,'m10v_dng_capture_stock',r),1)
  self.assertEqual(self.word(e,si+0x74330),0)
  self.make(e,r,o,f)
  self.assertEqual(self.call(e,'m10v_isp_frame_recipe_completed',r,si,25,data),0)
  self.encoded(e,r)
  self.assertEqual(self.call(e,'m10v_dng_capture_stock',r),0)
  self.make(e,r,o,f)
  self.assertEqual(self.call(e,'m10v_isp_frame_recipe_completed',r,si,25,data),1)
  self.assertEqual([struct.unpack('<H',e.u.mem_read(o+x,2))[0] for x in (0x1e4,0x1e6,0x1e0,0x1ee,0x1f6)],[0,2,6,8,1])
  e.call(0x5350e624,r,7);desc=e.alloc(0x600)
  self.call(e,'m10v_dng_capture_metadata',r+0xb4c,desc)
  clone=self.word(e,desc+0x134);self.assertNotEqual(clone,si)
  self.assertEqual(bytes(e.u.mem_read(clone+0x76c,3)),bytes((3,12,16)))
  self.assertEqual(bytes(e.u.mem_read(clone+0x77c,1)),b'\x0b')
  e.services.update((0x536a2f50,0x536a3008))
  for kind,index in ((1,0),(3,1)):
   out=e.alloc(0x50);self.call(e,'m10v_dng_capture_select',0,out,r+0xb4c,kind)
   p=self.word(e,out+0x34);n=self.word(e,out+0x28)
   self.assertEqual(bytes(e.u.mem_read(p,n)),self.payloads[index])
  bank=self.word(e,r+0x310);e.call(0x53521d14,self.pool_owner,r,8)
  self.assertEqual(self.frees,[bank]);self.assertEqual(e.assertions,[])
 def test_off_raw_only_keeps_single_plan_and_never_applies_film(self):
  e,r,o,f,si,q,data,owner=self.ready(0)
  plan=self.word(e,r+0x1c);self.producer(e,r,19);self.make(e,r,o,f);self.encoded(e,r)
  self.assertEqual(self.word(e,r+0x1c),plan)
  self.assertEqual(self.call(e,'m10v_dng_capture_stock',r),1)
  self.assertEqual(self.call(e,'m10v_isp_frame_recipe_completed',r,si,25,data),0)
  self.assertEqual(self.word(e,r+0x57f8+16),4)

 def test_stock_still_parameters_match_official_standard_at_both_stages(self):
  for stage in (0,1):
   with self.subTest(stage=stage):
    e,r,o,f,si,q,data,owner=self.ready(stage=stage);self.producer(e,r,19)
    for p in (si,si+0x71248):
     self.assertEqual(bytes(e.u.mem_read(p+0x76c,3)),bytes((3,12,16)))
     self.assertEqual(bytes(e.u.mem_read(p+0x794,1)),b'\4')
    self.make(e,r,o,f)
    ref=StockISP(self.rom);ref.make(11,stage,extra={0x76c:3,0x76d:12,0x76e:16,0x794:4})
    for at in (0x1e0,0x1e4,0x1e6,0x1ee,0x1f6):
     self.assertEqual(bytes(e.u.mem_read(o+at,2)),ref.object[at:at+2])
    self.assertEqual(e.assertions,[]);self.assertEqual(ref.assertions,[])
 def test_retention_failure_runs_native_second_pass_and_never_republishes_film(self):
  e,r,o,f,si,q,data,owner=self.ready();self.producer(e,r,19);self.make(e,r,o,f)
  self.e=e;self.r=r;core.DngCaptureArmTests.previews(self)
  e.w32(r+0x178+12,0x5000)
  self.assertEqual(self.call(e,'m10v_dng_capture_encoded',r+0x9b8),0xfffffffd)
  generation=self.word(e,si+0x74274)
  self.producer(e,r,4) # Must not reconstruct a film payload on later tasks.
  self.assertEqual(self.word(e,si+0x74280),0);self.assertEqual(self.word(e,si+0x74330),0)
  self.assertEqual(self.word(e,si+0x74274),generation)
  self.make(e,r,o,f)
  for at in (0x1e0,0x1e4,0x1e6,0x1ee,0x1f6):
   self.assertEqual(struct.unpack('<H',e.u.mem_read(o+at,2))[0],4)
  self.assertEqual(self.call(e,'m10v_dng_capture_stock',r),1)
  self.assertEqual(bytes(e.u.mem_read(q+12,2)),b'\1\1')
  e.call(0x5350e624,r,7);desc=e.alloc(0x600);e.w32(desc+0x134,si)
  self.call(e,'m10v_dng_capture_metadata',r+0xb4c,desc)
  self.assertEqual(self.word(e,desc+0x134),si)
  self.assertEqual(e.u.mem_read(si+0x77c,1),b'\x0b')

 def test_on_and_jpeg_only_real_reservation_keep_single_original_film_pass(self):
  for raw,policy in ((1,1),(0,0)):
   with self.subTest(raw=raw,policy=policy):
    e,r,o,f,si,q,data,owner=self.ready(raw=raw,policy=policy)
    self.assertEqual(self.allocs,[0x52840])
    self.assertEqual(self.word(e,r+0x57f8+16),6)
    plan=self.word(e,r+0x1c);self.producer(e,r,19)
    self.assertEqual(self.word(e,r+0x1c),plan)
    self.assertEqual(self.call(e,'m10v_dng_capture_stock',r),0)
    self.make(e,r,o,f)
    self.assertEqual(self.call(e,'m10v_isp_frame_recipe_completed',r,si,25,data),1)
    self.assertEqual(self.call(e,'m10v_dng_capture_encoded',r+0x9b8),0)
    self.assertEqual(bytes(e.u.mem_read(q+12,2)),bytes((1,raw)))
    self.assertEqual(e.assertions,[])

 def test_stock_clears_full_stale_grain_owner_without_changing_native_values(self):
  e,r,o,f,si,q,data,owner=self.ready();self.producer(e,r,19)
  context=r+0x4320;params=e.alloc(0x34);values=e.alloc(12)
  e.w32(context,0x53d0fc60);e.w32(context+0x30,r+0x1a8);e.w32(context+0x34,si)
  e.w32(params+0x10,values);native=struct.pack('<6h',123,4,2,0,7,8);e.u.mem_write(values,native)
  for phase in (0,1):
   e.w32(params+0x20,r) # Native STRB zero left this valid old pointer intact.
   self.assertEqual(self.call(e,'m10v_isp_frame_recipe_grain_settings',context,params,phase),0)
   self.assertEqual(self.word(e,params+0x20),0)
   self.assertEqual(bytes(e.u.mem_read(values,12)),native)
 def test_completed_dng_respects_diagnostics_mode_after_native_wait(self):
  for fail in (False,True):
   with self.subTest(fail=fail):
    e,r,o,f,si,q,data,owner=self.ready();self.producer(e,r,19)
    def corrupt(u,at,n,d):
     if at==self.manifest['symbols']['m10v_dng_capture_encoded'] and fail:e.w32(r+0x178+12,0x5000)
    h=e.u.hook_add(UC_HOOK_CODE,corrupt)
    try:self.encoded(e,r)
    finally:e.u.hook_del(h)
    facts=[row for row in self.debug if row[0]==431]
    if self.manifest['debug_mode']:
     self.assertEqual(len(facts),3)
     self.assertEqual(facts[0][2:4],(0,5 if fail else 3))
     self.assertEqual(facts[2][3],0xfffffffd if fail else 1)
    else:
     self.assertEqual(facts,[])
    self.assertEqual(self.waits,[0x536a9e8c])
