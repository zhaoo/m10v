#ifndef M10V_DNG_FILTER_CAMERA_H
#define M10V_DNG_FILTER_CAMERA_H
#include <stdint.h>
#define M10V_DNG_FILTER_OWNER_OFFSET 0x76c0u
#define M10V_DNG_FILTER_OWNER_BYTES 0x20u
void m10v_dng_filter_camera_init(uint32_t);
int m10v_dng_filter_camera_refresh(uint32_t);
uint32_t m10v_dng_filter_camera_value(void);
int m10v_dng_filter_camera_status(void);
int m10v_dng_filter_camera_save(uint32_t);
#if M10V_R28
uint32_t m10v_dng_filter_camera_assist_generation(void);
uint32_t m10v_dng_filter_camera_generation(void);
uint32_t m10v_dng_filter_camera_assist(void);
int m10v_dng_filter_camera_set_assist(uint32_t);
uint32_t m10v_dng_filter_camera_af_drive(void);
uint32_t m10v_dng_filter_camera_charge(void);
void m10v_dng_filter_camera_digits(volatile uint32_t *,uint32_t,uint32_t,uint32_t);
#endif
#endif
