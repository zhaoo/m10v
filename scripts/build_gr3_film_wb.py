"""Source-built private original-WB page, bounded inside the native runtime."""
import hashlib
import struct
from scripts.build_gr3_menu_patches import assembly,branch
from scripts.build_gr3_isp_color_hook import SHA

API=tuple('m10v_wb_'+n for n in ('init','dispose','factory','open','ready','enter','leave','event','mode','pad','label','move_ba','move_gm','is_custom','is_kelvin','is_transfer','accept','cancel','finish','axis'))
SCOPED={
 'pad':(0x531c1dac,0xe1a0c00d),'label':(0x531c1df0,0xe1a0c00d),
 'move_ba':(0x531c1ac4,0xe5902188),'move_gm':(0x531c1afc,0xe5902188),
 'is_custom':(0x531c2010,0xe1a0c00d),'is_kelvin':(0x531c22a0,0xe1a0c00d),
 'is_transfer':(0x531c1fe0,0xe1a0c00d),
 'accept':(0x531c2040,0xe1a0c00d),'cancel':(0x531c20a4,0xe1a0c00d),'finish':(0x531c1610,0xe1a0c00d)}
# Original Live gain computation and its temporal-history invalidation.
# All eight reads use the embedded SI at root+0x71248, never MakerNote writers.
LIVE_AXES=((0x53702778,1,0xe5da19b6,'sl',1),(0x537027a8,0,0xe5da29b5,'sl',2),
 (0x536fedd8,1,0xe5d329b6,'r3',2),(0x536fede0,0,0xe5d339b5,'r3',3),
 (0x536fef38,1,0xe5d329b6,'r3',2),(0x536fef40,0,0xe5d339b5,'r3',3),
 (0x536fef78,1,0xe5d329b6,'r3',2),(0x536fef80,0,0xe5d339b5,'r3',3))

def build_hooks(base,rom,symbols):
    if hashlib.sha256(rom).hexdigest()!=SHA:raise ValueError('WB requires exact GR III 2.10')
    words=struct.unpack_from('<15I',rom,0x53b3efa8-0x53000000)
    if words!=(0x5316c7e0,0x531c1328,0x531c1360,0x5316c740,0x531c131c,0x5316dfa8,0x531c1384,0x531c2f64,0x531c2df8,0x5316c758,0x531c30a4,0x5316c768,0x5316d0f0,0x531c13f0,0x5316cec8):raise ValueError('capture WB detail vtable differs')
    code=bytearray();exports={};patches=[]
    def add(site,old,new,entry,name):
        if struct.unpack_from('<I',rom,site-0x53000000)[0]!=old:raise ValueError('WB preimage differs: '+hex(site))
        patches.append(dict(address=site,expected=old,replacement=new,entry=entry,name=name))
    for name,(site,expected) in SCOPED.items():
        at=base+len(code)
        code+=struct.pack('<II',expected,branch(at+4,site+4))
        exports['m10v_wb_stock_'+name]=at
        add(site,expected,branch(site,symbols['m10v_wb_'+name]),symbols['m10v_wb_'+name],'scoped native WB '+name)
    for site,axis,expected,source,target in LIVE_AXES:
        at=base+len(code)
        code+=assembly('push {r0-r12,lr};mrs ip,cpsr;push {ip,lr};add r0,'+source+',#0x248;mov r1,#'+str(axis)+';bl '+hex(symbols['m10v_wb_axis'])+';str r0,[sp,#'+str(8+target*4)+'];pop {ip,lr};msr cpsr_f,ip;pop {r0-r12,lr};b '+hex(site+4),at)
        add(site,expected,branch(site,at),at,'native Live WB axis '+str(axis))
    return bytes(code),dict(schema='m10v-gr3-per-film-wb/v1',route=0x0200f10b,owner_offset=0x74c0,owner_bytes=0x200,
        range=[-14,14],neutral=14,final_axes=True,unset_inherits_body=True,body_bank_writes=0,
        capture_before_native_gain=True,live_before_native_gain=True,live_history_axes=True,
        scope='private original capture WB pad',exports=exports,patches=patches,camera_tested=False)
