/*

4 路 int16_t PCM
延时求和波束形成
支持配置麦克风间距、采样率、声速
支持动态调整拾音方向
支持交错输入格式：


#include "beamforming.h"

static Beamforming_Handle beamformer;
static int16_t mic_data[1600 * 4];
static int16_t beam_output[1600];

Beamforming_Init(&beamformer,
                 16000.0f,  // 采样率
                 0.034f,    // 麦克风间距：34 mm
                 343.0f);   // 声速

Beamforming_SetDirection(&beamformer, 0.0f);
// 0°：阵列正前方
// +90° / -90°：阵列两侧方向

Beamforming_ProcessBlock(&beamformer,
                         mic_data,
                         beam_output,
                         1600);


输出增益可以调整：Beamforming_SetOutputGain(&beamformer, 50);
*/

/*未测试*/
#include "beamforming.h"

#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

#define BEAMFORMING_PI 3.14159265358979323846f
#define BEAMFORMING_DEFAULT_SOUND_SPEED 343.0f
#define BEAMFORMING_DEFAULT_SPACING 0.034f
#define BEAMFORMING_DEFAULT_GAIN 25

static int16_t clamp_pcm16(float sample) {
    if (sample > (float)INT16_MAX) {
        return INT16_MAX;
    }
    if (sample < (float)INT16_MIN) {
        return INT16_MIN;
    }
    return (int16_t)sample;
}

void Beamforming_Reset(Beamforming_Handle *beamformer) {
    if (beamformer == NULL) {
        return;
    }

    memset(beamformer->history, 0, sizeof(beamformer->history));
    beamformer->history_index = 0U;
}

void Beamforming_Init(Beamforming_Handle *beamformer,
                      float sample_rate,
                      float mic_spacing,
                      float sound_speed) {
    if (beamformer == NULL) {
        return;
    }

    beamformer->sample_rate = (sample_rate > 0.0f) ? sample_rate : 16000.0f;
    beamformer->sound_speed =
        (sound_speed > 0.0f) ? sound_speed : BEAMFORMING_DEFAULT_SOUND_SPEED;
    if (mic_spacing <= 0.0f) {
        mic_spacing = BEAMFORMING_DEFAULT_SPACING;
    }

    for (uint32_t channel = 0U; channel < BEAMFORMING_CHANNELS; ++channel) {
        beamformer->mic_position[channel] =
            ((float)channel - 1.5f) * mic_spacing;
    }

    beamformer->output_gain = BEAMFORMING_DEFAULT_GAIN;
    (void)Beamforming_SetDirection(beamformer, 0.0f);
    Beamforming_Reset(beamformer);
}

int Beamforming_SetDirection(Beamforming_Handle *beamformer, float angle_degrees) {
    float arrival[BEAMFORMING_CHANNELS];
    float latest_arrival = 0.0f;

    if (beamformer == NULL || beamformer->sample_rate <= 0.0f ||
        beamformer->sound_speed <= 0.0f) {
        return -1;
    }

    const float angle = angle_degrees * BEAMFORMING_PI / 180.0f;
    const float direction = sinf(angle);
    for (uint32_t channel = 0U; channel < BEAMFORMING_CHANNELS; ++channel) {
        arrival[channel] = beamformer->mic_position[channel] * direction /
                           beamformer->sound_speed;
        if (arrival[channel] > latest_arrival) {
            latest_arrival = arrival[channel];
        }
    }

    for (uint32_t channel = 0U; channel < BEAMFORMING_CHANNELS; ++channel) {
        const float delay_samples =
            (latest_arrival - arrival[channel]) * beamformer->sample_rate;
        uint32_t rounded_delay =
            (delay_samples > 0.0f) ? (uint32_t)(delay_samples + 0.5f) : 0U;
        if (rounded_delay >= BEAMFORMING_MAX_DELAY) {
            rounded_delay = BEAMFORMING_MAX_DELAY - 1U;
        }
        beamformer->delay[channel] = (uint16_t)rounded_delay;
    }

    Beamforming_Reset(beamformer);
    return 0;
}

void Beamforming_SetOutputGain(Beamforming_Handle *beamformer, int16_t gain_percent) {
    if (beamformer == NULL) {
        return;
    }

    if (gain_percent < 0) {
        gain_percent = 0;
    } else if (gain_percent > 100) {
        gain_percent = 100;
    }
    beamformer->output_gain = gain_percent;
}

void Beamforming_ProcessBlock(Beamforming_Handle *beamformer,
                              const int16_t *microphones,
                              int16_t *output,
                              uint32_t frame_count) {
    if (beamformer == NULL || microphones == NULL || output == NULL) {
        return;
    }

    for (uint32_t frame = 0U; frame < frame_count; ++frame) {
        int32_t sum = 0;
        for (uint32_t channel = 0U; channel < BEAMFORMING_CHANNELS; ++channel) {
            beamformer->history[channel][beamformer->history_index] =
                microphones[frame * BEAMFORMING_CHANNELS + channel];
        }

        for (uint32_t channel = 0U; channel < BEAMFORMING_CHANNELS; ++channel) {
            const uint32_t delay = beamformer->delay[channel];
            const uint32_t read_index =
                (beamformer->history_index >= delay)
                    ? (beamformer->history_index - delay)
                    : (beamformer->history_index +
                       BEAMFORMING_MAX_DELAY - delay);
            sum += beamformer->history[channel][read_index];
        }

        output[frame] = clamp_pcm16(
            (float)sum * (float)beamformer->output_gain /
            (100.0f * (float)BEAMFORMING_CHANNELS));

        beamformer->history_index++;
        if (beamformer->history_index == BEAMFORMING_MAX_DELAY) {
            beamformer->history_index = 0U;
        }
    }
}