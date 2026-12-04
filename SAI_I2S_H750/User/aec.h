/*
Acoustic Echo Cancellation
*/

#ifndef __AEC_H__
#define __AEC_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "stdint.h"

int AEC_Init(void);
void AEC_Process(const int16_t *mic, const int16_t *speaker, int16_t *output);

#ifdef __cplusplus
}
#endif

#endif