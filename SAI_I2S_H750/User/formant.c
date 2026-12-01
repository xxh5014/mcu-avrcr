#include "formant.h"

#include "psola.h"

#include <math.h>
#include <stddef.h>

#define LPC_ORDER                 12U
#define LPC_FRAME_SIZE            320U
#define LPC_FRAME_HOP             160U
#define LPC_MAX_FRAMES            ((VOICE_CHANGE_MAX_SAMPLES + LPC_FRAME_HOP - 1U) / LPC_FRAME_HOP)
#define FORMANT_SPECTRUM_BINS     64U
#define FORMANT_PI                3.14159265358979323846f
#define FORMANT_EPSILON           1.0e-9f

/*
 * 静态工作区避免在 MCU 的较小任务栈上分配多个长数组。
 * 这也意味着 VoiceChange_Process 不可重入，接口说明中已明确这一点。
 */
static float input_float[VOICE_CHANGE_MAX_SAMPLES];
static float residual[VOICE_CHANGE_MAX_SAMPLES];
static float shifted_residual[VOICE_CHANGE_MAX_SAMPLES];
static float output_float[VOICE_CHANGE_MAX_SAMPLES];
static float analysis_frame[LPC_FRAME_SIZE];
static float analysis_lpc[LPC_MAX_FRAMES][LPC_ORDER + 1U];
static float lpc[LPC_MAX_FRAMES][LPC_ORDER + 1U];
static float frame_pitch_period[LPC_MAX_FRAMES];
static uint8_t frame_voiced[LPC_MAX_FRAMES];

/* 对相关序列执行 Levinson-Durbin 递推，得到 A(z)=1+a1*z^-1+...。 */
static int lpc_from_autocorrelation(const float *autocorrelation,
                                    float *coefficients)
{
    float previous[LPC_ORDER + 1U];
    float prediction_error = autocorrelation[0];
    uint32_t order;

    for (order = 0U; order <= LPC_ORDER; ++order)
    {
        coefficients[order] = 0.0f;
        previous[order] = 0.0f;
    }
    coefficients[0] = 1.0f;
    previous[0] = 1.0f;

    if (!(prediction_error > FORMANT_EPSILON) || !isfinite(prediction_error))
    {
        return 0;
    }

    for (order = 1U; order <= LPC_ORDER; ++order)
    {
        float correlation = autocorrelation[order];
        float reflection;
        uint32_t index;

        for (index = 1U; index < order; ++index)
        {
            correlation += previous[index] * autocorrelation[order - index];
        }

        reflection = -correlation / prediction_error;

        /* 限制反射系数，避免有限精度造成不稳定的全极点滤波器。 */
        if (reflection > 0.98f)
        {
            reflection = 0.98f;
        }
        else if (reflection < -0.98f)
        {
            reflection = -0.98f;
        }

        for (index = 1U; index < order; ++index)
        {
            coefficients[index] =
                previous[index] + reflection * previous[order - index];
        }
        coefficients[order] = reflection;

        for (index = 0U; index <= order; ++index)
        {
            previous[index] = coefficients[index];
        }

        prediction_error *= 1.0f - reflection * reflection;
        if (!(prediction_error > FORMANT_EPSILON) || !isfinite(prediction_error))
        {
            return 0;
        }
    }

    return 1;
}

/* 从加窗分析帧计算自相关，再用 LPC 拟合声道谱包络。 */
static int analyze_lpc_frame(const float *frame, float *coefficients)
{
    float autocorrelation[LPC_ORDER + 1U];
    uint32_t lag;

    for (lag = 0U; lag <= LPC_ORDER; ++lag)
    {
        float sum = 0.0f;
        uint32_t sample;

        for (sample = 0U; sample < LPC_FRAME_SIZE - lag; ++sample)
        {
            sum += frame[sample] * frame[sample + lag];
        }
        autocorrelation[lag] = sum;
    }

    return lpc_from_autocorrelation(autocorrelation, coefficients);
}

/*
 * 将 LPC 功率谱包络沿频率轴缩放，再从该包络的逆变换相关量重新拟合
 * 一组 LPC 系数。这样改变的是声道共振峰位置，而不是简单改变采样率。
 */
