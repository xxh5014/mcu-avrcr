#ifndef __SPECTRUM_H__
#define __SPECTRUM_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "stdint.h"
#include "sai.h"

void init_fft();
void spectrum_test();
void multipeak_spectrum_test();
#ifdef __cplusplus
}
#endif

#endif