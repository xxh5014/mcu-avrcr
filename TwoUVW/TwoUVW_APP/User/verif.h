#ifndef __VERIF_H__
#define __VERIF_H__

#include "stdint.h"
#ifdef __cplusplus
extern "C" {
#endif

extern unsigned short Cal_CRC16(unsigned char *data, unsigned int size);
extern uint8_t protocol_calulate_cs(uint8_t * msg, uint32_t msg_length);

#ifdef __cplusplus
}
#endif

#endif /* __VERIF_H__ */

