/*
采集三相电流 → 坐标变换 → PI 电流控制 → 反坐标变换 → SVPWM → 控制三相逆变器 → 电机旋转
FOC 控制流程：
1. 采集三相电流（A、B、C）
2. 进行 Clarke 坐标变换，得到 α、β 坐标系
3. 进行 Park 坐标变换，得到 d、q 坐标系
4. 对 d、q 坐标系的电流进行 PI 控制，得到 d、q 坐标系的电压
5. 进行 Park 逆变换，得到 α、β 坐标系的电压
6. 进行 Clarke 逆变换，得到三相电压（A、B、C）
7. 进行 SVPWM 计算，得到三相占空比（A、B、C）
8. 输出
FOC输入电角度（当前角度转化而来），还有Iq_ref（目标电流），通常将 Id_ref 设置为 0。，还有最大占空比限制	

典型 FOC 电流环：
采样三相电流 → Clarke/Park → 得到 Id、Iq 反馈；
误差：e_d = Id_ref - Id，e_q = Iq_ref - Iq；
PI 控制器算出 Ud、Uq；
Ud、Uq 经反 Park 变换成 αβ 电压；
SVPWM 根据 Vdc 和最大占空比限制，生成三相 PWM
*/

#include "foc.h"
#include "math.h"
#include "usart.h"

void init_foc(FOC_STRUCT *pfoc) {
    // ----------------------------------
    // 开环参数
    // ----------------------------------
    // 电角速度（每次更新增加多少弧度）
    pfoc->speed = 0.0f;

    // 缓慢加速
    pfoc->accel = 0.0001f;

    // 最大速度限制
    pfoc->speed_max = 0.008;//0.00872664626;0.02617993878;//0.013962634;//0.00345329252;//0.017453;//sync  Uq
    // 输出电压幅值（0.0 ~ 1.0）
    // 建议先小一点
    pfoc->Uq = 0;//0.16f;

    pfoc->max_duty = 3600;

    pfoc->radian = 0;
    pfoc->radian_limit_max = RADIAN_MAX_ONCE;
    pfoc->radian_limit_min = 0;
    pfoc->calib_s.angle = 0;

    pfoc->calib_s.calib_angle = 1;
    pfoc->calib_s.calib_timer_ms = 0;
}

// ----------------------------------
// SVPWM输出
// ----------------------------------
void SVPWM_Update(FOC_STRUCT *pfocs, uint32_t *pccr1, uint32_t *pccr2, uint32_t *pccr3) {
    //--------------------------------
    // 生成旋转矢量
    //--------------------------------
	double radian = pfocs->radian;
    float Valpha = pfocs->Uq * cosf(radian);
    float Vbeta  = pfocs->Uq * sinf(radian);

	/*ChatGPT 建议改成如下：
	float Valpha = pfocs->Ud * cosf(radian)
             - pfocs->Uq * sinf(radian);

	float Vbeta  = pfocs->Ud * sinf(radian)
				+ pfocs->Uq * cosf(radian);
	*/

    //--------------------------------
    // 三相反Clark变换
    //--------------------------------
    float Va = Valpha;
    float Vb = -0.5f * Valpha + 0.8660254f * Vbeta;
    float Vc = -0.5f * Valpha - 0.8660254f * Vbeta;

    //--------------------------------
    // SVPWM零序注入
    //--------------------------------
    float Vmax = fmaxf(Va, fmaxf(Vb, Vc));
    float Vmin = fminf(Va, fminf(Vb, Vc));
    float Voffset = 0.5f * (Vmax + Vmin);

    Va -= Voffset;
    Vb -= Voffset;
    Vc -= Voffset;

    //--------------------------------
    // 限幅保护
    //--------------------------------
    if(Va > 1.0f) Va = 1.0f;
    if(Va < -1.0f) Va = -1.0f;

    if(Vb > 1.0f) Vb = 1.0f;
    if(Vb < -1.0f) Vb = -1.0f;

    if(Vc > 1.0f) Vc = 1.0f;
    if(Vc < -1.0f) Vc = -1.0f;

    uint32_t max_duty = pfocs->max_duty;
    //--------------------------------
    // 转PWM占空比
    //--------------------------------
    *pccr1 = (uint32_t)((Va * 0.5f + 0.5f) * max_duty);
    *pccr2 = (uint32_t)((Vb * 0.5f + 0.5f) * max_duty);
    *pccr3 = (uint32_t)((Vc * 0.5f + 0.5f) * max_duty);

    //--------------------------------
    // CCR保护
    //--------------------------------
    if(*pccr1 > max_duty) *pccr1 = max_duty;
    if(*pccr2 > max_duty) *pccr2 = max_duty;
    if(*pccr3 > max_duty) *pccr3 = max_duty;
}

