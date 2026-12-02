/* GR III 2.10 crop extension. Identity 5 is private to 6x7; old photos
 * retain their identities and geometry. No RAW pixel data is accessed. */
#include "m10v_aspect_config.h"
typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
#define WORD(p,o) (*(u32 *)((p)+(o)))
#define BYTE(p,o) (*(u8 *)((p)+(o)))
#define CALL(a,t) ((t)(a))

/* Recognizable immutable record, rebound after the film resource range. */
__attribute__((used)) const volatile u32 m10v_aspect_id_record[3]={0x36523741,811,785};
const u8 m10v_aspect_values[]={0,3,1,2,4,5,
#if M10V_HALF_FRAME
6,
#endif
};
/* Keep native classes intact for movie/override consumers. The two real
 * still-view class loads use live_class() to select full backing only when
 * the verified still-mask policy is active. */
const u8 m10v_aspect_classes[]={2,1,3,4,0,
#if M10V_HALF_FRAME
0,
#endif
};

__attribute__((used)) const volatile u32 m10v_aspect_wide_record[2]={0x57463741,813};
u32 m10v_aspect_wide_id(void) { return m10v_aspect_wide_record[1]; }
u32 m10v_aspect_id(void) { return m10v_aspect_id_record[1]; }
#if M10V_HALF_FRAME
/* The integrated standalone menu can bind a session-owned gate. Standalone
 * crop overlays and earlier menu builds still expose Half by default. */
__attribute__((used)) const volatile u32 m10v_aspect_gate_record[2]={0x47463741,0};
#endif
u32 m10v_aspect_count(void) {
#if M10V_HALF_FRAME
    u32 count=m10v_aspect_gate_record[1];
    if(count) return CALL(count,u32 (*)(void))();
#endif
    return sizeof(m10v_aspect_values);
}
u32 m10v_aspect_next(u32 value) {
    u32 count=m10v_aspect_count();
    for(u32 i=1;i<count;i++) if(m10v_aspect_values[i-1]==value)
        return m10v_aspect_values[i];
    return 0;
}
u32 m10v_aspect_current(void) {
#if M10V_HALF_FRAME
    /* Preview follows the immediate ADJ/MENU copy. The committed capture
     * SettingsModel can still contain the previous ratio until native apply;
     * reading it here leaves the LCD at 3:2 while the UI already shows 6x7.
     * Do not initialize a UI singleton from a display callback during boot. */
    if(*(const volatile u32 *)0x55063ed0u&1u) {
        u32 ui_root=CALL(0x5320ad88,u32 (*)(void))();
        u32 model=ui_root?CALL(0x5320b31c,u32 (*)(u32))(ui_root):0;
        if(!(model&3u) && model>=0x55000000u && model<=0x7ffffff8u) {
            u32 properties=WORD(model,4);
            if(!(properties&3u) && properties>=0x55000000u && properties<=0x7ffffb3cu) {
                u32 ratio=CALL(0x53245260,u32 (*)(u32))(model);
                if(ratio<=6u) return ratio;
            }
        }
    }
#endif
    u32 root=CALL(0x53525d5c,u32 (*)(void))();
    return root && WORD(root,0) ? CALL(0x5354a778,u32 (*)(u32))(WORD(root,0)) : 0;
}
static u32 aspect_adj_canvas(void) {
#if M10V_HALF_FRAME
    /* ADJ owns its background canvas; the LiveView GridView mask is absent. */
    return (*(const volatile u32 *)0x55063e54u&1u) &&
           *(const volatile u32 *)0x550645f0u==0x02000000u;
#else
    return 0;
#endif
}
static u32 aspect_still_unforced(void) {
    u32 root=CALL(0x53525d5c,u32 (*)(void))();
    if(!root || !WORD(root,0) || CALL(0x53549958,u32 (*)(u32))(WORD(root,0))==1) return 0;
    u32 manager=CALL(0x53654150,u32 (*)(void))();
    return manager && !CALL(0x53654220,u32 (*)(u32,u32))(manager,0x4a);
}
#if M10V_HALF_FRAME
/* Visibility now includes the crop mask. Native grid-line selection must
 * still follow its own setting rather than that shared widget's visibility. */
