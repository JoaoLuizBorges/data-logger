#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "spi.h"
#include "main.h"
#include "stm32f4xx_hal_conf.h"

extern SPI_HandleTypeDef hspi1;
static uint8_t sd_is_sdhc = 0;
static uint8_t sd_dma_rx[SD_DMA_TX_SIZE];
volatile uint8_t sd_dma_done = 0;
volatile HAL_StatusTypeDef sd_dma_status = HAL_ERROR;

static uint8_t SD_SPI_TxRx(uint8_t data)
{
    uint8_t rx = 0xAA;

    HAL_SPI_TransmitReceive(
        &hspi1,
        &data,
        &rx,
        1,
        100
    );

//    printf("SPI TX=0x%02X RX=0x%02X HAL=%d\r\n",
//           data,
//           rx,
//           status);

    return rx;
}

static HAL_StatusTypeDef SD_SPI_TxRx_DMA(const uint8_t *tx, uint8_t *rx, uint16_t size) {

    sd_dma_done = 0;

    sd_dma_status = HAL_SPI_TransmitReceive_DMA(
        &hspi1,
        (uint8_t *)tx,
        rx,
        size
    );

//    printf(
//        "SD: DMA start status=%d SPI state=%d error=0x%08lX\r\n",
//        sd_dma_status,
//        HAL_SPI_GetState(&hspi1),
//        hspi1.ErrorCode
//    );
//
//    printf(
//        "SD: hdmarx=%p hdmatx=%p\r\n",
//        hspi1.hdmarx,
//        hspi1.hdmatx
//    );

    if(sd_dma_status != HAL_OK) {
        return sd_dma_status;
    }

    uint32_t start = HAL_GetTick();

    while(!sd_dma_done) {

    	if((HAL_GetTick() - start) >= 100)
    	    {
    	        printf("SD: DMA timeout\r\n");

    	        HAL_SPI_DMAStop(&hspi1);

    	        sd_dma_done = 1;
    	        sd_dma_status = HAL_TIMEOUT;

    	        return HAL_TIMEOUT;
    	    }
    }

    return sd_dma_status;
}

