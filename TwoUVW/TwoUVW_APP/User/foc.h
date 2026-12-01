#ifndef __FOC_H__
#define __FOC_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#define RADIAN_AMX 6.28318530718
#define RADIAN_AMX_2 12.5663706

#define RADIAN_MAX_ONCE 1.5707963268
typedef struct {
    float max;
    float mid;
    float min;
} HALL_RADIAN_RANGE;//HallRange;
typedef struct {
    HALL_RADIAN_RANGE hrr[7];
    float diff_radian;
    int8_t hall_dir;

    float angle, angle_max, angle_min;

    int8_t angle_dir;
    uint8_t calib_angle;
    uint16_t calib_timer_ms;
    uint16_t calib_cnt_period;

    float calib_radian_max;

    uint8_t prev_hall;
} CALIB_STRUCT;

typedef struct {
    float Uq;
    float speed;
    float accel;
    float speed_max;
    float max_duty;
    double radian;
    float radian_limit_max;
    float radian_limit_min;
    CALIB_STRUCT calib_s;
} FOC_STRUCT;

void SVPWM_Update(FOC_STRUCT *pfoc, uint32_t *pccr1, uint32_t *pccr2, uint32_t *pccr3);
void init_foc(FOC_STRUCT *pfoc);
void foc_calib(uint32_t tick_ms, FOC_STRUCT *pfocs, uint8_t step_hall);

#ifdef __cplusplus
}
#endif

#endif