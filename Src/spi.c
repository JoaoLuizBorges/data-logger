
#include <stdint.h>
#include <stdio.h>
#include "spi.h"
#include "main.h"

extern SPI_HandleTypeDef hspi1;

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

static uint8_t sd_is_sdhc = 0;

static uint8_t SD_SPI_TxRx(uint8_t data) {

    uint8_t rx;

    HAL_SPI_TransmitReceive(
        &hspi1,
        &data,
        &rx,
        1,
        100
    );

    return rx;
}

static void SD_SPI_Clock(uint32_t count) {

    for(uint32_t i = 0; i < count; i++) {

    	uint8_t rx = SD_SPI_TxRx(0xFF);

        printf("SD: clock RX[%lu] = 0x%02X\r\n", i, rx);
    }
}

void SD_Select(void) {

    HAL_GPIO_WritePin(
        SD_CS_GPIO_Port,
        SD_CS_Pin,
        GPIO_PIN_RESET
    );
}

void SD_Deselect(void) {

    HAL_GPIO_WritePin(
        SD_CS_GPIO_Port,
        SD_CS_Pin,
        GPIO_PIN_SET
    );

    SD_SPI_TxRx(0xFF);
}

static uint8_t SD_WaitReady(uint32_t timeout) {

    uint32_t start = HAL_GetTick();

    while((HAL_GetTick() - start) < timeout)  {

        if(SD_SPI_TxRx(0xFF) == 0xFF) {
            return 1;
        }
    }

    return 0;
}

uint8_t SD_SendCommand(
    uint8_t cmd,
    uint32_t arg,
    uint8_t crc
)
{
    uint8_t response;

    SD_SPI_TxRx(0xFF);

	SD_SPI_TxRx(0x40 | cmd);

	SD_SPI_TxRx((uint8_t)(arg >> 24));

	SD_SPI_TxRx((uint8_t)(arg >> 16));

	SD_SPI_TxRx((uint8_t)(arg >> 8));

	SD_SPI_TxRx((uint8_t)arg);

	SD_SPI_TxRx(crc);

    /* Espera R1 */
	for(uint8_t i = 0; i < 10; i++) {

	    response = SD_SPI_TxRx(0xFF);

	    if((response & 0x80) == 0) {
	        return response;
	    }
	}

    return 0xFF;
}

SD_Status_t SD_Init(void)
{

    uint8_t response;
    uint8_t ocr[4];

    SD_Deselect();

    SD_SPI_Clock(10);

    /* CMD0 */
    SD_Select();

    response = SD_SendCommand(CMD0, 0, 0x95);

    if(response != SD_R1_IDLE_STATE) {
        SD_Deselect();
        return SD_ERROR;
    }

    SD_Deselect();
    /* CMD8 */

    SD_Select();

    response = SD_SendCommand(CMD8, 0x000001AA, 0x87);

    if(response == SD_R1_IDLE_STATE) {

        ocr[0] = SD_SPI_TxRx(0xFF);
        ocr[1] = SD_SPI_TxRx(0xFF);
        ocr[2] = SD_SPI_TxRx(0xFF);
        ocr[3] = SD_SPI_TxRx(0xFF);

        SD_Deselect();

        if(ocr[2] != 0x01 || ocr[3] != 0xAA) {
            return SD_ERROR;
        }


        uint32_t start = HAL_GetTick();

        do {

            SD_Select();

            response = SD_SendCommand(CMD55, 0, 0x01);

            SD_Deselect();

            SD_Select();

            response = SD_SendCommand(ACMD41, 0x40000000, 0x01);

            SD_Deselect();

            if(response == SD_R1_READY) {
                break;
            }

        } while((HAL_GetTick() - start) < 1000);

        if(response != SD_R1_READY) {
            return SD_TIMEOUT;
        }

        /* CMD58 */
        SD_Select();

        response = SD_SendCommand(CMD58, 0, 0x01);

        if(response != SD_R1_READY) {
            SD_Deselect();
            return SD_ERROR;
        }

        ocr[0] = SD_SPI_TxRx(0xFF);
        ocr[1] = SD_SPI_TxRx(0xFF);
        ocr[2] = SD_SPI_TxRx(0xFF);
        ocr[3] = SD_SPI_TxRx(0xFF);

        SD_Deselect();

        if(ocr[0] & 0x40) {
            sd_is_sdhc = 1;
        } else {
            sd_is_sdhc = 0;
        }

    } else {

        SD_Deselect();

        sd_is_sdhc = 0;

        uint32_t start = HAL_GetTick();

        do {
            SD_Select();

            response = SD_SendCommand(CMD55, 0, 0x01);

            SD_Deselect();

            SD_Select();

            response = SD_SendCommand(ACMD41, 0, 0x01);

            SD_Deselect();

            if(response == SD_R1_READY) {
                break;
            }

        } while((HAL_GetTick() - start) < 1000);

        if(response != SD_R1_READY) {
            return SD_TIMEOUT;
        }

        SD_Select();

        response = SD_SendCommand(CMD16, 512, 0x01);

        SD_Deselect();

        if(response != SD_R1_READY) {
            return SD_ERROR;
        }
    }

    return SD_OK;
}

