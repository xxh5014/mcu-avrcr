/**
 * @brief 傅立叶变换，计算音频信号的频谱
 * 
 SAI DMA 接收
    ↓
sai_a_rx_buffer
    ↓
main.c 中转成 audio_buffer
    ↓
prepare_fft_input()
    ↓
去直流 + Hann 窗
    ↓
arm_rfft_fast_f32()
    ↓
搜索最大幅值 bin
    ↓
计算 peak_frequency


PCM 原始音频数据：int16_t · 1024 个采样点
arm_mean_f32()：计算直流偏置 DC
arm_sub_f32()：减去直流偏置
arm_mult_f32()：乘以 Hann 窗系数
arm_rfft_fast_f32()：时域转换成频域，计算傅立叶变换
arm_cmplx_mag_f32()：计算每个频率 bin 的幅值
arm_max_f32()：寻找最大幅值及其位置
*/


#include "spectrum.h"

#include "main.h"
#include "usart.h"
#include "i2s.h"

#include "arm_math.h"
#include "arm_const_structs.h"
#include <math.h>
#include "sai.h"
#include "digital_filter.h"
#include "voice.h"

#define FFT_SIZE       1024U


static float fft_input[FFT_SIZE];
static float fft_output[FFT_SIZE];

static arm_rfft_fast_instance_f32 fft_instance;
static float hann_window[FFT_SIZE];
void init_fft() {
    if (arm_rfft_fast_init_f32(&fft_instance, FFT_SIZE) != ARM_MATH_SUCCESS) {
        Error_Handler();
    }

    for (uint32_t i = 0; i < FFT_SIZE; i++) {
        hann_window[i] =
            0.5f - 0.5f * arm_cos_f32(
                2.0f * PI * (float)i / (float)(FFT_SIZE - 1U));
    }


    //lowpass_init(SAMPLE_RATE, 600.0f, 0.7071f);
    //notch_init(SAMPLE_RATE, 300.0f); // 初始化带阻滤波器，去除 300Hz 的噪声
    //highpass_init(SAMPLE_RATE, 100.0f, 0.7071f);
}

static void prepare_fft_input(const volatile int16_t *audio_buffer) {
    float dc = 0.0f;

    for (uint32_t i = 0; i < FFT_SIZE; i++) {
        int16_t sample = audio_buffer[i];

        // 16-bit 有符号数据归一化到约 [-1, 1]
        fft_input[i] = (float)sample / INT16_MAX;
        dc += fft_input[i];
    }
    dc /= FFT_SIZE;

    // 去直流并加 Hann 窗
    for (uint32_t i = 0; i < FFT_SIZE; i++) {
        fft_input[i] = (fft_input[i] - dc) * hann_window[i];
    }
}

#define MIN_SEARCH_BIN 2U

#define SPECTRUM_MAX_PEAKS 5U
#define PEAK_SEPARATION_BINS 2U
static uint32_t calculate_peak_frequencies(float *frequencies, float *magnitudes, uint32_t max_peaks)
{
    arm_rfft_fast_f32(&fft_instance, fft_input, fft_output, 0);

    if (max_peaks == 0U) {
        return 0U;
    }

    uint8_t suppressed[FFT_SIZE / 2U] = {0U};
    uint32_t peak_count = 0U;

    /*
     * Select the strongest local maxima one by one. Suppressing neighboring
     * bins prevents one wide spectral peak from being reported several times.
     */
    while (peak_count < max_peaks) {
        float strongest_magnitude_squared = 1.0e-16f;
        uint32_t strongest_bin = 0U;

        for (uint32_t k = MIN_SEARCH_BIN; k < (FFT_SIZE / 2U) - 1U; k++) {
            if (suppressed[k] != 0U) {
                continue;
            }

            float real = fft_output[2U * k];
            float imag = fft_output[2U * k + 1U];
            float magnitude_squared = real * real + imag * imag;

            float previous_real = fft_output[2U * (k - 1U)];
            float previous_imag = fft_output[2U * (k - 1U) + 1U];
            float next_real = fft_output[2U * (k + 1U)];
            float next_imag = fft_output[2U * (k + 1U) + 1U];
            float previous_magnitude_squared =
                previous_real * previous_real + previous_imag * previous_imag;
            float next_magnitude_squared =
                next_real * next_real + next_imag * next_imag;

            if (magnitude_squared > strongest_magnitude_squared &&
                magnitude_squared >= previous_magnitude_squared &&
                magnitude_squared >= next_magnitude_squared) {
                strongest_magnitude_squared = magnitude_squared;
                strongest_bin = k;
            }
        }

        if (strongest_bin == 0U) {
            break;
        }

        magnitudes[peak_count] = sqrtf(strongest_magnitude_squared);
        frequencies[peak_count] = (float)strongest_bin * SAMPLE_RATE / (float)FFT_SIZE;
        peak_count++;
        //frequencies[peak_count++] =
        //    (float)strongest_bin * SAMPLE_RATE / (float)FFT_SIZE;

        uint32_t first_suppressed = strongest_bin > PEAK_SEPARATION_BINS
                ? strongest_bin - PEAK_SEPARATION_BINS
                : MIN_SEARCH_BIN;
        uint32_t last_suppressed = strongest_bin + PEAK_SEPARATION_BINS;
        if (last_suppressed >= FFT_SIZE / 2U) {
            last_suppressed = (FFT_SIZE / 2U) - 1U;
        }
        for (uint32_t k = first_suppressed; k <= last_suppressed; k++) {
            suppressed[k] = 1U;
        }
    }

    return peak_count;
}

