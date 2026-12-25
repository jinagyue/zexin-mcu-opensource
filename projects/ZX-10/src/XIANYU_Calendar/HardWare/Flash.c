#include "Flash.h"
#include "OLED_Menue.h"

#define FLASH_STORAGE_ADDRESS 0x0801FC00

void Flash_SaveEvents(void)
{
    HAL_FLASH_Unlock();

    FLASH_EraseInitTypeDef EraseInitStruct;
    uint32_t PageError;

    EraseInitStruct.TypeErase = FLASH_TYPEERASE_PAGES;
    EraseInitStruct.PageAddress = FLASH_STORAGE_ADDRESS;
    EraseInitStruct.NbPages = 1;

    if (HAL_FLASHEx_Erase(&EraseInitStruct, &PageError) != HAL_OK)
    {
        // Error handling
    }

    for (int i = 0; i < num_events; i++)
    {
        uint32_t address = FLASH_STORAGE_ADDRESS + i * sizeof(CountdownEvent);
        HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, address, (uint64_t)&events[i]);
    }

    HAL_FLASH_Lock();
}

void Flash_LoadEvents(void)
{
    for (int i = 0; i < num_events; i++)
    {
        uint32_t address = FLASH_STORAGE_ADDRESS + i * sizeof(CountdownEvent);
        events[i] = *(CountdownEvent *)address;
    }
}