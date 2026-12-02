"""Execute Store observers with a retained DNG SI alias; no camera/SD claim."""
from pathlib import Path
import struct
import unittest
from unicorn import UC_HOOK_CODE,arm_const as A
from tests.test_gr3_isp_base import StockISP
from scripts.build_gr3_roll_capture import build_observers,CAPTURE_API
ROOT=Path(__file__).resolve().parents[1]
BASE=0x54400000
class RollDngCanonicalArmTests(unittest.TestCase):
 @classmethod
 def setUpClass(cls):
  cls.stock=(ROOT/'builds/gr3-extension-validation/official-rtos.bin').read_bytes()
  names=(*CAPTURE_API,'m10v_roll_device_capture_channel','m10v_dng_capture_canonical')
  cls.imports={n:0x54380000+4*i for i,n in enumerate(names)}
  cls.builds={}
  for enabled in(False,True):
   imports=dict(cls.imports)
   if not enabled:del imports['m10v_dng_capture_canonical']
   code,manifest=build_observers(cls.stock,BASE,imports)
   rom=bytearray(cls.stock);rom.extend(bytes(BASE-0x53000000+len(code)-len(rom)))
   rom[BASE-0x53000000:]=code;cls.builds[enabled]=(bytes(rom),manifest)
 def setup_case(self,enabled=True):
  rom,self.report=self.builds[enabled];e=self.e=StockISP(rom)
  self.channel=e.alloc(0x200);self.si=e.alloc(0x74340);self.clone=e.alloc(0x74340)
  self.group=e.alloc(0x365c);self.request=e.alloc(0x20);self.setter=e.alloc(0x40)
  self.entry=e.alloc(0x20);self.tag=e.alloc(32);manager=e.alloc(0x218)
  e.w32(0x55345328,manager);e.w32(manager+0x20,0x74280);e.w32(manager+0x88,self.si)
  e.w32(self.si+0x74274,17);e.w32(self.channel,3);e.w32(self.channel+4,9)
  e.w32(self.channel+8,self.si);e.w32(self.channel+12,17)
  e.w32(self.request+8,self.group);e.w32(self.request+12,0x800001)
  e.u.mem_write(self.group,b'\1\0\0\1');self.mapping=True;self.completions=[];self.alias_calls=[]
  def hook(u,at,size,_):
   if at==self.imports['m10v_roll_device_capture_channel']:value=self.channel
   elif at==self.imports['m10v_dng_capture_canonical']:
    g=u.reg_read(A.UC_ARM_REG_R0);si=u.reg_read(A.UC_ARM_REG_R1);self.alias_calls.append((g,si))
    value=self.si if self.mapping and g==self.group and si==self.clone else si
   elif at==self.imports['m10v_roll_capture_copy_marker']:
    e.u.mem_write(u.reg_read(A.UC_ARM_REG_R3),b'M'*32);value=1
   elif at==self.imports['m10v_roll_capture_complete']:
    self.completions.append(u.reg_read(A.UC_ARM_REG_R3));value=1
   elif at==0x535d02f4:e.u.mem_write(self.tag,bytes(32));value=0
   elif at==0x535d034c:
    e.u.mem_write(self.tag,bytes(e.u.mem_read(u.reg_read(A.UC_ARM_REG_R1),32)));value=0
   else:return
   u.reg_write(A.UC_ARM_REG_R0,value);u.reg_write(A.UC_ARM_REG_PC,u.reg_read(A.UC_ARM_REG_LR))
  e.u.hook_add(UC_HOOK_CODE,hook)
  for offset,si in((0x14,self.si),(0x1178,self.clone)):
   d=self.group+offset;w=d+0x45c;e.w32(d+0x134,si);e.w32(w+4,d+0x478)
   e.w32(w+8,d+0x3f0);e.w32(w+0x10,d)
  e.w32(self.entry+4,(7<<16)|0xc7f2);e.w32(self.entry+8,32);e.w32(self.entry+16,self.tag)
 def call(self,name,*args):self.e.call(self.report['exports']['m10v_roll_camera_'+name],*args)
 def word(self,p):return struct.unpack('<I',self.e.u.mem_read(p,4))[0]
 def test_dng_clone_keeps_both_markers_and_combined_receipt(self):
  self.setup_case();self.call('group_start',self.request,0)
  self.assertEqual(self.word(self.channel+16),self.group)
  for offset,si in((0x14,self.si),(0x1178,self.clone)):
   d=self.group+offset;w=d+0x45c;self.call('writer_start',w);self.e.w32(self.setter+24,si)
   self.call('write_tag',self.setter,self.entry)
   self.assertEqual(bytes(self.e.u.mem_read(self.tag,32)),b'M'*32)
   self.call('writer_phases',d+0x478);self.call('output',w,d,self.group,1);self.call('writer_finish',w)
  self.call('group_finish',self.group,0x800001)
  self.assertEqual(self.completions,[3]);self.assertEqual(self.e.assertions,[])
 def test_claimed_stock_fallback_keeps_receipt_after_film_identity_is_cleared(self):
  self.setup_case();self.mapping=False
  # Failure recovery keeps the original SI and generation while removing all
  # film metadata; both native descriptors now use that original leased SI.
  self.e.u.mem_write(self.si+0x74270,struct.pack('<4I',0,17,0,0))
  self.e.w32(self.group+0x1178+0x134,self.si)
  self.call('group_start',self.request,0)
  self.assertEqual(self.word(self.channel+16),self.group)
  for offset in(0x14,0x1178):
   d=self.group+offset;w=d+0x45c;self.call('writer_start',w)
   self.e.w32(self.setter+24,self.si);self.call('write_tag',self.setter,self.entry)
   self.assertEqual(bytes(self.e.u.mem_read(self.tag,32)),b'M'*32)
   self.call('writer_phases',d+0x478);self.call('output',w,d,self.group,1)
   self.call('writer_finish',w)
  self.call('group_finish',self.group,0x800001)
  self.assertEqual(self.completions,[3]);self.assertEqual(self.e.assertions,[])
 def test_stale_or_foreign_dng_alias_cannot_claim_group(self):
  self.setup_case();self.mapping=False;self.call('group_start',self.request,0)
  self.assertEqual(self.word(self.channel+16),0)
  self.e.w32(self.group+0x1178+0x134,self.clone+4);self.mapping=True
  self.call('group_start',self.request,0);self.assertEqual(self.word(self.channel+16),0)
 def test_jpeg_clone_is_never_canonicalized(self):
  self.setup_case();self.e.u.mem_write(self.group+3,b'\0')
  self.e.w32(self.group+0x14+0x134,self.clone);self.call('group_start',self.request,0)
  self.assertEqual(self.word(self.channel+16),0);self.assertEqual(self.alias_calls,[])
 def test_without_dng_import_original_si_matching_is_unchanged(self):
  self.setup_case(False);self.call('group_start',self.request,0)
  self.assertEqual(self.word(self.channel+16),0);self.assertEqual(self.alias_calls,[])
  self.e.w32(self.group+0x1178+0x134,self.si);self.call('group_start',self.request,0)
  self.assertEqual(self.word(self.channel+16),self.group)
if __name__=='__main__':unittest.main()
