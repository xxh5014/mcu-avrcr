#ifndef ANTI_HOWLING_H
#define ANTI_HOWLING_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int anti_howling_init(float sample_rate);
int16_t anti_howling_process_sample(int16_t sample);

#ifdef __cplusplus
}
#endif

#endif