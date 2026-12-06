#include "avrcr_opus.h"
#include <stddef.h>
#include <stdint.h>
#include "i2s.h"

static OPUS_QUEUE_STRUCT opus_queue;

static int16_t opus_encode_buf[MONO_16kHz_20ms_size];
static uint16_t opus_encode_buf_index = 0;

uint8_t opus_decode_packet[MONO_16kHz_20ms_size];
static PCM_QUEUE_STRUCT pcm_queue;




static OpusEncoder *s_encoder;
static OpusDecoder *s_decoder;

static void audio_codec_destroy_states(void) {
    if (s_encoder != NULL) {
        opus_encoder_destroy(s_encoder);
        s_encoder = NULL;
    }

    if (s_decoder != NULL) {
        opus_decoder_destroy(s_decoder);
        s_decoder = NULL;
    }
}

int audio_codec_init(void)
{
    int error;
    int status;

    if (s_encoder != NULL && s_decoder != NULL) {
        return OPUS_OK;
    }

    audio_codec_destroy_states();

    s_encoder = opus_encoder_create(AUDIO_CODEC_SAMPLE_RATE,
                                    AUDIO_CODEC_CHANNELS,
                                    OPUS_APPLICATION_VOIP,
                                    &error);
    if (s_encoder == NULL || error != OPUS_OK) {
        audio_codec_destroy_states();
        return (error != OPUS_OK) ? error : OPUS_ALLOC_FAIL;
    }

    status = opus_encoder_ctl(s_encoder, OPUS_SET_BITRATE(16000));
    if (status == OPUS_OK) {
        status = opus_encoder_ctl(s_encoder, OPUS_SET_COMPLEXITY(2));
    }
    if (status == OPUS_OK) {
        status = opus_encoder_ctl(s_encoder, OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));
    }
    if (status == OPUS_OK) {
        status = opus_encoder_ctl(s_encoder, OPUS_SET_VBR(0));
    }
    if (status != OPUS_OK) {
        audio_codec_destroy_states();
        return status;
    }

    s_decoder = opus_decoder_create(AUDIO_CODEC_SAMPLE_RATE,
                                    AUDIO_CODEC_CHANNELS,
                                    &error);
    if (s_decoder == NULL || error != OPUS_OK) {
        audio_codec_destroy_states();
        return (error != OPUS_OK) ? error : OPUS_ALLOC_FAIL;
    }

    opus_queue.write_index = 0;
    opus_queue.read_index = 0;  
    opus_encode_buf_index = 0;
    return OPUS_OK;
}

int audio_codec_encode(const int16_t *pcm, uint8_t *packet, int packet_capacity) {
    if (s_encoder == NULL || pcm == NULL || packet == NULL ||
        packet_capacity <= 0) {
        return OPUS_BAD_ARG;
    }

    return opus_encode(s_encoder, pcm, AUDIO_CODEC_FRAME_SAMPLES,
                       packet, packet_capacity);
}

int audio_codec_decode(const uint8_t *packet, int packet_len,
                       int16_t *pcm, int pcm_capacity_samples_per_channel) {
    if (s_decoder == NULL || packet == NULL || packet_len <= 0 ||
        pcm == NULL ||
        pcm_capacity_samples_per_channel < AUDIO_CODEC_MAX_DECODE_SAMPLES) {
        return OPUS_BAD_ARG;
    }

    return opus_decode(s_decoder, packet, packet_len, pcm,
                       pcm_capacity_samples_per_channel, 0);
}



void push_stereo_opus_mono(volatile int16_t *rx_buffer,uint32_t size) {
  uint16_t write_index = opus_queue.write_index;
  int16_t *buf = opus_queue.buf;

  for(int i=0; i<size; i+=2) {
    buf[write_index++] = rx_buffer[i];
    if(write_index>=MONO_OPUS_PACKET_SIZE) write_index = 0;
  }

  opus_queue.write_index = write_index;
}

int pop_opus_stereo() {
    uint16_t read_index = opus_queue.read_index;
    uint16_t write_index = opus_queue.write_index;
    int16_t *buf = opus_queue.buf;
    
    while(read_index != write_index) {
        opus_encode_buf[opus_encode_buf_index++] = buf[read_index++];
        if(read_index >= MONO_OPUS_PACKET_SIZE) {
            read_index = 0;
        }
        if(opus_encode_buf_index >= MONO_16kHz_20ms_size) {
            opus_encode_buf_index = 0;
            opus_queue.read_index = read_index;
            return MONO_16kHz_20ms_size;
        }
    }
    opus_queue.read_index = read_index;
    return -1;
}

void handle_opus() {
    int size = pop_opus_stereo();
    if(size > 0) {
        int packet_len = audio_codec_encode(opus_encode_buf, opus_decode_packet, MONO_16kHz_20ms_size);
        //if(packet_len > 0) {
        //        
        //        
        //}

            uint16_t write_index = pcm_queue.write_index;
            int16_t *buf = pcm_queue.buf;

            int solt = 0;
            for(int i=0; i<size; i++) {
                buf[write_index+solt] = opus_encode_buf[i];
                write_index += 2;
                if(write_index>=STEREO_HALF_FRAME_SIZE) {
                    push_i2s_stereo(&i2s1_stereo_queue, buf);
                    write_index = 0;
                    pcm_queue.write_index = write_index;
                }
            }

            pcm_queue.write_index = write_index;

    }
}