#!/usr/bin/env python3
"""
streamer.py
UPS UDP Test Streamer
Author: Noridel Herron

Streams test data to ESP nodes via UDP for testing without real sensors.
Use with generator.py to create test data files first.
"""

import socket
import time
import os
import threading

DATA_DIR = "data"

BROADCAST_IP = "192.168.4.255"
STREAM_PORT  = 6001
CMD_PORT     = 6000

sock_stream = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock_stream.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)

sock_cmd = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock_cmd.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)

# ==================== GLOBAL STATE ====================
streaming_enabled = False
selected_file = None
stream_delay = 0.05

state_lock = threading.Lock()

# ==================== HELPERS ====================
def send_cmd(msg: str):
    sock_cmd.sendto(msg.encode(), (BROADCAST_IP, CMD_PORT))
    print(f"[CMD] {msg}")

def set_selected_file(filename: str):
    global selected_file
    path = os.path.join(DATA_DIR, filename)
    if not os.path.exists(path):
        print(f"[ERR] File not found: {filename}")
        print(f"      Run 'python generator.py' first to create test data")
        return False
    with state_lock:
        selected_file = filename
    print(f"[DATA] Selected: {filename}")
    return True

# ==================== STREAM WORKER ====================
def stream_worker():
    global streaming_enabled

    last_file = None
    lines = []
    idx = 0

    while True:
        time.sleep(0.001)

        with state_lock:
            en = streaming_enabled
            fname = selected_file
            delay = stream_delay

        if not en:
            last_file = None
            lines = []
            idx = 0
            continue

        if not fname:
            continue

        if fname != last_file:
            path = os.path.join(DATA_DIR, fname)
            try:
                with open(path, "r") as f:
                    lines = [ln.strip() for ln in f if ln.strip()]
            except FileNotFoundError:
                print(f"[ERR] File not found: {fname}")
                with state_lock:
                    streaming_enabled = False
                continue

            last_file = fname
            idx = 0
            print(f"[STREAM] Now streaming: {fname}")

        if not lines:
            continue

        sock_stream.sendto(lines[idx].encode(), (BROADCAST_IP, STREAM_PORT))
        idx = (idx + 1) % len(lines)
        time.sleep(delay)

# ==================== MENU ====================
def menu():
    print("\n" + "=" * 50)
    print("           UPS TEST STREAMER")
    print("=" * 50)
    print("\nMODE CONTROL")
    print("  a1  ESP1 -> ADC          u1  ESP1 -> UDP")
    print("  a2  ESP2 -> ADC          u2  ESP2 -> UDP")
    print("  a3  ESP3 -> ADC          u3  ESP3 -> UDP")
    print("  aa  ALL  -> ADC          uu  ALL  -> UDP")
    print("\nSTREAM CONTROL")
    print("  s   Start streaming      x   Stop streaming")
    print("\n" + "-" * 50)
    print("ESP1 - REGULATOR")
    print("-" * 50)
    print("  11  Normal (14.4V, 2A)")
    print("  12  Fault: Undervoltage (10V)")
    print("  13  Fault: Overvoltage (16V)")
    print("  14  Fault: Overcurrent (8A)")
    print("  15  Main Power Fail (0V)")
    print("\n" + "-" * 50)
    print("ESP2 - BATTERY")
    print("-" * 50)
    print("  21  Normal Charging (13.2V, 1.5A)")
    print("  22  Low Voltage (11V)")
    print("  23  Fault: Undervoltage (10V)")
    print("  24  Fault: Overvoltage (15.5V)")
    print("  25  Fault: Overcurrent (6A)")
    print("  26  Fault: Overtemp (55°C)")
    print("  27  Full (14.4V)")
    print("  28  Taper Region (14.0V)")
    print("  29  Discharging (no charge current)")
    print("\n" + "-" * 50)
    print("ESP3 - LOAD MONITOR")
    print("-" * 50)
    print("  31  Normal Load (12V, 3A = 36W)")
    print("  32  Light Load (12V, 0.5A = 6W)")
    print("  33  Heavy Load (12V, 5A = 60W)")
    print("  34  No Load (12V, 0A)")
    print("\n" + "-" * 50)
    print("SCENARIOS (for ESP1 or ESP2)")
    print("-" * 50)
    print("  91  Main Power Failure Sequence")
    print("  92  Main Power Recovery Sequence")
    print("  93  Battery Charge Cycle")
    print("\n  q   Quit")
    print("=" * 50)

# ==================== MAIN ====================
def main():
    global streaming_enabled

    t = threading.Thread(target=stream_worker, daemon=True)
    t.start()

    # File mapping
    files = {
        # ESP1 - Regulator
        "11": "esp1_normal.txt",
        "12": "esp1_fault_uv.txt",
        "13": "esp1_fault_ov.txt",
        "14": "esp1_fault_oc.txt",
        "15": "esp1_main_fail.txt",
        # ESP2 - Battery
        "21": "esp2_normal_charging.txt",
        "22": "esp2_low_voltage.txt",
        "23": "esp2_fault_uv.txt",
        "24": "esp2_fault_ov.txt",
        "25": "esp2_fault_oc.txt",
        "26": "esp2_fault_ot.txt",
        "27": "esp2_full.txt",
        "28": "esp2_taper.txt",
        "29": "esp2_discharging.txt",
        # ESP3 - Load Monitor
        "31": "esp3_normal_load.txt",
        "32": "esp3_light_load.txt",
        "33": "esp3_heavy_load.txt",
        "34": "esp3_no_load.txt",
        # Scenarios
        "91": "scenario_main_fail.txt",
        "92": "scenario_main_recover.txt",
        "93": "scenario_battery_charge.txt",
    }

    while True:
        menu()
        cmd = input(">> ").strip().lower()

        # Mode commands
        if cmd in ("a1", "u1", "a2", "u2", "a3", "u3", "aa", "uu"):
            if cmd == "a1": send_cmd("MODE|ADC|1")
            elif cmd == "u1": send_cmd("MODE|UDP|1")
            elif cmd == "a2": send_cmd("MODE|ADC|2")
            elif cmd == "u2": send_cmd("MODE|UDP|2")
            elif cmd == "a3": send_cmd("MODE|ADC|3")
            elif cmd == "u3": send_cmd("MODE|UDP|3")
            elif cmd == "aa": send_cmd("MODE|ADC|-1")
            elif cmd == "uu": send_cmd("MODE|UDP|-1")
            continue

        # Stream control
        if cmd == "s":
            with state_lock:
                if not selected_file:
                    print("[ERR] Select a data file first (e.g., 11, 21, 31)")
                else:
                    streaming_enabled = True
                    print("[STREAM] ON")
            continue

        if cmd == "x":
            with state_lock:
                streaming_enabled = False
            print("[STREAM] OFF")
            continue

        if cmd == "q":
            break

        # Data file selection
        if cmd in files:
            set_selected_file(files[cmd])
            continue

        print("[ERR] Invalid option")

if __name__ == "__main__":
    main()
