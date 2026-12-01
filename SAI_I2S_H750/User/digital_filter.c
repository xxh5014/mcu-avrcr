#include "digital_filter.h"

#include <math.h>
#include <stdint.h>

#define PI 3.14159265358979323846f


void bpf() {//带通滤波器

}


typedef struct {
    float b0, b1, b2;
    float a1, a2;

    float d1, d2;
} Notch_IIR_Filter;


void notch_IIR_init(Notch_IIR_Filter *f, float fs, float freq, float Q) {
    float w0 = 2.0f * PI * freq / fs;
    float alpha = sinf(w0) / (2.0f * Q);
    float a0 = 1.0f + alpha;

    f->b0 = 1.0f / a0;
    f->b1 = -2.0f * cosf(w0) / a0;
    f->b2 = 1.0f / a0;

    f->a1 = -2.0f * cosf(w0) / a0;
    f->a2 = (1.0f - alpha) / a0;

    f->d1 = 0.0f;
    f->d2 = 0.0f;
}

float notch_IIR_process(Notch_IIR_Filter *f, float x) {
    float y = f->b0 * x + f->d1;

    float d1 = f->b1 * x - f->a1 * y + f->d2;
    float d2 = f->b2 * x - f->a2 * y;

    f->d1 = d1;
    f->d2 = d2;

    return y;
}
void notch_IIR_reset(Notch_IIR_Filter *f) {//切换频率或重新开始处理时，应清零 d1、d2，否则旧状态可能造成瞬态噪声：
    f->d1 = 0.0f;
    f->d2 = 0.0f;
}
Notch_IIR_Filter notch_iir_filter;
void notch_init(float fs,float freq) {
    notch_IIR_init(&notch_iir_filter, fs, freq, 30.0f);
}
void notch(int16_t *pcm, uint32_t len) {
    float input[len];
    float output[len];
    for(uint32_t i = 0; i < len; i++) {
        input[i] = (float)pcm[i] / 32768.0f;
    }
    for (uint32_t i = 0; i < len; i++) {
        output[i] = notch_IIR_process(&notch_iir_filter, input[i]);
    }
    for(uint32_t i = 0; i < len; i++) {
        pcm[i] = (int16_t)(output[i] * 32768.0f);
    }
}


typedef struct {
    float b0, b1, b2;
    float a1, a2;
    float d1, d2;
} Lowpass_IIR_Filter;
static Lowpass_IIR_Filter lowpass_iir_filter;

void lowpass_IIR_init(Lowpass_IIR_Filter *f, float fs, float freq, float Q) {
    if (f == NULL) {
        return;
    }

    if (!(fs > 0.0f) || !(freq > 0.0f) || !(freq < 0.5f * fs) ||
        !(Q > 0.0f)) {
        f->b0 = 1.0f;
        f->b1 = 0.0f;
        f->b2 = 0.0f;
        f->a1 = 0.0f;
        f->a2 = 0.0f;
        f->d1 = 0.0f;
        f->d2 = 0.0f;
        return;
    }

    float w0 = 2.0f * PI * freq / fs;
    float c = cosf(w0);
    float alpha = sinf(w0) / (2.0f * Q);
    float a0 = 1.0f + alpha;

    f->b0 = (1.0f - c) * 0.5f / a0;
    f->b1 = (1.0f - c) / a0;
    f->b2 = f->b0;
    f->a1 = -2.0f * c / a0;
    f->a2 = (1.0f - alpha) / a0;
    f->d1 = 0.0f;
    f->d2 = 0.0f;
}

float lowpass_IIR_process(Lowpass_IIR_Filter *f, float x) {
    if (f == NULL) {
        return 0.0f;
    }
    
    float y = f->b0 * x + f->d1;//float y = fmaf(f->b0, x, f->d1);//
    float d1 = f->b1 * x - f->a1 * y + f->d2;//float d1 = fmaf(-f->a1, y, fmaf(f->b1, x, f->d2));//
    float d2 = f->b2 * x - f->a2 * y;//float d2 = fmaf(-f->a2, y, f->b2 * x);//

    f->d1 = d1;
    f->d2 = d2;
    return y;
}

void lowpass_IIR_reset(Lowpass_IIR_Filter *f) {
    if (f != NULL) {
        f->d1 = 0.0f;
        f->d2 = 0.0f;
    }
}

void lowpass_init(float fs, float freq, float Q) {
    lowpass_IIR_init(&lowpass_iir_filter, fs, freq, Q);
}

void lowpass(int16_t *pcm, uint32_t len) {
    if (pcm == NULL) {
        return;
    }

    for (uint32_t i = 0; i < len; i++) {
        float x = (float)pcm[i] / 32768.0f;
        float y = lowpass_IIR_process(&lowpass_iir_filter, x);

        if (y > 1.0f) {
            y = 1.0f;
        } else if (y < -1.0f) {
            y = -1.0f;
        }

        pcm[i] = (int16_t)(y * 32767.0f);
    }
}

typedef struct {
    Lowpass_IIR_Filter stage1;
    Lowpass_IIR_Filter stage2;
} Lowpass4_IIR_Filter;
static Lowpass4_IIR_Filter lowpass4_iir_filter;

void lowpass4_init(float fs, float freq) {
    lowpass_IIR_init(&lowpass4_iir_filter.stage1, fs, freq, 0.5411961f);
    lowpass_IIR_init(&lowpass4_iir_filter.stage2, fs, freq, 1.3065630f);
}

