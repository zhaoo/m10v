/* No heap ownership or image color processing. Native resource8 owns the
 * retained byte arena and its existing post-Store completion release. */
#include "m10v_dng_capture.h"
#include "m10v_dng_filter_policy.h"
#include "m10v_dng_filter_camera.h"
#include "m10v_film_identity.h"
#define WORKSPACE_BYTES 0x52840u
#define RGB_BYTES 57600u
#define SI_BYTES 0x74270u
#define DNG_JPEG_REQUESTED 1u
#define DNG_REPORT_ATTACH_FAILURE 0x10000u
#define DNG_INPUT_SHAPES_SAVED 0x20000u
#define DNG_STOCK_PLAN_RESTORED 0x40000u
static int bytes(uint32_t p,uint32_t n){return p>=0x55000000u&&n<=0x2b000000u&&p<=0x80000000u-n;}
static int ram(uint32_t p,uint32_t n){return !(p&3u)&&bytes(p,n);}
static uint32_t word(uint32_t p){return *(const uint32_t *)(uintptr_t)p;}
static int overlap(uint32_t a,uint32_t an,uint32_t b,uint32_t bn){return a<b+bn&&b<a+an;}
static uint32_t aligned(uint32_t n){return (n+63u)&~63u;}
static void copy(void *out,const void *in,uint32_t n){
 ((void (*)(void *,const void *,uint32_t))0x5313fd80u)(out,in,n);
}
static m10v_dng_capture_shot *tail(uint32_t r){
 if(!ram(r,M10V_DNG_CAPTURE_OFFSET+M10V_DNG_CAPTURE_BYTES)||word(r)!=0x53d0fc90u||
    word(r+M10V_SAVE_RECIPE_BYTES)!=M10V_SAVE_TRACE_MAGIC)return 0;
 return (void *)(uintptr_t)(r+M10V_DNG_CAPTURE_OFFSET);
}
static m10v_dng_capture_shot *owned(uint32_t r){
 m10v_dng_capture_shot *s=tail(r);
 return s&&__atomic_load_n(&s->magic,__ATOMIC_ACQUIRE)==M10V_DNG_CAPTURE_MAGIC&&s->owner==r&&
  s->si==word(r+0x44c8u)?s:0;
}
static m10v_dng_capture_shot *context_shot(uint32_t c,uint32_t offset){
 if(c<0x55000000u+offset||!ram(c,0x40))return 0;
 uint32_t r=c-offset;
 m10v_dng_capture_shot *s=owned(r);
 return s&&word(c+0x30u)==r+0x1a8u&&word(c+0x34u)==s->si?s:0;
}
static void body(uint32_t si,uint32_t packed){
 uint8_t *p=(void *)(uintptr_t)si;
 p[0x76c]=(uint8_t)(packed>>1);p[0x76d]=(uint8_t)((packed>>9)&31u);
 p[0x76e]=(uint8_t)((packed>>14)&31u);p[0x794]=(uint8_t)((packed>>27)&15u);
}
int m10v_dng_capture_prepare(uint32_t r){
 if(!ram(r,4)||word(r)!=0x53d0fc90u)return 0;
 m10v_dng_capture_shot *s=tail(r);
 if(!s)return 0;
 if(s->magic==M10V_DNG_CAPTURE_MAGIC&&s->owner==r){
  if(s->phase==M10V_DNG_BYPASS)return 0;
  if(s->si!=word(r+0x44c8u))return -1;
  if((s->flags&DNG_JPEG_REQUESTED)&&!(s->flags&DNG_STOCK_PLAN_RESTORED))
   *(uint32_t *)(uintptr_t)(r+0x1cu)=(uint32_t)(uintptr_t)&s->plan;
  return 1;
 }
 uint32_t si=word(r+0x44c8u),request=word(r+0x5cu),mode=word(r+0x18u);
 if(!ram(si,SI_BYTES)||!ram(request,0x40u)||word(request)!=0x53d0fe60u)return 0;
 const uint8_t *p=(const void *)(uintptr_t)si,*q=(const void *)(uintptr_t)request;
 s->owner=r;s->si=si;s->phase=M10V_DNG_BYPASS;
 if(m10v_dng_filter_camera_value()||q[13]!=1u||q[12]>1u||p[0x77c]<25u||p[0x77c]>34u||mode>1u){
  __atomic_store_n(&s->magic,M10V_DNG_CAPTURE_MAGIC,__ATOMIC_RELEASE);return 0;
 }
 /* Resource4 has not necessarily been bound at reservation entry. Query
  * the same pure native capacities its later encoded-bank setter uses. */
 uint32_t calculator;
 ((void (*)(void *))0x53664740u)(&calculator);
 uint32_t original=word(r+0x1cu),thumb=((uint32_t (*)(void))0x53664758u)(),
          preview=((uint32_t (*)(void *,uint32_t))0x53664b54u)(&calculator,si);
 ((void (*)(void *))0x53664720u)(&calculator);
 if(!m10v_adjust_shot_owned(si)||!ram(original,M10V_DNG_PLAN_BYTES)||word(r+0x370u)!=WORKSPACE_BYTES||word(r+0x310u)||
    !*(const uint8_t *)(uintptr_t)(r+0x2d8u+8u)||thumb!=0xfc00u||!preview||preview>64u*1024u*1024u)return -1;
 uint32_t packed=m10v_dng_filter_pack(0,p[0x76c],p[0x76d],p[0x76e],p[0x77c],p[0x794]);
 if(!packed)return -1;
 int plan=m10v_dng_plan_build((const void *)(uintptr_t)original,&s->plan,mode,&s->plan_info);
 if(plan!=M10V_DNG_PLAN_OK)return plan;
 s->body=packed;s->flags=q[12]|((uint32_t)q[13]<<8);s->workspace=WORKSPACE_BYTES;
 s->original_plan=original;
 s->reserve_bytes=63u+aligned(SI_BYTES)+(q[12]?aligned(thumb)+aligned(preview)+aligned(RGB_BYTES):0u);
 s->phase=M10V_DNG_PREPARED;s->result=0;s->bank=s->stock_si=0;
 __atomic_store_n(&s->magic,M10V_DNG_CAPTURE_MAGIC,__ATOMIC_RELEASE);
 if(q[12])*(uint32_t *)(uintptr_t)(r+0x1cu)=(uint32_t)(uintptr_t)&s->plan;
 return 1;
}
uint32_t m10v_dng_capture_resource_size(uint32_t r,uint32_t id){
 uint32_t original=((uint32_t (*)(uint32_t,uint32_t))0x5350d47cu)(r,id);
 m10v_dng_capture_shot *s=owned(r);
 if(id!=8u||!s||s->phase==M10V_DNG_BYPASS||original!=s->workspace)return original;
 return original+s->reserve_bytes;
}
static int stock_failure(m10v_dng_capture_shot *,int);
void m10v_dng_capture_attach(uint32_t r){
 m10v_dng_capture_shot *s=owned(r);
 if(!s||s->phase!=M10V_DNG_PREPARED)return;
 m10v_film_identity *lease=m10v_film_identity_owned(s->si);
 m10v_adjust_shot *a=m10v_adjust_shot_owned(s->si);
 uint32_t bank=word(r+0x310u);
 if(!lease||!a||!ram(bank,s->workspace+s->reserve_bytes)){
  /* The original and expanded plans agree up to and including their first
   * Develop task. The native producer selects its module after this hook.
   * Restore the original plan before any duplicated work is submitted. */
  if((s->flags&DNG_JPEG_REQUESTED)&&word(r+0x14u)<=s->plan_info.prefix_begin&&
     word(r+0x1cu)==(uint32_t)(uintptr_t)&s->plan){
   *(uint32_t *)(uintptr_t)(r+0x1cu)=s->original_plan;
   s->flags|=DNG_STOCK_PLAN_RESTORED;
   /* Before any Develop, a valid shot without retention storage can
    * still use the ordinary single-pass JPEG+RAW path. No bank access,
    * no stock SI substitution. DNG shares the JPEG preview on this shot. */
   if(lease&&a){
    s->generation=lease->generation;
    s->flags|=DNG_REPORT_ATTACH_FAILURE;
    s->result=bank?-9:-8;
    __atomic_store_n(&s->phase,M10V_DNG_SHARED_PREVIEW,__ATOMIC_RELEASE);
    return;
   }
  }
  (void)stock_failure(s,-7);
  return;
 }
 s->generation=lease->generation;s->bank=bank;
 if(s->flags&DNG_JPEG_REQUESTED){
  copy(s->input_shapes,(const void *)(uintptr_t)(r+0x70u),sizeof(s->input_shapes));
  s->flags|=DNG_INPUT_SHAPES_SAVED;
 }
 copy(s->adjustment,a,16);
 const uint8_t *p=(const void *)(uintptr_t)s->si;
 s->filtered_si=p[0x76d]|((uint32_t)p[0x76e]<<8)|((uint32_t)p[0x794]<<16);
 __atomic_store_n(&a->magic,0,__ATOMIC_RELEASE);
 body(s->si,s->body);body(s->si+0x71248u,s->body);
 *(uint8_t *)(uintptr_t)(word(r+0x5cu)+12u)=0;
 __atomic_store_n(&s->phase,M10V_DNG_STOCK,__ATOMIC_RELEASE);
}
int m10v_dng_capture_stock(uint32_t r){return m10v_dng_capture_stock_inline(r);}
static void filtered(m10v_dng_capture_shot *s){
 /* Native mode0 BackResize replaces source with its centered crop; other
  * modes can replace destination/preview descriptors. Develop reuses these
  * plane addresses on its next pass, so restore the original bank views.
  * Retained DNG descriptors were copied separately before this transition.
  * Only 160 bytes of metadata move; no pixel, RAW or allocation is touched. */
 if(s->flags&DNG_INPUT_SHAPES_SAVED){
  copy((void *)(uintptr_t)(s->owner+0x70u),s->input_shapes,sizeof(s->input_shapes));
  s->flags&=~DNG_INPUT_SHAPES_SAVED;
 }
 uint8_t *p=(void *)(uintptr_t)s->si;
 p[0x76d]=(uint8_t)s->filtered_si;p[0x76e]=(uint8_t)(s->filtered_si>>8);
 p[0x794]=(uint8_t)(s->filtered_si>>16);
 m10v_adjust_shot *a=m10v_adjust_shot_owned(s->si);
 if(a){copy((uint8_t *)a+4,(const uint8_t *)s->adjustment+4,12);
  __atomic_store_n(&a->magic,s->adjustment[0],__ATOMIC_RELEASE);}
 *(uint8_t *)(uintptr_t)(word(s->owner+0x5cu)+12u)=(uint8_t)s->flags;
}
static int retained(const m10v_dng_capture_shot *s){
 m10v_film_identity *lease=m10v_film_identity_owned(s->si);
 return s->stock_si&&s->bank==word(s->owner+0x310u)&&lease&&lease->generation==s->generation&&
  (s->phase==M10V_DNG_FILTERED||s->phase==M10V_DNG_RAW_FINAL);
}
/* Preserve the original plan, output count and cleanup on retention failure.
 * The second native pass then produces an entirely stock JPEG+DNG. Keep the
 * already-claimed roll generation, but never tag this stock photo as a film.
 * No partial retained descriptor is published and no abort opcode is invented. */
