/// ============================================================
// main_process1.c
// UPS Process 1 - Network controller
//
// Description:
//   Entry point for UPS Process 1.
//   This process is responsible for all network-facing tasks,
//   including receiving UDP packets from ESP nodes, aggregating
//   system state, and transmitting control commands back to nodes.
//
//   Threads created:
//     - udp_receiver_thread : Receives and aggregates sensor data
//     - command_thread      : Sends charge/control commands to ESPs
//
//   Process 1 acts as the communication bridge between
//   distributed ESP nodes and Process 2 via IPC.
//
// Author: Noridel Herron
// ==================================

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
    pthread_t net_t, cmd_t;

    // Setup signal handling for graceful shutdown
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    // Initialize IPC shared memory and semaphore
    if (ipc_init() < 0) {
        fprintf(stderr, "IPC init failed\n");
        return 1;
    }

    printf("[P1] Process 1 starting...\n");

    // Start network receiver and command threads
    pthread_create(&net_t, NULL, udp_receiver_thread, NULL);
    pthread_create(&cmd_t, NULL, command_thread, NULL);

    // Wait for both threads
    pthread_join(net_t, NULL);
    pthread_join(cmd_t, NULL);

    // Cleanup
    ipc_cleanup();
    printf("[P1] Process 1 exiting\n");

    return 0;
}