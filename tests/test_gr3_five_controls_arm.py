"""Actual Fn callbacks and native parameter decoder, no ISP parameter stubs."""
import struct
import unittest
import zlib
import json
import gc
from unicorn import UC_HOOK_CODE
from unicorn import arm_const as A
from tests import test_gr3_film_pipeline_current as pipeline
from tests.test_gr3_isp_base import StockISP
from tests.test_gr3_detail_selection_arm import DetailSelectionArmTests

class FiveControlsArmTests(DetailSelectionArmTests):
    def test_five_controls_per_film_defaults_failure_and_reset(self):
        e,c,ui,event,active,writes=self.selection_machine()
        self.journal['files'][b'M10V7A.bin']=bytes(self.journal['state'])
        self.journal['real_load']=True
        for row,values in ((14,[0,2,4,6,8]),(15,[8,6,4,2,0])):
            e.call(0x531a0ba0,c,row);e.call(0x531acbe4,ui)
            for f in range(12,17):self.assertEqual(self.call(e,'m10v_detail_control',1,ui,f),4)
            for f,v in enumerate(values,12):
                self.assertEqual(self.call(e,'m10v_detail_control',2,ui,f<<8|v),1)
                self.assertEqual(self.call(e,'m10v_detail_control',1,ui,f),v)
        e.call(0x531a0ba0,c,14);e.call(0x531acbe4,ui)
        self.assertEqual([self.call(e,'m10v_detail_control',1,ui,f) for f in range(12,17)],[0,2,4,6,8])
        self.journal['fail']=True
        slider=e.alloc(4);e.w32(ui+0x164,slider)
        self.assertEqual(self.call(e,'m10v_detail_control',2,ui,12<<8|8),0)
        self.assertEqual(self.journal['rollback'][-1],0)
        self.assertEqual(self.call(e,'m10v_detail_control',1,ui,12),0)
        self.journal['fail']=False
        self.assertEqual(self.call(e,'m10v_detail_control',7,ui,0),1)
        self.assertEqual([self.call(e,'m10v_detail_control',1,ui,f) for f in range(12,17)],[4]*5)

    def test_five_controls_use_stock_chinese_captions_and_mono_hides_saturation(self):
        from scripts.build_gr3_native_detail import STOCK_CAPTIONS
        report=self.manifest['detail']
        self.assertTrue(set(range(30,35)).issubset(report['ids']))
        self.assertNotIn(32,report['variant_ids']['mono'])
        e,c,ui,*_=self.selection_machine()
        self.assertEqual(bytes(e.u.mem_read(report['captions']+30*4,20)),
            b''.join(STOCK_CAPTIONS[i*4:i*4+4] for i in (2,3,0,6,14)))

    def test_compact_detail_table_accepts_only_proven_native_kind_zero(self):
        e,c,ui,*_=self.selection_machine()
        e.call(0x531a0ba0,c,14);e.call(0x531acbe4,ui)
        self.assertEqual(e.u.mem_read(ui+0x19a,1),b'\0')
        for kind in (1,11,35,45,255):
            e.u.mem_write(ui+0x19a,bytes([kind]))
            self.assertEqual(self.call(e,'m10v_detail_table',ui),0x53b3488c)
            self.assertEqual(self.call(e,'m10v_detail_control',2,ui,12<<8|8),0)

    def test_reboot_bad_page_and_native_user_box_preserve_independent_values(self):
        e,c,ui,*_=self.selection_machine()
        self.journal['files'][b'M10V7A.bin']=bytes(self.journal['state'])
        self.journal['real_load']=True
        e.call(0x531a0ba0,c,14);e.call(0x531acbe4,ui)
        self.assertEqual(self.call(e,'m10v_detail_control',2,ui,12<<8|2),1)
        self.assertEqual(self.call(e,'m10v_camera_library_save_box',1),1)
        self.assertEqual(self.call(e,'m10v_detail_control',2,ui,12<<8|7),1)
        owner=struct.unpack('<I',e.u.mem_read(0x55063914+0x74,4))[0]
        self.call(e,'m10v_camera_library_preview_init',owner)
        self.assertEqual(self.call(e,'m10v_detail_control',1,ui,12),7)
        header=e.alloc(4);e.w32(0x55063ed0,1);e.w32(0x55063f30,header)
        e.u.mem_write(header,b'\1')
        self.assertEqual(self.call(e,'m10v_detail_control',1,ui,12),2)
        e.u.mem_write(header,b'\0')
        self.assertEqual(self.call(e,'m10v_detail_control',1,ui,12),7)
        pages=[(struct.unpack_from('<I',v,16)[0],k) for k,v in self.journal['files'].items() if k.startswith(b'M10VT0')]
        _,key=max(pages);bad=bytearray(self.journal['files'][key]);bad[-1]^=1
        self.journal['files'][key]=bytes(bad)
        self.call(e,'m10v_camera_library_preview_init',owner)
        self.assertEqual(self.call(e,'m10v_detail_control',1,ui,12),2)