u32 m10v_aspect_grid_lines(u32 display) {
    u32 mode=BYTE(display,0x2d1);
    if(mode>2u) return 0;
    u32 root=CALL(0x5320ad88,u32 (*)(void))();
    u32 model=CALL(0x5320b31c,u32 (*)(u32))(root);
    static const u32 getters[3]={0x5324621c,0x53246228,0x53246234};
    return CALL(getters[mode],u32 (*)(u32))(model)!=0;
}
#endif
u32 m10v_aspect_mask_active(void) {
    u32 ratio=m10v_aspect_current();
    if(ratio!=4 && ratio!=5 && !(M10V_HALF_FRAME && (ratio==2 || ratio==6))) return 0;
    if(aspect_adj_canvas() && (ratio==4 || ratio==5 || ratio==6)) return 0;
    return aspect_still_unforced();
}

/* index is the original table index(raw_id-1), never a native CLASS. */
u32 m10v_aspect_live_class(u32 index,u32 native_class) {
    if(aspect_adj_canvas()) {
        u32 selected=m10v_aspect_current();
        if((selected==4 || selected==5 || selected==6) && aspect_still_unforced())
            return selected; /* Existing private LCD size/source-rectangle adapters. */
    }
    if(M10V_HALF_FRAME && index==1 && m10v_aspect_mask_active()) return 0;
    return native_class;
}

/* Exact integer-mm float values only; no VFP state or writable global state. */
u32 m10v_aspect_mm(u32 bits) {
    if(bits<0x3f800000 || bits>0x40649249) return 0;
    u32 shift=(bits>>23)==127?10:9;
    u32 q=((bits&0x7fffff)|0x800000)+(1u<<(shift-1));
    q>>=shift;
    u32 mm=(q*28+4096)/8192;
    if(mm<28 || mm>100) return 0;
    u32 mantissa=((mm<<23)+14)/28;
    u32 expected=0x3f000000+mantissa;
    if(mm>=56) expected=0x3f800000+(((mm<<22)+14)/28);
    return bits==expected?mm:0;
}
static u32 stock_q13(u32 q) {
    return q==0x2000 || q==0x2800 || q==0x38f6 || q==0x3925;
}

static void aspect_resolution(u32 mag,u32 quality,u16 *width,u16 *height,const u16 sizes[4][2]) {
    if(quality>3 || !width || !height) return;
    u32 index=quality;
    if(mag==0x3fa00000 && index<1) index=1;
    else if((mag==0x3fe3d70a || mag==0x3fe49249) && index<2) index=2;
    else if(mag!=0x3f800000 && mag!=0x3fa00000 && mag!=0x3fe3d70a && mag!=0x3fe49249) {
        u32 mm=m10v_aspect_mm(mag);
        if(!mm) return;
        u32 w=(sizes[0][0]*28/mm/16)*16,h=(4000*28/mm/16)*16;
        *width=w<sizes[index][0]?w:sizes[index][0];
        *height=h<sizes[index][1]?h:sizes[index][1];
        return;
    }
    *width=sizes[index][0]; *height=sizes[index][1];
}
void m10v_aspect_resolution(u32 mag,u32 quality,u16 *width,u16 *height) {
    static const u16 sizes[4][2]={{4672,4000},{3728,3200},{2608,2240},{1488,1280}};
    aspect_resolution(mag,quality,width,height,sizes);
}
#if M10V_HALF_FRAME
void m10v_aspect_half_resolution(u32 mag,u32 quality,u16 *width,u16 *height) {
    static const u16 sizes[4][2]={{2992,4000},{2400,3200},{1680,2240},{960,1280}};
    aspect_resolution(mag,quality,width,height,sizes);
}
/* Independent immutable binding; existing text/icon IDs retain their ABI. */
__attribute__((used)) const volatile u32 m10v_aspect_half_record[3]={0x48463741,812,0};
u32 m10v_aspect_half_id(void) { return m10v_aspect_half_record[1]; }
u32 m10v_aspect_half_filter(u32 mag,u32 crop_enabled) {
    if(crop_enabled || mag==0x3f800000) return 0x3f315574;
    if(mag==0x3fa00000) return 0x3f0e00d5;
    if(mag==0x3fe3d70a || mag==0x3fe49249) return 0x3ec6cdf7;
    return 0x3f315574;
}
#endif
extern const u8 m10v_aspect_caption[],m10v_aspect_wide_caption[];
#if M10V_HALF_FRAME
extern const u8 m10v_aspect_half_caption[];
#endif
const u8 *m10v_aspect_caption_for(u32 id,u32 language) {
    if(language>20) return 0;
    if(id==m10v_aspect_wide_id()) return m10v_aspect_wide_caption;
    if(id==m10v_aspect_id()) return m10v_aspect_caption;
#if M10V_HALF_FRAME
    if(id==m10v_aspect_half_id()) return m10v_aspect_half_caption;
#endif
    return 0;
}
/* Native filter radius follows the diagonal of the output, normalized by
 * the uncropped 6000x4000 frame, as in the existing wide crop adapter. */