static float _lowpass4_IIR_process(Lowpass4_IIR_Filter *f, float x) {
    float y = lowpass_IIR_process(&f->stage1, x);
    return lowpass_IIR_process(&f->stage2, y);
}
float lowpass4_IIR(float x) {
    Lowpass4_IIR_Filter *f = &lowpass4_iir_filter;
    float y = lowpass_IIR_process(&f->stage1, x);
    return lowpass_IIR_process(&f->stage2, y);
}

void lowpass4(int16_t *pcm, uint32_t len) {
    if (pcm == NULL) {
        return;
    }

    for (uint32_t i = 0; i < len; i++) {
        float x = (float)pcm[i] / 32768.0f;
        float y = _lowpass4_IIR_process(&lowpass4_iir_filter, x);

        if (y > 1.0f) {
            y = 1.0f;
        } else if (y < -1.0f) {
            y = -1.0f;
        }

        pcm[i] = (int16_t)(y * 32767.0f);
    }
}

typedef struct {
    float b0, b1, b2;
    float a1, a2;
    float d1, d2;
} Highpass_IIR_Filter;
static Highpass_IIR_Filter highpass_iir_filter;

void highpass_IIR_init(Highpass_IIR_Filter *f, float fs, float freq, float Q) {
    if (f == NULL) {
        return;
    }

    if (!(fs > 0.0f) || !(freq > 0.0f) || !(freq < 0.5f * fs) ||
        !(Q > 0.0f)) {
        f->b0 = 1.0f;
        f->b1 = 0.0f;
        f->b2 = 0.0f;
        f->a1 = 0.0f;
        f->a2 = 0.0f;
        f->d1 = 0.0f;
        f->d2 = 0.0f;
        return;
    }

    float w0 = 2.0f * PI * freq / fs;
    float c = cosf(w0);
    float alpha = sinf(w0) / (2.0f * Q);
    float a0 = 1.0f + alpha;

    f->b0 = (1.0f + c) * 0.5f / a0;
    f->b1 = -(1.0f + c) / a0;
    f->b2 = f->b0;
    f->a1 = -2.0f * c / a0;
    f->a2 = (1.0f - alpha) / a0;
    f->d1 = 0.0f;
    f->d2 = 0.0f;
}

float highpass_IIR_process(Highpass_IIR_Filter *f, float x) {
    if (f == NULL) {
        return 0.0f;
    }

    float y = (f->b0 * x) + f->d1;
    float d1 = (f->b1 * x) - (f->a1 * y) + f->d2;
    float d2 = (f->b2 * x) - (f->a2 * y);

    f->d1 = d1;
    f->d2 = d2;
    return y;
}

void highpass_IIR_reset(Highpass_IIR_Filter *f) {
    if (f != NULL) {
        f->d1 = 0.0f;
        f->d2 = 0.0f;
    }
}

void highpass_init(float fs, float freq, float Q) {
    highpass_IIR_init(&highpass_iir_filter, fs, freq, Q);
}

void highpass(int16_t *pcm, uint32_t len) {
    if (pcm == NULL) {
        return;
    }

    for (uint32_t i = 0; i < len; i++) {
        float x = (float)pcm[i] / 32768.0f;
        float y = highpass_IIR_process(&highpass_iir_filter, x);

        if (y > 1.0f) {
            y = 1.0f;
        } else if (y < -1.0f) {
            y = -1.0f;
        }

        pcm[i] = (int16_t)(y * 32767.0f);
    }
}

typedef struct {
    Highpass_IIR_Filter stage1;
    Highpass_IIR_Filter stage2;
} Highpass4_IIR_Filter;
static Highpass4_IIR_Filter highpass4_iir_filter;

void highpass4_init(float fs, float freq) {
    highpass_IIR_init(&highpass4_iir_filter.stage1, fs, freq, 0.5411961f);
    highpass_IIR_init(&highpass4_iir_filter.stage2, fs, freq, 1.3065630f);
}

static float _highpass4_IIR_process(Highpass4_IIR_Filter *f, float x) {
    float y = highpass_IIR_process(&f->stage1, x);
    return highpass_IIR_process(&f->stage2, y);
}
static float highpass4_IIR(float x) {
    Highpass4_IIR_Filter *f = &highpass4_iir_filter;
    float y = highpass_IIR_process(&f->stage1, x);
    return highpass_IIR_process(&f->stage2, y);
}

void highpass4(int16_t *pcm, uint32_t len) {
    if (pcm == NULL) {
        return;
    }

    for (uint32_t i = 0; i < len; i++) {
        float x = (float)pcm[i] / 32768.0f;
        float y = _highpass4_IIR_process(&highpass4_iir_filter, x);

        if (y > 1.0f) {
            y = 1.0f;
        } else if (y < -1.0f) {
            y = -1.0f;
        }

        pcm[i] = (int16_t)(y * 32767.0f);
    }
}
















































































































void bandpass() {//带通滤波器

}

void bandstop() {//带阻滤波器

}

void allpass() {//全通滤波器

}

void peaking_eq() {//峰值均衡器

}

void low_shelf() {//低架均衡器

}

void high_shelf() {//高架均衡器

}


void reverb() {//混响滤波器

}

void comb() {//comb 滤波器

}

void delay() {

}

void echo() {//回声滤波器

}
void echo_delay() {//回声延迟滤波器

}
void chorus() {//合唱滤波器

} 

void flanger() {//颤波滤波器

}

void phaser() {//相位滤波器

}

void tremolo() {//震音滤波器

}

void vibrato() {//颤音滤波器

}

void ring_modulator() {//环形调制器 

}

void amplitude_modulator() {//振幅调制器

}

void frequency_modulator() {//频率调制器

}   
void phase_modulator() {//相位调制器

}