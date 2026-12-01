#include "voice.h"

#include "math.h"
#include "stdint.h"
#include "i2s.h"


#include <limits.h>


// 这里表示 PCM sample 的数量
//#define I2S_FRAME_NUM   4410
#define I2S_TX_LEN      (I2S_FRAME_NUM * 2)

//static int32_t tone_buffer[I2S_TX_LEN];

static float phase = 0.0f;

static int16_t clamp_pcm16(float value) {
    if (value > INT16_MAX) {
        return INT16_MAX;
    }

    if (value < INT16_MIN) {
        return INT16_MIN;
    }

    return (int16_t)value;
}

void Generate_Sine(volatile int16_t *tone_buffer, float_t freq, float_t amplitude)
{
    const float phase_inc =
        2.0f * 3.14159265358979323846f * freq / SAMPLE_RATE;

    for (uint32_t frame = 0; frame < MONO_FRAME_SIZE; frame++)
    {
        // 产生 -1 ~ +1 的正弦波
        float sine = sinf(phase);

        int16_t sample = clamp_pcm16(sine * amplitude);

        // 左声道
        tone_buffer[frame * 2U] = sample;

        // 右声道
        tone_buffer[frame * 2U + 1U] = sample;

        phase += phase_inc;

        // 防止 phase 无限增大
        if (phase >= 2.0f * 3.14159265358979323846f)
        {
            phase -= 2.0f * 3.14159265358979323846f;
        }
    }
}

void Play_Sine(void)
{
    //Generate_Sine();

    //if (HAL_I2S_Transmit(&hi2s2, (uint16_t *)tone_buffer, I2S_TX_LEN, 
    //                    HAL_MAX_DELAY) != HAL_OK) {
    //    Error_Handler();
    //}
}