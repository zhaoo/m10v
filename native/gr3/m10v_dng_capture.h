#ifndef M10V_DNG_CAPTURE_H
#define M10V_DNG_CAPTURE_H
#include <stdint.h>
#include "m10v_save_trace.h"
#include "m10v_dng_plan.h"
#ifndef M10V_DNG_CAPTURE
#define M10V_DNG_CAPTURE 0
#endif
#ifndef M10V_DNG_CAPTURE_OFFSET
#define M10V_DNG_CAPTURE_OFFSET 0x57f8u
#endif
#define M10V_DNG_CAPTURE_BYTES 0x600u
#define M10V_DNG_CAPTURE_MAGIC 0x31474e44u
enum {M10V_DNG_PREPARED=1,M10V_DNG_STOCK=2,M10V_DNG_FILTERED=3,
      M10V_DNG_RAW_FINAL=4,M10V_DNG_FAILED=5,M10V_DNG_BYPASS=6,M10V_DNG_SHARED_PREVIEW=7};
typedef struct {
 uint32_t magic,owner,si,generation,phase,body,flags,workspace,reserve_bytes;
 uint32_t bank,stock_si,stock_rgb,filtered_si,adjustment[4];
 int32_t result;
 uint32_t shapes[3][8],coded[2][6];
 m10v_dng_plan_result plan_info;
 m10v_dng_native_plan plan;
 /* Original Develop banks, before first-pass BackResize aliases/crops them.
  * Appended to preserve all existing private tail offsets. */
 uint32_t input_shapes[5][8];
 uint32_t original_plan;
} m10v_dng_capture_shot;
_Static_assert(sizeof(m10v_dng_capture_shot)<=M10V_DNG_CAPTURE_BYTES,"DNG private recipe tail");
static __attribute__((unused)) int m10v_dng_capture_stock_inline(uint32_t recipe){
#if M10V_DNG_CAPTURE
 if((recipe&3u)||recipe<0x55000000u||recipe>0x80000000u-M10V_DNG_CAPTURE_OFFSET-M10V_DNG_CAPTURE_BYTES||
    *(const uint32_t *)(uintptr_t)recipe!=0x53d0fc90u||
    *(const uint32_t *)(uintptr_t)(recipe+M10V_SAVE_RECIPE_BYTES)!=M10V_SAVE_TRACE_MAGIC)return 0;
 const m10v_dng_capture_shot *s=(const void *)(uintptr_t)(recipe+M10V_DNG_CAPTURE_OFFSET);
 return __atomic_load_n(&s->magic,__ATOMIC_ACQUIRE)==M10V_DNG_CAPTURE_MAGIC&&s->owner==recipe&&
  s->si==*(const uint32_t *)(uintptr_t)(recipe+0x44c8u)&&
  (s->phase==M10V_DNG_STOCK||s->phase==M10V_DNG_RAW_FINAL||s->phase==M10V_DNG_FAILED);
#else
 (void)recipe;return 0;
#endif
}
/* Called in original resource reservation, before any first19 submission.
 * No I/O, allocation, waits, shared-plan mutation or image access. */
int m10v_dng_capture_prepare(uint32_t recipe);
uint32_t m10v_dng_capture_resource_size(uint32_t recipe,uint32_t resource);
void m10v_dng_capture_attach(uint32_t recipe);
int m10v_dng_capture_stock(uint32_t recipe);
/* Worker only, after original codec completion and cache boundaries. Copies
 * encoded previews/RGB160 and SI into the original resource8's reserved tail. */
int m10v_dng_capture_encoded(uint32_t context);
uint32_t m10v_dng_capture_select(uint32_t object,uint32_t output,uint32_t context,uint32_t kind);
void m10v_dng_capture_metadata(uint32_t context,uint32_t descriptor);
uint32_t m10v_dng_capture_canonical(uint32_t group,uint32_t si);
#endif
