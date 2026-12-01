#ifndef __KALMAN_H__
#define __KALMAN_H__

#include "stdint.h"
#ifdef __cplusplus
extern "C" {
#endif


typedef struct {
    float x;      // 状态估计值
    float p;      // 估计误差协方差
    float q;      // 过程噪声协方差
    float r;      // 观测噪声协方差
    float k;      // 卡尔曼增益
} KalmanFilter;

extern void Kalman_Init(KalmanFilter* kf, float init_x, float init_p, float q, float r);
extern float Kalman_Update(KalmanFilter* kf, float measurement);
#ifdef __cplusplus
}
#endif

#endif /* __KALMAN_H__ */

