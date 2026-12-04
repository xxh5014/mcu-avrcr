#ifndef __VOICE_H__
#define __VOICE_H__

#ifdef __cplusplus
extern "C" {
#endif


#define TONE_FREQ       1000.0f
#define AMPLITUDE       20000.0f

#define SAMPLE_RATE     16000.0f //44100.0f


#define STEREO_FRAME_SIZE       3200 //8820 Stereo
#define STEREO_HALF_FRAME_SIZE       1600 //8820 Stereo
#define MONO_FRAME_SIZE       1600 //8820  mono
#define MONO_HALF_FRAME_SIZE       800 //8820  mono

#include "stdint.h"
#include "sai.h"
void Play_Sine(void);
void Generate_Sine(volatile int16_t *tone_buffer, float_t freq, float_t amplitude);
#ifdef __cplusplus
}
#endif

#endif