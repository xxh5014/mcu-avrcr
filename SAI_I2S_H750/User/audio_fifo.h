
#ifndef __AUDIO_FIFO_H__
#define __AUDIO_FIFO_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include "main.h"

#define AUDIO_FIFO_COUNT  3U
#define AUDIO_FIFO_SIZE   3200U

typedef struct
{
    /* 32 字节对齐，方便 H750 Cache 管理 */
    __ALIGNED(32) int16_t buffer[AUDIO_FIFO_COUNT][AUDIO_FIFO_SIZE];

    /* 生产者写序号 */
    volatile uint32_t write_seq;

    /* 消费者读序号 */
    volatile uint32_t read_seq;

} AudioFIFO;

/* 初始化 */
void AudioFIFO_Init(AudioFIFO *fifo);

/* 获取空闲缓冲区，生产者调用 */
int16_t *AudioFIFO_GetWriteBuffer(AudioFIFO *fifo);

/* 提交写入，生产者调用 */
void AudioFIFO_CommitWrite(AudioFIFO *fifo);

/* 获取最早写入的缓冲区，消费者调用 */
const int16_t *AudioFIFO_GetReadBuffer(AudioFIFO *fifo);

/* 释放读取完成的缓冲区，消费者调用 */
void AudioFIFO_ReleaseRead(AudioFIFO *fifo);



#ifdef __cplusplus
}
#endif

#endif