u32 m10v_aspect_filter(u32 mag,u32 crop_enabled) {
    if(crop_enabled) return 0x3f5a583c;
    if(mag==0x3fa00000) return 0x3f2e6ac0;
    if(mag==0x3fe3d70a || mag==0x3fe49249) return 0x3ef418fc;
    return 0x3f5a583c;
}
u32 m10v_aspect_live_width(u32 a,u32 b,u32 c,u32 d,u32 ratio) {
    u32 width=CALL(0x540b8678,u32 (*)(u32,u32,u32,u32,u32))(a,b,c,d,0);
    if(!m10v_aspect_mask_active()) {
        if(ratio==5) return 2*((width*7+9)/18);
        if(M10V_HALF_FRAME && ratio==6) return 2*((width*2992+6000)/12000);
    }
    return width;
}
u32 m10v_aspect_live_height(u32 a,u32 b,u32 c,u32 d,u32 ratio) {
    u32 height=CALL(0x540b8680,u32 (*)(u32,u32,u32,u32,u32))(a,b,c,d,0);
    return ratio==4 && !m10v_aspect_mask_active()?2*((height*69+125)/250):height;
}
u32 m10v_aspect_write_active(u32 context,u32 unused,u32 mag) {
    (void)unused;
    /* Quantized JPEG dimensions mapped into the native 45x30 Q16 sensor
     * coordinates: width,height,left,top. Crop origins are centered in the
     * complete 6000x4000 sensor, including the native crop magnification.
     */
    static const u32 rects[3][4]={
        {2296381,1966080,326369,0},
        {1832387,1572864,558367,196608},
        {1281884,1101005,833618,432538}
    };
    if(!stock_q13(mag) && mag>=8192 && mag<=29257) {
        CALL(0x53665c2c,void (*)(u32))(context);
        /* Use the native calculator's rectangle, never a second crop table. */
        u32 w=WORD(context,0x24)*7/9,h=WORD(context,0x28);
        WORD(context,0x64)=w; WORD(context,0x68)=h;
        WORD(context,0x6c)=(2949120-w+1)/2;
        WORD(context,0x70)=WORD(context,0x30);
        return CALL(0x536ae870,u32 (*)(u32))(context+0x24bc);
    }
    u32 index=CALL(0x540b62f8,u32 (*)(u32))(mag);
    if(index>2) index=0;
    CALL(0x53665c2c,void (*)(u32))(context);
    for(u32 i=0;i<4;i++) WORD(context,0x64+4*i)=rects[index][i];
    /* Notification can return zero after a valid write. Publish only after
     * the final geometry is stored and retain its native return convention.
     */
    return CALL(0x536ae870,u32 (*)(u32))(context+0x24bc);
}

