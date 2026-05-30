#ifndef __SD_SPI_H
#define __SD_SPI_H

#include "main.h"
#include <stdio.h>

#define SD_SPI_OK          0
#define SD_SPI_ERROR       1

#define SD_BLOCK_SIZE       512U

uint8_t SD_SPI_InitCard(void);
uint8_t SD_SPI_ReadBlocks(uint8_t* buffer, uint32_t sector, uint32_t count);
uint8_t SD_SPI_WriteBlocks(const uint8_t* buffer, uint32_t sector, uint32_t count);
uint8_t SD_SPI_Sync(void);


#endif 
