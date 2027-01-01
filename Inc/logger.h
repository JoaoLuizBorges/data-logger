#ifndef LOGGER_H
#define LOGGER_H

#include <stdint.h>


uint8_t Logger_Open(void);


uint8_t Logger_Write(
    const char *line
);


void Logger_Close(void);

#endif // LOGGER_H
