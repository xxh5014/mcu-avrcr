
#ifndef __NOTCH_H
#define __NOTCH_H

#include <stdint.h>

#define NOTCH_MAX_COUNT  10U

typedef struct {
    float b0, b1, b2;
    float a1, a2;

    float d1, d2;
} Notch_IIR_Filter;

typedef struct {
    Notch_IIR_Filter filters[NOTCH_MAX_COUNT];
    uint32_t count;
    float fs;
    float Q;
} Multi_Notch_Filter;

void multi_notch_init(Multi_Notch_Filter *f, float fs, float Q);

int multi_notch_add(Multi_Notch_Filter *f, float freq);

void multi_notch_clear(Multi_Notch_Filter *f);

float multi_notch_process(Multi_Notch_Filter *f, float x);

void multi_notch_pcm(Multi_Notch_Filter *f,
                     int16_t *pcm,
                     uint32_t len);

#endif
