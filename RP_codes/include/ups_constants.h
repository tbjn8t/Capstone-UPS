// ============================================================
// ups_constants.h
//
// Author: Noridel Herron
// Thomas, please change the value under "CHANGE"
//      I just use the value that was in the report
//      and made some assumption with some value to test the esps
// ============================================================
#ifndef UPS_CONSTANTS_H
#define UPS_CONSTANTS_H

// ==================== UPS Nodes ==================== 
#define NODE_REGULATOR  1
#define NODE_BATTERY    2
#define NODE_MOSFET     3

#define NUM_NODES 3

// ==================== NETWORK ==================== 
#define DATA_PORT 5005
#define CMD_PORT  6000

// ==================== ESP MODES ==================== 
#define MODE_ADC  0
#define MODE_UDP  1

// ==================== REGULATOR FAULT CODES ==================== 
#define REG_FAULT_NONE 0
#define REG_FAULT_OC   1
#define REG_FAULT_UV   2

// ==================== BATTERY FAULT CODES ==================== 
#define BAT_FAULT_NONE  0
#define BAT_FAULT_OV    1
#define BAT_FAULT_UV    2
#define BAT_FAULT_OC    3
#define BAT_FAULT_OT    4
#define BAT_FAULT_FULL  5

// ==================== SOURCE STATES ==================== 
#define CHARGE_DISABLE        0
#define CHARGE_ENABLE_FULL    1   // CV Absorption
#define CHARGE_ENABLE_LIMITED 2   // CC Bulk

// ==================== SOURCE STATES (inferred in Pi) ====================
#define SRC_MAIN 0
#define SRC_BATT 1

// ==================== CHANGE ====================
#define CHARGE_LIMIT_A        2.0f
#define VOLTAGE_LOW_ENTER     11.5f  // Start charging below this
#define VOLTAGE_LOW_EXIT      12.2f  // Continue until this
#define VOLTAGE_HIGH_ENTER    14.0f  // Switch to full charge
#define VOLTAGE_HIGH_EXIT     14.4f  // Stop charging above this
#define HYSTERESIS            0.3f   // Hysteresis band
#define VBAT_MIN              10.5f

// ==================== GPIO MAP ==================== 
// Note: The LED are mainly use for debugging during development
#define LED_REG_OK     16
#define LED_REG_FAULT  20
#define LED_BAT_OK     21
#define LED_BAT_FAULT  18
#define LED_SRC_MAIN   23
#define LED_SRC_BATT   24
#define LED_CHG_EN     17
#define LED_CHG_LIMIT  27
#define LED_CHG_OFF    22

// External Power button
#define BTN_TOGGLE     4    
#endif // UPS_CONSTANTS_H