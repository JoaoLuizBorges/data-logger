#include <stdio.h>

#include "gnss.h"
#include "gnss_packet.h"
#include "main.h"

extern UART_HandleTypeDef huart5;

static uint8_t gnss_rx_buffer[GNSS_RX_SIZE];

static uint16_t gnss_old_pos = 0;

static gnss_parser_t gnss_parser;

static gnss_data_t gnss_data;

void gnss_init(void)
{
    gnss_parser_init(&gnss_parser);

    gnss_old_pos = 0;

    HAL_UART_Receive_DMA(
        &huart5,
        gnss_rx_buffer,
        GNSS_RX_SIZE);

    __HAL_DMA_DISABLE_IT(
        huart5.hdmarx,
        DMA_IT_HT);
}

void gnss_print(gnss_data_t *data) {


	printf("GNSS: lat=%.6f lng=%.6f alt=%.2f sat=%u fix=%u\r\n",
	       data->latitude,
	       data->longitude,
	       data->altitude,
	       data->satellites,
	       data->fix);

}

void gnss_process(void)
{
    uint16_t current_pos =
        GNSS_RX_SIZE -
        __HAL_DMA_GET_COUNTER(
            huart5.hdmarx);

    if (current_pos == gnss_old_pos)
        return;

    if (current_pos > gnss_old_pos)
    {
        for (uint16_t i = gnss_old_pos;
             i < current_pos;
             i++)
        {
            gnss_parser_byte(
                &gnss_parser,
                gnss_rx_buffer[i]);

            if (gnss_parser.frame_ready) {

//            	gnss_line_print(&gnss_parser);

                if(gnss_parse_sentence(&gnss_parser, &gnss_data)) {

                	if(gnss_data.valid) {

//                		gnss_print(&gnss_data);
                	}
                }
            }
        }
    }
    else
    {
        /*
         * DMA deu wrap-around
         */

        for (uint16_t i = gnss_old_pos;
             i < GNSS_RX_SIZE;
             i++)
        {
            gnss_parser_byte(
                &gnss_parser,
                gnss_rx_buffer[i]);

            if (gnss_parser.frame_ready) {

//            	gnss_line_print(&gnss_parser);

                if(gnss_parse_sentence(&gnss_parser, &gnss_data)) {

                	if(gnss_data.valid) {

//						gnss_print(&gnss_data);
					}
                }
            }
        }

        for (uint16_t i = 0;
             i < current_pos;
             i++)
        {
            gnss_parser_byte(
                &gnss_parser,
                gnss_rx_buffer[i]);

            if (gnss_parser.frame_ready) {

//            	gnss_line_print(&gnss_parser);

                if(gnss_parse_sentence(&gnss_parser, &gnss_data)) {

                	if(gnss_data.valid) {

//						gnss_print(&gnss_data);
					}
                }
            }
        }
    }

    gnss_old_pos = current_pos;
}

void gnss_get_data(gnss_data_t *data) {

    if(data == NULL)
        return;

    *data = gnss_data;
}
