#ifndef __BEAMFORMING_H__
#define __BEAMFORMING_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "stdint.h"

#define BEAMFORMING_CHANNELS 4U
#define BEAMFORMING_MAX_DELAY 128U

typedef struct {
    float sample_rate;
    float sound_speed;
    float mic_position[BEAMFORMING_CHANNELS];
    uint16_t delay[BEAMFORMING_CHANNELS];
    int16_t history[BEAMFORMING_CHANNELS][BEAMFORMING_MAX_DELAY];
    uint16_t history_index;
    int16_t output_gain;
} Beamforming_Handle;

void Beamforming_Init(Beamforming_Handle *beamformer,
                      float sample_rate,
                      float mic_spacing,
                      float sound_speed);
void Beamforming_Reset(Beamforming_Handle *beamformer);
int Beamforming_SetDirection(Beamforming_Handle *beamformer,
                             float angle_degrees);
void Beamforming_SetOutputGain(Beamforming_Handle *beamformer,
                               int16_t gain_percent);
void Beamforming_ProcessBlock(Beamforming_Handle *beamformer,
                              const int16_t *microphones,
                              int16_t *output,
                              uint32_t frame_count);

#ifdef __cplusplus
}
#endif

#endif