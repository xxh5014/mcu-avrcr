/*
你的代码流程是这样吗？
原始人声 PCM -> LPC 分析，提取声道模型 LPC 系数 -> LPC 逆滤波，提取激励残差 Excitation -> PSOLA，改变基频 F0 -> Formant Shifting，修改 LPC 声道模型的共振峰 -> LPC 声道合成 -> 使用变换后的 LPC 系数重建声音 -> 输出PCM

1. **LPC 分析**：逐帧分析原始 PCM，得到原始声道模型系数 `analysis_lpc`。
2. **LPC 逆滤波**：使用原始系数处理输入 PCM，提取激励残差 `residual`。
3. **PSOLA 调整基频**：对残差做 PSOLA；基音周期由输入语音帧估计，原始 PCM 也用于定位音高标记。
4. **Formant Shifting**：将 LPC 功率谱包络沿频率轴缩放，并重新拟合得到变换后的 LPC 系数 `lpc`。
5. **LPC 合成**：用 PSOLA 处理后的残差和变换后的 `lpc` 合成输出 PCM。

有个实现顺序上的细节：代码在完成每帧 LPC 分析时就预先计算了变换后的系数，但逆滤波仍使用 `analysis_lpc`，合成才使用变换后的 `lpc`。因此它**逻辑上符合你写的顺序**，只是提前准备了合成用的系数。

另外，这里的 Formant Shifting 是对 LPC **谱包络做频率缩放后重新拟合**，不是逐个显式提取 F1、F2 等共振峰频率再移动。



方案	效果	实时性	适用情况
PSOLA + LPC	音高可变，同时较好保留原来的音色；自然度通常不错	较好	只想升降调，不希望音色变化太大
PSOLA + Formant	理论上可改变音色，但如果直接检测、移动 F1/F2，短帧和噪声下容易估错，音质可能不稳定	取决于检测方法	有可靠的 Formant 跟踪器时
PSOLA + LPC 提取并变换 Formant	音高和音色都可控，通常是这三者中效果与可控性较均衡的方案	较好，但比单纯 PSOLA + LPC 多一些计算	实时变声、男女声效果等


1. LPC 分析
预加重、分帧、窗函数、计算 LPC 系数、提取声道共振峰特征| 预加重 → Hann 窗 → 自相关 → Levinson-Durbin → LPC 系数
残差信号提取：LPC 逆滤波，分离声源激励信号
2. PSOLA 基频变换
基频 F0 检测、提取基音周期、调整基音周期、同步叠加
3. LPC Formant 变换
调整声道共振峰位置，尽量保留原始音色特征，避免单纯变调造成声音失真 | 调整声道共振峰频谱包络，重建人声
*/
#include "psola.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

#define PSOLA_MAX_SAMPLES 2048U
#define PSOLA_MAX_MARKS   128U
#define PSOLA_PI          3.14159265358979323846f

/*
 * PSOLA 的 overlap-add 累加区与权重区放在静态存储区，避免占用 MCU 栈。
 * 这两个缓冲区也使本模块不可重入。
 */
static float overlap_sum[PSOLA_MAX_SAMPLES];
static float overlap_weight[PSOLA_MAX_SAMPLES];
static uint16_t source_marks[PSOLA_MAX_MARKS];

static void copy_signal(const float *source, float *destination, uint32_t length)
{
    uint32_t sample;

    for (sample = 0U; sample < length; ++sample)
    {
        destination[sample] = source[sample];
    }
}

