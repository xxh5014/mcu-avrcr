
#include "notch.h"

#include <math.h>
#include <stddef.h>

#define PI 3.14159265358979323846f

static void notch_IIR_init(Notch_IIR_Filter *f,
                           float fs,
                           float freq,
                           float Q)
{
    float w0 = 2.0f * PI * freq / fs;
    float c = cosf(w0);
    float alpha = sinf(w0) / (2.0f * Q);
    float a0 = 1.0f + alpha;

    f->b0 = 1.0f / a0;
    f->b1 = -2.0f * c / a0;
    f->b2 = 1.0f / a0;

    f->a1 = -2.0f * c / a0;
    f->a2 = (1.0f - alpha) / a0;

    f->d1 = 0.0f;
    f->d2 = 0.0f;
}

void multi_notch_init(Multi_Notch_Filter *f, float fs, float Q) {
    if (f == NULL || fs <= 0.0f || Q <= 0.0f) {
        return;
    }

    f->fs = fs;
    f->Q = Q;
    f->count = 0;
}

int multi_notch_add(Multi_Notch_Filter *f, float freq) {
    if (f == NULL ||
        f->count >= NOTCH_MAX_COUNT ||
        freq <= 0.0f ||
        freq >= f->fs * 0.5f) {
        return -1;
    }

    notch_IIR_init(&f->filters[f->count],
                   f->fs,
                   freq,
                   f->Q);

    f->count++;

    return 0;
}

void multi_notch_clear(Multi_Notch_Filter *f) {
    if (f == NULL) {
        return;
    }

    f->count = 0;
}

float multi_notch_process(Multi_Notch_Filter *f, float x) {
    if (f == NULL) {
        return x;
    }

    for (uint32_t i = 0; i < f->count; i++) {
        Notch_IIR_Filter *n = &f->filters[i];

        float y = n->b0 * x + n->d1;

        float d1 = n->b1 * x - n->a1 * y + n->d2;
        float d2 = n->b2 * x - n->a2 * y;

        n->d1 = d1;
        n->d2 = d2;

        x = y;
    }

    return x;
}

void multi_notch_pcm(Multi_Notch_Filter *f, int16_t *pcm, uint32_t len) {
    if (f == NULL || pcm == NULL) {
        return;
    }

    for (uint32_t i = 0; i < len; i++) {
        float x = (float)pcm[i] * (1.0f / 32768.0f);

        float y = multi_notch_process(f, x);

        // 限幅，避免转换 int16_t 时溢出
        if (y > 0.999969f) {
            y = 0.999969f;
        } else if (y < -1.0f) {
            y = -1.0f;
        }

        pcm[i] = (int16_t)(y * 32768.0f);
    }
}


/*
不建议直接使用变长数组。
float input[len];
float output[len];
会占用大量栈空间。新代码直接逐采样处理，不需要额外数组，也减少了内存复制。

BW = f->fs / (2.0f * Q)

Multi_Notch_Filter notch_filter;

void audio_init(void)
{
    multi_notch_init(&notch_filter, 16000.0f, 30.0f);

    multi_notch_add(&notch_filter, 500.0f);
    multi_notch_add(&notch_filter, 1000.0f);
    multi_notch_add(&notch_filter, 1800.0f);
    multi_notch_add(&notch_filter, 2500.0f);
    multi_notch_add(&notch_filter, 4200.0f);
}

void audio_process(int16_t *pcm, uint32_t len)
{
    multi_notch_pcm(&notch_filter, pcm, len);
}


如果要重新设置全部陷波频率，可以先调用：
multi_notch_clear(&notch_filter);

multi_notch_add(&notch_filter, 800.0f);
multi_notch_add(&notch_filter, 1500.0f);
multi_notch_add(&notch_filter, 3000.0f);
*/