static int stock_failure(m10v_dng_capture_shot *s,int reason){
 if(s->flags&DNG_INPUT_SHAPES_SAVED){
  copy((void *)(uintptr_t)(s->owner+0x70u),s->input_shapes,sizeof(s->input_shapes));
  s->flags&=~DNG_INPUT_SHAPES_SAVED;
 }
 m10v_adjust_shot *a=m10v_adjust_shot_owned(s->si);
 m10v_film_identity *lease=m10v_film_identity_owned(s->si);
 uint32_t *payload=m10v_photo_recipe_owned(s->si,lease);
 if(a)__atomic_store_n(&a->magic,0,__ATOMIC_RELEASE);
 if(payload)__atomic_store_n(payload,0,__ATOMIC_RELEASE);
 if(lease){__atomic_store_n(&lease->magic,0,__ATOMIC_RELEASE);lease->code=0;lease->check=0;}
 body(s->si,s->body);body(s->si+0x71248u,s->body);
 *(uint8_t *)(uintptr_t)(s->si+0x77cu)=11;
 *(uint8_t *)(uintptr_t)(s->si+0x71248u+0x77cu)=11;
 *(uint8_t *)(uintptr_t)(word(s->owner+0x5cu)+12u)=(uint8_t)s->flags;
 s->stock_si=0;s->stock_rgb=0;s->result=reason;
 if(reason==-7)s->flags|=DNG_REPORT_ATTACH_FAILURE;
 __atomic_store_n(&s->phase,M10V_DNG_FAILED,__ATOMIC_RELEASE);
 return reason;
}
int m10v_dng_capture_encoded(uint32_t c){
 m10v_dng_capture_shot *s=context_shot(c,0x9b8u);
 if(!s)return 0;
 if((s->phase==M10V_DNG_FAILED||s->phase==M10V_DNG_SHARED_PREVIEW)&&(s->flags&DNG_REPORT_ATTACH_FAILURE)){
  s->flags&=~DNG_REPORT_ATTACH_FAILURE;return s->result;
 }
 if(s->phase!=M10V_DNG_STOCK)return 0;
 uint32_t r=s->owner,base=aligned(s->bank+s->workspace),end=s->bank+s->workspace+s->reserve_bytes;
 if(!ram(s->bank,s->workspace+s->reserve_bytes)||s->bank!=word(r+0x310u))return stock_failure(s,-1);
 uint32_t raw=word(r+0x60u),dimensions=word(r+0x230u);
 if(!ram(dimensions,4))return stock_failure(s,-2);
 uint32_t w=*(const uint16_t *)(uintptr_t)dimensions,h=*(const uint16_t *)(uintptr_t)(dimensions+2u);
 uint32_t raw_bytes=w*h*2u;
 if(!w||!h||w>16384u||h>16384u||!bytes(raw,raw_bytes)||
    overlap(base,end-base,raw,raw_bytes)||overlap(base,end-base,r,M10V_DNG_CAPTURE_OFFSET+M10V_DNG_CAPTURE_BYTES)||
    overlap(base,end-base,s->si,SI_BYTES))return stock_failure(s,-2);
 uint32_t si=base,next=base+aligned(SI_BYTES),rgb=word(r+0x954u);
 static const uint16_t controls[2]={0x148,0x178},geometry[3]={0xd0,0x110,0xf0};
 for(uint32_t i=0;i<2;i++){
  const uint32_t *source=(const void *)(uintptr_t)(r+controls[i]);
  uint32_t n=source[3],capacity=source[2],address=source[0];
  if(!n||n>capacity||capacity>64u*1024u*1024u||((const uint8_t *)source)[16]!=1u||!bytes(address,n)||
     overlap(address,n,raw,raw_bytes)||overlap(address,n,base,end-base))return stock_failure(s,-3);
  copy(s->coded[i],source,24);
  if(s->flags&1u){
   if(next>end||capacity>end-next)return stock_failure(s,-4);
   ((void (*)(uint32_t,uint32_t,uint32_t))0x536bbcc0u)(((uint32_t (*)(void))0x536bbc30u)(),address,n);
   copy((void *)(uintptr_t)next,(const void *)(uintptr_t)address,n);
   s->coded[i][0]=next;s->coded[i][2]=aligned(n);next+=aligned(capacity);
  }
 }
 if(word(r+0x1a4u)!=RGB_BYTES||!bytes(rgb,RGB_BYTES)||overlap(rgb,RGB_BYTES,raw,raw_bytes))return stock_failure(s,-5);
 if(s->flags&1u){
  if(next>end||RGB_BYTES>end-next||overlap(rgb,RGB_BYTES,base,end-base))return stock_failure(s,-6);
  copy((void *)(uintptr_t)next,(const void *)(uintptr_t)rgb,RGB_BYTES);rgb=next;
 }
 copy((void *)(uintptr_t)si,(const void *)(uintptr_t)s->si,SI_BYTES);
 body(si,s->body);body(si+0x71248u,s->body);
 *(uint8_t *)(uintptr_t)(si+0x77cu)=11;*(uint8_t *)(uintptr_t)(si+0x71248u+0x77cu)=11;
 for(uint32_t i=0;i<3;i++)copy(s->shapes[i],(const void *)(uintptr_t)(r+geometry[i]),32);
 s->stock_si=si;s->stock_rgb=rgb;s->result=1;
 if(s->flags&1u){filtered(s);__atomic_store_n(&s->phase,M10V_DNG_FILTERED,__ATOMIC_RELEASE);}
 else __atomic_store_n(&s->phase,M10V_DNG_RAW_FINAL,__ATOMIC_RELEASE);
 return 1;
}
uint32_t m10v_dng_capture_select(uint32_t object,uint32_t output,uint32_t c,uint32_t kind){
 m10v_dng_capture_shot *s=context_shot(c,0xb4cu);
 if(!s||!retained(s)||(kind!=1u&&kind!=3u&&kind!=4u))
  return ((uint32_t (*)(uint32_t,uint32_t,uint32_t,uint32_t))0x5350afecu)(object,output,c,kind);
 uint32_t shadow[30];copy(shadow,(const void *)(uintptr_t)c,sizeof(shadow));
 shadow[0x34/4]=s->stock_si;
 shadow[0x44/4]=(uint32_t)(uintptr_t)s->shapes[0];shadow[0x4c/4]=(uint32_t)(uintptr_t)s->shapes[1];
 shadow[0x48/4]=(uint32_t)(uintptr_t)s->shapes[2];
 shadow[0x54/4]=(uint32_t)(uintptr_t)s->coded[0];shadow[0x5c/4]=(uint32_t)(uintptr_t)s->coded[1];
 shadow[0x68/4]=RGB_BYTES;shadow[0x6c/4]=s->stock_rgb;
 return ((uint32_t (*)(uint32_t,uint32_t,uint32_t,uint32_t))0x5350afecu)(object,output,(uint32_t)(uintptr_t)shadow,kind);
}
void m10v_dng_capture_metadata(uint32_t c,uint32_t descriptor){
 m10v_dng_capture_shot *s=context_shot(c,0xb4cu);
 if(s&&retained(s)&&ram(descriptor,0x138u))*(uint32_t *)(uintptr_t)(descriptor+0x134u)=s->stock_si;
}
uint32_t m10v_dng_capture_canonical(uint32_t group,uint32_t si){
 if(!ram(group,0x365cu))return si;
 uint32_t meta=word(group+0x3648u);
 if(!ram(meta,0x20u))return si;
 uint32_t r=word(meta+0x14u);
 if(!ram(r,M10V_DNG_CAPTURE_OFFSET+M10V_DNG_CAPTURE_BYTES)||meta!=r+0x5f0u+32u*7u)return si;
 m10v_dng_capture_shot *s=owned(r);
 return s&&retained(s)&&si==s->stock_si?s->si:si;
}
