#ifndef USER_FORMANT_H
#define USER_FORMANT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 变声函数的最大输入块长（单位：单声道 PCM 采样点）。 */
#define VOICE_CHANGE_MAX_SAMPLES 2048U

typedef enum
{
    VOICE_CHANGE_OK = 0,
    VOICE_CHANGE_INVALID_ARGUMENT,
    VOICE_CHANGE_BUFFER_TOO_LARGE
} VoiceChange_Status;

/**
 * @brief 使用 LPC 声道包络与 PSOLA 激励进行单声道人声变声。
 *
 * 函数保持输入块长度不变。pitch_ratio > 1 提高基频，< 1 降低基频；
 * formant_ratio > 1 将 LPC 声道包络整体向高频移动，< 1 向低频移动。
 *
 * 输入、输出可以指向同一缓冲区。该函数使用模块内静态工作区，不可重入；
 * 应在一个执行上下文中调用，且不要从音频中断和主循环同时调用。
 *
 * 建议每次输入至少数个基音周期；16 kHz 语音可用 800--1600 点
 * （约 50--100 ms）获得较稳定的基音估计。块太短时会退回不做 PSOLA。
 * 超过 VOICE_CHANGE_MAX_SAMPLES 的数据应拆块处理。
 *
 * @param input         输入有符号 16 位单声道 PCM。
 * @param output        输出有符号 16 位单声道 PCM。
 * @param sample_count  输入/输出采样点数。
 * @param sample_rate   采样率，支持 8000--48000 Hz。
 * @param pitch_ratio   音高比例，支持 0.5--2.0。
 * @param formant_ratio 共振峰包络频率比例，支持 0.7--1.4。
 * @return VoiceChange_Status，参数不合法或块长超限时返回对应错误。
 */
VoiceChange_Status VoiceChange_Process(const volatile int16_t *input,
                                       volatile int16_t *output,
                                       uint32_t sample_count,
                                       uint32_t sample_rate,
                                       float pitch_ratio,
                                       float formant_ratio);

#ifdef __cplusplus
}
#endif

#endif /* USER_FORMANT_H */