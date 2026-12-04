#include <stddef.h>
#include <stdint.h>

#include <speex/speex_echo.h>
#include <speex/speex_preprocess.h>

#define AEC_SAMPLE_RATE     16000
#define AEC_FRAME_SIZE      256//160//10–20 ms
#define AEC_FILTER_LENGTH   1600//100–500 ms

static SpeexEchoState *aec_state = NULL;
static SpeexPreprocessState *pre_state = NULL;

int AEC_Init(void) {
    int sample_rate = AEC_SAMPLE_RATE;

    aec_state = speex_echo_state_init(AEC_FRAME_SIZE,AEC_FILTER_LENGTH);

    if (aec_state == NULL) {
        return -1;
    }

    if (speex_echo_ctl(aec_state, SPEEX_ECHO_SET_SAMPLING_RATE, &sample_rate) != 0) {
        speex_echo_state_destroy(aec_state);
        aec_state = NULL;
        return -2;
    }

    //创建 preprocess 后处理实例，就是前面说的：降噪、残余回声抑制、AGC、VAD、去混响的状态内存
    pre_state = speex_preprocess_state_init(AEC_FRAME_SIZE,AEC_SAMPLE_RATE);
    if (pre_state == NULL) {
        speex_echo_state_destroy(aec_state);
        aec_state = NULL;
        return -3;
    }

    int iret = speex_preprocess_ctl(pre_state, SPEEX_PREPROCESS_SET_ECHO_STATE,aec_state);
    if (iret != 0) {
        speex_preprocess_state_destroy(pre_state);
        pre_state = NULL;
        speex_echo_state_destroy(aec_state);
        aec_state = NULL;
        return -4;
    }

    // 开启噪声抑制
    int denoise = 1;
    speex_preprocess_ctl(pre_state, SPEEX_PREPROCESS_SET_DENOISE, &denoise);
    // 关闭混响
    int dereverb = 0;
    speex_preprocess_ctl(pre_state, SPEEX_PREPROCESS_SET_DEREVERB, &dereverb);
    // 关闭 AGC 
    int agc = 0;
    speex_preprocess_ctl(pre_state, SPEEX_PREPROCESS_SET_AGC, &agc);
    // 关闭 VAD（Voice Activity Detection） **VAD 判断当前这一帧音频里，有没有人在说话（人声 / 静音）**，输出二分类：**有人声 ｜ 静音**
    int vad = 0;
    speex_preprocess_ctl(pre_state, SPEEX_PREPROCESS_SET_VAD, &vad);


    return 0;
}

void AEC_Process(const int16_t *mic, const int16_t *speaker, int16_t *output) {
    if (aec_state == NULL || pre_state == NULL ||
        mic == NULL || speaker == NULL || output == NULL) {
        return;
    }

    // 主回声消除
    speex_echo_cancellation(
        aec_state,
        mic,
        speaker,
        output
    );

    // 后处理
    //int vad_result = speex_preprocess_run(
    //    pre_state,
    //    output
    //);
}

