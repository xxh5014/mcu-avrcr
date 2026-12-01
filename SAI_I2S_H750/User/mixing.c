#include "mixing.h"

#include <limits.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include "embedfire.h"
#include "i2s.h"

#define MIXING_MAX_GAIN 2.0f

volatile MIXING_QUEUE_STRUCT mixing_mono_queue_1;
volatile MIXING_QUEUE_STRUCT mixing_mono_queue_2;

void mixing_push_to_queue(volatile MIXING_QUEUE_STRUCT *queue, volatile int16_t *stereo_buf, uint8_t stereo_slot) {
  volatile uint8_t write_index = queue->write_index;
  volatile int16_t *buf = queue->buf[write_index];
  for(int i=0, n=0; i<STEREO_HALF_FRAME_SIZE; i+=2, n++) {
    buf[n] = stereo_buf[i + stereo_slot];
  }
  __DMB();
  
  write_index++;
  if(write_index>=MIXING_QUEUE_CNT) 
    write_index = 0;
  queue->write_index = write_index;
}

void handle_mixing() {
    volatile uint8_t m1_read_index = mixing_mono_queue_1.read_index;
    if(m1_read_index != mixing_mono_queue_1.write_index) {
        volatile uint8_t m2_read_index = mixing_mono_queue_2.read_index;
        if(m2_read_index != mixing_mono_queue_2.write_index) {
            volatile int16_t *mono1 = mixing_mono_queue_1.buf[m1_read_index];
            volatile int16_t *mono2 = mixing_mono_queue_2.buf[m2_read_index];
            volatile int16_t output_stereo[STEREO_HALF_FRAME_SIZE];
            //mixing_stereo(mixing_mono_queue_1.buf[m1_read_index], 0, mixing_mono_queue_2.buf[m2_read_index], output_stereo, 0, STEREO_HALF_FRAME_SIZE, MIXING_MAX_GAIN);
            for(int i=0,n=0; i<STEREO_HALF_FRAME_SIZE; i+=2, n++) {
                output_stereo[i] = mono1[n] + mono2[n];
                //output_stereo[i] <<= 2;
            }
            push_i2s_stereo(&i2s1_stereo_queue, output_stereo);

            m1_read_index++;
            if(m1_read_index>=MIXING_QUEUE_CNT)
                m1_read_index = 0;
            mixing_mono_queue_1.read_index = m1_read_index;

            m2_read_index++;
            if(m2_read_index>=MIXING_QUEUE_CNT)
                m2_read_index = 0;
            mixing_mono_queue_2.read_index = m2_read_index;
        }
    }

}

/*

#include "mixing.h"

Mixing_Status status = Mixing_MixMicWithBackground(
    mic_block,                         // 800 个麦克风采样
    background_stereo_block,           // 立体声背景：每帧 L、R 两个采样
    tx_free_half,                      // 输出：对应的空闲 I2S 半缓冲区
    800,                               // 帧数，不是立体声采样总数
    MIXING_BACKGROUND_STEREO,
    0.8f,                              // 麦克风音量
    0.25f                              // 背景音量：原幅度的四分之一
);
*/