volatile int16_t fft_inbuf[MONO_FRAME_SIZE];
volatile uint16_t fft_inbuf_size;
void multipeak_spectrum_test() {
    if (fft_inbuf_size == MONO_FRAME_SIZE) {
        fft_inbuf_size = 0;



        //notch((int16_t *)mic_mono_buffer[0], MIC_MONO_BUFFER_SIZE);
        //lowpass((int16_t *)mic_mono_buffer[0], MIC_MONO_BUFFER_SIZE);
        //highpass((int16_t *)mic_mono_buffer[0], MIC_MONO_BUFFER_SIZE);
        lowpass4((int16_t *)fft_inbuf, MONO_FRAME_SIZE);

        prepare_fft_input(fft_inbuf);

        float peak_frequencies[SPECTRUM_MAX_PEAKS];
        float peak_magnitudes[SPECTRUM_MAX_PEAKS];
        uint32_t peak_count = calculate_peak_frequencies(
            peak_frequencies, peak_magnitudes, SPECTRUM_MAX_PEAKS);

        myprint(SERIAL_N_DEBUG, (char *)"peak frequencies:");
        for (uint32_t i = 0U; i < peak_count; i++) {
            //myprint(SERIAL_N_DEBUG, (char *)" %.2f Hz", peak_frequencies[i]);
            myprint(SERIAL_N_DEBUG,
            (char *)" %4.2fHz(M %1.2f)",
            peak_frequencies[i],
            peak_magnitudes[i]);
        }
        myprint(SERIAL_N_DEBUG, (char *)"\r\n");
    }
}








static float calculate_peak_frequency_sqrtf(void)
{
    arm_rfft_fast_f32(&fft_instance, fft_input, fft_output, 0);

    float max_magnitude = 0.0f;
    uint32_t max_bin = 0U;

    // 跳过第 0 个 bin，避免直流分量影响
    for (uint32_t k = 1U; k < FFT_SIZE / 2U; k++) {
        float real = fft_output[2U * k];
        float imag = fft_output[2U * k + 1U];

        float magnitude = sqrtf(real * real + imag * imag);
        if (magnitude > max_magnitude) {
            max_magnitude = magnitude;
            max_bin = k;
        }
    }
    if (max_magnitude < 1.0e-8f) {
        return 0.0f;
    }
    return (float)max_bin * SAMPLE_RATE / (float)FFT_SIZE;
}
static float calculate_peak_frequency(void)
{
    arm_rfft_fast_f32(&fft_instance, fft_input, fft_output, 0);

    float max_magnitude = 0.0f;
    uint32_t max_bin = 0U;

    // 跳过第 0 个 bin，避免直流分量影响
    for (uint32_t k = 1U; k < FFT_SIZE / 2U; k++) {
        float real = fft_output[2U * k];
        float imag = fft_output[2U * k + 1U];

        float magnitude_squared = real * real + imag * imag;
        if (magnitude_squared > max_magnitude) {
            max_magnitude = magnitude_squared;
            max_bin = k;
        }
    }
    if (max_magnitude < 1.0e-16f) {
        return 0.0f;
    }
    return (float)max_bin * SAMPLE_RATE / (float)FFT_SIZE;
}

void spectrum_test() {
    if (fft_inbuf_size == MONO_FRAME_SIZE) {
        fft_inbuf_size = 0;

        prepare_fft_input(fft_inbuf);

        float peak_frequency = calculate_peak_frequency();

        myprint(SERIAL_N_DEBUG,
                (char *)"peak frequency: %.2f Hz\r\n",
                peak_frequency);
    }
}