// ============================================================
// led_thread.c
//
// Description:
//   LED debug and status indication thread for Process 2.
//   Drives GPIO-connected LEDs to reflect real-time UPS state,
//   including regulator status, battery status, power source,
//   and charging mode.
//
//   Power source (MAIN/BATTERY) is inferred from regulator
//   voltage and battery current, not received from ESP.
//
//   A physical button allows enabling/disabling LED output
//   for debugging or power-saving purposes.
//
// Author: Noridel Herron
// Note: Thomas, I'm making and assumption here based on the 
//       regulator and battery information to display which source
//       is being use for display purpose. You can remove the 
//       led_thread though.
// ============================================================

#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <wiringPi.h>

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

// Global enable flag controlled by button input
static int led_enabled = 1;

// ==================== HELPERS ====================
// Turn all status LEDs off
static void all_leds_off(void)
{
    digitalWrite(LED_REG_OK,    LOW);
    digitalWrite(LED_REG_FAULT, LOW);
    digitalWrite(LED_BAT_OK,    LOW);
    digitalWrite(LED_BAT_FAULT, LOW);
    digitalWrite(LED_SRC_MAIN,  LOW);
    digitalWrite(LED_SRC_BATT,  LOW);
    digitalWrite(LED_CHG_EN,    LOW);
    digitalWrite(LED_CHG_LIMIT, LOW);
    digitalWrite(LED_CHG_OFF,   LOW);
}

/* ==================== THREAD ==================== */
void* led_thread(void *arg)
{
    (void)arg;
    sensor_packet_t pkt;

    // WiringPi uses BCM numbering 
    wiringPiSetupGpio();

    // LED outputs 
    int leds[] = {
        LED_REG_OK, LED_REG_FAULT,
        LED_BAT_OK, LED_BAT_FAULT,
        LED_SRC_MAIN, LED_SRC_BATT,
        LED_CHG_EN, LED_CHG_LIMIT, LED_CHG_OFF
    };

    // Configure all LEDs as outputs and turn them off
    for (int i = 0; i < 9; i++) {
        pinMode(leds[i], OUTPUT);
        digitalWrite(leds[i], LOW);
    }

    // Button input with pull-up resistor
    pinMode(BTN_TOGGLE, INPUT);
    pullUpDnControl(BTN_TOGGLE, PUD_UP);

    printf("[P2] LED debug thread started\n");

    int last_btn = HIGH;

    while (1) {

        // Button toggle 
        int btn = digitalRead(BTN_TOGGLE);
        if (btn == LOW && last_btn == HIGH) {
            led_enabled = !led_enabled;
            if (!led_enabled)
                all_leds_off();
            printf("[LED] Debug LEDs %s\n",
                   led_enabled ? "ENABLED" : "DISABLED");
            usleep(300 * 1000); // debounce
        }
        last_btn = btn;

        // Skip LED updates if disabled
        if (!led_enabled) {
            usleep(100 * 1000);
            continue;
        }

        // Read latest system state
        p2_get_latest(&pkt);

        // Infer source state from sensor data
        int source_state = infer_source_state(pkt.v_reg, pkt.i_bat);

        // Regulator status
        digitalWrite(LED_REG_OK,
            pkt.reg_fault == REG_FAULT_NONE);
        digitalWrite(LED_REG_FAULT,
            pkt.reg_fault != REG_FAULT_NONE);

        // Battery status
        digitalWrite(LED_BAT_OK,
            pkt.bat_fault == BAT_FAULT_NONE);
        digitalWrite(LED_BAT_FAULT,
            pkt.bat_fault != BAT_FAULT_NONE);

        // Power Source
        digitalWrite(LED_SRC_MAIN,
            source_state == SRC_MAIN);
        digitalWrite(LED_SRC_BATT,
            source_state == SRC_BATT);

        // Charging mode
        digitalWrite(LED_CHG_EN,
            pkt.charge_mode == CHARGE_ENABLE_FULL);
        digitalWrite(LED_CHG_LIMIT,
            pkt.charge_mode == CHARGE_ENABLE_LIMITED);
        digitalWrite(LED_CHG_OFF,
            pkt.charge_mode == CHARGE_DISABLE);

        usleep(100 * 1000);
    }

    return NULL;
}
