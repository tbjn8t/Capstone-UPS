// ============================================================
// process2_helpers.c
//
// Description:
//   Helper functions for Process 2.
//   Provides utility calculations used by UI components,
//   such as converting battery voltage into a percentage
//   for display purposes.
//
// Author: Noridel Herron
// Note: Thomas, you can adjust this
// ============================================================
#include "processes_functions.h"
#include "ups_constants.h"

/*
 * NOTE:
 * This SOC estimate is for UI / visualization only.
 * Charging control and safety enforcement are handled on ESP2.
 *
 * 0%  -> Battery effectively empty (VBAT_MIN)
 * 100%-> Battery fully charged (VOLTAGE_HIGH_EXIT)
 */
float battery_percent_from_voltage(float v)
{
    if (v <= VBAT_MIN)
        return 0.0f;

    if (v >= VOLTAGE_HIGH_EXIT)
        return 100.0f;

    return (v - VBAT_MIN) /
           (VOLTAGE_HIGH_EXIT - VBAT_MIN) * 100.0f;
}
