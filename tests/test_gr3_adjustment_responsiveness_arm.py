"""Device R23 regressions: live cache blackout/SD chatter and WB return lookup."""
import struct
import unittest
from unicorn import UC_HOOK_CODE
from unicorn import arm_const as A
from tests import test_gr3_per_film_wb_arm as wb

class AdjustmentResponsivenessTests(unittest.TestCase):
    setUpClass=classmethod(wb.WhiteBalanceMenuTests.setUpClass.__func__)
    call=wb.WhiteBalanceMenuTests.call
    publish_owner=wb.WhiteBalanceMenuTests.publish_owner
    selection_machine=wb.WhiteBalanceMenuTests.selection_machine
    editor=wb.WhiteBalanceMenuTests.editor
    packed=wb.WhiteBalanceMenuTests.packed

    def watch(self,e):
        owner=struct.unpack('<I',e.u.mem_read(0x55063988,4))[0]
        self.io=[];self.blackouts=[]
        def observe(u,at,size,unused):
            if at in (0x53828014,0x53825648,0x53825fa8):
                self.io.append(at)
                if struct.unpack('<I',u.mem_read(owner+0x2140,4))[0]&1:self.blackouts.append(at)
        e.u.hook_add(UC_HOOK_CODE,observe)

    def test_warm_detail_reads_never_touch_sd_or_interrupt_live_cache(self):
        e,c,ui,w,pad,body=self.editor();self.call(e,'m10v_wb_cancel',w)
        self.watch(e)
        for field in range(12,17):
            for _ in range(3):self.assertEqual(self.call(e,'m10v_detail_control',1,ui,field),4)
        self.assertEqual(self.io,[],'drawing slider values must use the published cache')

    def test_adjustment_has_one_verified_write_and_no_io_while_live_cache_is_locked(self):
        e,c,ui,w,pad,body=self.editor();self.call(e,'m10v_wb_cancel',w)
        self.watch(e);self.film_trace.clear()
        self.assertEqual(self.call(e,'m10v_detail_control',2,ui,12<<8|8),1)
        self.assertEqual(self.io.count(0x53825fa8),1)
        self.assertEqual(self.io.count(0x53825648),1,'only verify the newly written page')
        self.assertEqual(self.blackouts,[],'SD reads must not hide the active film from Live')
        self.assertEqual(self.film_trace,[],'successful slider steps must not write debug pages')

    def test_original_wb_return_can_resolve_source_controller_after_save_and_cancel(self):
        for save in (True,False):
            with self.subTest(save=save):
                self.real_wb_return=True
                e,c,ui,w,pad,body=self.editor()
                self.call(e,'m10v_wb_accept' if save else 'm10v_wb_cancel',w)
                self.assertEqual(self.queued_routes[-1],(w,0x02000014,0x10000000))
                self.assertEqual(e.u.mem_read(w+0x154,1),b'\1')
                self.assertEqual(self.call(e,'m10v_hdf_menu_factory',0x55006000,0x0200f10b),w,
                                 'native route transition still looks up the retained source page')
                self.call(e,'m10v_wb_leave',w)
                self.assertEqual(self.call(e,'m10v_wb_factory'),w)

    def test_failed_readback_keeps_previous_live_value_and_failure_diagnostics(self):
        e,c,ui,w,pad,body=self.editor();self.call(e,'m10v_wb_cancel',w)
        self.watch(e);self.film_trace.clear();fail=[True]
        def reject(u,at,size,unused):
            if fail[0]:
                fail[0]=False
                u.reg_write(A.UC_ARM_REG_R0,0);u.reg_write(A.UC_ARM_REG_PC,u.reg_read(A.UC_ARM_REG_LR))
        h=e.u.hook_add(UC_HOOK_CODE,reject,begin=0x53825648,end=0x53825648)
        try:self.assertEqual(self.call(e,'m10v_detail_control',2,ui,12<<8|8),0)
        finally:e.u.hook_del(h)
        self.assertEqual(self.call(e,'m10v_detail_control',1,ui,12),4)
        self.assertEqual(self.blackouts,[])
        failed=[r for r in self.film_trace if r[0]==364]
        if self.manifest['debug_mode']:
            self.assertTrue(failed);self.assertNotEqual(failed[-1][3],0)
        else:self.assertEqual(failed,[])

    def test_roll_cache_reentry_during_write_keeps_durable_and_live_values_consistent(self):
        import zlib
        e,c,ui,w,pad,body=self.editor();self.call(e,'m10v_wb_cancel',w)
        u=e.u;sentinel=0x5e000000;stopped=[]
        owner=struct.unpack('<I',u.mem_read(0x55063988,4))[0]
        cache=owner+0x213c
        def pause_after_write(u,at,size,unused):
            # The fixture's real write leaf has copied the journal and set
            # PC=LR before this observer runs. Pause the caller at that return
            # boundary; do not nest Unicorn emu_start inside a code hook.
            if not stopped:
                stopped.append(u.reg_read(A.UC_ARM_REG_PC));u.emu_stop()
        h=u.hook_add(UC_HOOK_CODE,pause_after_write,begin=0x53825fa8,end=0x53825fa8)
        for reg,value in ((A.UC_ARM_REG_R0,2),(A.UC_ARM_REG_R1,ui),(A.UC_ARM_REG_R2,12<<8|8),
                          (A.UC_ARM_REG_SP,0x5effff00),(A.UC_ARM_REG_LR,sentinel)):
            u.reg_write(reg,value)
        u.reg_write(A.UC_ARM_REG_CPSR,0x13)
        try:u.emu_start(self.manifest['symbols']['m10v_detail_control'],sentinel,count=5000000)
        finally:u.hook_del(h)
        self.assertEqual(len(stopped),1)
        outer=u.context_save();resume=u.reg_read(A.UC_ARM_REG_PC)
        self.assertEqual(resume,stopped[0]);self.assertNotEqual(resume,0x53825fa8)
        state=bytes(u.mem_read(cache+8,184));version=struct.unpack('<I',u.mem_read(cache+4,4))[0]
        # Execute the actual native cache-only roll operation on a separate
        # mapped task stack, then resume the interrupted adjustment caller.
        for reg,value in ((A.UC_ARM_REG_R0,0),(A.UC_ARM_REG_R1,1),
                          (A.UC_ARM_REG_SP,0x5ef7ff00),(A.UC_ARM_REG_LR,sentinel)):
            u.reg_write(reg,value)
        u.emu_start(self.manifest['symbols']['m10v_camera_library_roll_prepare'],sentinel,count=100000)
        self.assertEqual(u.reg_read(A.UC_ARM_REG_PC),sentinel)
        self.assertEqual(u.reg_read(A.UC_ARM_REG_R0),1)
        self.assertEqual(bytes(u.mem_read(cache+8,184)),state)
        self.assertEqual(struct.unpack('<I',u.mem_read(cache+4,4))[0],version+2)
        u.context_restore(outer);u.emu_start(resume,sentinel,count=5000000)
        self.assertEqual(u.reg_read(A.UC_ARM_REG_PC),sentinel)
        result=u.reg_read(A.UC_ARM_REG_R0)
        records=[b for name,b in self.journal['files'].items() if name.startswith(b'M10VT0')]
        self.assertEqual(len(records),1);record=records[0]
        self.assertEqual(zlib.crc32(record[:-4]),struct.unpack_from('<I',record,len(record)-4)[0])
        self.assertEqual(struct.unpack_from('<I',record,192)[0]&15,12,'verified disk value is8')
        self.assertEqual(result,1,'cache-only roll reentry must not turn a durable save into failure')
        self.assertEqual(self.call(e,'m10v_detail_control',1,ui,12),8)
