#ifndef M10V_DNG_PLAN_H
#define M10V_DNG_PLAN_H
#include <stdint.h>
#define M10V_DNG_PLAN_CAPACITY 128u
#define M10V_DNG_PLAN_BYTES 0x404u
/* GR III native sequence: header is1, NOT a step count; kind11 terminates. */
typedef struct {
 uint32_t header;
 uint32_t kind[M10V_DNG_PLAN_CAPACITY];
 uint16_t module[M10V_DNG_PLAN_CAPACITY];
 uint16_t extra[M10V_DNG_PLAN_CAPACITY];
} m10v_dng_native_plan;
typedef struct {
 uint32_t source_count,total_count;
 uint32_t prefix_begin,prefix_end; /* Right-open; filtered pass begins at end. */
} m10v_dng_plan_result;
enum {
 M10V_DNG_PLAN_OK=1,
 M10V_DNG_PLAN_ARGUMENT=-1,
 M10V_DNG_PLAN_MODE=-2,
 M10V_DNG_PLAN_CORRUPT=-3,
 M10V_DNG_PLAN_FULL=-4
};
/* Caller supplies stable readable source and writable out, each exactly BYTES,
 * plus a writable result; all three regions must be4-aligned and disjoint.
 * Mode0/1 only. Inserts stock processing/wait pairs before the original first4,
 * preserving every original effective step/extra and its order. Header stays1;
 * unused output entries become0. All validation precedes any output write.
 * No allocation, shared-plan mutation, callbacks, pixels or hardware execution.
 * This metadata transform does not prove same-frame DSP reentrancy/lifetime. */
int m10v_dng_plan_build(const m10v_dng_native_plan *,m10v_dng_native_plan *,
                        uint32_t,m10v_dng_plan_result *);
#endif
