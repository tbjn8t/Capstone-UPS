#!/usr/bin/env python3
"""
generator.py
UPS Test Data Generator
Author: Noridel Herron

Generates test data files for all three ESP nodes:
  ESP1 - Regulator (DC voltage/current)
  ESP2 - Battery (DC voltage/current/temp)
  ESP3 - Load Monitor (DC voltage/current)
"""

import os

OUT_DIR = "data"
os.makedirs(OUT_DIR, exist_ok=True)

# ============================================================
# Constants (must match ESP code)
# ============================================================
ADC_RESOLUTION = 4095.0
VREF = 3.3
ADC_TO_VOLTS = VREF / ADC_RESOLUTION

# ESP gains (all DC now)
V_GAIN_DC  = 0.02
I_SENS_DC  = 0.185
TEMP_GAIN  = 100.0

# ============================================================
# Inverse helpers (REAL WORLD → ADC COUNTS)
# ============================================================
def adc_from_voltage(v, gain=V_GAIN_DC):
    return int((v * gain) / ADC_TO_VOLTS)

def adc_from_current(i, sens=I_SENS_DC):
    return int((i * sens) / ADC_TO_VOLTS)

def adc_from_temp_c(t_c):
    return int((t_c / TEMP_GAIN) / ADC_TO_VOLTS)

def clamp(x):
    return max(0, min(4095, int(x)))

# ============================================================
# File helper
# ============================================================
def write_file(name, lines):
    with open(os.path.join(OUT_DIR, name), "w") as f:
        for l in lines:
            f.write(l + "\n")
    print(f"[GEN] {name}")

# ============================================================
# ESP1 - REGULATOR TEST DATA
# Format: DC|v_adc|i_adc
# ============================================================

# Normal operation: 14.4V, 2A
esp1_normal = [
    f"DC|{adc_from_voltage(14.4)}|{adc_from_current(2.0)}"
] * 200

# Regulator undervoltage fault: 10V (below 13.5V threshold)
esp1_fault_uv = [
    f"DC|{adc_from_voltage(10.0)}|{adc_from_current(1.0)}"
] * 100

# Regulator overvoltage fault: 16V (above 15V threshold)
esp1_fault_ov = [
    f"DC|{adc_from_voltage(16.0)}|{adc_from_current(2.0)}"
] * 100

# Regulator overcurrent fault: 8A (above 7.5A threshold)
esp1_fault_oc = [
    f"DC|{adc_from_voltage(14.4)}|{adc_from_current(8.0)}"
] * 100

# Main power fail simulation: voltage drops to 0
esp1_main_fail = [
    f"DC|{adc_from_voltage(0.0)}|{adc_from_current(0.0)}"
] * 100

# ============================================================
# ESP2 - BATTERY TEST DATA
# Format: DC|v_adc|i_adc|temp_adc
# ============================================================

# Normal charging: 13.2V, 1.5A charging, 25°C
esp2_normal_charging = [
    f"DC|{adc_from_voltage(13.2)}|{adc_from_current(1.5)}|{adc_from_temp_c(25.0)}"
] * 200

# Battery low (needs charging): 11.0V
esp2_low_voltage = [
    f"DC|{adc_from_voltage(11.0)}|{adc_from_current(0.5)}|{adc_from_temp_c(25.0)}"
] * 100

# Battery critical low (fault): 10.0V (below 10.5V threshold)
esp2_fault_uv = [
    f"DC|{adc_from_voltage(10.0)}|{adc_from_current(0.0)}|{adc_from_temp_c(25.0)}"
] * 100

# Battery overvoltage fault: 15.5V (above 15V threshold)
esp2_fault_ov = [
    f"DC|{adc_from_voltage(15.5)}|{adc_from_current(0.0)}|{adc_from_temp_c(25.0)}"
] * 100

# Battery overcurrent fault: 6A (above 5A threshold)
esp2_fault_oc = [
    f"DC|{adc_from_voltage(13.0)}|{adc_from_current(6.0)}|{adc_from_temp_c(25.0)}"
] * 100

# Battery overtemp fault: 55°C (above 50°C threshold)
esp2_fault_ot = [
    f"DC|{adc_from_voltage(13.0)}|{adc_from_current(1.0)}|{adc_from_temp_c(55.0)}"
] * 100

# Battery full: 14.4V, low current
esp2_full = [
    f"DC|{adc_from_voltage(14.4)}|{adc_from_current(0.2)}|{adc_from_temp_c(25.0)}"
] * 100

# Battery taper region: 14.0V (between VOLTAGE_HIGH_ENTER and EXIT)
esp2_taper = [
    f"DC|{adc_from_voltage(14.0)}|{adc_from_current(0.8)}|{adc_from_temp_c(25.0)}"
] * 100