static uint32_t SD_GetAddress(uint32_t sector) {

    if(sd_is_sdhc) {
        return sector;

    } else {
        return sector * SD_BLOCK_SIZE;
    }
}

SD_Status_t SD_ReadBlocks(uint8_t *buffer, uint32_t sector, uint32_t count) {

    uint32_t address;
    uint8_t response;

    if(buffer == NULL || count == 0) {
        return SD_ERROR;
    }

    address = SD_GetAddress(sector);

    while(count--) {

        SD_Select();

        response = SD_SendCommand(CMD17, address, 0x01);

        if(response != SD_R1_READY) {
            SD_Deselect();
            return SD_ERROR;
        }

        uint32_t start = HAL_GetTick();

        do {
            response = SD_SPI_TxRx(0xFF);

            if(response == SD_START_BLOCK_TOKEN) {
                break;
            }

        } while((HAL_GetTick() - start) < 200);


        if(response != SD_START_BLOCK_TOKEN) {
            SD_Deselect();
            return SD_TIMEOUT;
        }

        for(uint32_t i = 0; i < SD_BLOCK_SIZE; i++) {
            buffer[i] = SD_SPI_TxRx(0xFF);
        }

        SD_SPI_TxRx(0xFF);
        SD_SPI_TxRx(0xFF);

        SD_Deselect();

        buffer += SD_BLOCK_SIZE;

        if(sd_is_sdhc) {
            address++;
        }else{
            address += SD_BLOCK_SIZE;
        }
    }
    return SD_OK;
}

SD_Status_t SD_WriteBlocks(const uint8_t *buffer, uint32_t sector, uint32_t count) {

    uint32_t address;
    uint8_t response;


    if(buffer == NULL || count == 0) {
        return SD_ERROR;
    }

    address = SD_GetAddress(sector);

    while(count--) {

        SD_Select();

        /*
         * CMD24 = WRITE_SINGLE_BLOCK
         */
        response = SD_SendCommand(CMD24, address, 0x01);

        if(response != SD_R1_READY) {
            SD_Deselect();
            return SD_ERROR;
        }

        SD_SPI_TxRx(0xFF);

        SD_SPI_TxRx(SD_START_WRITE_TOKEN);

        for(uint32_t i = 0; i < SD_BLOCK_SIZE; i++)
        {
            SD_SPI_TxRx(buffer[i]);
        }

        SD_SPI_TxRx(0xFF);
        SD_SPI_TxRx(0xFF);

        response = SD_SPI_TxRx(0xFF);

        if((response & 0x1F) != 0x05) {
            SD_Deselect();
            return SD_ERROR;
        }

        if(!SD_WaitReady(500)) {
            SD_Deselect();
            return SD_TIMEOUT;
        }

        SD_Deselect();

        buffer += SD_BLOCK_SIZE;

        if(sd_is_sdhc) {
            address++;
        } else {
            address += SD_BLOCK_SIZE;
        }
    }
    return SD_OK;
}

uint8_t SD_IsReady(void) {

    SD_Select();

    uint8_t ready = SD_WaitReady(100);

    SD_Deselect();

    return ready;
}
