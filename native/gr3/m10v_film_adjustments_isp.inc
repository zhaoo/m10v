#include "m10v_film_adjustments.h"
#define ADJUST_SHOT_MAGIC 0x31535441u
static uint32_t adjustment_frozen(uint32_t si,uint32_t *packed){
 m10v_adjust_shot *a=m10v_adjust_shot_owned(si);
 if(!a||__atomic_load_n(&a->magic,__ATOMIC_ACQUIRE)!=ADJUST_SHOT_MAGIC)return 0;
 m10v_film_identity *p=(m10v_film_identity *)(uintptr_t)(si+M10V_FILM_SI_BYTES);
 uint32_t v=a->packed,g=a->generation;
 if(g!=p->generation||a->check!=(~v^g))return 0;
 __atomic_thread_fence(__ATOMIC_ACQUIRE);
 if(a->magic!=ADJUST_SHOT_MAGIC||g!=p->generation)return 0;
 *packed=v;return 1;
}
void m10v_adjust_isp_clear(uint32_t si){
 m10v_adjust_shot *a=m10v_adjust_shot_owned(si);
 if(a)__atomic_store_n(&a->magic,0,__ATOMIC_RELEASE);
}
/* Called at the original parameter decoder's return, before any native
 * curve/matrix/edge consumers. No image access, storage, allocation or UI read. */
void m10v_adjust_isp_parameters(void *tuning,uint32_t si){
 uintptr_t t=(uintptr_t)tuning;
 if((t&3)||t<0x55000000u||t>0x80000000u-0x218u||
    (si&3)||si<0x55000000u||si>0x80000000u-0x800u)return;
 uint32_t kind=*(const uint32_t *)tuning,packed=0,tone=*(const uint8_t *)(uintptr_t)(si+0x77c);
 if(kind==0x53dbd938u){
  uint32_t candidate=*(const uint32_t *)(t+0x210)&255u;
  if(candidate)tone=candidate;
  uint32_t value=*(const uint32_t *)(t+0x214);
  if(!(value&0x80000000u))return;
  packed=value&0x7fffffffu;
 }else if(kind==0x53dbd8a0u){
  if(!adjustment_frozen(si,&packed)&&
     (si<0x55071248u||!adjustment_frozen(si-0x71248u,&packed)))return;
 }else return;
 if(!m10v_tone_valid(tone)||!packed||!m10v_adjust_valid(packed))return;
 static const uint16_t offsets[5]={0x1e4,0x1e6,0x1e0,0x1ee,0x1f6};
 for(uint32_t i=0;i<5;i++)*(uint16_t *)(t+offsets[i])=(uint16_t)m10v_adjust_get(packed,i);
 *(uint8_t *)(uintptr_t)(si+0x794)=(uint8_t)m10v_adjust_get(packed,4);
}
int m10v_adjust_isp_freeze(uint32_t recipe,uint32_t si,uint32_t packed){
 m10v_adjust_shot *a=m10v_adjust_shot_owned(si);
 if(!a)return packed?0:1;
 m10v_film_identity *p=(m10v_film_identity *)(uintptr_t)(si+M10V_FILM_SI_BYTES);
 a->generation=p->generation;a->packed=packed;a->check=~packed^p->generation;
 __atomic_store_n(&a->magic,ADJUST_SHOT_MAGIC,__ATOMIC_RELEASE);
 if(packed&M10V_WB_ENABLED){
  *(uint8_t *)(uintptr_t)(si+0x76d)=(uint8_t)m10v_wb_gm(packed);
  *(uint8_t *)(uintptr_t)(si+0x76e)=(uint8_t)m10v_wb_ba(packed);
 }
 uint32_t clarity=m10v_adjust_get(packed,4);
 *(uint8_t *)(uintptr_t)(si+0x794)=(uint8_t)clarity;
 if(clarity!=4){
  uint32_t request=*(const uint32_t *)(uintptr_t)(recipe+0x5c);
  if(!(request&3)&&request>=0x55000000u&&request<=0x80000000u-0x40u)
   *(uint8_t *)(uintptr_t)(request+0x24)=1;
 }
 return 1;
}
/* Original CWhiteBalanceCte Still Make, before its first parameter/gain read.
 * Stage1 may pass the native embedded SI view; resolve only its leased parent.
 * No live/UI values can alter a queued exposure here. */
void m10v_adjust_isp_white_balance(uint32_t si){
 if((si&3)||si<0x55000000u||si>0x80000000u-0x800u)return;
 uint32_t p=0;
 if(!adjustment_frozen(si,&p)&&(si<0x55071248u||!adjustment_frozen(si-0x71248u,&p)))return;
 if(!(p&M10V_WB_ENABLED)||!m10v_adjust_valid(p))return;
 *(uint8_t *)(uintptr_t)(si+0x76d)=(uint8_t)m10v_wb_gm(p);
 *(uint8_t *)(uintptr_t)(si+0x76e)=(uint8_t)m10v_wb_ba(p);
}
void m10v_adjust_isp_live(void *tuning,const m10v_library_state *state,uint32_t tone){
 uint32_t packed=0,slot=m10v_tone_slot(tone);
 if(m10v_camera_library_adjustments(state,slot,&packed))
  *(uint32_t *)((uint8_t *)tuning+0x214)=0x80000000u|packed;
}
