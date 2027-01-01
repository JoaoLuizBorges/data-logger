#ifndef SPI_H
#define SPI_H

#include <stdint.h>

#define SD_BLOCK_SIZE 512U

typedef enum {

    SD_OK = 0,
    SD_ERROR,
    SD_TIMEOUT,
    SD_NOT_READY

} SD_Status_t;

SD_Status_t SD_Init(void);
SD_Status_t SD_ReadBlocks(
    uint8_t *buffer,
    uint32_t sector,
    uint32_t count
);
SD_Status_t SD_WriteBlocks(
    const uint8_t *buffer,
    uint32_t sector,
    uint32_t count
);
void SD_Select(void);
void SD_Deselect(void);
uint8_t SD_IsReady(void);

#endif // SPI_H
