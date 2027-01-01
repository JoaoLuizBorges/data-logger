#include "fatfs.h"
#include <stdio.h>
#include <string.h>

#include "logger.h"

static FIL log_file;
static uint8_t logger_opened = 0;
static uint16_t sync_counter = 0;

uint8_t Logger_Open(void)
{
    FRESULT result;

    /*
     * Força a limpeza/desmontagem de qualquer montagem anterior corrompida
     * antes de tentar montar novamente.
     */
    Logger_Close();

    printf("LOGGER: montando SD...\r\n");

    result = f_mount(
        &USERFatFS,
        (TCHAR const*)USERPath,
        1
    );

    printf("LOGGER: f_mount = %d\r\n", result);

    if(result != FR_OK)
    {
        return 0;
    }

    printf("LOGGER: SD montado\r\n");

    result = f_open(
        &log_file,
        "ROBOT.TXT",
        FA_WRITE | FA_OPEN_ALWAYS
    );

    printf("LOGGER: f_open = %d\r\n", result);

    if(result != FR_OK)
    {
        Logger_Close();
        return 0;
    }

    /* Vai para o final do arquivo */
    f_lseek(
        &log_file,
        f_size(&log_file)
    );

    /* Se o arquivo acabou de ser criado, escreve o cabeçalho */
    if(f_size(&log_file) == 0)
    {
        const char *header =
            "timestamp,latitude,longitude,"
            "altitude,status\r\n";

        UINT written;

        result = f_write(
            &log_file,
            header,
            strlen(header),
            &written
        );

        if(result != FR_OK || written != strlen(header))
        {
            Logger_Close();
            return 0;
        }

        printf("LOGGER: arquivo aberto e cabecalho escrito\r\n");
    }

    logger_opened = 1;

    return 1;
}

//uint8_t Logger_Open(void)
//{
//    FRESULT result;
//
//    printf("LOGGER: montando SD...\r\n");
//
//    result = f_mount(
//        &USERFatFS,
//        (TCHAR const*)USERPath,
//        1
//    );
//
//    printf("LOGGER: f_mount = %d\r\n", result);
//
//    if(result != FR_OK)
//    {
//        return 0;
//    }
//
//    printf("LOGGER: SD montado\r\n");
//
//    result = f_open(
//        &log_file,
//        "ROBOT.TXT",
//        FA_WRITE | FA_OPEN_ALWAYS
//    );
//
//    printf("LOGGER: f_open = %d\r\n", result);
//
//    if(result != FR_OK)
//    {
//        return 0;
//    }
//
//
//    /*
//     * Vai para o final.
//     */
//    f_lseek(
//        &log_file,
//        f_size(&log_file)
//    );
//
//
//    /*
//     * Se acabou de criar o arquivo,
//     * escreve cabeçalho.
//     */
//    if(f_size(&log_file) == 0)
//    {
//        const char *header =
//            "timestamp,latitude,longitude,"
//            "altitude,status\r\n";
//
//        UINT written;
//
//
//        result = f_write(
//            &log_file,
//            header,
//            strlen(header),
//            &written
//        );
//
//
//        if(result != FR_OK)
//        {
//            f_close(&log_file);
//
//            return 0;
//        }
//
//        printf("LOGGER: arquivo aberto\r\n");
//    }
//
//
//    logger_opened = 1;
//
//    return 1;
//}

uint8_t Logger_Write(const char *line)
{
    // Se o logger estiver fechado (devido a erro anterior), tenta reabrir
    if(!logger_opened) {
        if(!Logger_Open()) {
            // Pequena pausa para evitar chamadas contínuas se o SD foi removido
            HAL_Delay(200);
            return 0;
        }
    }

    UINT written;
    UINT len = strlen(line);

    printf("LOGGER: tentando escrever %u bytes\r\n", len);

    FRESULT result = f_write(
        &log_file,
        line,
        len,
        &written
    );

    printf("LOGGER: f_write result=%d written=%u\r\n", result, written);

    if(result != FR_OK || written != len)
    {
        printf("LOGGER: Erro de escrita. Forçando reset do driver...\r\n");
        Logger_Close();
        return 0;
    }

    // Executa f_sync a cada 10 escritas bem-sucedidas
    if(++sync_counter >= 10)
    {
        sync_counter = 0;

        result = f_sync(&log_file);
        printf("LOGGER: f_sync result=%d\r\n", result);

        if(result != FR_OK)
        {
            printf("LOGGER: Erro no f_sync. Forçando reset do driver...\r\n");
            Logger_Close();
            return 0;
        }
    }

    return 1;
}

//uint8_t Logger_Write(const char *line)
//{
//    if(!logger_opened) {
//        if(!Logger_Open()) {
//    	    return 0;
//    	}
//    }
//
//    UINT written;
//    UINT len = strlen(line);
//
//    printf("LOGGER: tentando escrever %u bytes\r\n", len);
//
//    FRESULT result = f_write(
//        &log_file,
//        line,
//        len,
//        &written
//    );
//
//   printf("LOGGER: f_write result=%d written=%u\r\n",
//           result,
//           written);
//
//    if(result != FR_OK || written != len)
//    {
//    	Logger_Close();
//        return 0;
//    }
//
//    if(++sync_counter >= 10)
//        {
//            sync_counter = 0;
//
//            FRESULT result = f_sync(&log_file);
//            printf("LOGGER: f_sync result=%d\r\n", result);
//
//            if(result != FR_OK)
//            {
//            	Logger_Close();
//                return 0;
//            }
//        }
//
////    result = f_sync(&log_file);
////
//
////
////    if(result != FR_OK)
////    {
////        return 0;
////    }
//
//    return 1;
//}

void Logger_Close(void)
{
    if(logger_opened)
    {
        f_sync(&log_file);

        f_close(&log_file);

        logger_opened = 0;
    }


    f_mount(
        NULL,
        (TCHAR const*)USERPath,
        1
    );
}


