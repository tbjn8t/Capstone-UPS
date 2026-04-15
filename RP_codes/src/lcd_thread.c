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

// Shared memory from Process 1
extern sensor_packet_t *shared_packet;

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

 float get_bat_pct(void) { return battery_percentage_from_voltage(pkt.v_bat);}
 float get_load_power(void) { return pkt.v_load * pkt.i_load;}
 float get_discharge_min(void) {
    C = 7; //Ah
    V_nom = 12;
    E_remaining = C * get_bat_pct() * V_nom;

    return E_remaining / get_load_power();
}

void* lcd_thread(void *arg)
{
    (void)arg;
    sensor_packet_t pkt;

    printf("[P2] LCD thread started\n");

    setvbuf(stdout, NULL, _IONBF, 0);

    while (1) {

        p2_get_latest(&pkt);

        // Collect data from packet
        // Call calculation functions
        float voltage = pkt.v_bat;
        float power = get_load_power();
        float charge = get_bat_pct();
        float discharge_mins = get_discharge_min();

        // Pull source from packet
        // Return a string lcd.py understands
        char[7] source_main = "SRC_MAIN";
        char[7] source_batt = "SRC_BATT";
        char[7] source = pkt.source_state;
        char[6] string_primary = "primary";
        char[6] string_battery = "battery";
        if (strcmp(source, source_main) == 0) {
            strcpy(source, string_primary);
        }
        if (strcmp(source, source_batt) == 0) {
            strcpy(source, string_battery);
        }

        // Print test data in the expected format for lcd.py
        printf("%.1f,%.1f,%d,%.1f,%s\n", power, charge, discharge_mins, voltage, source);
        fflush(stdout);

        // Sleep for 1 second before sending next data point
        sleep(1);

        sleep(1);
    }
    return NULL;
}
