#include "fatfs.h"
#include <stdio.h>
#include <string.h>

#include "logger.h"

static FIL log_file;
static uint8_t logger_opened = 0;

uint8_t Logger_Open(void)
{
    FRESULT result;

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
        return 0;
    }


    /*
     * Vai para o final.
     */
    f_lseek(
        &log_file,
        f_size(&log_file)
    );


    /*
     * Se acabou de criar o arquivo,
     * escreve cabeçalho.
     */
    if(f_size(&log_file) == 0)
    {
        const char *header =
            "timestamp,latitude,longitude,"
            "satellites,status\r\n";

        UINT written;


        result = f_write(
            &log_file,
            header,
            strlen(header),
            &written
        );


        if(result != FR_OK)
        {
            f_close(&log_file);

            return 0;
        }

        printf("LOGGER: arquivo aberto\r\n");
    }


    logger_opened = 1;

    return 1;
}

uint8_t Logger_Write(const char *line)
{
    if(!logger_opened)
    {
        printf("LOGGER: arquivo nao esta aberto\r\n");
        return 0;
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

    printf("LOGGER: f_write result=%d written=%u\r\n",
           result,
           written);

    if(result != FR_OK)
    {
        return 0;
    }

    if(written != len)
    {
        printf("LOGGER: escrita incompleta\r\n");
        return 0;
    }

    result = f_sync(&log_file);

    printf("LOGGER: f_sync result=%d\r\n", result);

    if(result != FR_OK)
    {
        return 0;
    }

    return 1;
}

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


