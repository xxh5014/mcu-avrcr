#ifndef USER_PSOLA_H
#define USER_PSOLA_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 对 LPC 激励信号执行基音同步重叠相加（PSOLA）。
 *
 * pitch_reference 用于在激励中定位音高周期的对应位置；voiced 为 0
 * 时原样复制激励，非浊音不会被强行做周期拼接。
 *
 * @return 0 表示处理成功，非 0 表示参数无效。
 */
int Psola_PitchShift(const float *excitation,
                     const float *pitch_reference,
                     float *output,
                     uint32_t sample_count,
                     uint32_t pitch_period,
                     float pitch_ratio,
                     int voiced);

#ifdef __cplusplus
}
#endif

#endif /* USER_PSOLA_H */