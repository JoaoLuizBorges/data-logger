#ifndef GNSS_H
#define GNSS_H

#include <stdint.h>
#include <stdbool.h>

#define GNSS_RX_SIZE       512
#define GNSS_SENTENCE_SIZE 128

typedef struct gnss_data_t {
	double latitude;
	double longitude;
	float altitude;
	float hdop;
	float speed;
	uint8_t satellites;
	uint8_t fix;
	uint8_t day;
	uint8_t month;
	uint8_t year;
	uint8_t hour;
	uint8_t minute;
	uint8_t second;
	uint16_t millisecond;

	bool valid;
} gnss_data_t;

void gnss_init(void);

void gnss_print(gnss_data_t *data);

void gnss_process(void);

void gnss_get_data(gnss_data_t *data);

#endif // GNSS_H
