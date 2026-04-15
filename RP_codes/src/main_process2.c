// ============================================================
// main_process2.c
// UPS Process 2 - Control and UI
//
// Description:
//   Entry point for UPS Process 2.
//   This process consumes aggregated system state from IPC
//   and performs system-level control, decision-making,
//   and user interface updates.
//
//   Threads created:
//     - ipc_rx_thread : Receives packets from Process 1 via IPC
//     - logic_thread  : Applies system-level charging policy
//     - lcd_thread    : Displays UPS status to LCD / console
//     - led_thread    : Drives GPIO LEDs for visual debugging
//
// Author: Noridel Herron
// Note: Thomas, if you decided to omit the led_thread,
//      you can safely remove the pthread_create and pthread_join.
// ============================================================

#include <stdio.h>
#include <signal.h>
#include <pthread.h>
#include "processes_functions.h"
#include "ups_ipc.h"

// Global run flag for graceful shutdown
static volatile int running = 1;

// Signal handler to request clean exit
void signal_handler(int sig)
{
    (void)sig;
    running = 0;
}

int main(void)
{
    pthread_t rx_t, logic_t, control_t, lcd_t, led_t;

    // Setup signal handling for graceful shutdown
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    // Initialize IPC shared memory and semaphore
    if (ipc_init() < 0) {
        fprintf(stderr, "IPC init failed\n");
        return 1;
    }

    pwm_init();

    printf("[P2] Process 2 starting...\n");

    // Start IPC, logic, and UI threads
    pthread_create(&rx_t,    NULL, ipc_rx_thread,    NULL);
    pthread_create(&logic_t, NULL, logic_thread,     NULL);
    pthread_create(&control_t, NULL, control_logic,     NULL);
    pthread_create(&lcd_t,   NULL, lcd_thread,       NULL);
    pthread_create(&led_t,   NULL, led_thread, NULL);  

    // Wait for all threads
    pthread_join(rx_t,    NULL);
    pthread_join(logic_t, NULL);
    pthread_join(control_t, NULL);
    pthread_join(lcd_t,   NULL);
    pthread_join(led_t,   NULL);

    // Cleanup
    ipc_cleanup();
    printf("[P2] Process 2 exiting\n");

    return 0;
}