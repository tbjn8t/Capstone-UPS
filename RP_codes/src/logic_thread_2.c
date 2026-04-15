// ============================================================
// logic_thread.c
// Charging control logic with hysteresis
//
// Description:
//   Implements system-level charging policy for the UPS.
//   The Pi determines when charging is allowed based on
//   global system state (regulator health, inferred source state),
//   while the battery ESP enforces local safety and actuation.
//
//   Source state (MAIN/BATTERY) is inferred from:
//     - Regulator voltage (v_reg < 12V = on battery)
//     - Battery current (i_bat < -0.1A = discharging)
//
//   Battery voltage hysteresis is used to prevent rapid
//   charge mode oscillation.
//
// Author: Noridel Herron
// Note  : Thomas
// ============================================================

#include <stdio.h>
#include <unistd.h>
#include <math.h>
#include "processes_functions.h"
#include "ups_packets.h"

// Shared memory from Process 1
extern sensor_packet_t *shared_packet;

// Threshold for inferring source state
#define VREG_MIN_THRESHOLD 12.0f
#define IBAT_DISCHARGE_THRESHOLD -0.1f

#define CHARGE_DISABLE        0
#define CHARGE_CV             1   
#define CHARGE_CC             2
#define CHARGE_FLOAT          3

#define CHARGE_LIMIT_A        1.0f   // CC current limit
#define V_CV_threshold        14.4f  // Stop charging above this
#define V_FLOAT               13.5f  // Stop CC->CV
#define A_FLOAT_threshold    0.25f  // Stop CV->Float
#define V_MAX                 15.0f  // Maximum battery voltage

// Infer source state from regulator voltage and battery current
static int infer_source_state(float v_reg, float i_bat)
{
    // On battery if regulator voltage dropped or battery is discharging
    if (v_reg < VREG_MIN_THRESHOLD || i_bat < IBAT_DISCHARGE_THRESHOLD)
        return SRC_BATT;
    return SRC_MAIN;
}

void* logic_thread(void *arg)
{
    (void)arg;
    sensor_packet_t pkt;
    int prev_mode   = CHARGE_DISABLE;
    int prev_source = SRC_MAIN;

    printf("[P2] Logic thread started\n");

    while (1) {

        /* Retrieve latest aggregated system state */
        p2_get_latest(&pkt);

        int   new_mode  = CHARGE_DISABLE;
        float new_limit = 0.0f;

        /* Infer source state from sensor data */
        int source_state = infer_source_state(pkt.v_reg, pkt.i_bat);

        /* ============================================================
         * SYSTEM-LEVEL SAFETY GATE
         *
         * Charging is disabled if:
         *   - Regulator is faulted or unstable
         *   - System is currently running on battery
         *
         * This protects the battery from an out-of-spec
         * or unstable upstream power source.
         * ============================================================ */
        if (pkt.reg_fault != REG_FAULT_NONE ||
            source_state == SRC_BATT) {

            new_mode  = CHARGE_DISABLE;
            new_limit = 0.0f;
        }

        /* ==================== BATTERY-LEVEL POLICY ==================== */
        else if (pkt.bat_fault == BAT_FAULT_NONE) {

            // CC (Bulk) beings if voltage below 14.4V
            if (pkt.v_bat < V_CV_threshold) {
                new_mode  = CHARGE_CC;
                new_limit = CHARGE_LIMIT_A;
            }

            // CV (Absorption) begins if voltage reaches 14.4V
            if (pkt.v_bat > V_CV_threshold) {
                if (prev_mode == CHARGE_CC){
                    new_mode  = CHARGE_CV;
                }
            }

            // Float beings if current drops below 0.25A
            else if (pkt.v_bat > V_CV_threshold) {
                if (prev_mode == CHARGE_CV && pkt.i_bat < A_FLOAT_threashold) {
                    new_mode = CHARGE_FLOAT;
                }
            }
            else if (pkt.v_bat < CHARGE_FLOAT) {
                if (prev_mode == CHARGE_FLOAT) {
                    new_mode = CHARGE_CV;
                }
            }
        }
        else {
            // Any battery fault disables charging 
            new_mode = CHARGE_DISABLE;
            printf("[LOGIC] Battery fault %d - charging disabled\n",
                   pkt.bat_fault);
        }

        /* ==================== UPDATE SHARED STATE ==================== */
        pthread_mutex_lock(&shared_packet->lock);
        shared_packet->charge_mode          = new_mode;
        shared_packet->charge_current_limit = new_limit;
        shared_packet->source_state         = source_state;
        pthread_mutex_unlock(&shared_packet->lock);

        /* ==================== LOG MODE CHANGES ==================== */
        if (new_mode != prev_mode) {
            const char *mode_str[] = {
                "DISABLE",
                "CV",
                "CC"
            };
            printf("[LOGIC] Charge mode: %s (Vbat=%.2fV)\n",
                   mode_str[new_mode], pkt.v_bat);
        }

        if (source_state != prev_source) {
            printf("[LOGIC] Source: %s\n",
                   source_state == SRC_MAIN ? "MAIN" : "BATTERY");
        }

        prev_mode   = new_mode;
        prev_source = source_state;
        usleep(200 * 1000);
    }

    return NULL;
}
