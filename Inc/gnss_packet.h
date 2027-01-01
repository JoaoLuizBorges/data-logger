#ifndef GNSS_PACKET_H
#define GNSS_PACKET_H

#include <stdint.h>
#include <stdbool.h>

typedef struct gnss_data_t gnss_data_t;

typedef enum {
	GNSS_WAIT_START,
	GNSS_RECEIVING,
	GNSS_WAIT_LF
} gnss_parser_state_t;

typedef struct {
	gnss_parser_state_t state;
	char line[128];
	uint16_t index;
	bool frame_ready;
} gnss_parser_t;

void gnss_line_print(gnss_parser_t *p);

void gnss_parser_init(gnss_parser_t *parser);

void gnss_parser_byte(gnss_parser_t *p, uint8_t byte);

bool gnss_parse_sentence(gnss_parser_t *parser, gnss_data_t *data);

#endif // GNSS_PACKET_H
