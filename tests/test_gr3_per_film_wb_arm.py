"""Exercise real per-film persistence and original WB instructions in final BIN."""
import struct
import unittest
import zlib
from unicorn import arm_const as A
from unicorn import UC_HOOK_CODE
from tests import test_gr3_detail_selection_arm as selection
from tests import test_gr3_five_controls_arm as five
from tests.test_gr3_isp_base import StockISP
from tests.test_gr3_per_film_wb import wb

class WhiteBalanceStorageTests(unittest.TestCase):
    setUpClass=classmethod(selection.DetailSelectionArmTests.setUpClass.__func__)
    call=selection.DetailSelectionArmTests.call
    publish_owner=selection.DetailSelectionArmTests.publish_owner
    selection_machine=selection.DetailSelectionArmTests.selection_machine
    def setting(self,e,ui,gm,ba):
        state=e.alloc(184)
        self.assertGreaterEqual(self.call(e,'m10v_camera_library_load',state),0)
        slot=e.u.mem_read(ui+0x198,1)[0]-25
        return self.call(e,'m10v_camera_library_adjust',state,slot,5,wb(gm,ba)>>20)

    def packed(self,e,ui):
        state=e.alloc(184);out=e.alloc(4)
        self.assertGreaterEqual(self.call(e,'m10v_camera_library_load',state),0)
        slot=e.u.mem_read(ui+0x198,1)[0]-25
        self.assertEqual(self.call(e,'m10v_camera_library_adjustments',state,slot,out),1)
        return struct.unpack('<I',e.u.mem_read(out,4))[0]

    def test_independent_final_axes_preserve_five_controls_and_reboot(self):
        e,c,ui,*_=self.selection_machine()
        self.journal['files'][b'M10V7A.bin']=bytes(self.journal['state'])
        self.journal['real_load']=True
        for row,axes in ((14,(0,28)),(15,(28,0))):
            e.call(0x531a0ba0,c,row);e.call(0x531acbe4,ui)
            self.assertEqual(self.setting(e,ui,*axes),0)
            self.assertEqual(self.call(e,'m10v_detail_control',2,ui,12<<8|7),1)
            self.assertEqual(self.packed(e,ui),wb(*axes)|3)
        owner=struct.unpack('<I',e.u.mem_read(0x55063914+0x74,4))[0]
        self.call(e,'m10v_camera_library_preview_init',owner)
        e.call(0x531a0ba0,c,14);e.call(0x531acbe4,ui)
        self.assertEqual(self.packed(e,ui),wb(0,28)|3)
        self.assertEqual(self.setting(e,ui,14,14),0)
        self.assertEqual(self.packed(e,ui),wb(14,14)|3)

    def test_version_one_migrates_and_failed_save_retains_previous_axes(self):
        e,c,ui,*_=self.selection_machine()
        state=bytes(self.journal['state'])
        record=struct.pack('<II',0x3141544d,1)+state+struct.pack('<10I',3,*([0]*9))
        record+=struct.pack('<I',zlib.crc32(record))
        self.journal['files'][b'M10VT0A.BIN']=record;self.journal['real_load']=True
        # Installing a legacy SD record is a cold-start event, not a slider
        # redraw. Invalidate through the real constructor cache API.
        owner=struct.unpack('<I',e.u.mem_read(0x55063988,4))[0]
        self.call(e,'m10v_camera_library_preview_init',owner)
        e.call(0x531a0ba0,c,14);e.call(0x531acbe4,ui)
        self.assertEqual(self.packed(e,ui),3)
        self.journal['fail']=True
        self.assertNotEqual(self.setting(e,ui,0,28),0)
        self.assertEqual(self.packed(e,ui),3)
        self.journal['fail']=False
        self.assertEqual(self.setting(e,ui,0,28),0)
        self.assertEqual(self.packed(e,ui),wb(0,28)|3)
        newest=max((struct.unpack_from('<I',v,16)[0],v) for k,v in self.journal['files'].items() if k.startswith(b'M10VT0'))[1]
        self.assertEqual(struct.unpack_from('<I',newest,4)[0],2)

    def test_user_box_and_reset_preserve_independent_storage_semantics(self):
        e,c,ui,*_=self.selection_machine()
        self.journal['files'][b'M10V7A.bin']=bytes(self.journal['state']);self.journal['real_load']=True
        e.call(0x531a0ba0,c,14);e.call(0x531acbe4,ui)
        self.assertEqual(self.setting(e,ui,1,27),0)
        self.assertEqual(self.call(e,'m10v_camera_library_save_box',1),1)
        self.assertEqual(self.setting(e,ui,27,1),0)
        header=e.alloc(4);e.w32(0x55063ed0,1);e.w32(0x55063f30,header)
        e.u.mem_write(header,b'\1');self.assertEqual(self.packed(e,ui),wb(1,27))
        e.u.mem_write(header,b'\0');self.assertEqual(self.packed(e,ui),wb(27,1))
        self.assertEqual(self.call(e,'m10v_detail_control',7,ui,0),1)
        self.assertEqual(self.packed(e,ui),0,'reset must restore body inheritance')