int Psola_PitchShift(const float *excitation,
                     const float *pitch_reference,
                     float *output,
                     uint32_t sample_count,
                     uint32_t pitch_period,
                     float pitch_ratio,
                     int voiced)
{
    uint32_t source_mark_count = 0U;
    uint32_t output_mark_count;
    uint32_t anchor;
    uint32_t search_start;
    uint32_t search_end;
    uint32_t sample;
    uint32_t output_mark_index;
    float output_period;
    int mark_positive;

    if (excitation == NULL || pitch_reference == NULL || output == NULL ||
        sample_count == 0U || sample_count > PSOLA_MAX_SAMPLES ||
        !isfinite(pitch_ratio) || pitch_ratio < 0.5f || pitch_ratio > 2.0f)
    {
        return -1;
    }

    if (!voiced || pitch_period < 2U || pitch_ratio == 1.0f ||
        pitch_period >= sample_count)
    {
        copy_signal(excitation, output, sample_count);
        return 0;
    }

    /*
     * 找到靠近第一个完整周期的局部强峰，作为 PSOLA 的初始音高标记。
     * 以绝对幅度选峰，兼容主要波峰为正或为负的不同声门波形。
     */
    search_start = pitch_period / 2U;
    search_end = pitch_period + pitch_period / 2U;
    if (search_end >= sample_count)
    {
        search_end = sample_count - 1U;
    }
    if (search_start > search_end)
    {
        copy_signal(excitation, output, sample_count);
        return 0;
    }

    anchor = search_start;
    for (sample = search_start + 1U; sample <= search_end; ++sample)
    {
        if (fabsf(pitch_reference[sample]) >
            fabsf(pitch_reference[anchor]))
        {
            anchor = sample;
        }
    }
    mark_positive = (pitch_reference[anchor] >= 0.0f);

    /*
     * 建立输入音高标记序列。块长度受限，因此 128 个标记足够覆盖
     * 2048 点、最高 400 Hz 的输入块。
     */
    sample = anchor;
    while (sample < sample_count && source_mark_count < PSOLA_MAX_MARKS)
    {
        uint32_t local_start =
            (sample > pitch_period / 4U) ? sample - pitch_period / 4U : 0U;
        uint32_t local_end = sample + pitch_period / 4U;
        uint32_t peak = sample;
        int has_peak = 0;

        if (local_end >= sample_count)
        {
            local_end = sample_count - 1U;
        }
        for (uint32_t candidate = local_start;
             candidate <= local_end;
             ++candidate)
        {
            const float candidate_value = pitch_reference[candidate];

            if ((mark_positive && candidate_value >= 0.0f) ||
                (!mark_positive && candidate_value < 0.0f))
            {
                if (!has_peak ||
                    (mark_positive &&
                     candidate_value > pitch_reference[peak]) ||
                    (!mark_positive &&
                     candidate_value < pitch_reference[peak]))
                {
                    peak = candidate;
                    has_peak = 1;
                }
            }
        }

        if (!has_peak)
        {
            peak = sample;
            for (uint32_t candidate = local_start;
                 candidate <= local_end;
                 ++candidate)
            {
                if (fabsf(pitch_reference[candidate]) >
                    fabsf(pitch_reference[peak]))
                {
                    peak = candidate;
                }
            }
        }

        /* 防止搜索窗口相邻时重复记录同一个局部峰。 */
        if (source_mark_count == 0U ||
            peak > source_marks[source_mark_count - 1U])
        {
            source_marks[source_mark_count++] = (uint16_t)peak;
        }

        if (sample > UINT32_MAX - pitch_period)
        {
            break;
        }
        sample += pitch_period;
    }

    if (source_mark_count < 2U)
    {
        copy_signal(excitation, output, sample_count);
        return 0;
    }

    output_period = (float)pitch_period / pitch_ratio;
    if (output_period < 2.0f)
    {
        output_period = 2.0f;
    }

    output_mark_count =
        (uint32_t)(((float)(sample_count - 1U - anchor) / output_period) + 1.0f);
    if (output_mark_count < 2U)
    {
        copy_signal(excitation, output, sample_count);
        return 0;
    }
    if (output_mark_count > PSOLA_MAX_MARKS)
    {
        output_mark_count = PSOLA_MAX_MARKS;
    }

    memset(overlap_sum, 0, sample_count * sizeof(overlap_sum[0]));
    memset(overlap_weight, 0, sample_count * sizeof(overlap_weight[0]));

    /*
     * 输出标记按目标周期排列，输入标记则均匀映射到整块输入的标记范围。
     * 这样在保持块时长不变的同时，改变相邻输出周期的间距（即音高）。
     */
    for (output_mark_index = 0U;
         output_mark_index < output_mark_count;
         ++output_mark_index)
    {
        const float source_position =
            (output_mark_count > 1U)
                ? (float)output_mark_index * (float)(source_mark_count - 1U) /
                      (float)(output_mark_count - 1U)
                : 0.0f;
        uint32_t source_mark_index = (uint32_t)(source_position + 0.5f);
        const uint32_t output_center =
            anchor + (uint32_t)((float)output_mark_index * output_period + 0.5f);
        int32_t offset;

        if (source_mark_index >= source_mark_count)
        {
            source_mark_index = source_mark_count - 1U;
        }

        /*
         * 每个输入音高标记周围取两个输入周期的波形，并乘余弦窗；
         * 多个片段在目标音高标记处重叠，以窗权重归一化消除增益变化。
         */
        for (offset = -(int32_t)pitch_period;
             offset <= (int32_t)pitch_period;
             ++offset)
        {
            const int32_t source_index =
                (int32_t)source_marks[source_mark_index] + offset;
            const int32_t destination_index =
                (int32_t)output_center + offset;
            const float normalized_offset =
                (float)offset / (float)pitch_period;
            const float window =
                0.5f * (1.0f + cosf(PSOLA_PI * normalized_offset));

            if (source_index >= 0 && (uint32_t)source_index < sample_count &&
                destination_index >= 0 &&
                (uint32_t)destination_index < sample_count)
            {
                overlap_sum[(uint32_t)destination_index] +=
                    excitation[(uint32_t)source_index] * window;
                overlap_weight[(uint32_t)destination_index] += window;
            }
        }
    }

    for (sample = 0U; sample < sample_count; ++sample)
    {
        if (overlap_weight[sample] > 1.0e-6f)
        {
            output[sample] = overlap_sum[sample] / overlap_weight[sample];
        }
        else
        {
            /* 块边缘或无窗覆盖的位置保留原始激励，避免出现未初始化空洞。 */
            output[sample] = excitation[sample];
        }
    }

    return 0;
}