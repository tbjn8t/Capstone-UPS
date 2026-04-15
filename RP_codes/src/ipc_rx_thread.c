// ============================================================
// ipc_rx_thread.c
//
// Description:
//   IPC receive thread for Process 2.
//   This thread blocks on IPC reception and updates the
//   latest Process 2 state whenever a new packet arrives
//   from Process 1.
//
// Author: Noridel Herron
// ============================================================

#include <stdio.h>
#include "processes_functions.h"

/* ============================================================
 * ipc_rx_thread
 *
 * Thread entry point responsible for:
 *   - Receiving sensor packets via IPC
 *   - Updating Process 2's latest state
 * ============================================================ */
void* ipc_rx_thread(void *arg)
{
    (void)arg;
    sensor_packet_t pkt;

    printf("[P2] IPC RX thread started\n");

    while (1) {
        // Block until a packet is received from IPC
        if (ipc_receive_packet(&pkt) == 0) {
            // Update Process 2 state with latest data
            p2_update_latest(&pkt);
        }
    }
    return NULL;
}
