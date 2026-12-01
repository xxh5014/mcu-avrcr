/*
Acoustic Echo Cancellation

AEC_Handle aec;

AEC_Init(&aec, 0.1f, 0.0001f);

AEC_ProcessBlock(&aec,
                 far_end_buffer,   // 扬声器参考信号
                 mic_buffer,       // 麦克风信号
                 output_buffer,    // 消除回声后的信号
                 sample_count);
*/

#include "aec.h"

#include <limits.h>
#include <stddef.h>
#include <string.h>

static int16_t clamp_pcm16(float sample) {
    if (sample > (float)INT16_MAX) {
        return INT16_MAX;
    }
    if (sample < (float)INT16_MIN) {
        return INT16_MIN;
    }
    return (int16_t)sample;
}

void AEC_Reset(AEC_Handle *aec) {
    if (aec == NULL) {
        return;
    }

    memset(aec->weights, 0, sizeof(aec->weights));
    memset(aec->reference_history, 0, sizeof(aec->reference_history));
    aec->history_index = 0U;
}

void AEC_Init(AEC_Handle *aec, float step_size, float leakage) {
    if (aec == NULL) {
        return;
    }

    aec->step_size = (step_size > 0.0f) ? step_size : 0.1f;
    aec->leakage = (leakage >= 0.0f && leakage < 1.0f) ? leakage : 0.f;//0.0001f;
    AEC_Reset(aec);
}

int16_t AEC_ProcessSample(AEC_Handle *aec, int16_t reference, int16_t microphone) {
    float prediction = 0.0f;
    float energy = 1.0f;
    float error;
    uint32_t index;

    if (aec == NULL) {
        return microphone;
    }

    aec->reference_history[aec->history_index] = (float)reference;
    index = aec->history_index;

    for (uint32_t tap = 0U; tap < AEC_FILTER_TAPS; ++tap) {
        const float sample = aec->reference_history[index];
        prediction += aec->weights[tap] * sample;
        energy += sample * sample;
        index = (index == 0U) ? (AEC_FILTER_TAPS - 1U) : (index - 1U);
    }

    error = (float)microphone - prediction;
    const float adaptation = aec->step_size * error / energy;
    index = aec->history_index;
    for (uint32_t tap = 0U; tap < AEC_FILTER_TAPS; ++tap) {
        aec->weights[tap] =
            (1.0f - aec->leakage) * aec->weights[tap] +
            adaptation * aec->reference_history[index];
        index = (index == 0U) ? (AEC_FILTER_TAPS - 1U) : (index - 1U);
    }

    aec->history_index++;
    if (aec->history_index == AEC_FILTER_TAPS) {
        aec->history_index = 0U;
    }

    return clamp_pcm16(error);
}

void AEC_ProcessBlock(AEC_Handle *aec, const int16_t *reference, const int16_t *microphone,
                      int16_t *output, uint32_t sample_count) {
    if (aec == NULL || reference == NULL || microphone == NULL || output == NULL) {
        return;
    }

    for (uint32_t i = 0U; i < sample_count; ++i) {
        output[i] = AEC_ProcessSample(aec, reference[i], microphone[i]);
    }
}



