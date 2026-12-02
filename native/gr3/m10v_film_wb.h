#ifndef M10V_FILM_WB_H
#define M10V_FILM_WB_H
#include <stdint.h>
#define M10V_WB_ROUTE 0x0200f10bu
#define M10V_WB_OWNER_OFFSET 0x74c0u
#define M10V_WB_OWNER_BYTES 0x200u
void m10v_wb_init(uint32_t);
void m10v_wb_dispose(uint32_t);
uint32_t m10v_wb_factory(void);
uint32_t m10v_wb_open(uint32_t,uint32_t);
uint32_t m10v_wb_axis(uint32_t,uint32_t);
#endif
