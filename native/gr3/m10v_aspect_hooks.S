#include "m10v_aspect_config.h"
.syntax unified
.arm
.fpu vfpv3
.text
.macro entry name
.global m10v_aspect_\name
.type m10v_aspect_\name,%function
m10v_aspect_\name:
.endm
.macro jump address
    ldr pc, =\address
.endm

#if M10V_HALF_FRAME
/* Displaced native class loads. Both register/flag contracts are unchanged;
 * only raw2 normal-still class1 becomes full-backing class0. Movie and native
 * forced-aspect overrides retain their original class, then normal dispatch. */
entry common_class
    ldrb r5,[r2,r3]
    push {r0-r4,r6,ip,lr}
    mrs r6,apsr
    mov r0,r3
    mov r1,r5
    bl m10v_aspect_live_class
    mov r5,r0
    msr apsr_nzcvq,r6
    pop {r0-r4,r6,ip,lr}
    jump 0x534371ec
entry mapper_class
    /* Raw0 has no table entry; retain its native class0, but still let the
     * ADJ canvas use a newer private UI ratio than the capture snapshot. */
    ldrbls r4,[r3,r0]
    push {r0-r3,r5,r6,ip,lr}
    mrs r6,apsr
    mov r1,r4
    bl m10v_aspect_live_class
    mov r4,r0
    msr apsr_nzcvq,r6
    pop {r0-r3,r5,r6,ip,lr}
1:  jump 0x53669460
#endif

entry label
    cmp r1,#2
    beq m10v_aspect_wide_id
#if M10V_HALF_FRAME
    cmp r1,#6
    beq m10v_aspect_half_id
#endif
    cmp r1,#5
    beq m10v_aspect_id
    cmp r1,#1
    jump 0x540b942c
entry resolution_hook
#if M10V_HALF_FRAME
    cmp r2,#6
    bne 8f
    ldr ip,[sp]
    mov r2,r3
    mov r3,ip
    vmov r0,s0
    b m10v_aspect_half_resolution
8:
#endif
    cmp r2,#5
    bne 1f
    ldr ip,[sp]
    mov r2,r3
    mov r3,ip
    vmov r0,s0
    b m10v_aspect_resolution
1:  cmp r2,#4
    jump 0x540b9454
/* Only the two encoded-bank sizing callers use this entry. Full-frame
 * capacity/target leaves room for two Half exposures; capture resolution,
 * sensor window and per-exposure DNG geometry retain raw identity 6. */
entry encoded_resolution
#if M10V_HALF_FRAME
    cmp r2,#6
    moveq r2,#0
#endif
    jump 0x536a2a30

