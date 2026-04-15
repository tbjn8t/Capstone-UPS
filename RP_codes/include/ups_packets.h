// ============================================================
// ups_packets.h
//
// Author: Noridel Herron
// ============================================================
#ifndef UPS_PACKETS_H
#define UPS_PACKETS_H

#include <stdint.h>
#include <pthread.h>
#include "ups_constants.h"

/* =========================================================
 * AGGREGATED UPS STATE (PROCESS 1 <-> PROCESS 2)
 *
 * Maintained by:
 *   Raspberry Pi Process 1
 *
 * Purpose:
 *   - Combine data from multiple ESP32 nodes
 *   - Provide a unified system snapshot
 *   - Carry high-level control commands from Process 2
 * ========================================================= */

#define UPS_SHM_MAGIC 0x55505331u  // "UPS1"

typedef struct {

    // Shared memory init guard 
    uint32_t shm_magic;

    // Node status 
    uint8_t node_active[NUM_NODES];   // Heartbeat / online status

    // Regulator state (ESP1 – DC)
    float   v_reg;                  // DC voltage
    float   i_reg;                  // DC current
    uint8_t reg_fault;

    // Battery state (ESP2 – DC) 
    float   v_bat;                  // DC battery voltage
    float   i_bat;                  // DC battery current
    float   temp_bat;
    uint8_t bat_fault;

    // Load monitoring state (ESP3 – DC)
    float   v_load;                 // DC load voltage
    float   i_load;                 // DC load current

    // Charging control (Process 2 -> ESP2)
    int     charge_mode;            // CHARGE_DISABLE / FULL / LIMITED
    float   charge_current_limit;   // Valid only if LIMITED

    // Source control (Process 2 -> ESP3)
    int     source_state;           // SRC_MAIN / SRC_BATT

    // Synchronization 
    pthread_mutex_t lock;

} sensor_packet_t;

// Shared memory pointer (mapped in ipc.c) 
extern sensor_packet_t *shared_packet;

// ESP1 -> Pi (Regulator node – DC) 
typedef struct {
    uint32_t node_id;
    uint32_t cycle_id;
    float    v_reg;      // DC voltage
    float    i_reg;      // DC current
    uint8_t  reg_fault;
} __attribute__((packed)) esp1_reg_packet_t;

// ESP2 -> Pi (Battery node – DC) 
typedef struct {
    uint32_t node_id;
    uint32_t cycle_id;
    float    v_bat;      // DC battery voltage
    float    i_bat;      // DC battery current
    float    temp_bat;
    uint8_t  bat_fault;
} __attribute__((packed)) esp2_bat_packet_t;

// ESP3 -> Pi (Load monitor node – DC)
typedef struct {
    uint32_t node_id;
    uint32_t cycle_id;
    float    v_load;     // DC load voltage
    float    i_load;     // DC load current
} __attribute__((packed)) esp3_load_packet_t;

#endif // UPS_PACKETS_H