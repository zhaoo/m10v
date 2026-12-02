#ifndef M10V_DNG_FILTER_STORE_H
#define M10V_DNG_FILTER_STORE_H
#include "m10v_dng_filter_policy.h"
/* UI owns initialization/load/save. Capture only calls value(), which neither
 * touches storage nor waits for the writer. Allocate and zero once per owner. */
typedef struct {uint32_t committed,sequence,busy,reserved;} m10v_dng_filter_store;
typedef struct {
 void *context;
 /* read: 1 exact record, 0 confirmed missing, negative I/O failure.
  * Adapter must distinguish missing from an unreadable card/file. */
 int (*read)(void *,uint32_t,void *);
 /* write: 1 reported success; anything else has unconfirmed persistence. */
 int (*write)(void *,uint32_t,const void *);
} m10v_dng_filter_io;
uint32_t m10v_dng_filter_store_value(const m10v_dng_filter_store *);
int m10v_dng_filter_store_load(m10v_dng_filter_store *,const m10v_dng_filter_io *);
/* -5 means disk commit is uncertain. Old cache remains active, but disk may
 * contain the new value. Require successful load before any further save;
 * callers must report uncertainty rather than promise reboot rolls it back. */
int m10v_dng_filter_store_save(m10v_dng_filter_store *,const m10v_dng_filter_io *,uint32_t);
#endif
