/*
Acoustic Echo Cancellation
*/

#ifndef __AEC_H__
#define __AEC_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "stdint.h"

#define AEC_FILTER_TAPS 128U

typedef struct {
    float weights[AEC_FILTER_TAPS];
    float reference_history[AEC_FILTER_TAPS];
    uint32_t history_index;
    float step_size;
    float leakage;
} AEC_Handle;

void AEC_Init(AEC_Handle *aec, float step_size, float leakage);
void AEC_Reset(AEC_Handle *aec);
int16_t AEC_ProcessSample(AEC_Handle *aec, int16_t reference, int16_t microphone);
void AEC_ProcessBlock(AEC_Handle *aec,
                      const int16_t *reference,
                      const int16_t *microphone,
                      int16_t *output,
                      uint32_t sample_count);


#ifdef __cplusplus
}
#endif

#endif