void foc_calib(uint32_t tick_ms, FOC_STRUCT *pfocs, uint8_t step_hall) {
	CALIB_STRUCT *pcalib_s = &(pfocs->calib_s);

	pcalib_s->calib_timer_ms += tick_ms;

	if(pcalib_s->calib_timer_ms>50000) {
		pcalib_s->calib_timer_ms = 0;
		pcalib_s->calib_angle = 0;
		pfocs->Uq = 0;
        //myprint(SERIAL_N_DEBUG, (char *)"CALIB END\r\n");
	} else if(pcalib_s->calib_timer_ms > 100) {
		pcalib_s->calib_cnt_period += tick_ms;
		if(pcalib_s->calib_cnt_period > 100) {
			pcalib_s->calib_cnt_period = 0;
			pfocs->Uq = 0.28f;
			if(pcalib_s->angle_dir > 0) {
				pcalib_s->angle += 0.5f;
				if(pcalib_s->angle>100) {
					pcalib_s->angle_dir = -1;
				}
			} else if(pcalib_s->angle_dir < 0) {
				pcalib_s->angle -= 0.5f;
				if(pcalib_s->angle<0) pcalib_s->angle_dir = 1;
			} else pcalib_s->angle_dir = 1;

			myprint(SERIAL_N_DEBUG, (char *)"dir:%d  angle:%.3f\r\n", pcalib_s->angle_dir, pcalib_s->angle);
			if(pcalib_s->prev_hall != step_hall) {
				if(pcalib_s->angle_dir > 0) {
					if(pcalib_s->angle >= 30) {
						pcalib_s->angle_max = pcalib_s->angle;
						pcalib_s->angle_dir = -1;
					}
				} else if(pcalib_s->angle_dir<0) {
					pcalib_s->angle_dir = 1;
					pcalib_s->angle_min = pcalib_s->angle;
					pcalib_s->diff_radian = pcalib_s->angle_max - pcalib_s->angle_min;
					float mid_angle = (pcalib_s->angle_max+pcalib_s->angle_min)/2;

					pcalib_s->hall_dir = 0;
					switch(step_hall) {
						case 4:{
							if(pcalib_s->prev_hall == 5) pcalib_s->hall_dir = 1;
							else if(pcalib_s->prev_hall == 6) pcalib_s->hall_dir = -1;
						} break;
						case 5:{
							if(pcalib_s->prev_hall == 1) pcalib_s->hall_dir = 1;
							else if(pcalib_s->prev_hall == 4) pcalib_s->hall_dir = -1;
						} break;
						case 1:{
							if(pcalib_s->prev_hall == 3) pcalib_s->hall_dir = 1;
							else if(pcalib_s->prev_hall == 5) pcalib_s->hall_dir = -1;
						} break;
						case 3:{
							if(pcalib_s->prev_hall == 2) pcalib_s->hall_dir = 1;
							else if(pcalib_s->prev_hall == 1) pcalib_s->hall_dir = -1;
						} break;
						case 2:{
							if(pcalib_s->prev_hall == 6) pcalib_s->hall_dir = 1;
							else if(pcalib_s->prev_hall == 3) pcalib_s->hall_dir = -1;
						} break;
						case 6:{
							if(pcalib_s->prev_hall == 4) pcalib_s->hall_dir = 1;
							else if(pcalib_s->prev_hall == 2) pcalib_s->hall_dir = -1;
						} break;
					}
					//myprint(SERIAL_N_DEBUG, (char *)"%d-%d:%d  %.3f  %.3f  %.3f, mid:%.3f\r\n", 
					//	pcalib_s->prev_hall, step_hall, pcalib_s->hall_dir, 
					//	pcalib_s->angle_min, pcalib_s->angle, pcalib_s->angle_max, mid_angle);

					mid_angle += 30;
					float hall_step_1 = -1;
					double head_angle = -1;
					switch(pcalib_s->prev_hall) {
						case 4: {//pcalib_s->hall_mid_radian[5] = mid_radian;
							if(pcalib_s->hall_dir>0) hall_step_1 = mid_angle+120;
							else if(pcalib_s->hall_dir<0) hall_step_1 = mid_angle+240;
						} break;
						case 5: {//pcalib_s->hall_mid_radian[1] = mid_radian;
							if(pcalib_s->hall_dir>0) hall_step_1 = mid_angle+60;
							else if(pcalib_s->hall_dir<0) hall_step_1 = mid_angle+300;
						} break;
						case 1: {//pcalib_s->hall_mid_radian[3] = mid_radian;
							hall_step_1 = mid_angle;
						} break;
						case 3: {//pcalib_s->hall_mid_radian[2] = mid_radian;
							if(pcalib_s->hall_dir>0) hall_step_1 = mid_angle+300;
							else if(pcalib_s->hall_dir<0) hall_step_1 = mid_angle+60;
						} break;
						case 2: {//pcalib_s->hall_mid_radian[6] = mid_radian;
							if(pcalib_s->hall_dir>0) hall_step_1 = mid_angle+240;
							else if(pcalib_s->hall_dir<0) hall_step_1 = mid_angle+120;
						} break;
						case 6: {//pcalib_s->hall_mid_radian[4] = mid_radian;
							if(pcalib_s->hall_dir>0) hall_step_1 = mid_angle+180;
							else if(pcalib_s->hall_dir<0) hall_step_1 = mid_angle+180;
						} break;
					}

					if(pcalib_s->hall_dir>0) {
						pcalib_s->hrr[1].mid = hall_step_1;
						pcalib_s->hrr[2].mid = hall_step_1+120;
						pcalib_s->hrr[3].mid = hall_step_1+60;
						pcalib_s->hrr[4].mid = hall_step_1+240;
						pcalib_s->hrr[5].mid = hall_step_1+300;
						pcalib_s->hrr[6].mid = hall_step_1+180;
					} else if(pcalib_s->hall_dir<0) {
						pcalib_s->hrr[1].mid = hall_step_1;
						pcalib_s->hrr[2].mid = hall_step_1+240;
						pcalib_s->hrr[3].mid = hall_step_1+300;
						pcalib_s->hrr[4].mid = hall_step_1+120;
						pcalib_s->hrr[5].mid = hall_step_1+60;
						pcalib_s->hrr[6].mid = hall_step_1+180;
					}

					pcalib_s->calib_radian_max = 0;
					for(int i=1; i<7; i++) {
						pcalib_s->hrr[i].mid = fmod(pcalib_s->hrr[i].mid, 360.f);
						if(pcalib_s->hrr[i].mid<30) {
							pcalib_s->hrr[i].mid += 360.f;
						}
						pcalib_s->hrr[i].max = pcalib_s->hrr[i].mid+30.f+pcalib_s->diff_radian/2;
						pcalib_s->hrr[i].min = pcalib_s->hrr[i].mid-30.f-pcalib_s->diff_radian/2;
						if(pcalib_s->hrr[i].min<0) pcalib_s->hrr[i].min += 360.f;
						
						myprint(SERIAL_N_DEBUG, (char *)"HALL:%d   RADIAN: mx:%.3f mid:%.3f mn:%.3f\r\n", i, 
							pcalib_s->hrr[i].max, pcalib_s->hrr[i].mid,pcalib_s->hrr[i].min);

						pcalib_s->hrr[i].max *= M_PI/180;
						pcalib_s->hrr[i].mid *= M_PI/180;
						pcalib_s->hrr[i].min *= M_PI/180;
						
						if(pcalib_s->calib_radian_max < pcalib_s->hrr[i].max)
							pcalib_s->calib_radian_max = pcalib_s->hrr[i].max;
					}

					pcalib_s->diff_radian *= M_PI/180;

					pcalib_s->calib_angle = 0;

					myprint(SERIAL_N_DEBUG, (char *)"\r\n\r\n");
				}
				pcalib_s->prev_hall = step_hall;
			}
		}
	} else {
		pcalib_s->calib_cnt_period = 0;
		pfocs->Uq = 0.38f;
		pcalib_s->angle = 0;
		pcalib_s->angle_dir = 1;
		pcalib_s->prev_hall = step_hall;
	}
	//f(pfocs->calib_timer_ms <= 0) {
	//	pfocs->calib_timer_ms = 0;
	//	pfocs->calib_angle = 0;
	//
	pfocs->radian = pcalib_s->angle*M_PI/180;
}