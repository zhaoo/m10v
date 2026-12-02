#ifndef M10V_FILM_ADJUSTMENTS_H
#define M10V_FILM_ADJUSTMENTS_H
#include <stdint.h>
/* Native slider indices 0..8 represent -4..+4. Zero record is neutral. */
static inline uint32_t m10v_adjust_get(uint32_t p,uint32_t f){return f<5?((p>>(f*4))&15u)^4u:4u;}
static inline uint32_t m10v_adjust_set(uint32_t p,uint32_t f,uint32_t v){return f<5&&v<=8?(p&~(15u<<(f*4)))|((v^4u)<<(f*4)):p;}
/* Final native WB indices, not deltas. Disabled payload must be all zero;
 * explicit14/14 is distinct from inheriting the current body WB bank. */
#define M10V_WB_ENABLED 0x40000000u
static inline uint32_t m10v_wb_gm(uint32_t p){return (p>>20)&31u;}
static inline uint32_t m10v_wb_ba(uint32_t p){return (p>>25)&31u;}
static inline int m10v_adjust_valid(uint32_t p){
 if(p&0x80000000u)return 0;
 if(p&M10V_WB_ENABLED){if(m10v_wb_gm(p)>28||m10v_wb_ba(p)>28)return 0;}
 else if(p>>20)return 0;
 for(uint32_t f=0;f<5;f++)if(m10v_adjust_get(p,f)>8)return 0;
 return 1;
}
#if M10V_PHOTO_RECIPE
#include "m10v_library.h"
int m10v_camera_library_adjustments(const m10v_library_state *,uint32_t,uint32_t *);
int m10v_camera_library_adjust(m10v_library_state *,uint32_t,uint32_t,uint32_t);
void m10v_adjust_isp_parameters(void *,uint32_t);
void m10v_adjust_isp_clear(uint32_t);
void m10v_adjust_isp_white_balance(uint32_t);
int m10v_adjust_isp_freeze(uint32_t,uint32_t,uint32_t);
void m10v_adjust_isp_live(void *,const m10v_library_state *,uint32_t);
#endif
#endif