static void SD_SPI_Clock(uint32_t count) {

    for(uint32_t i = 0; i < count; i++) {

    	SD_SPI_TxRx(0xFF);

//        printf("SD: clock RX[%lu] = 0x%02X\r\n", i, rx);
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

    while((HAL_GetTick() - start) < timeout) {
        if(SD_SPI_TxRx(0xFF) == 0xFF) {
            // Garante clocks extras de sincronização do barramento
            SD_SPI_TxRx(0xFF);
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

    // Garante 8 clocks com a linha SPI limpa antes de enviar qualquer comando
    SD_SPI_TxRx(0xFF);

    SD_SPI_TxRx(0x40 | cmd);
    SD_SPI_TxRx((uint8_t)(arg >> 24));
    SD_SPI_TxRx((uint8_t)(arg >> 16));
    SD_SPI_TxRx((uint8_t)(arg >> 8));
    SD_SPI_TxRx((uint8_t)arg);
    SD_SPI_TxRx(crc);

    /* Espera R1 (byte com bit mais significativo em 0) */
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

//    printf("CMD0 response: 0x%02X\r\n", response);

    if(response != SD_R1_IDLE_STATE) {
        SD_Deselect();
        return SD_ERROR;
    }

    SD_Deselect();
    /* CMD8 */

    SD_Select();

    response = SD_SendCommand(CMD8, 0x000001AA, 0x87);

//    printf("CMD8 response: 0x%02X\r\n", response);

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
//            printf("CMD55 response: 0x%02X\r\n", response);

            SD_Deselect();

            SD_Select();

            response = SD_SendCommand(ACMD41, 0x40000000, 0x01);
//            printf("ACMD41 response: 0x%02X\r\n", response);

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
//        printf("CMD58 response: 0x%02X\r\n", response);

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

    if(buffer == NULL || count == 0) return SD_ERROR;

    address = SD_GetAddress(sector);

    while(count--) {
        SD_Select();

        response = SD_SendCommand(CMD24, address, 0x01);

        if(response != SD_R1_READY) {
            printf("SD_ERR: CMD24 recusado! Resposta: 0x%02X no setor %lu\r\n", response, address);
            SD_Deselect();
            return SD_ERROR;
        }

        SD_SPI_TxRx(0xFF);
        SD_SPI_TxRx(SD_START_WRITE_TOKEN);

        for(uint32_t i = 0; i < SD_BLOCK_SIZE; i++) {
            SD_SPI_TxRx(buffer[i]);
        }

        SD_SPI_TxRx(0xFF);
        SD_SPI_TxRx(0xFF);

        response = SD_SPI_TxRx(0xFF);

        if((response & 0x1F) != 0x05) {
            printf("SD_ERR: Dados Rejeitados pelo Cartao! Data Response: 0x%02X\r\n", response);
            SD_Deselect();
            SD_SPI_TxRx(0xFF);
            return SD_ERROR;
        }

        if(!SD_WaitReady(2000)) {
            printf("SD_ERR: Timeout no Busy State (Cartao nao finalizou a escrita)\r\n");
            SD_Deselect();
            return SD_TIMEOUT;
        }

        SD_Deselect();
        SD_SPI_TxRx(0xFF);

        if(sd_is_sdhc) address++;
        else address += SD_BLOCK_SIZE;
        buffer += SD_BLOCK_SIZE;
    }
    return SD_OK;
}

//SD_Status_t SD_WriteBlocks(const uint8_t *buffer, uint32_t sector, uint32_t count) {
//
//    uint32_t address;
//    uint8_t response;
//
//
//    if(buffer == NULL || count == 0) {
//        return SD_ERROR;
//    }
//
//    address = SD_GetAddress(sector);
//
//    while(count--) {
//
//        SD_Select();
//
//        /*
//         * CMD24 = WRITE_SINGLE_BLOCK
//         */
//        response = SD_SendCommand(CMD24, address, 0x01);
//
//        if(response != SD_R1_READY) {
//            SD_Deselect();
//            return SD_ERROR;
//        }
//
//        SD_SPI_TxRx(0xFF);
//
//        SD_SPI_TxRx(SD_START_WRITE_TOKEN);
//
//        for(uint32_t i = 0; i < SD_BLOCK_SIZE; i++)
//        {
//            SD_SPI_TxRx(buffer[i]);
//        }
//
//        SD_SPI_TxRx(0xFF);
//        SD_SPI_TxRx(0xFF);
//
//        response = SD_SPI_TxRx(0xFF);
//
//        if((response & 0x1F) != 0x05) {
//            SD_Deselect();
//            return SD_ERROR;
//        }
//
//        if(!SD_WaitReady(500)) {
//            SD_Deselect();
//            return SD_TIMEOUT;
//        }
//
//        SD_Deselect();
//
//        buffer += SD_BLOCK_SIZE;
//
//        if(sd_is_sdhc) {
//            address++;
//        } else {
//            address += SD_BLOCK_SIZE;
//        }
//    }
//    return SD_OK;
//}

//SD_Status_t SD_WriteBlocks(const uint8_t *buff, uint32_t sector, uint32_t count) {
//
//    if(buff == NULL || count == 0)
//    {
//        return SD_ERROR;
//    }
//
//    for(uint32_t block = 0; block < count; block++)
//    {
//        uint32_t address;
//
//        /*
//         * SDHC/SDXC:
//         * endereço = número do setor.
//         */
//        if(sd_is_sdhc)
//        {
//            address = sector + block;
//        }
//        /*
//         * SDSC:
//         * endereço = endereço em bytes.
//         */
//        else
//        {
//            address = (sector + block) * SD_BLOCK_SIZE;
//        }
//
//        /*
//         * Seleciona o cartão.
//         */
//        SD_Select();
//
//        /*
//         * CMD24 = WRITE_SINGLE_BLOCK
//         */
//        uint8_t response = SD_SendCommand(
//            CMD24,
//            address,
//            0x01
//        );
//
//        if(response != SD_R1_READY)
//        {
//            printf(
//                "SD: CMD24 erro 0x%02X\r\n",
//                response
//            );
//
//            SD_Deselect();
//
//            return SD_ERROR;
//        }
//
//        /*
//         * Um clock adicional antes do data token.
//         */
//        SD_SPI_TxRx(0xFF);
//
//        /*
//         * Buffer enviado pelo DMA:
//         *
//         * [0]             = 0xFE
//         * [1 ... 512]     = dados
//         * [513]           = CRC
//         * [514]           = CRC
//         */
//        static uint8_t tx_buffer[SD_DMA_TX_SIZE];
//
//        tx_buffer[0] = SD_START_WRITE_TOKEN;
//
//        memcpy(
//            &tx_buffer[1],
//            &buff[block * SD_BLOCK_SIZE],
//            SD_BLOCK_SIZE
//        );
//
//        /*
//         * Como estamos em SPI mode e não estamos
//         * usando CRC real para o bloco:
//         */
//        tx_buffer[SD_BLOCK_SIZE + 1] = 0xFF;
//        tx_buffer[SD_BLOCK_SIZE + 2] = 0xFF;
//
////        printf(
////            "SD: DMA write sector=%lu\r\n",
////            sector + block
////        );
//
//        /*
//         * Transfere:
//         *
//         * FE + 512 bytes + FF + FF
//         *
//         * via DMA.
//         */
//        HAL_StatusTypeDef dma_status =
//            SD_SPI_TxRx_DMA(
//                tx_buffer,
//                sd_dma_rx,
//                SD_DMA_TX_SIZE
//            );
//
//        if(dma_status != HAL_OK)
//        {
//            printf(
//                "SD: DMA write error=%d\r\n",
//                dma_status
//            );
//
//            SD_Deselect();
//
//            return SD_ERROR;
//        }
//
//        /*
//         * O cartão responde ao bloco escrito
//         * no próximo byte.
//         */
//        response = SD_SPI_TxRx(0xFF);
//
////        printf(
////            "SD: DATA RESPONSE=0x%02X\r\n",
////            response
////        );
//
//        /*
//         * 01001 = data accepted
//         */
//        if((response & 0x1F) != 0x05)
//        {
//            printf(
//                "SD: data rejeitado 0x%02X\r\n",
//                response
//            );
//
//            SD_Deselect();
//
//            return SD_ERROR;
//        }
//
//        /*
//         * Agora o cartão está gravando internamente.
//         *
//         * MISO:
//         *
//         * 00 = BUSY
//         * FF = READY
//         */
//        if(!SD_WaitReady(200))
//        {
//            printf(
//                "SD: write busy timeout\r\n"
//            );
//
//            SD_Deselect();
//
//            return SD_TIMEOUT;
//        }
//
//        /*
//         * Finaliza transação.
//         */
//        SD_Deselect();
//
////        printf(
////            "SD: sector %lu written\r\n",
////            sector + block
////        );
//    }
//
//    return SD_OK;
//}

uint8_t SD_IsReady(void) {

    SD_Select();

    uint8_t ready = SD_WaitReady(100);

    SD_Deselect();

    return ready;
}

void HAL_SPI_TxRxCpltCallback(SPI_HandleTypeDef *hspi) {

    if(hspi->Instance == SPI1) {
        sd_dma_status = HAL_OK;
        sd_dma_done = 1;
    }
}

void HAL_SPI_ErrorCallback(SPI_HandleTypeDef *hspi) {

    if(hspi->Instance == SPI1){

//        printf(
//            "SD: SPI DMA error, ErrorCode=0x%08lX\r\n",
//            hspi->ErrorCode
//        );

        sd_dma_status = HAL_ERROR;
        sd_dma_done = 1;
    }
}
