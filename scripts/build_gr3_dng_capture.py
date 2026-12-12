"""SHA-locked native DNG preview routing. Preserve all arbitrary-site state."""
import hashlib,struct
from scripts.build_gr3_menu_patches import assembly,branch
from scripts.build_gr3_roll_capture import PUSH,POP,SHA

def build(rom,base,exports,recipe_offset=0x57f8):
    if recipe_offset not in (0x57d8,0x57f8):raise ValueError('DNG private recipe offset differs')
    if hashlib.sha256(rom).hexdigest()!=SHA:raise ValueError('DNG requires locked GR III RTOS')
    code=bytearray();patches=[]
    def add(site,expected,text=None,target=None,link=False):
        if struct.unpack_from('<I',rom,site-0x53000000)[0]!=expected:
            raise ValueError('DNG native preimage differs at '+hex(site))
        if text is not None:
            at=base+len(code);code.extend(assembly(text,at));replacement=branch(site,at,link=link)
        else:at=target;replacement=target
        patches.append(dict(address=site,expected_hex=struct.pack('<I',expected).hex(),replacement_hex=struct.pack('<I',replacement).hex(),entry=at))
    f=lambda n:hex(exports['m10v_dng_capture_'+n])
    # Negative preparation returns the same native reservation failure value;
    # owner keeps its existing retry path, without a new allocation or abort.
    add(0x5352125c,0xe1a0c00d,PUSH+'mov r0,r1;bl '+f('prepare')+';cmp r0,#0;bge 1f;mov r0,#0;str r0,[sp,#264];'+POP+'bx lr;1:'+POP+'.word 0xe1a0c00d;b 0x53521260')
    add(0x53d0fd10,0x5350d47c,target=exports['m10v_dng_capture_resource_size'])
    add(0x53504970,0xe51b2030,PUSH+'mov r0,r4;bl '+f('encoded')+';cmp r0,#0;beq 2f;mov r2,r0;mov r0,r4;mov r1,#190;bl '+hex(exports['m10v_lifecycle_phase'])+';2:'+POP+'.word 0xe51b2030;b 0x53504974')
    add(0x5350c2e0,0xe589e134,'.word 0xe589e134;'+PUSH+'mov r0,r4;mov r1,sb;bl '+f('metadata')+';'+POP+'b 0x5350c2e4')
    for site in (0x5350c2f8,0x5350c314,0x5350c330):
        expected=branch(site,0x5350afec,link=True)
        # Original AAPCS selector call: only original caller-clobbered state.
        add(site,expected,'b '+f('select'),link=True)
    return bytes(code),dict(schema='m10v-dng-native-capture/v1',base=base,bytes=len(code),patches=patches,
        required_rtos_sha256=SHA,recipe_offset=recipe_offset,recipe_bytes=0x600,
        resource=8,workspace_bytes=0x52840,owner='native resource8 original post-Store release',
        camera_tested=False,cpu_color_processing=False,producer_filesystem_calls=0,isp_filesystem_calls=0,codec_diagnostic_batches_max=1,capture_data_heap_allocations=0,second_pass_geometry='restore-five-original-bank-descriptors-before-filtered-or-stock-retry',second_pass_metadata_bytes=160,diagnostic_boundary='original JPEG worker after native wait and cache, once per DNG shot')
