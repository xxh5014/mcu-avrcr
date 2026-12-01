
#include "audio_fifo.h"
#include "stm32h7xx.h"

void AudioFIFO_Init(AudioFIFO *fifo) {
    fifo->write_seq = 0;
    fifo->read_seq = 0;
}

/* ISR：获取空闲缓冲区 */
int16_t *AudioFIFO_GetWriteBuffer(AudioFIFO *fifo) {
    uint32_t w = fifo->write_seq;
    uint32_t r = fifo->read_seq;

    if ((uint32_t)(w - r) >= AUDIO_FIFO_COUNT)
    {
        return 0;
    }

    return fifo->buffer[w % AUDIO_FIFO_COUNT];
}

/* ISR：提交写入 */
void AudioFIFO_CommitWrite(AudioFIFO *fifo) {
    uint32_t w = fifo->write_seq;

    /* 确保数据写入先于提交序号 */
    __DMB();

    fifo->write_seq = w + 1U;
}

/* 任务：获取最早写入的缓冲区 */
const int16_t *AudioFIFO_GetReadBuffer(AudioFIFO *fifo) {
    uint32_t r = fifo->read_seq;
    uint32_t w = fifo->write_seq;

    if (r == w)
    {
        return 0;
    }

    /* 确保先观察到提交，再读取数据 */
    __DMB();

    return fifo->buffer[r % AUDIO_FIFO_COUNT];
}

/* 任务：释放读取完成的缓冲区 */
void AudioFIFO_ReleaseRead(AudioFIFO *fifo) {
    uint32_t r = fifo->read_seq;

    /* 确保读取完成后再释放 */
    __DMB();

    fifo->read_seq = r + 1U;
}