static void shift_formant_envelope(const float *source_lpc,
                                   float *destination_lpc,
                                   float formant_ratio)
{
    float spectrum[FORMANT_SPECTRUM_BINS + 1U];
    float warped_spectrum[FORMANT_SPECTRUM_BINS + 1U];
    float autocorrelation[LPC_ORDER + 1U];
    uint32_t bin;
    uint32_t lag;

    if (fabsf(formant_ratio - 1.0f) < 0.001f)
    {
        for (bin = 0U; bin <= LPC_ORDER; ++bin)
        {
            destination_lpc[bin] = source_lpc[bin];
        }
        return;
    }

    /* 计算 LPC all-pole 模型在 0..Nyquist 的功率谱包络。 */
    for (bin = 0U; bin <= FORMANT_SPECTRUM_BINS; ++bin)
    {
        const float omega = FORMANT_PI * (float)bin / (float)FORMANT_SPECTRUM_BINS;
        float real = 1.0f;
        float imaginary = 0.0f;
        uint32_t coefficient;

        for (coefficient = 1U; coefficient <= LPC_ORDER; ++coefficient)
        {
            const float angle = omega * (float)coefficient;
            real += source_lpc[coefficient] * cosf(angle);
            imaginary -= source_lpc[coefficient] * sinf(angle);
        }

        spectrum[bin] = 1.0f / (real * real + imaginary * imaginary + 1.0e-8f);
        if (spectrum[bin] > 1.0e8f)
        {
            spectrum[bin] = 1.0e8f;
        }
    }

    /*
     * 输出频率 f 对应输入频率 f/formant_ratio。
     * 超出 Nyquist 的部分沿用 Nyquist 端点，避免访问越界。
     */
    for (bin = 0U; bin <= FORMANT_SPECTRUM_BINS; ++bin)
    {
        const float source_bin =
            (float)bin / formant_ratio;
        uint32_t lower = (uint32_t)source_bin;

        if (lower >= FORMANT_SPECTRUM_BINS)
        {
            warped_spectrum[bin] = spectrum[FORMANT_SPECTRUM_BINS];
        }
        else
        {
            const float fraction = source_bin - (float)lower;
            warped_spectrum[bin] =
                spectrum[lower] +
                fraction * (spectrum[lower + 1U] - spectrum[lower]);
        }
    }

    /* 对变换后的功率谱做余弦逆变换，得到新的 LPC 拟合自相关。 */
    for (lag = 0U; lag <= LPC_ORDER; ++lag)
    {
        float sum = 0.0f;

        for (bin = 0U; bin <= FORMANT_SPECTRUM_BINS; ++bin)
        {
            const float endpoint_weight =
                (bin == 0U || bin == FORMANT_SPECTRUM_BINS) ? 0.5f : 1.0f;
            const float omega =
                FORMANT_PI * (float)bin / (float)FORMANT_SPECTRUM_BINS;

            sum += endpoint_weight * warped_spectrum[bin] *
                   cosf(omega * (float)lag);
        }
        autocorrelation[lag] = sum;
    }

    if (!lpc_from_autocorrelation(autocorrelation, destination_lpc))
    {
        /* 若变换谱数值退化，退回原始稳定 LPC，而不输出错误系数。 */
        for (lag = 0U; lag <= LPC_ORDER; ++lag)
        {
            destination_lpc[lag] = source_lpc[lag];
        }
    }
}

/*
 * 在每一帧中用归一化自相关估计基音周期。
 * 对低置信度（通常是清音或噪声）的帧标记为非浊音，不参与 PSOLA。
 */
static int estimate_pitch_period(const float *frame,
                                 uint32_t sample_rate,
                                 float *period)
{
    uint32_t minimum_lag = sample_rate / 400U;
    uint32_t maximum_lag = sample_rate / 70U;
    float best_correlation = 0.0f;
    uint32_t best_lag = 0U;
    float zero_lag_energy = 0.0f;
    uint32_t sample;
    uint32_t lag;

    if (minimum_lag < 2U)
    {
        minimum_lag = 2U;
    }
    if (maximum_lag >= LPC_FRAME_SIZE)
    {
        maximum_lag = LPC_FRAME_SIZE - 1U;
    }
    if (minimum_lag > maximum_lag)
    {
        return 0;
    }

    for (sample = 0U; sample < LPC_FRAME_SIZE; ++sample)
    {
        zero_lag_energy += frame[sample] * frame[sample];
    }
    if (zero_lag_energy < 1.0e-7f)
    {
        return 0;
    }

    for (lag = minimum_lag; lag <= maximum_lag; ++lag)
    {
        float cross_correlation = 0.0f;
        float delayed_energy = 0.0f;
        float current_energy = 0.0f;
        float normalized_correlation;

        for (sample = 0U; sample < LPC_FRAME_SIZE - lag; ++sample)
        {
            const float current = frame[sample];
            const float delayed = frame[sample + lag];

            cross_correlation += current * delayed;
            current_energy += current * current;
            delayed_energy += delayed * delayed;
        }

        normalized_correlation =
            cross_correlation /
            sqrtf(current_energy * delayed_energy + FORMANT_EPSILON);

        if (normalized_correlation > best_correlation)
        {
            best_correlation = normalized_correlation;
            best_lag = lag;
        }
    }

    if (best_correlation < 0.35f || best_lag == 0U)
    {
        return 0;
    }

    *period = (float)best_lag;
    return 1;
}

