#include "verif.h"
unsigned short UpdateCRC16(unsigned short crcIn, unsigned char byte) {
    unsigned int crc = crcIn;
    unsigned int in = byte | 0x100;
    do {
        crc <<= 1;
        in <<= 1;
        if (in & 0x100)
            ++crc;
        if (crc & 0x10000)
            crc ^= 0x1021;
    } while (!(in & 0x10000));
    return crc & 0xffffu;
}//sprintf(debugBuf, "tmp2:%d tmp:%d\r\n", tmp2, tmp);
unsigned short Cal_CRC16(unsigned char *data, unsigned int size) {
    unsigned int crc = 0;
    const unsigned char *dataEnd = data + size;
    while (data < dataEnd)
        crc = UpdateCRC16(crc, *data++);

    crc = UpdateCRC16(crc, 0);
    crc = UpdateCRC16(crc, 0);
    return crc & 0xffffu;
}

uint8_t protocol_calulate_cs(uint8_t * msg, uint32_t msg_length) {
	uint32_t i;
	uint8_t cs = 0;

	for(i = 0; i < msg_length; i++)
		cs += msg[i];

	return (uint8_t)(~cs + 1);
}