u32 m10v_aspect_private_active(u32 context,u32 ratio,u32 mag) {
#if M10V_HALF_FRAME
    if(ratio==6) {
        static const u32 rects[3][4]={{1470628,1966080,739246,0},
            {1179648,1572864,884736,196608},{825754,1101005,1061683,432538}};
        CALL(0x53665c2c,void (*)(u32))(context);
        if(!stock_q13(mag) && mag>=8192 && mag<=29257) {
            u32 w=WORD(context,0x24)*2992/6000,h=WORD(context,0x28);
            WORD(context,0x64)=w;WORD(context,0x68)=h;
            WORD(context,0x6c)=(2949120-w+1)/2;
            WORD(context,0x70)=WORD(context,0x30);
        } else {
            u32 index=CALL(0x540b62f8,u32 (*)(u32))(mag);
            if(index>2) index=0;
            for(u32 i=0;i<4;i++) WORD(context,0x64+4*i)=rects[index][i];
        }
        return CALL(0x536ae870,u32 (*)(u32))(context+0x24bc);
    }
#endif
    if(!stock_q13(mag) && mag>=8192 && mag<=29257 && (ratio==2 || ratio==4)) {
        CALL(0x53665c2c,void (*)(u32))(context);
        u32 w=WORD(context,0x24),h=WORD(context,0x28);
        if(ratio==2) w=w*8/9; else h=h*69/250;
        WORD(context,0x64)=w;WORD(context,0x68)=h;
        WORD(context,0x6c)=(2949120-w+1)/2;
        WORD(context,0x70)=(1966080-h+1)/2;
        return CALL(0x536ae870,u32 (*)(u32))(context+0x24bc);
    }
    return CALL(0x540b6240,u32 (*)(u32,u32,u32))(context,ratio,mag);
}

/* Masked live view keeps the native 3:2 focal crop underneath the mask.
 * Both AF and common refresh must publish the SAME source rectangle. Native
 * +24 is recomputed for crop/AF; fixed still-JPEG rectangles cannot replace it.
 * Outside this view (magnified focus/movie), retain the existing adapters. */
u32 m10v_aspect_live_region(u32 context,u32 mode,u32 ratio,u32 mag) {
    if(m10v_aspect_mask_active())
        return CALL(0x53666770,u32 (*)(u32,u32))(context,mag==0x2000?0:1);
    if(ratio==5) return m10v_aspect_write_active(context,mode,mag);
    if(M10V_HALF_FRAME && ratio==6) return m10v_aspect_private_active(context,ratio,mag);
    if(!stock_q13(mag) && mag>=8192 && mag<=29257) {
        CALL(0x53665c2c,void (*)(u32))(context);
        u32 w=WORD(context,0x24),h=WORD(context,0x28)*69/250;
        WORD(context,0x64)=w; WORD(context,0x68)=h;
        WORD(context,0x6c)=WORD(context,0x2c);
        WORD(context,0x70)=(1966080-h+1)/2;
        return CALL(0x536ae870,u32 (*)(u32))(context+0x24bc);
    }
    return CALL(0x540b6240,u32 (*)(u32,u32,u32))(context,4,mag);
}

