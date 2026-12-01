#include "stm32f1xx_hal.h"
#include "flash.h"

//#define PAGE_START_ADDRESS 0x801FC00
//paramSizeKb 程序大小
//data 准备写入数据
//len 大小
bool flashEaseWriteData(int start_page, uint32_t *data, size_t len) {
    HAL_FLASH_Unlock();//解锁flash
    //准备擦除整页,写入前需要擦除
    FLASH_EraseInitTypeDef f;
    f.TypeErase = FLASH_TYPEERASE_PAGES;//页擦除
    f.PageAddress = PAGE_START_ADDRESS + (1024 * start_page);//擦除页地址
    f.NbPages = 1;//擦除1页

    uint32_t PageError = 0;
    HAL_FLASHEx_Erase(&f, &PageError);//擦除PageError == 0xFFFFFFFF表示成功
    if(PageError != 0xFFFFFFFF) {
        return false;
    }
    //开始写数据
    uint32_t startAddressIndex = PAGE_START_ADDRESS + (1024 * start_page);
    //startAddressIndex += 8,写入位置，每次+8是因为存储的类型是uint64_t,占用64bit,8字节
    for(int i = 0 ; i < len;  i++, startAddressIndex+=4) {
        //写入数据
        HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, startAddressIndex, data[i]);
    }
    //重新上锁
    HAL_FLASH_Lock();
    return true;
}

bool flash_ease_1kb(uint32_t start_address, uint32_t page_cnt)
{
    FLASH_EraseInitTypeDef erase;
    uint32_t PageError;
    HAL_StatusTypeDef status;

    HAL_FLASH_Unlock();

    erase.TypeErase = FLASH_TYPEERASE_PAGES;
    erase.NbPages   = 1;

    for(uint32_t i = 0; i < page_cnt; i++)
    {
        erase.PageAddress = start_address + i * 1024;
        PageError = 0xFFFFFFFF;

        status = HAL_FLASHEx_Erase(&erase, &PageError);
        if(status != HAL_OK || PageError != 0xFFFFFFFF)
        {
            HAL_FLASH_Lock();
            return false;
        }
    }

    HAL_FLASH_Lock();
    return true;
}

bool flash_write_halfword(int start_address, uint16_t *data, size_t len) {
    HAL_FLASH_Unlock();
    for(int i = 0 ; i < len;  i++, start_address+=2) {
        if(HAL_FLASH_Program(FLASH_TYPEPROGRAM_HALFWORD, start_address, data[i]) != HAL_OK) {
					HAL_FLASH_Lock();
					return false;
				}
    }
    HAL_FLASH_Lock();
    return true;
}
//读取数据
//paramSizeKb 程序大小
//data 读入数据
//len 读入数据长度
void flash_read_u32_data(int start_page, uint32_t *data, size_t len) {
    uint32_t startAddressIndex = PAGE_START_ADDRESS + (1024 * start_page);
    for(int i = 0; i < len; i++, startAddressIndex+=4){
        data[i] = *(__IO uint32_t*)(startAddressIndex);
    }
}
void flash_read_u16_data(int start_address, uint16_t *data, size_t len) {
    for(int i = 0; i < len; i++, start_address+=2){
        data[i] = *(__IO uint16_t*)(start_address);
    }
}