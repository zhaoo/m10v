#ifndef M10V_DNG_FILTER_POLICY_H
#define M10V_DNG_FILTER_POLICY_H
#include <stdint.h>
#define M10V_DNG_FILTER_RECORD_BYTES 16u
/* Independent global setting; old/missing records never opt DNG in. */
uint32_t m10v_dng_filter_default(void);
int m10v_dng_filter_encode(void *,uint32_t,uint32_t);
int m10v_dng_filter_decode(const void *,uint32_t *,uint32_t *);
/* Two journal pages, each NULL or exactly RECORD_BYTES. Returns page index,
 * or -1 without changing outputs if neither valid or generations conflict. */
int m10v_dng_filter_select(const void *,const void *,uint32_t *,uint32_t *);
/* Capture the body values BEFORE per-film WB/five-control application.
 * Caller binds this immutable word to its exposure lease/generation. */
uint32_t m10v_dng_filter_pack(uint32_t,uint32_t,uint32_t,uint32_t,uint32_t,uint32_t);
#endif
