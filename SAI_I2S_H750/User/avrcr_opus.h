#ifndef __AVRCR_OPUS_H__
#define __AVRCR_OPUS_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <opus.h>
#include "voice.h"

#define MONO_16kHz_5ms_size          80
#define MONO_16kHz_10ms_size         160
#define MONO_16kHz_20ms_size         320
#define MONO_16kHz_40ms_size         640
#define MONO_16kHz_80ms_size         1280

#define MONO_OPUS_PACKET_SIZE        2000


typedef struct OPUS_QUEUE_STRUCT {
    int16_t buf[MONO_OPUS_PACKET_SIZE];
    uint16_t read_index; // 读取索引
    uint16_t write_index; // 写入索引
} OPUS_QUEUE_STRUCT;

typedef struct PCM_QUEUE_STRUCT {
    int16_t buf[STEREO_HALF_FRAME_SIZE];
    uint16_t read_index; // 读取索引
    uint16_t write_index; // 写入索引
} PCM_QUEUE_STRUCT;

#define AUDIO_CODEC_SAMPLE_RATE          16000
#define AUDIO_CODEC_CHANNELS             1
#define AUDIO_CODEC_FRAME_MS             20
#define AUDIO_CODEC_FRAME_SAMPLES        \
    (AUDIO_CODEC_SAMPLE_RATE * AUDIO_CODEC_FRAME_MS / 1000)
#define AUDIO_CODEC_MAX_DECODE_SAMPLES   \
    (AUDIO_CODEC_SAMPLE_RATE * 120 / 1000)

int audio_codec_init(void);
int audio_codec_encode(const int16_t *pcm, uint8_t *packet, int packet_capacity);
int audio_codec_decode(const uint8_t *packet, int packet_len,
                       int16_t *pcm, int pcm_capacity_samples_per_channel);

void push_stereo_opus_mono(volatile int16_t *rx_buffer,uint32_t size);
int pop_opus_stereo();
void handle_opus();
#ifdef __cplusplus
}
#endif

#endif