class WhiteBalanceMenuTests(unittest.TestCase):
    setUpClass=classmethod(WhiteBalanceStorageTests.setUpClass.__func__)
    call=WhiteBalanceStorageTests.call
    publish_owner=WhiteBalanceStorageTests.publish_owner
    selection_machine=WhiteBalanceStorageTests.selection_machine
    packed=WhiteBalanceStorageTests.packed
    def editor(self,real_refresh=False,base_mode=0):
        e,c,ui,*_=self.selection_machine()
        self.journal['files'][b'M10V7A.bin']=bytes(self.journal['state']);self.journal['real_load']=True
        owner=struct.unpack('<I',e.u.mem_read(0x55063988,4))[0]
        self.call(e,'m10v_wb_init',owner)
        e.call(0x531a0ba0,c,14);e.call(0x531acbe4,ui)
        e.w32(ui+0x124,0x02000014)
        native_si=e.alloc(0x1000);backend=e.alloc(0x51c);holder=e.alloc(4)
        e.w32(0x553458ac,1);e.w32(0x553458b0,backend);e.w32(backend+0x518,holder);e.w32(holder,native_si)
        e.w32(0x550645a8,1);e.u.mem_write(0x55067923,b'\0')
        e.u.mem_write(native_si+0x76d,bytes([12,17]));e.u.mem_write(native_si+0x77c,bytes([25]))
        controller=owner+0x74c0;pad=e.alloc(0x110)
        self.native_ui_calls=[];self.body_writes=[];self.returned=[]
        self.widget_flags=[];self.formatted_axes=[]
        graphics={0x5323c0ac,0x5323bc6c,0x533ac1b4,0x533ad3c0,0x53396f80,0x53396dc8,
                  0x533ac8a0,0x5339f194,0x5339f210,0x5339f328,0x533a1080,0x533a1170,
                  0x5339eeac,0x5339ee98,0x5339b7d4}
        def leaves(u,at,size,unused):
            r0=u.reg_read(A.UC_ARM_REG_R0)
            if at==0x531c1d20:
                # Widget construction is the native graphics boundary; all
                # pad state, direction and callbacks execute original ARM.
                for offset in range(0x158,0x1a4,4):e.w32(r0+offset,e.alloc(0x120))
                e.w32(r0+0x188,pad)
                e.w32(pad+0xfc,0);e.w32(pad+0x100,28);e.w32(pad+0x104,0);e.w32(pad+0x108,28)
                result=r0
            elif real_refresh and at in (0x531c1668,0x531c16fc,0x531c19d0,0x531c296c):return
            elif real_refresh and at==0x5320b1fc:result=0x55006100
            elif real_refresh and at==0x532ca4a0:result=base_mode
            elif real_refresh and at==0x5329215c:result=1
            elif real_refresh and at in graphics:
                self.widget_flags.append((at,r0,u.reg_read(A.UC_ARM_REG_R1)));result=1 if at==0x53396dc8 else 0
            elif at in (0x531c1668,0x531c16fc,0x531c19d0,0x531c296c,0x5316d354,0x533a0ba0,0x532adbb0,0x53390ef8,0x53396f80,0x532cb3fc):
                self.native_ui_calls.append(at);result=0
                if at==0x532adbb0:self.formatted_axes.append((u.reg_read(A.UC_ARM_REG_R2),u.reg_read(A.UC_ARM_REG_R3)))
            elif at==0x5316ca28:
                if getattr(self,'real_wb_return',False):return
                self.returned.append(r0);result=0
            elif at in (0x532ca504,0x532ca89c,0x532cac34,0x532cad8c,0x532c9ebc):
                self.body_writes.append(at);raise AssertionError('private editor reached body WB setter')
            elif at==0x5320b67c:result=0x55006000
            else:return
            u.reg_write(A.UC_ARM_REG_R0,result);u.reg_write(A.UC_ARM_REG_PC,u.reg_read(A.UC_ARM_REG_LR))
        e.u.hook_add(UC_HOOK_CODE,leaves)
        self.call(e,'m10v_wb_open',ui,0)
        self.assertEqual(self.queued_routes[-1][1],0x0200f10b)
        self.assertEqual(self.call(e,'m10v_wb_factory'),controller)
        e.w32(controller+0x124,0x0200f10b);e.w32(controller+0x150,0x02000014)
        self.call(e,'m10v_wb_enter',controller,0x0200f10b,0)
        self.call(e,'m10v_wb_pad',controller)
        return e,c,ui,controller,pad,native_si

    def test_native_pad_entry_is_a_private_fn_row_with_owned_lifecycle(self):
        feature=self.manifest.get('per_film_white_balance')
        self.assertIsNotNone(feature,'per-film native WB controller is not installed')
        self.assertEqual(feature['route'],0x0200f10b)
        self.assertEqual(feature['owner_offset'],0x74c0)
        self.assertIn(35,self.manifest['detail']['ids'])
        self.assertIn(35,self.manifest['detail']['variant_ids']['mono'])
        self.assertEqual(feature['range'],[-14,14])
        self.assertEqual(feature['capture_before_native_gain'],True)

    def test_private_page_uses_native_wb_key_dispatch_and_rejects_foreign_fn_route(self):
        e,c,ui,w,pad,body=self.editor()
        def route(u,at,size,unused):
            if at!=0x53228c4c:return
            u.reg_write(A.UC_ARM_REG_R0,0x0200f10b);u.reg_write(A.UC_ARM_REG_PC,u.reg_read(A.UC_ARM_REG_LR))
        h=e.u.hook_add(UC_HOOK_CODE,route)
        self.assertEqual(self.call(e,'m10v_settings_controller_key_route',0x55006000),0x02000052)
        e.u.hook_del(h)
        self.assertEqual(self.call(e,'m10v_hdf_menu_factory',0x55006000,0x0200f10b),w)
        e.w32(ui+0x124,0x0200004a)
        count=len(self.queued_routes);self.call(e,'m10v_wb_open',ui,0)
        self.assertEqual(len(self.queued_routes),count)

    def test_original_directions_native_limits_and_cancel_do_not_write_body_or_film(self):
        e,c,ui,w,pad,body=self.editor()
        for code in ([0xcf]*40+[0xd1]*40+[0xce]*3+[0xd0]*4):
            event=e.alloc(4);e.w32(event,code);self.call(e,'m10v_wb_event',w,event)
        self.assertEqual(self.call(e,'m10v_wb_axis',body,1),25)
        self.assertEqual(self.call(e,'m10v_wb_axis',body,0),24)
        self.assertEqual(self.packed(e,ui),0)
        event=e.alloc(4);e.w32(event,0x35);self.call(e,'m10v_wb_event',w,event)
        self.assertEqual(self.packed(e,ui),0)
        self.assertEqual(self.call(e,'m10v_wb_axis',body,0),12)
        self.assertEqual(self.call(e,'m10v_wb_axis',body,1),17)
        self.assertEqual(e.u.mem_read(body+0x76d,2),bytes([12,17]))
        self.assertEqual(self.returned,[w]);self.assertEqual(self.body_writes,[])

    def test_ok_saves_frozen_film_target_and_failed_write_can_retry(self):
        e,c,ui,w,pad,body=self.editor()
        event=e.alloc(4);e.w32(event,0xcf);self.call(e,'m10v_wb_event',w,event)
        self.journal['fail']=True;e.w32(event,0xda);self.call(e,'m10v_wb_event',w,event)
        self.assertEqual(self.packed(e,ui),0);self.assertEqual(self.returned,[])
        self.journal['fail']=False
        self.call(e,'m10v_wb_event',w,event)
        self.assertEqual(self.packed(e,ui),wb(12,18))
        self.assertEqual(self.returned,[w]);self.assertEqual(self.body_writes,[])
        e.call(0x531a0ba0,c,15);e.call(0x531acbe4,ui)
        self.assertEqual(self.packed(e,ui),0)

    def test_editor_target_does_not_follow_later_cursor_and_movie_driver_stays_stock(self):
        e,c,ui,w,pad,body=self.editor()
        event=e.alloc(4);e.w32(event,0xcf);self.call(e,'m10v_wb_event',w,event)
        e.call(0x531a0ba0,c,15);e.call(0x531acbe4,ui)
        e.u.mem_write(body+0x74e,b'\1')
        self.assertEqual(self.call(e,'m10v_wb_axis',body,1),17)
        e.u.mem_write(body+0x74e,b'\0');e.u.mem_write(body+0x77c,b'\13')
        self.assertEqual(self.call(e,'m10v_wb_axis',body,1),17)
        e.w32(event,0xda);self.call(e,'m10v_wb_event',w,event)
        self.assertEqual(self.packed(e,ui),0)
        e.call(0x531a0ba0,c,14);e.call(0x531acbe4,ui)
        self.assertEqual(self.packed(e,ui),wb(12,18))

    def test_live_backend_does_not_require_opening_stock_wb_menu_after_boot(self):
        e,c,ui,w,pad,body=self.editor()
        event=e.alloc(4);e.w32(event,0xcf);self.call(e,'m10v_wb_event',w,event)
        e.w32(0x550645a8,0)
        self.assertEqual(self.call(e,'m10v_wb_axis',body,1),18)

    @staticmethod
    def live_gains(e,root):
        # Genuine Live CWhiteBalanceCte lookup/multiply block. The native
        # hardware gain source has already returned before this block.
        gains=e.alloc(16);e.u.mem_write(gains+4,struct.pack('<4H',8192,4096,4096,8192))
        u=e.u
        for reg,value in ((A.UC_ARM_REG_R5,root),(A.UC_ARM_REG_R6,gains),
                          (A.UC_ARM_REG_R7,root+0x67000),(A.UC_ARM_REG_R9,0x9330),
                          (A.UC_ARM_REG_R10,root+0x71000),
                          (A.UC_ARM_REG_FP,0x5effff80),(A.UC_ARM_REG_SP,0x5efffe00)):
            u.reg_write(reg,value)
        u.emu_start(0x53702770,0x5370283c,count=100000)
        assert u.reg_read(A.UC_ARM_REG_PC)==0x5370283c
        return bytes(u.mem_read(root+0x672a0,8))

    def test_actual_live_gain_block_uses_private_axes_and_never_changes_body_si(self):
        e,c,ui,w,pad,body=self.editor()
        root=e.alloc(0x74340);inner=root+0x71248
        e.u.mem_write(inner+0x77c,b'\x19');e.u.mem_write(inner+0x76d,bytes([12,17]))
        event=e.alloc(4);e.w32(event,0xcf);self.call(e,'m10v_wb_event',w,event)
        ref=StockISP(self.rom);ref_root=ref.alloc(0x74340)
        def expected(gm,ba):
            ref.u.mem_write(ref_root+0x71248+0x76d,bytes([gm,ba]))
            return self.live_gains(ref,ref_root)
        self.assertEqual(self.live_gains(e,root),expected(12,18),'native preview must use staged pad axes')
        self.call(e,'m10v_wb_cancel',w)
        self.call(e,'m10v_camera_library_adj_tone_set',0)
        for axes in ((0,28),(28,0),(14,14)):
            self.assertEqual(WhiteBalanceStorageTests.setting(self,e,ui,*axes),0)
            self.assertEqual(self.live_gains(e,root),expected(*axes))
        for offset,value in ((0x74e,1),(0x77c,11)):
            e.u.mem_write(inner+offset,bytes([value]))
            self.assertEqual(self.live_gains(e,root),expected(12,17))
            e.u.mem_write(inner+offset,b'\0' if offset==0x74e else b'\x19')
        state=e.alloc(184);self.call(e,'m10v_camera_library_load',state)
        self.assertEqual(self.call(e,'m10v_camera_library_adjust',state,0,5,0),0)
        self.assertEqual(self.live_gains(e,root),expected(12,17))
        self.assertEqual(e.u.mem_read(body+0x76d,2),bytes([12,17]))
        self.assertEqual(e.u.mem_read(inner+0x76d,2),bytes([12,17]))
        self.assertEqual(self.body_writes,[])

    def test_live_wb_follows_immediate_adj_candidate_before_frame_si_catches_up(self):
        e,c,ui,w,pad,body=self.editor();self.call(e,'m10v_wb_cancel',w)
        self.assertEqual(WhiteBalanceStorageTests.setting(self,e,ui,0,28),0)
        e.call(0x531a0ba0,c,15);e.call(0x531acbe4,ui)
        self.assertEqual(WhiteBalanceStorageTests.setting(self,e,ui,28,0),0)
        self.call(e,'m10v_camera_library_adj_tone_set',26)
        root=e.alloc(0x74340);inner=root+0x71248
        e.u.mem_write(inner+0x77c,b'\x19');e.u.mem_write(inner+0x76d,bytes([12,17]))
        ref=StockISP(self.rom);ref_root=ref.alloc(0x74340)
        ref.u.mem_write(ref_root+0x71248+0x76d,bytes([28,0]))
        self.assertEqual(self.live_gains(e,root),self.live_gains(ref,ref_root))
        self.call(e,'m10v_camera_library_adj_tone_set',11)
        ref.u.mem_write(ref_root+0x71248+0x76d,bytes([12,17]))
        self.assertEqual(self.live_gains(e,root),self.live_gains(ref,ref_root))
        self.assertEqual(e.u.mem_read(body+0x76d,2),bytes([12,17]))

    def test_live_wb_resolves_roll_preview_identity_through_existing_native_cache(self):
        e,c,ui,w,pad,body=self.editor();self.call(e,'m10v_wb_cancel',w)
        self.call(e,'m10v_camera_library_adj_tone_set',0)
        tone=self.call(e,'m10v_camera_library_roll_prepare',66,1)
        self.assertGreaterEqual(tone,25)
        root=e.alloc(0x74340);inner=root+0x71248
        e.u.mem_write(inner+0x77c,bytes([tone]));e.u.mem_write(inner+0x76d,bytes([12,17]))
        at=self.manifest['symbols']['m10v_camera_library_roll_preview'];seen=[]
        def observe(u,address,size,unused):seen.append(u.reg_read(A.UC_ARM_REG_R1))
        h=e.u.hook_add(UC_HOOK_CODE,observe,begin=at,end=at)
        try:
            self.assertEqual(self.call(e,'m10v_wb_axis',inner,0),12)
            self.assertEqual(self.call(e,'m10v_wb_axis',inner,1),17)
        finally:e.u.hook_del(h)
        self.assertEqual(seen,[tone,tone])

    def test_live_five_controls_and_color_banks_remain_stable_with_wb_preview(self):
        e,c,ui,w,pad,body=self.editor();self.call(e,'m10v_wb_cancel',w)
        self.call(e,'m10v_camera_library_adj_tone_set',0)
        snapshot=self.manifest['capture_lifecycle']['snapshot']
        entry=next(p['entry'] for p in snapshot['patches'] if p['address']==0x53dbd954)
        offsets=(0x1e4,0x1e6,0x1e0,0x1ee,0x1f6)
        state=e.alloc(184)
        def setting(field,value):
            self.assertGreaterEqual(self.call(e,'m10v_camera_library_load',state),0)
            self.assertEqual(self.call(e,'m10v_camera_library_adjust',state,0,field,value),0)
        for values in ([4]*5,[0,2,6,8,1],[8]*5):
            with self.subTest(values=values):
                for field,value in enumerate(values):setting(field,value)
                setting(5,0)
                obj=e.cursor
                _,_,inner=e.make(25,1,True,{0x76d:12,0x76e:17},actual_live=True)
                frame=obj+0x1400
                self.call(e,'m10v_wb_axis',inner,0)
                e.call(entry,obj,frame)
                neutral=bytes(e.u.mem_read(frame+0x120,0x5088-0x120))
                self.assertEqual([struct.unpack('<H',e.u.mem_read(obj+off,2))[0] for off in offsets],values)
                setting(5,wb(0,28)>>20)
                forbidden=[]
                def observe(u,at,size,unused):forbidden.append(at)
                hooks=[e.u.hook_add(UC_HOOK_CODE,observe,begin=at,end=at) for at in
                       (0x5383c8a8,0x536af2a8,0x536af31c,0x536a27e8,0x535847d8,0x53828014)]
                try:
                    for phase in (2,1,2,1):
                        e.u.mem_write(frame+0x82ac,bytes([phase]));e.call(entry,obj,frame)
                        self.assertEqual(bytes(e.u.mem_read(frame+0x120,0x5088-0x120)),neutral)
                    self.assertEqual(self.call(e,'m10v_wb_axis',inner,0),0)
                    self.assertEqual(self.call(e,'m10v_wb_axis',inner,1),28)
                finally:
                    for h in hooks:e.u.hook_del(h)
                self.assertEqual(forbidden,[],'preview must not allocate, access pixels or read SD')
        self.assertEqual(e.assertions,[])

    def test_all_native_live_axis_reads_preserve_other_registers_flags_and_fp_state(self):
        e,c,ui,w,pad,body=self.editor()
        root=e.alloc(0x74340);inner=root+0x71248
        e.u.mem_write(inner+0x77c,b'\x19');e.u.mem_write(inner+0x76d,bytes([12,17]))
        event=e.alloc(4);e.w32(event,0xcf);self.call(e,'m10v_wb_event',w,event)
        sites=((0x53702778,10,1,18),(0x537027a8,10,2,12),
               (0x536fedd8,3,2,18),(0x536fede0,3,3,12),
               (0x536fef38,3,2,18),(0x536fef40,3,3,12),
               (0x536fef78,3,2,18),(0x536fef80,3,3,12))
        u=e.u;regs=[getattr(A,f'UC_ARM_REG_R{i}') for i in range(13)]
        for site,source,target,value in sites:
            with self.subTest(site=hex(site)):
                for i,reg in enumerate(regs):u.reg_write(reg,0x1000+i)
                u.reg_write(regs[source],root+0x71000)
                u.reg_write(A.UC_ARM_REG_SP,0x5effff00);u.reg_write(A.UC_ARM_REG_LR,0x5e000000)
                u.reg_write(A.UC_ARM_REG_CPSR,0xa80f0013)
                for i in range(32):u.reg_write(getattr(A,f'UC_ARM_REG_D{i}'),0x123456789abcdef0+i)
                check=regs+[A.UC_ARM_REG_SP,A.UC_ARM_REG_LR,A.UC_ARM_REG_CPSR]
                before=[u.reg_read(reg) for reg in check];before[target]=value
                u.emu_start(site,site+4,count=100000)
                self.assertEqual(u.reg_read(A.UC_ARM_REG_PC),site+4)
                self.assertEqual([u.reg_read(reg) for reg in check],before)
                self.assertEqual([u.reg_read(getattr(A,f'UC_ARM_REG_D{i}')) for i in range(32)],
                                 [0x123456789abcdef0+i for i in range(32)])

    def test_stock_wb_page_still_reaches_original_body_setters(self):
        e,c,ui,*_=self.selection_machine()
        owner=struct.unpack('<I',e.u.mem_read(0x55063988,4))[0];self.call(e,'m10v_wb_init',owner)
        stock=e.alloc(0x1ac);pad=e.alloc(0x110);e.w32(stock+0x188,pad)
        e.w32(pad+0xf4,20);e.w32(pad+0xf8,8);calls=[]
        def leaf(u,at,size,unused):
            if at==0x5320bafc:result=0x5506791c
            elif at in (0x532ca89c,0x532ca504):
                calls.append((at,u.reg_read(A.UC_ARM_REG_R0),u.reg_read(A.UC_ARM_REG_R1)));result=0
            else:return
            u.reg_write(A.UC_ARM_REG_R0,result);u.reg_write(A.UC_ARM_REG_PC,u.reg_read(A.UC_ARM_REG_LR))
        e.u.hook_add(UC_HOOK_CODE,leaf)
        e.call(0x531c1ac4,stock);e.call(0x531c1afc,stock)
        self.assertEqual(calls,[(0x532ca89c,0x5506791c,20),(0x532ca504,0x5506791c,8)])

    def test_private_view_retains_original_native_mode_gate_and_initializes_still_context(self):
        e,c,ui,w,pad,body=self.editor()
        for value in range(9):
            parameters=e.alloc(4);e.w32(parameters,value)
            e.call(0x532ca218,w,parameters);expected=e.u.reg_read(A.UC_ARM_REG_R0)
            self.assertEqual(self.call(e,'m10v_wb_mode',w,parameters),expected)
        parameters=0x53b3efa8
        e.call(0x532ca218,w,parameters);expected=e.u.reg_read(A.UC_ARM_REG_R0)
        self.assertEqual(self.call(e,'m10v_wb_mode',w,parameters),expected)

    def test_private_entry_initializes_still_context_after_native_movie_wb_page(self):
        e,c,ui,w,pad,body=self.editor()
        e.u.mem_write(0x55067923,b'\1') # Last native WB menu was in movie mode.
        self.call(e,'m10v_wb_enter',w,0x0200f10b,0)
        self.assertEqual(e.u.mem_read(0x55067923,1),b'\0')
        self.assertEqual(self.body_writes,[])

    def test_manual_base_wb_cannot_expose_factory_transfer_action_in_private_pad(self):
        e,c,ui,w,pad,body=self.editor()
        def mode(u,at,size,unused):
            if at!=0x532ca4a0:return
            u.reg_write(A.UC_ARM_REG_R0,13);u.reg_write(A.UC_ARM_REG_PC,u.reg_read(A.UC_ARM_REG_LR))
        e.u.hook_add(UC_HOOK_CODE,mode)
        e.call(0x531c1fe0,w);self.assertEqual(e.u.reg_read(A.UC_ARM_REG_R0),0)
        stock=e.alloc(0x1ac);e.call(0x531c1fe0,stock)
        self.assertEqual(e.u.reg_read(A.UC_ARM_REG_R0),1)

    def test_original_view_refresh_draws_private_axes_and_hides_base_mode_actions(self):
        for mode in (0,11,13,253):
            with self.subTest(base_mode=mode):
                e,c,ui,w,pad,body=self.editor(real_refresh=True,base_mode=mode)
                widget=struct.unpack('<I',e.u.mem_read(w+0x19c,4))[0]
                self.assertIn((0x533ad3c0,widget,0),self.widget_flags)
                self.assertEqual(self.formatted_axes[-1],(12,17))
                self.assertEqual(e.u.mem_read(pad+0xf4,8),struct.pack('<II',17,12))
                self.assertEqual(self.body_writes,[]);self.assertEqual(e.assertions,[])

    def test_switching_to_movie_cancels_private_edit_without_saving(self):
        e,c,ui,w,pad,body=self.editor()
        event=e.alloc(4);e.w32(event,0xcf);self.call(e,'m10v_wb_event',w,event)
        e.u.mem_write(body+0x74e,b'\1');e.w32(event,0x15e)
        self.call(e,'m10v_wb_event',w,event)
        self.assertEqual(self.returned,[w]);self.assertEqual(self.packed(e,ui),0)

