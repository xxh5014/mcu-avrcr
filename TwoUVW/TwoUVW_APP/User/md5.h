#ifndef _MD5_H_
#define _MD5_H_

#include <stdint.h>

#define MD5_CHECKSUM_LEN 16

typedef struct {
    uint32_t state[4];
    uint32_t count[2];
    uint8_t  buffer[64];
} MD5_CTX;

void MD5_Init(MD5_CTX *context);
void MD5_Update(MD5_CTX *context, const uint8_t *input, uint32_t len);
void MD5_Final(uint8_t digest[16], MD5_CTX *context);
int32_t obtain_md5_checksum(uint8_t data_buf[], uint32_t data_len, uint8_t md5_buf[]);
#endif