u32 m10v_aspect_live_icon(u32 owner,u32 ratio);
static void aspect_label(u32 view,u32 surface,u32 ratio) {
    if((ratio!=4 && ratio!=5 && !(M10V_HALF_FRAME && ratio==6)) || !view || !surface || !BYTE(view,0x9e) || !m10v_aspect_mask_active()) return;
    u32 *canvas=(u32 *)(view+0x30),*clip=(u32 *)(view+0x64);
    if(canvas[0] || canvas[1] || !((canvas[2]==720&&canvas[3]==480)||(canvas[2]==360&&canvas[3]==240))) return;
    u32 id=m10v_aspect_live_icon(0,ratio);
    if(!id) return;
    u32 manager=CALL(0x5320804c,u32 (*)(void))();
    if(!manager) return;
    u32 graphics=CALL(0x53208298,u32 (*)(u32))(manager);
    if(!graphics) return;
    /* Native icon draw packet: surface, destination, clip, ID, rotation.
     * Keep the top status row clear; use the native synchronous RGBA blitter. */
    u32 x=canvas[2]-68,y=48;
    u32 left=clip[0]>x?clip[0]:x,top=clip[1]>y?clip[1]:y;
    u32 right=clip[0]+clip[2],bottom=clip[1]+clip[3];
    if(right>x+60) right=x+60;
    if(bottom>y+40) bottom=y+40;
    if(left>=right || top>=bottom) return;
    u32 packet[11]={surface,x,y,60,40,left,top,right-left,bottom-top,id,0};
    CALL(0x5320a7a8,void (*)(u32,u32 *))(graphics,packet);
}
void m10v_aspect_draw(u32 view,u32 surface) {
    u32 ratio=m10v_aspect_current();
    if(ratio!=4 && ratio!=5 && !(M10V_HALF_FRAME && (ratio==2 || ratio==6))) {
        CALL(0x540b8000,void (*)(u32,u32))(view,surface);
        aspect_label(view,surface,ratio);
        return;
    }
    if(M10V_HALF_FRAME && ratio==2 && !m10v_aspect_mask_active()) return;
    if(!view || !surface || !BYTE(view,0x9e)) return;
    u32 *canvas=(u32 *)(view+0x30),*clip=(u32 *)(view+0x64);
    if(canvas[0] || canvas[1] || !((canvas[2]==720&&canvas[3]==480)||(canvas[2]==360&&canvas[3]==240))) return;
    u32 graphics=CALL(0x5320804c,u32 (*)(void))();
    if(!graphics) return;
    graphics=CALL(0x532081ec,u32 (*)(u32))(graphics);
    if(!graphics) return;
    u32 scale=canvas[2]==720?2:1, mask=(ratio==5?40:54)*scale;
    u32 colour=M10V_HALF_FRAME && ratio==2?1:16; /* Wide framing is opaque black. */
    typedef void (*Draw)(u32,u32,u32 *,u32 *,u32,u32,u32,u32,u32);
    Draw draw=CALL(0x540b88b4,Draw);
    /* Keep the aspect mask; the native view already owns its edge frame. */
    if(M10V_HALF_FRAME && ratio==2) mask=(canvas[3]-(canvas[3]*3376/4000/2)*2)/2;
    if(M10V_HALF_FRAME && ratio==6) mask=(canvas[2]-canvas[3]*2992/4000+1)/2;
    if(ratio==5 || (M10V_HALF_FRAME && ratio==6)){
        draw(graphics,surface,canvas,clip,0,0,mask,canvas[3],colour);
        draw(graphics,surface,canvas,clip,canvas[2]-mask,0,mask,canvas[3],colour);
    }else{
        draw(graphics,surface,canvas,clip,0,0,canvas[2],mask,colour);
        draw(graphics,surface,canvas,clip,0,canvas[3]-mask,canvas[2],mask,colour);
    }
    aspect_label(view,surface,ratio);
}

