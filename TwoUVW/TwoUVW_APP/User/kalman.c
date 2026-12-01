#include "kalman.h"

/*
应用			q
温度			0.0001
电压			0.001
IMU角度		    0.01
电机速度	    0.05~0.5

r小				相信当前测量值
r大				相信历史值
*/
void Kalman_Init(KalmanFilter* kf, float init_x, float init_p, float q, float r) {
    kf->x = init_x;
    kf->p = init_p;
    kf->q = q;
    kf->r = r;
    kf->k = 0;
}

float Kalman_Update(KalmanFilter* kf, float measurement) {
    // 预测更新
    kf->p = kf->p + kf->q;

    // 计算卡尔曼增益
    kf->k = kf->p / (kf->p + kf->r);

    // 更新估计值
    kf->x = kf->x + kf->k * (measurement - kf->x);

    // 更新误差协方差
    kf->p = (1 - kf->k) * kf->p;

    return kf->x;
}