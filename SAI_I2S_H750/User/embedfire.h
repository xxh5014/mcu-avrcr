#ifndef __EMBEDFIRE_H__
#define __EMBEDFIRE_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "stdint.h"
#include "protocol.h"

extern uint8_t handle_embedfire(PROTOCAL_STRUCT *protocol);
extern void embedfire_send_actual_val(uint8_t ch, int32_t actual_val);

#ifdef __cplusplus
}
#endif

#endif /* __EMBEDFIRE_H__ */