# Battery discharging (on battery power): negative current representation
# Note: If sensor reads magnitude only, this simulates low/no charge current
esp2_discharging = [
    f"DC|{adc_from_voltage(12.5)}|{adc_from_current(0.0)}|{adc_from_temp_c(25.0)}"
] * 100

# ============================================================
# ESP3 - LOAD MONITOR TEST DATA
# Format: DC|v_adc|i_adc
# ============================================================

# Normal load: 12V, 3A (36W)
esp3_normal_load = [
    f"DC|{adc_from_voltage(12.0)}|{adc_from_current(3.0)}"
] * 200

# Light load: 12V, 0.5A (6W)
esp3_light_load = [
    f"DC|{adc_from_voltage(12.0)}|{adc_from_current(0.5)}"
] * 100

# Heavy load: 12V, 5A (60W)
esp3_heavy_load = [
    f"DC|{adc_from_voltage(12.0)}|{adc_from_current(5.0)}"
] * 100

# No load: 12V, 0A
esp3_no_load = [
    f"DC|{adc_from_voltage(12.0)}|{adc_from_current(0.0)}"
] * 100

# ============================================================
# COMBINED SCENARIOS
# ============================================================

# Scenario: Main power failure sequence
# Regulator voltage drops, battery takes over
scenario_main_fail = []
# Normal for 50 samples
for _ in range(50):
    scenario_main_fail.append(f"DC|{adc_from_voltage(14.4)}|{adc_from_current(2.0)}")
# Voltage dropping
for v in [12.0, 10.0, 8.0, 5.0, 2.0, 0.0]:
    for _ in range(10):
        scenario_main_fail.append(f"DC|{adc_from_voltage(v)}|{adc_from_current(0.5)}")
# Stays at 0
for _ in range(50):
    scenario_main_fail.append(f"DC|{adc_from_voltage(0.0)}|{adc_from_current(0.0)}")

# Scenario: Main power recovery
scenario_main_recover = []
# Failed state
for _ in range(30):
    scenario_main_recover.append(f"DC|{adc_from_voltage(0.0)}|{adc_from_current(0.0)}")
# Voltage recovering
for v in [5.0, 8.0, 10.0, 12.0, 13.0, 14.0, 14.4]:
    for _ in range(10):
        scenario_main_recover.append(f"DC|{adc_from_voltage(v)}|{adc_from_current(1.0)}")
# Stable
for _ in range(50):
    scenario_main_recover.append(f"DC|{adc_from_voltage(14.4)}|{adc_from_current(2.0)}")

# Scenario: Battery charge cycle
scenario_battery_charge = []
# Start low
for v in [11.0, 11.5, 12.0, 12.5, 13.0, 13.5, 14.0, 14.2, 14.4]:
    for _ in range(20):
        # Current decreases as voltage increases (taper charging)
        i = max(0.2, 2.0 - (v - 11.0) * 0.5)
        scenario_battery_charge.append(
            f"DC|{adc_from_voltage(v)}|{adc_from_current(i)}|{adc_from_temp_c(25.0)}"
        )

# ============================================================
# WRITE ALL FILES
# ============================================================

print("\n=== ESP1 (Regulator) ===")
write_file("esp1_normal.txt", esp1_normal)
write_file("esp1_fault_uv.txt", esp1_fault_uv)
write_file("esp1_fault_ov.txt", esp1_fault_ov)
write_file("esp1_fault_oc.txt", esp1_fault_oc)
write_file("esp1_main_fail.txt", esp1_main_fail)

print("\n=== ESP2 (Battery) ===")
write_file("esp2_normal_charging.txt", esp2_normal_charging)
write_file("esp2_low_voltage.txt", esp2_low_voltage)
write_file("esp2_fault_uv.txt", esp2_fault_uv)
write_file("esp2_fault_ov.txt", esp2_fault_ov)
write_file("esp2_fault_oc.txt", esp2_fault_oc)
write_file("esp2_fault_ot.txt", esp2_fault_ot)
write_file("esp2_full.txt", esp2_full)
write_file("esp2_taper.txt", esp2_taper)
write_file("esp2_discharging.txt", esp2_discharging)

print("\n=== ESP3 (Load Monitor) ===")
write_file("esp3_normal_load.txt", esp3_normal_load)
write_file("esp3_light_load.txt", esp3_light_load)
write_file("esp3_heavy_load.txt", esp3_heavy_load)
write_file("esp3_no_load.txt", esp3_no_load)

print("\n=== Scenarios ===")
write_file("scenario_main_fail.txt", scenario_main_fail)
write_file("scenario_main_recover.txt", scenario_main_recover)
write_file("scenario_battery_charge.txt", scenario_battery_charge)

print("\n[GEN] All data files generated.")