static int16_t float_to_pcm16(float sample)
{
    if (sample >= 1.0f)
    {
        return INT16_MAX;
    }
    if (sample <= -1.0f)
    {
        return INT16_MIN;
    }
    return (int16_t)(sample * 32767.0f);
}

/*
input / output：单声道 int16_t PCM 输入、输出缓冲区。
sample_count：采样点数，不能超过 2048。
sample_rate：采样率，支持 8000–48000 Hz。
pitch_ratio：音高比例；大于 1 升高，小于 1 降低，范围 0.5–2.0。
formant_ratio：共振峰包络比例；大于 1 声音偏亮、尖，小于 1 偏沉、厚，范围 0.7–1.4。
*/
VoiceChange_Status VoiceChange_Process(const volatile int16_t *input,
                                       volatile int16_t *output,
                                       uint32_t sample_count,
                                       uint32_t sample_rate,
                                       float pitch_ratio,
                                       float formant_ratio)
{
    uint32_t frame_count;
    uint32_t frame_index;
    uint32_t sample_index;
    uint32_t voiced_frame_count = 0U;
    float voiced_periods[LPC_MAX_FRAMES];
    float average_pitch_period = 0.0f;
    float input_energy = 0.0f;
    float output_energy = 0.0f;
    float output_peak = 0.0f;
    float output_gain = 1.0f;
    int voiced = 0;

    if (input == NULL || output == NULL ||
        sample_count == 0U ||
        sample_rate < 8000U || sample_rate > 48000U ||
        !isfinite(pitch_ratio) || pitch_ratio < 0.5f || pitch_ratio > 2.0f ||
        !isfinite(formant_ratio) || formant_ratio < 0.7f || formant_ratio > 1.4f)
    {
        return VOICE_CHANGE_INVALID_ARGUMENT;
    }
    if (sample_count > VOICE_CHANGE_MAX_SAMPLES)
    {
        return VOICE_CHANGE_BUFFER_TOO_LARGE;
    }

    /*
     * 先将 volatile PCM 复制到工作区。此举既允许直接传入 DMA 相关缓冲区，
     * 也允许 input/output 指向同一块内存。
     */
    for (sample_index = 0U; sample_index < sample_count; ++sample_index)
    {
        input_float[sample_index] = (float)input[sample_index] / 32768.0f;
        input_energy += input_float[sample_index] * input_float[sample_index];
    }

    frame_count = (sample_count + LPC_FRAME_HOP - 1U) / LPC_FRAME_HOP;

    /*
     * 逐帧执行 LPC 声道分析。窗中心每 LPC_FRAME_HOP 个采样点前移；
     * 块首尾缺失的样本以零补齐，避免访问输入块以外的内存。
     */
    for (frame_index = 0U; frame_index < frame_count; ++frame_index)
    {
        const int32_t frame_start =
            (int32_t)(frame_index * LPC_FRAME_HOP) -
            (int32_t)(LPC_FRAME_SIZE / 2U);
        float frame_mean = 0.0f;
        uint32_t frame_sample;

        for (frame_sample = 0U; frame_sample < LPC_FRAME_SIZE; ++frame_sample)
        {
            const int32_t source_index = frame_start + (int32_t)frame_sample;
            float value = 0.0f;

            if (source_index >= 0 && (uint32_t)source_index < sample_count)
            {
                value = input_float[(uint32_t)source_index];
            }
            analysis_frame[frame_sample] = value;
            frame_mean += value;
        }
        frame_mean /= (float)LPC_FRAME_SIZE;

        for (frame_sample = 0U; frame_sample < LPC_FRAME_SIZE; ++frame_sample)
        {
            const float window =
                0.54f - 0.46f *
                cosf(2.0f * FORMANT_PI * (float)frame_sample /
                     (float)(LPC_FRAME_SIZE - 1U));

            analysis_frame[frame_sample] =
                (analysis_frame[frame_sample] - frame_mean) * window;
        }

        if (!analyze_lpc_frame(analysis_frame, analysis_lpc[frame_index]))
        {
            /* 静音或病态帧使用单位滤波器，确保残差与输入一致且稳定。 */
            uint32_t coefficient;
            for (coefficient = 0U; coefficient <= LPC_ORDER; ++coefficient)
            {
                analysis_lpc[frame_index][coefficient] =
                    (coefficient == 0U) ? 1.0f : 0.0f;
            }
        }

        shift_formant_envelope(analysis_lpc[frame_index],
                               lpc[frame_index],
                               formant_ratio);

        frame_voiced[frame_index] =
            (uint8_t)estimate_pitch_period(analysis_frame,
                                           sample_rate,
                                           &frame_pitch_period[frame_index]);
        if (frame_voiced[frame_index] != 0U)
        {
            voiced_periods[voiced_frame_count] =
                frame_pitch_period[frame_index];
            ++voiced_frame_count;
        }
    }

    if (voiced_frame_count != 0U)
    {
        uint32_t period_index;

        for (period_index = 1U;
             period_index < voiced_frame_count;
             ++period_index)
        {
            const float period = voiced_periods[period_index];
            uint32_t insert_index = period_index;

            while (insert_index > 0U &&
                   voiced_periods[insert_index - 1U] > period)
            {
                voiced_periods[insert_index] =
                    voiced_periods[insert_index - 1U];
                --insert_index;
            }
            voiced_periods[insert_index] = period;
        }

        average_pitch_period = voiced_periods[voiced_frame_count / 2U];
        voiced = (voiced_frame_count >= 2U);
    }

    /*
     * LPC 逆滤波从原始语音中提取激励/残差。
     * residual = A(z) * input，之后由 PSOLA 调整其周期结构。
     */
    for (sample_index = 0U; sample_index < sample_count; ++sample_index)
    {
        const uint32_t selected_frame =
            sample_index / LPC_FRAME_HOP < frame_count
                ? sample_index / LPC_FRAME_HOP
                : frame_count - 1U;
        float value = input_float[sample_index];
        uint32_t coefficient;

        for (coefficient = 1U;
             coefficient <= LPC_ORDER && coefficient <= sample_index;
             ++coefficient)
        {
            value += analysis_lpc[selected_frame][coefficient] *
                     input_float[sample_index - coefficient];
        }
        residual[sample_index] = value;
    }

    if (Psola_PitchShift(residual,
                         input_float,
                         shifted_residual,
                         sample_count,
                         (uint32_t)(average_pitch_period + 0.5f),
                         pitch_ratio,
                         voiced) != 0)
    {
        return VOICE_CHANGE_INVALID_ARGUMENT;
    }

    /*
     * 用已缩放的 LPC 声道包络合成语音。PSOLA 只作用于激励，
     * LPC 滤波器负责恢复并移动声道共振峰（formants）。
     */
    for (sample_index = 0U; sample_index < sample_count; ++sample_index)
    {
        const uint32_t selected_frame =
            sample_index / LPC_FRAME_HOP < frame_count
                ? sample_index / LPC_FRAME_HOP
                : frame_count - 1U;
        float value = shifted_residual[sample_index];
        uint32_t coefficient;

        for (coefficient = 1U;
             coefficient <= LPC_ORDER && coefficient <= sample_index;
             ++coefficient)
        {
            value -= lpc[selected_frame][coefficient] *
                     output_float[sample_index - coefficient];
        }
        output_float[sample_index] = value;
        output_energy += value * value;
        if (fabsf(value) > output_peak)
        {
            output_peak = fabsf(value);
        }
    }

    /*
     * LPC 分析/合成会稍微改变整体增益。只做有限范围的 RMS 补偿，
     * 避免输出忽大忽小；限制增益可以减少爆音和削波风险。
     */
    if (input_energy > FORMANT_EPSILON && output_energy > FORMANT_EPSILON)
    {
        output_gain = sqrtf(input_energy / output_energy);
        if (output_gain > 2.0f)
        {
            output_gain = 2.0f;
        }
        else if (output_gain < 0.5f)
        {
            output_gain = 0.5f;
        }
    }

    if (output_peak > FORMANT_EPSILON)
    {
        const float peak_limited_gain = 0.98f / output_peak;
        if (output_gain > peak_limited_gain)
        {
            output_gain = peak_limited_gain;
        }
    }

    for (sample_index = 0U; sample_index < sample_count; ++sample_index)
    {
        output[sample_index] =
            float_to_pcm16(output_float[sample_index] * output_gain);
    }

    return VOICE_CHANGE_OK;
}