class WhiteBalancePipelineTests(unittest.TestCase):
    setUpClass=classmethod(five.FiveControlsPipelineTests.setUpClass.__func__)
    call=five.FiveControlsPipelineTests.call
    fixture=five.FiveControlsPipelineTests.fixture
    publish_owner=five.FiveControlsPipelineTests.publish_owner
    enqueue=five.FiveControlsPipelineTests.enqueue
    make=five.FiveControlsPipelineTests.make
    capture=five.FiveControlsPipelineTests.capture
    adjusted_fixture=five.FiveControlsPipelineTests.adjusted_fixture
    def gains(self,e,si):
        # Execute the genuine native BA/GM lookup and gain multiplication.
        # Stop before the downstream hardware/calibration function call.
        out=e.alloc(0x1000);o=e.alloc(0x54);settings=e.alloc(0x80)
        e.w32(o+0x40,settings);e.w32(settings+0x34,2)
        u=e.u
        for reg,value in ((A.UC_ARM_REG_R4,o),(A.UC_ARM_REG_R5,si),
                          (A.UC_ARM_REG_R6,out),(A.UC_ARM_REG_R2,512),
                          (A.UC_ARM_REG_R12,256),(A.UC_ARM_REG_FP,0x5effff80),
                          (A.UC_ARM_REG_SP,0x5efffe00)):
            u.reg_write(reg,value)
        u.emu_start(0x53700a7c,0x53700afc,count=1000)
        self.assertEqual(u.reg_read(A.UC_ARM_REG_PC),0x53700afc)
        return struct.unpack('<4H',u.mem_read(out+0xbb0,8))

    def test_actual_task_freezes_final_axes_before_native_wb_and_recipe_metadata(self):
        for stage in (0,1):
            e,r,o,f,si,q,data,owner=self.adjusted_fixture([4]*5,stage,white_balance=(0,28))
            e.u.mem_write(si+0x76d,bytes([12,17]))
            self.enqueue(e,r,19)
            self.assertEqual(e.u.mem_read(si+0x76d,2),bytes([0,28]))
            recorded=struct.unpack('<I',e.u.mem_read(si+0x74280+18*4,4))[0]
            self.assertEqual((recorded>>16)&255,0)
            self.assertEqual(recorded>>24,28)
            e.u.mem_write(owner+0x2144,bytes(184));e.w32(owner+0x2140,42)
            effective=si+(0x71248 if stage else 0)
            e.u.mem_write(effective+0x76d,bytes([14,14]))
            self.call(e,'m10v_isp_frame_adjust_white_balance',effective)
            self.assertEqual(e.u.mem_read(effective+0x76d,2),bytes([0,28]))
            actual=self.gains(e,effective)
            ref=StockISP(self.rom);s=ref.alloc(0x1000)
            ref.u.mem_write(s+0x76d,bytes([0,28]))
            self.assertEqual(actual,self.gains(ref,s))
            ref.u.mem_write(s+0x76d,bytes([14,14]))
            self.assertNotEqual(actual,self.gains(ref,s),'axes must affect native gains')

    def test_unset_and_unleased_si_keep_original_axes(self):
        e,r,o,f,si,q,data,owner=self.adjusted_fixture([4]*5,1)
        e.u.mem_write(si+0x76d,bytes([12,17]));self.enqueue(e,r,19)
        self.assertEqual(e.u.mem_read(si+0x76d,2),bytes([12,17]))
        for p in (si,si+0x71248,e.alloc(0x1000)):
            e.u.mem_write(p+0x76d,bytes([12,17]))
            self.call(e,'m10v_isp_frame_adjust_white_balance',p)
            self.assertEqual(e.u.mem_read(p+0x76d,2),bytes([12,17]))

    def test_raw_development_reusing_a_capture_lease_keeps_its_own_native_wb(self):
        for mode in (9,10,11,12):
            with self.subTest(mode=mode):
                e,r,o,f,si,q,data,owner=self.adjusted_fixture([4]*5,0,white_balance=(0,28))
                self.enqueue(e,r,19)
                e.w32(r+0x18,mode)
                self.assertEqual(self.call(e,'m10v_isp_frame_raw_snapshot',r,mode,0x1000+66),1)
                e.u.mem_write(si+0x76d,bytes([12,17]))
                self.call(e,'m10v_isp_frame_adjust_white_balance',si)
                self.assertEqual(e.u.mem_read(si+0x76d,2),bytes([12,17]))

    def test_installed_native_wb_entry_preserves_registers_flags_and_fp_state(self):
        e,r,o,f,si,q,data,owner=self.adjusted_fixture([4]*5,1,white_balance=(28,0))
        self.enqueue(e,r,19)
        effective=si+0x71248;e.u.mem_write(effective+0x76d,bytes([14,14]));u=e.u
        regs=[getattr(A,f'UC_ARM_REG_R{i}') for i in range(13)]
        for i,reg in enumerate(regs):u.reg_write(reg,0x1000+i)
        u.reg_write(A.UC_ARM_REG_R1,effective);u.reg_write(A.UC_ARM_REG_SP,0x5effff00)
        u.reg_write(A.UC_ARM_REG_LR,0x5e000000);u.reg_write(A.UC_ARM_REG_CPSR,0xa80f0013)
        for i in range(32):u.reg_write(getattr(A,f'UC_ARM_REG_D{i}'),0x123456789abcdef0+i)
        check=regs+[A.UC_ARM_REG_SP,A.UC_ARM_REG_LR,A.UC_ARM_REG_CPSR]
        before=[u.reg_read(reg) for reg in check];before[12]=0x5effff00 # Displaced mov ip,sp.
        u.emu_start(0x5370074c,0x53700750,count=100000)
        self.assertEqual(u.reg_read(A.UC_ARM_REG_PC),0x53700750)
        self.assertEqual([u.reg_read(reg) for reg in check],before)
        self.assertEqual([u.reg_read(getattr(A,f'UC_ARM_REG_D{i}')) for i in range(32)],
                         [0x123456789abcdef0+i for i in range(32)])
        self.assertEqual(u.mem_read(effective+0x76d,2),bytes([28,0]))

    def test_final_axes_keep_native_only_encoder_for_color_mono_and_leica_films(self):
        for film in (33,66,75,299,327,331):
            for gm,ba in ((0,28),(28,0)):
                with self.subTest(film=film,gm=gm,ba=ba):
                    e,r,o,f,si,q,data,owner=self.adjusted_fixture([4]*5,1,film,white_balance=(gm,ba))
                    self.enqueue(e,r,19);self.make(e,r,o,f)
                    self.assertEqual(self.call(e,'m10v_isp_frame_recipe_completed',r,si,25,data),1)
                    self.assertEqual(self.capture(e,r,si,q),0,'WB must not add CPU color processing')
                    self.assertEqual(e.assertions,[])
