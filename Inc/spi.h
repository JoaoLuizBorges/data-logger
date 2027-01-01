#ifndef SPI_H
#define SPI_H

#include <stdint.h>
#include "main.h"

#define SD_CS_GPIO_Port GPIOA
#define SD_CS_Pin       GPIO_PIN_4

#define CMD0    0
#define CMD8    8
#define CMD9    9
#define CMD16   16
#define CMD17   17
#define CMD24   24
#define CMD55   55
#define CMD58   58
#define ACMD41  41

#define SD_R1_IDLE_STATE       0x01
#define SD_R1_READY            0x00

#define SD_START_BLOCK_TOKEN   0xFE

#define SD_START_WRITE_TOKEN   0xFE

#define SD_BLOCK_SIZE 512U

#define SD_DMA_TX_SIZE    (SD_BLOCK_SIZE + 3)

extern volatile uint8_t sd_dma_done;
extern volatile HAL_StatusTypeDef sd_dma_status;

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