entry capture_identity
#if M10V_HALF_FRAME
    cmp r9,#6
    bne 8f
    mov r3,#6
    strb r3,[r7,#0x9fe]
    jump 0x534525e4
8:
#endif
    cmp r9,#5
    bne 1f
    mov r3,#5
    strb r3,[r7,#0x9fe]
    jump 0x534525e4
1:  cmp r9,#4
    jump 0x540b9578
entry binary_class
    uxtb r0,r0
    cmp r0,#2
    moveq r0,#0
    bxeq lr
    cmp r0,#5
#if M10V_HALF_FRAME
    cmpne r0,#6
#endif
    moveq r0,#0
    bxeq lr
    jump 0x540b978c
entry write
    ldr ip,[r0,#0x20]
    ldrb ip,[ip,#0xf2]
#if M10V_HALF_FRAME
    /* Half JPEG pixels are already cropped, and the second exposure can
     * contain the baked pair. Native MakerNote byte 1 decodes to raw0
     * (uncropped), so playback does not apply private Half origins again.
     * Do not mutate capture properties: DNG DefaultCropTags still derive
     * their individual Half crop from frozen raw6 and sensor geometry. */
    cmp ip,#6
    bne 8f
    mov r0,r1
    mov r1,#0
    mov r2,#1
    jump 0x535d02b4
8:
#endif
    cmp ip,#5
    bne 1f
    mov r0,r1
    mov r1,#0
    mov r2,ip
    jump 0x535d02b4
1:  ldr ip,[r0,#0x20]
    jump 0x540b9774
entry extract
    push {r0,r1,r4,lr}
    mov r0,r1
    mov r1,#0
    bl native_ifd_byte
    cmp r0,#5
#if M10V_HALF_FRAME
    cmpne r0,#6
#endif
    mov ip,r0
    pop {r0,r1,r4,lr}
    bne 1f
    ldr r0,[r0,#0xc]
    strb ip,[r0,#0x7b6]
    bx lr
1:  cmp ip,#4
    beq old_extract65
    mov ip,sp
    jump 0x535ed43c
entry merge
    push {r4,r5,r6,lr}
    mov r4,r1
    ldrb r5,[r1,#0x4c2]
    bl old_native_merge
    cmp r5,#1
    cmpne r5,#4
    cmpne r5,#5
#if M10V_HALF_FRAME
    cmpne r5,#6
#endif
    strbeq r5,[r4,#0x4c2]
    pop {r4,r5,r6,pc}
entry ubox
    cmp r1,#1
    blo old_native_ubox
    cmp r1,#6
    bhi old_native_ubox
    push {r4,r5,r6,lr}
    ldr r4,[r0,#4]
    ldrb r5,[r4,#0x4c2]
    add r6,r0,#8
    ldr r4,[r6,r1,lsl#2]
    bl old_native_ubox
    cmp r5,#1
    cmpne r5,#4
    cmpne r5,#5
#if M10V_HALF_FRAME
    cmpne r5,#6
#endif
    strbeq r5,[r4,#0x4c2]
    pop {r4,r5,r6,pc}
entry shading
    ldr ip,[sp,#8]
    cmp ip,#0
    beq old_native_shading
    ldrb ip,[ip,#0xf2]
    cmp ip,#5
#if M10V_HALF_FRAME
    cmpne ip,#6
#endif
    beq old_shading65
    ldr ip,[sp,#8]
    jump 0x540b94c8
entry screen_origin
#if M10V_HALF_FRAME
    cmp r1,#6
    bne 8f
    mov ip,#181
    strh ip,[r2]
    mov ip,#0
    strh ip,[r3]
    bx lr
8:
#endif
    cmp r1,#5
    bne 1f
    mov ip,#80
    strh ip,[r2]
    mov ip,#0
    strh ip,[r3]
    bx lr
1:  cmp r1,#4
    jump 0x540b94ec
entry thumb_origin
#if M10V_HALF_FRAME
    cmp r1,#6
    bne 8f
    mov ip,#23
    strh ip,[r2]
    mov ip,#0
    strh ip,[r3]
    bx lr
8:
#endif
    cmp r1,#5
    bne 1f
    mov ip,#10
    strh ip,[r2]
    mov ip,#0
    strh ip,[r3]
    bx lr
1:  cmp r1,#4
    jump 0x540b9510
entry filter_hook
#if M10V_HALF_FRAME
    cmp r0,#6
    bne 8f
    push {r0,r1,r2,r3,ip,lr}
    ldr r0,[r5,#0x7b8]
    mov r1,r7
    bl m10v_aspect_half_filter
    vmov s15,r0
    pop {r0,r1,r2,r3,ip,lr}
    jump 0x535030e0
8:
#endif
    cmp r0,#5
    bne 1f
    push {r0,r1,r2,r3,ip,lr}
    ldr r0,[r5,#0x7b8]
    mov r1,r7
    bl m10v_aspect_filter
    vmov s15,r0
    pop {r0,r1,r2,r3,ip,lr}
    jump 0x535030e0
1:  cmp r0,#4
    jump 0x540b8cb0
entry live_width_hook
    ldrb ip,[sp]
    cmp ip,#4
    cmpne ip,#5
#if M10V_HALF_FRAME
    cmpne ip,#6
#endif
    beq m10v_aspect_live_width
    jump 0x540b85bc
entry live_height_hook
    ldrb ip,[sp]
    cmp ip,#4
    cmpne ip,#5
#if M10V_HALF_FRAME
    cmpne ip,#6
#endif
    beq m10v_aspect_live_height
    jump 0x540b860c
entry face_config
#if M10V_HALF_FRAME
    cmp r3,#6
    moveq r3,#0
#endif
    cmp r3,#5
    moveq r3,#0
    cmp r3,#4
    jump 0x540b9144
entry live_select
    cmp r2,#4
    cmpne r2,#5
#if M10V_HALF_FRAME
    cmpne r2,#6
#endif
    bne 1f
    cmp r1,#1
    bhi 1f
    b m10v_aspect_live_region
1:  cmp r2,#4
    jump 0x540b916c
entry common_dispatch
    push {r0,r1,r2,r3,r4,r5,ip,lr}
    cmp r1,#1
    bhi 1f
    bl m10v_aspect_current
    cmp r0,#4
    cmpne r0,#5
#if M10V_HALF_FRAME
    cmpne r0,#6
#endif
    bne 1f
    str r0,[sp,#8]
    pop {r0,r1,r2,r3,r4,r5,ip,lr}
    mov r3,r4
    bl m10v_aspect_live_region
    sub sp,fp,#0x1c
    ldm sp,{r3,r4,r5,r6,fp,sp,lr}
    bx lr
1:  pop {r0,r1,r2,r3,r4,r5,ip,lr}
    cmp r5,#4
    jump 0x540b92d4

/* The extra caption is intercepted before the unchanged native/film routes. */
entry text_prepare
    push {r0,r1,r2,r3,ip,lr}
    mrs r3,apsr
    push {r3,r4}
    mov r0,r7
    ldr r1,[sp,#8]
    bl m10v_aspect_caption_for
    cmp r0,#0
    beq 1f
    str r0,[sp,#24]
    pop {r3,r4}
    msr apsr_nzcvq,r3
    pop {r0,r1,r2,r3,ip,lr}
    mov r9,r0
    sub r8,fp,#0xb0
    mov r0,r8
    mov r7,ip
    movw ip,#:lower16:m10v_aspect_id_record
    movt ip,#:upper16:m10v_aspect_id_record
    ldr r3,[ip,#8]
    jump 0x53396700
1:  pop {r3,r4}
    msr apsr_nzcvq,r3
    pop {r0,r1,r2,r3,ip,lr}
    push {ip,lr}
    jump 0x540b89fc
entry text_draw
    push {r0,r1,r2,r3,ip,lr}
    mrs r3,apsr
    push {r3,r4}
    mov r0,r7
    ldr r1,[sp,#8]
    bl m10v_aspect_caption_for
    cmp r0,#0
    beq 1f
    str r0,[sp,#24]
    pop {r3,r4}
    msr apsr_nzcvq,r3
    pop {r0,r1,r2,r3,ip,lr}
    mov r3,ip
    jump 0x5339710c
1:  pop {r3,r4}
    msr apsr_nzcvq,r3
    pop {r0,r1,r2,r3,ip,lr}
    push {ip,lr}
    jump 0x540b8bc8

#if M10V_HALF_FRAME
/* Native grid OFF currently hides the same widget the crop layer keeps
 * visible. On every property refresh that publishes hidden -> visible to
 * the compositor. Keep only the verified still mask's GridView visible;
 * explicit hide (r2==0), other layers, movie, ADJ and overrides stay native.
 * This hook is reached only by the native grid-setting == OFF branch. */
entry grid_keep_visible
    push {r0-r3,ip,lr}
    ldr r0,[r4,#0x160]
    cmp r0,r6
    bne 2f
    ldrb r0,[r4,#0x2d1]
    cmp r0,#3
    beq 2f
    bl m10v_aspect_mask_active
    cmp r0,#0
    beq 2f
    pop {r0-r3,ip,lr}
    mov r5,#1
    jump 0x53177534
2:  pop {r0-r3,ip,lr}
    jump 0x53177530

/* The retained crop setup used native visibility as a proxy for grid ON.
 * After suppressing the grid-OFF hide, obtain that setting independently
 * so keeping a mask visible cannot accidentally turn grid lines on. */
entry grid_style
    push {r0-r3,ip,lr}
    mrs ip,apsr
    push {r4,ip}
    mov r0,r7
    bl m10v_aspect_grid_lines
    mov r9,r0
    pop {r4,ip}
    msr apsr_nzcvq,ip
    pop {r0-r3,ip,lr}
    jump 0x540b7ca8

/* The native LiveView property-setup callback, never the OnDraw callback.
 * Every active private ratio needs a fresh parent canvas even when two ratios
 * share the same native class, full-frame geometry and custom grid vtable.
 * Preserve the legacy return registers, including its invalidation tail-call
 * return, and post-call IP/flags while publishing additional invalidation. */
entry grid_setup
    push {r0,r1,r2,r3,r4,r5,r6,lr}
    mov r4,r0
    mov r5,r1
    mov r6,r2
    bl legacy_grid_setup
    stm sp,{r0,r1,r2,r3}
    mrs r3,apsr
    push {r3,r7,ip,lr}
    cmp r4,#0
    beq 1f
    cmp r5,#1
    bne 1f
    cmp r6,#0
    beq 1f
    bl m10v_aspect_mask_active
    cmp r0,#0
    beq 1f
    ldr r0,[r4,#0x160]
    cmp r0,#0
    beq 1f
    ldr r1,[r4,#0x15c]
    bl invalidate_grid_canvas
1:  pop {r3,r7,ip,lr}
    msr apsr_nzcvq,r3
    pop {r0,r1,r2,r3,r4,r5,r6,pc}
legacy_grid_setup:
    jump 0x540b7bf4
invalidate_grid_canvas:
    jump 0x540b9554
#endif

/* Native shooting status widget, after its unchanged mode/visibility checks.
 * Its model+14 is a reduced native enum and cannot identify private Half.
 * Override Half only from immediate UI properties, retaining every other
 * native ratio mapping and the original icon setting/show code. */
entry status_icon
    push {r0,r1,r2,r3,ip,lr}
    bl m10v_aspect_status_tile
    cmp r0,#0
    beq 1f
    str r0,[sp,#8]
    pop {r0,r1,r2,r3,ip,lr}
    jump 0x531f922c
1:  pop {r0,r1,r2,r3,ip,lr}
    cmp r3,#3
    jump 0x531f9210

entry af_bounds_branch
    cmp r0,#2
    beq af_bounds_private
#if M10V_HALF_FRAME
    cmp r0,#6
    beq af_bounds_private
#endif
    cmp r0,#5
    beq af_bounds_private
    cmp r0,#1
    jump 0x540b66a4
entry af_size_branch
    cmp r0,#2
    beq af_size_private
#if M10V_HALF_FRAME
    cmp r0,#6
    beq af_size_private
#endif
    cmp r0,#5
    beq af_size_private
    cmp r0,#1
    jump 0x540b66e8
entry af_small_branch
    cmp r0,#2
    beq af_small_private
#if M10V_HALF_FRAME
    cmp r0,#6
    beq af_small_private
#endif
    cmp r0,#5
    beq af_small_private
    cmp r0,#1
    jump 0x540b6730

.section .rodata,"a",%progbits
.align 2
.global m10v_aspect_caption
m10v_aspect_caption:
    .byte 4,1,0,0
    .word m10v_aspect_caption+8
    .hword 54,120,55,0

#if M10V_HALF_FRAME
.align 2
.global m10v_aspect_half_caption
m10v_aspect_half_caption:
    .byte 5,1,0,0
    .word m10v_aspect_half_caption+8
    .hword 72,97,108,102,0
#endif

.align 2
.global m10v_aspect_wide_caption
m10v_aspect_wide_caption:
    .byte 5,1,0,0
    .word m10v_aspect_wide_caption+8
    .hword 49,54,58,57,0

.text
.p2align 2
/* Preserve native ADJ preview and selection semantics, including the property
 * update and return value. Reject a stale/out-of-range list index first. */
.macro adj_ratio_row name, continuation
entry \name
    push {r0-r3,ip,lr}
    bl m10v_aspect_adj_count
    ldr r1,[sp,#4]
    cmp r1,r0
    pop {r0-r3,ip,lr}
    movhs r0,#0
    bxhs lr
    mov ip,sp
    jump \continuation
.endm
adj_ratio_row adj_apply, 0x531a0ddc
adj_ratio_row adj_checked, 0x531a121c