class FiveControlsPipelineTests(unittest.TestCase):
    setUpClass=classmethod(pipeline.CurrentFilmPipelineTests.setUpClass.__func__)
    call=pipeline.CurrentFilmPipelineTests.call
    fixture=pipeline.CurrentFilmPipelineTests.fixture
    publish_owner=pipeline.CurrentFilmPipelineTests.publish_owner
    enqueue=pipeline.CurrentFilmPipelineTests.enqueue
    make=pipeline.CurrentFilmPipelineTests.make
    capture=pipeline.CurrentFilmPipelineTests.capture

    def adjusted_fixture(self,values,stage,film=66,white_balance=None):
        e,r,o,f,old_si,q,data=self.fixture(film,stage=stage)
        si=e.alloc(0x74340)
        e.u.mem_write(si,bytes(e.u.mem_read(old_si,0x74270)))
        e.w32(r+0x44c8,si);e.w32(f+0x82d0,si)
        e.u.reg_write(A.UC_ARM_REG_R0,r);e.u.reg_write(A.UC_ARM_REG_R4,r)
        e.u.emu_start(0x5350eb10,0x5350eb38,count=100)
        pool=e.alloc(0x218);e.w32(pool+0x20,0x74340);e.w32(pool+0x88,si);e.w32(0x55345328,pool)
        owner=self.publish_owner(e,data)
        manager,link,fs=e.alloc(12),e.alloc(4),e.alloc(0x24)
        e.w32(manager+8,link);e.w32(link,fs);e.u.mem_write(fs+0x20,b'\1')
        files={}
        def storage(u,at,size,unused):
            if at==0x53828014:result=manager
            elif at in (0x53825648,0x53825fa8):
                name=bytes(u.mem_read(u.reg_read(A.UC_ARM_REG_R1),12)).split(b'\0')[0]
                count,ptr=u.reg_read(A.UC_ARM_REG_R2),u.reg_read(A.UC_ARM_REG_R3)
                if at==0x53825fa8:files[name]=bytes(u.mem_read(ptr,count));result=1
                else:
                    result=int(name in files and len(files[name])==count)
                    if result:u.mem_write(ptr,files[name])
            elif at in (self.manifest['symbols'].get('m10v_companion_ui_storage_enter'),
                        self.manifest['symbols'].get('m10v_companion_ui_storage_current'),
                        self.manifest['symbols'].get('m10v_companion_ui_storage_leave')):result=1
            else:return
            u.reg_write(A.UC_ARM_REG_R0,result);u.reg_write(A.UC_ARM_REG_PC,u.reg_read(A.UC_ARM_REG_LR))
        hook=e.u.hook_add(UC_HOOK_CODE,storage)
        for field,value in enumerate(values):self.assertEqual(self.call(e,'m10v_camera_library_adjust',data,0,field,value),0)
        if white_balance is not None:
            gm,ba=white_balance
            self.assertEqual(self.call(e,'m10v_camera_library_adjust',data,0,5,0x400|gm|(ba<<5)),0)
            self.assertEqual(self.call(e,'m10v_border_camera_refresh',owner),0)
        e.u.hook_del(hook)
        e.u.mem_write(r+0x4a08,bytes(1796))
        return e,r,o,f,si,q,data,owner

    def test_real_producer_freezes_five_native_parameters_and_zero_pixel_encode(self):
        values=(0,2,6,8,1)
        for stage in (0,1):
            with self.subTest(stage=stage):
                e,r,o,f,si,q,data,owner=self.adjusted_fixture(values,stage)
                self.enqueue(e,r,19)
                self.assertEqual(bytes(e.u.mem_read(q+0x24,1)),b'\1','clarity must arm original planning before enqueue')
                # Retire the UI cache; native Make must use this exposure only.
                e.u.mem_write(owner+0x2144,bytes(184));e.w32(owner+0x2140,42)
                self.make(e,r,o,f)
                actual=[struct.unpack('<H',e.u.mem_read(o+at,2))[0] for at in (0x1e4,0x1e6,0x1e0,0x1ee,0x1f6)]
                self.assertEqual(actual,list(values))
                self.assertEqual(self.call(e,'m10v_isp_frame_recipe_completed',r,si,25,data),1)
                self.assertEqual(self.capture(e,r,si,q),0)
                self.assertEqual(e.assertions,[])

    def test_five_values_match_original_standard_parameter_decoder(self):
        values=(1,7,2,6,0)
        for stage in (0,1):
            e,r,o,f,si,q,data,owner=self.adjusted_fixture(values,stage)
            self.enqueue(e,r,19)
            # Exact original decoder consumes these five bytes for Standard.
            ref=StockISP(self.rom)
            ref.make(11,stage,extra=dict(zip((0x77f,0x780,0x77d,0x784,0x794),values)))
            effective=si+(0x71248 if stage else 0)
            e.call(0x536db7d8,o,f)
            for at in (0x1e4,0x1e6,0x1e0,0x1ee,0x1f6):
                self.assertEqual(bytes(e.u.mem_read(o+at,2)),ref.object[at:at+2])
            self.assertEqual(e.u.mem_read(effective+0x794,1)[0],values[4])

    def test_neutral_clarity_clears_previous_native_si_before_task_planning(self):
        for stage in (0,1):
            e,r,o,f,si,q,data,owner=self.adjusted_fixture([4]*5,stage)
            # User resets clarity and fires before LiveView has refreshed.
            # The copied SI can still contain the preceding film's value.
            e.u.mem_write(si+0x794,b'\10')
            self.enqueue(e,r,19)
            self.assertEqual(e.u.mem_read(si+0x794,1),b'\4')

    def test_visible_ordinary_films_keep_native_only_encode_at_both_control_extremes(self):
        directory=json.loads((pipeline.ROOT/'web/gr3/film-directory.json').read_text())
        films=sorted({film['id'] for group in directory['groups'] for film in group['films']}-{289,290,329,330})
        for film in films:
            for limit in (0,8):
                with self.subTest(film=film,limit=limit):
                    values=[limit]*5
                    if film in (75,291,314,315,328) or 299<=film<=305:values[2]=4
                    axes=(0,28) if limit==0 else (28,0)
                    e,r,o,f,si,q,data,owner=self.adjusted_fixture(values,1,film,white_balance=axes)
                    self.enqueue(e,r,19)
                    # The installed native WB ingress must resolve this leased
                    # stage1 view before the genuine R2Y Make / encoder bridge.
                    e.u.reg_write(A.UC_ARM_REG_R1,si+0x71248)
                    e.u.reg_write(A.UC_ARM_REG_SP,0x5effff00)
                    e.u.emu_start(0x5370074c,0x53700750,count=100000)
                    self.assertEqual(e.u.mem_read(si+0x71248+0x76d,2),bytes(axes))
                    self.make(e,r,o,f)
                    self.assertEqual(self.call(e,'m10v_isp_frame_recipe_completed',r,si,25,data),1)
                    self.assertEqual(self.capture(e,r,si,q),0,'ordinary controls must not trigger CPU color fallback')
                    self.assertEqual(e.assertions,[])
                    del e
                gc.collect()