/* AF retains the native safety inset and follows all three crop magnifications. */
u32 m10v_aspect_af_bounds(u32 ratio,u32 crop,u32 *out) {
    if(ratio==2) {
        if(!out) return 0;
        u32 owner=CALL(0x5320ad88,u32 (*)(void))();
        owner=owner?CALL(0x5320b31c,u32 (*)(u32))(owner):0;
        u32 props=owner?WORD(owner,4):0;
        u32 mm=props?m10v_aspect_mm(WORD(props,0x4c4)):0;
        if(!mm) mm=crop==1?35:crop==2?50:28;
        u32 w=720*28/mm,h=405*28/mm;
        u32 l=(720-w+1)/2,t=(480-h+1)/2;
        if(l<80)l=80;
        if(t<60)t=60;
        out[0]=l;out[1]=t;out[2]=720-l;out[3]=480-t;
        return 1;
    }
#if M10V_HALF_FRAME
    if(ratio==6) {
        if(!out) return 0;
        u32 owner=CALL(0x5320ad88,u32 (*)(void))();
        owner=owner?CALL(0x5320b31c,u32 (*)(u32))(owner):0;
        u32 props=owner?WORD(owner,4):0,bits=props?WORD(props,0x4c4):0;
        /* Project aligned still dimensions, rounded inward, into 720x480. */
        u16 w=0,h=0;m10v_aspect_half_resolution(bits?bits:0x3f800000,0,&w,&h);
        if(!w || !h) { w=crop==1?2400:crop==2?1680:2992;h=crop==1?3200:crop==2?2240:4000; }
        u32 left=(720-(w*720/6000/2)*2)/2,top=(480-(h*480/4000/2)*2)/2;
        if(top<60) top=60;
        out[0]=left;out[1]=top;out[2]=720-left;out[3]=480-top;
        return 1;
    }
#endif
    if(out && (ratio==1 || ratio==4 || ratio==5)) {
        u32 owner=CALL(0x5320ad88,u32 (*)(void))();
        owner=owner?CALL(0x5320b31c,u32 (*)(u32))(owner):0;
        u32 props=owner?WORD(owner,4):0;
        u32 bits=props?WORD(props,0x4c4):0;
        u32 mm=m10v_aspect_mm(bits);
        if(mm && mm!=28 && mm!=35 && mm!=50) {
            u32 shift=(bits>>23)==127?10:9;
            u32 q=(((bits&0x7fffff)|0x800000)+(1u<<(shift-1)))>>shift;
            /* Native Q13 centered crop projected into the aspect view and
             * intersected with the existing AF safety extent. Device AF
             * behavior requires camera validation. Existing size helper caps
             * mode0 at560x360 and modes14/15 at336x216. */
            u32 w=((ratio==1?640:ratio==5?560:720)*8192+q/2)/q;
            u32 h=((ratio==4?264:480)*8192+q/2)/q;
            u32 left=(720-w+1)/2,top=(480-h+1)/2;
            u32 inset=ratio==5?120:80;
            if(left<inset) left=inset;
            if(top<60) top=60;
            out[0]=left;out[1]=top;out[2]=720-left;out[3]=480-top;
            return 1;
        }
    }
    if(ratio!=5) return CALL(0x540b6458,u32 (*)(u32,u32,u32 *))(ratio,crop,out);
    static const u16 rects[3][4]={{120,60,600,420},{136,60,584,420},{203,106,517,374}};
    if(!out) return 0;
    if(crop>2) crop=0;
    for(u32 i=0;i<4;i++) out[i]=rects[crop][i];
    return 1;
}

/* The shooting status widget is refreshed from the immediate UI properties.
 * The locked capture SettingsModel may lag a menu selection until half-press;
 * use the same InputPropertyModel getter as the native ratio menu instead. */
u32 m10v_aspect_status_tile(void) {
#if M10V_HALF_FRAME
    u32 root=CALL(0x5320ad88,u32 (*)(void))();
    u32 model=root?CALL(0x5320b31c,u32 (*)(u32))(root):0;
    if(model && CALL(0x53245260,u32 (*)(u32))(model)==6)
        return m10v_aspect_half_record[2];
#endif
    return 0;
}

/* Bound only by the verified integrated composer; zero means no private art. */
u32 m10v_aspect_live_icon(u32 owner,u32 ratio);
__attribute__((used)) const volatile u32 m10v_aspect_icon_record[4]={0x49413741,0,0,(u32)m10v_aspect_live_icon};
u32 m10v_aspect_live_icon(u32 owner,u32 ratio) {
    (void)owner;
    switch(ratio) {
    case 0: return 257;
    case 3: return 256;
    case 1: return 339;
    case 2: return 337;
    case 4: return m10v_aspect_icon_record[1];
    case 5: return m10v_aspect_icon_record[2];
#if M10V_HALF_FRAME
    case 6: return m10v_aspect_half_record[2];
#endif
    default: return 0;
    }
}

/* ADJ has its own native list and immediate property setter. Use the MENU
 * order, and keep the two stock rows when private artwork is unavailable. */
u32 m10v_aspect_adj_count(u32 owner) {
    if(!owner || BYTE(owner,0x270)) return 2;
    if(!m10v_aspect_icon_record[1] || !m10v_aspect_icon_record[2]) return 2;
#if M10V_HALF_FRAME
    if(!m10v_aspect_half_record[2]) return sizeof(m10v_aspect_values)-1;
#endif
    return m10v_aspect_count();
}
