#ifndef __DIGITAL_FILTER_H__
#define __DIGITAL_FILTER_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "stdint.h"

void notch_init(float fs,float freq);
void notch(int16_t *pcm, uint32_t len);

void lowpass_init(float fs, float freq, float Q);
void lowpass(int16_t *pcm, uint32_t len);

void lowpass4_init(float fs, float freq);
void lowpass4(int16_t *pcm, uint32_t len);
float lowpass4_IIR(float x);

void highpass_init(float fs, float freq, float Q);
void highpass(int16_t *pcm, uint32_t len);

void highpass4_init(float fs, float freq);
void highpass4(int16_t *pcm, uint32_t len);

#ifdef __cplusplus
}
#endif

#endif