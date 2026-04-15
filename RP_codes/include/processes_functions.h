#ifndef PROCESSES_FUNCTIONS_H
#define PROCESSES_FUNCTIONS_H

#include <stdint.h>
#include "ups_packets.h"
#include "ups_ipc.h"

//=============== Process 1 ================
// Threads
void* udp_receiver_thread(void *arg);
void* command_thread(void *arg);

// Utils
uint64_t GET_TIMESTAMP_MS(void);
void enable_raw_mode(void);

//=============== Process 2 ================
// Threads 
void* ipc_rx_thread(void *arg);
void* logic_thread(void *arg);
void* control_logic(void *arg);
void* lcd_thread(void *arg);
void* led_thread(void *arg);

void pwm_init();

// Latest telemetry buffer helpers
void  p2_update_latest(const sensor_packet_t *pkt);
void  p2_get_latest(sensor_packet_t *out);

// Helpers
float battery_percent_from_voltage(float vbat);

#endif // PROCESS1_FUNCTIONS_H
