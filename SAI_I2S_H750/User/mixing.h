#ifndef USER_MIXING_H
#define USER_MIXING_H

#include <stdint.h>
#include "voice.h"

#ifdef __cplusplus
extern "C" {
#endif

/* 背景音频 PCM 的声道布局。立体声数据按 L、R、L、R 顺序交错。 */
typedef enum
{
    MIXING_BACKGROUND_MONO = 1,
    MIXING_BACKGROUND_STEREO = 2
} Mixing_BackgroundChannels;

typedef enum
{
    MIXING_OK = 0,
    MIXING_INVALID_ARGUMENT
} Mixing_Status;


#define MIXING_QUEUE_CNT     3
typedef struct MIXING_QUEUE_STRUCT {
    int16_t buf[MIXING_QUEUE_CNT][MONO_HALF_FRAME_SIZE]; // 音频样本数据
    uint8_t read_index; // 读取索引
    uint8_t write_index; // 写入索引
} MIXING_QUEUE_STRUCT;

extern volatile MIXING_QUEUE_STRUCT mixing_mono_queue_1;
extern volatile MIXING_QUEUE_STRUCT mixing_mono_queue_2;
void mixing_push_to_queue(volatile MIXING_QUEUE_STRUCT *queue, volatile int16_t *stereo_buf, uint8_t stereo_slot);
void handle_mixing();

#ifdef __cplusplus
}
#endif

#endif /* USER_MIXING_H */