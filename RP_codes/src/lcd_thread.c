// ============================================================
// lcd_thread.c
//
// Description:
//   LCD / console display thread for Process 2.
//   Periodically retrieves the latest UPS state and
//   renders a human-readable system status view.
//
//   Source state (MAIN/BATTERY) is inferred from regulator
//   voltage and battery current, not received from ESP.
//
// Author: Noridel Herron
// Note: Thomas, you can change this for the display.
//       Also, if you want to add the power button,
//       this is the good place. Otherwise, if you want
//       to add a new thread to monitor that its up to you.
// ============================================================

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "processes_functions.h"
#include "ups_constants.h"

// Threshold for inferring source state
#define VREG_MIN_THRESHOLD 12.0f
#define IBAT_DISCHARGE_THRESHOLD -0.1f

// Infer source state from regulator voltage and battery current
static int infer_source_state(float v_reg, float i_bat)
{
    if (v_reg < VREG_MIN_THRESHOLD || i_bat < IBAT_DISCHARGE_THRESHOLD)
        return SRC_BATT;
    return SRC_MAIN;
}

/* ============================================================
 * lcd_thread
 *
 * Thread entry point responsible for:
 *   - Fetching latest UPS state from Process 2 cache
 *   - Computing derived metrics (power, battery percentage)
 *   - Displaying formatted system status
 * ============================================================ */

 float get_discharge_min(float voltage_bat, float voltage_load, float current_load) {
    if (voltage_load <= 0.0f || current_load <= 0.0f) {
        return 0.0f;
    }
    
    float batt_pct = battery_percent_from_voltage(voltage_bat) / 100.0f;
    if (batt_pct <= 0.0f) {
        return 0.0f;
    }

    float E_remaining = 7 * battery_percent_from_voltage(voltage_bat) * 12;
    return E_remaining / (voltage_load * current_load);
}

void* lcd_thread(void *arg)
{
    (void)arg;
    sensor_packet_t pkt;
    char source[8];
    float power;
    float charge;
    float discharge_mins = 0.0f;
    int count = 0;

    printf("[P2] LCD thread started\n");

    setvbuf(stdout, NULL, _IONBF, 0);

    while (1) {

        p2_get_latest(&pkt);

        // Collect data from packet
        // Call calculation functions
        power = pkt.v_load * pkt.i_load;
        charge = battery_percent_from_voltage(pkt.v_bat);


        if (++count >= 5){
            discharge_mins = get_discharge_min(pkt.v_bat, pkt.v_load, pkt.i_load);
            count = 0;
        }


        // Pull source from packet
        // Return a string lcd.py understands
        int state = infer_source_state(pkt.v_reg, pkt.i_bat);

        if (state == SRC_BATT) {
            strcpy(source, "battery") ;
        }
        else {
            strcpy(source, "primary") ;
        }

        // Print test data in the expected format for lcd.py
        printf("%.1f,%.1f,%f,%.1f,%s\n", power, charge, discharge_mins, pkt.v_bat, source);
        fflush(stdout);

        // Sleep for 1 second before sending next data point
        sleep(1);



    }
    return NULL;
}


