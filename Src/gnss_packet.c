#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#include "gnss_packet.h"
#include "gnss.h"

void gnss_line_print(gnss_parser_t *p) {

	printf("NMEA: %s\r\n", p->line);

}

void gnss_parser_init(gnss_parser_t *parser)
{
    parser->state = GNSS_WAIT_START;
    parser->index = 0;
    parser->frame_ready = false;

    memset(
        parser->line,
        0,
        sizeof(parser->line));
}

void gnss_parser_byte(gnss_parser_t *p, uint8_t byte) {

	switch(p->state) {

		case GNSS_WAIT_START:

			if(byte == '$') {
				p->state = GNSS_RECEIVING;
				p->index = 0;
				p->line[p->index++] = byte;
			}
			break;

		case GNSS_RECEIVING:

			if(p->index < sizeof(p->line) -1) {
				p->line[p->index++] = byte;
			} else {
				p->state = GNSS_WAIT_START;
				p->index = 0;
			}

			if(byte == '\r') {
				p->state = GNSS_WAIT_LF;
			}

			break;

		case GNSS_WAIT_LF:

			if(byte == '\n') {
				p->line[p->index] = '\0';
				p->frame_ready =true;
			}

			p->state = GNSS_WAIT_START;

			break;
	}
}

static uint8_t gnss_calculate_checksum(const char *sentence) {

	uint8_t checksum = 0;

	sentence++;

	while(*sentence != '\0' &&
		  *sentence != '*') {
		checksum ^= (uint8_t)*sentence;
		sentence++;
	}

	return checksum;
}

static int gnss_ascii_to_int(char c) {

    if (c >= '0' && c <= '9')
        return c - '0';

    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;

    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;

    return -1;
}

static bool gnss_validate_checksum(const char *sentence) {

    const char *asterisk = strchr(sentence, '*');

    if (asterisk == NULL)
        return false;

    if (asterisk[1] == '\0' || asterisk[2] == '\0')
        return false;

    int high = gnss_ascii_to_int(asterisk[1]);

    int low = gnss_ascii_to_int(asterisk[2]);

    if (high < 0 || low < 0)
        return false;

    uint8_t received = (uint8_t)((high << 4) | low);

    uint8_t calculated = gnss_calculate_checksum(sentence);

    return calculated == received;

}

static bool gnss_is_gga(const char *sentence) {

    return (
        sentence[3] == 'G' &&
        sentence[4] == 'G' &&
        sentence[5] == 'A'
    );
}

static bool gnss_is_rmc(const char *sentence) {

    return (
        sentence[3] == 'R' &&
        sentence[4] == 'M' &&
        sentence[5] == 'C'
    );
}

static uint8_t gnss_split_fields(char *sentence, char *fields[], uint8_t max_fields) {

    uint8_t count = 0;

    char *start = sentence;

    /*
     * Ignora o '$'
     */
    if (*start == '$')
        start++;

    fields[count++] = start;

    while (*start != '\0' && count < max_fields) {

        if (*start == ',') {

            *start = '\0';

            fields[count++] = start + 1;
        }

        start++;
    }

    return count;
}

static double gnss_nmea_to_decimal(const char *value, char direction) {

    double coordinate = atof(value);

    int degrees = (int)(coordinate / 100.0);

    double minutes = coordinate - (degrees * 100.0);

    double decimal = degrees + (minutes / 60.0);

    if (direction == 'S' || direction == 'W') {

        decimal = -decimal;
    }

    return decimal;
}

static void gnss_parse_time(const char *time, gnss_data_t *data)
{
    if (time == NULL || strlen(time) < 6)
        return;

    data->hour =
        (time[0] - '0') * 10 +
        (time[1] - '0');

    data->minute =
        (time[2] - '0') * 10 +
        (time[3] - '0');

    data->second =
        (time[4] - '0') * 10 +
        (time[5] - '0');

    data->millisecond = 0;

    if (time[6] == '.') {
        uint16_t ms = 0;

        if (time[7] >= '0' && time[7] <= '9')
            ms += (time[7] - '0') * 100;

        if (time[8] >= '0' && time[8] <= '9')
            ms += (time[8] - '0') * 10;

        if (time[9] >= '0' && time[9] <= '9')
            ms += (time[9] - '0');

        data->millisecond = ms;
    }
}

static bool gnss_parse_gga(char *fields[], uint8_t count, gnss_data_t *data) {

    if (count < 10)
        return false;



    /*
     * Fix
     */
    data->fix = (uint8_t)atoi(fields[6]);

    /*
     * Número de satélites
     */
    data->satellites = (uint8_t)atoi(fields[7]);

    if(data->fix == 0) {
    	data->valid = false;
        return true;
    }

    /*
     * HDOP
     */
    data->hdop = (float)atof(fields[8]);

    /*
     * Altitude
     */
    data->altitude = (float)atof(fields[9]);

    /*
     * Timestamp
     */
    gnss_parse_time(fields[1], data);

    /*
	 * Latitude
	 */
	if (fields[2][0] != '\0' && fields[3][0] != '\0') {

		data->latitude = gnss_nmea_to_decimal(fields[2], fields[3][0]);
	}

	/*
	 * Longitude
	 */
	if (fields[4][0] != '\0' && fields[5][0] != '\0') {

		data->longitude =  gnss_nmea_to_decimal(fields[4], fields[5][0]);
	}

	data->valid = true;

	return true;

//    data->valid = (data->fix > 0);
//
//    return true;
}

bool gnss_parse_rmc(
    char **fields,
    uint8_t count,
    gnss_data_t *data
)
{
    if (count < 10)
        return false;

    // RMC: campo 9 = data no formato ddmmyy
    if (strlen(fields[9]) < 6)
        return false;

    data->day =
        (fields[9][0] - '0') * 10 +
        (fields[9][1] - '0');

    data->month =
        (fields[9][2] - '0') * 10 +
        (fields[9][3] - '0');

    data->year =
        (fields[9][4] - '0') * 10 +
        (fields[9][5] - '0');

    return true;
}

bool gnss_parse_sentence(gnss_parser_t *parser, gnss_data_t *data) {

    if (!parser->frame_ready)
        return false;

    parser->frame_ready = false;

    if (!gnss_validate_checksum(parser->line))
        return false;

    bool is_gga = gnss_is_gga(parser->line);

    bool is_rmc = gnss_is_rmc(parser->line);

    char *fields[20];

    uint8_t count = gnss_split_fields(parser->line, fields, 20);

    if (is_gga) {
        return gnss_parse_gga(fields, count, data);

    }

    if (is_rmc) {
        return gnss_parse_rmc(fields, count, data);

    }

    return false;
}

