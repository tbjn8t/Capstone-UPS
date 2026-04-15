// ============================================================
// process2_shared.c
// Process 2 shared state helpers
//
// Description:
//   Maintains the latest aggregated UPS state for Process 2.
//   Provides thread-safe accessors for updating and retrieving
//   the most recent sensor packet received via IPC.
//
// Author: Noridel Herron
// Note: Thomas
// ============================================================

#include <string.h>
#include <pthread.h>
#include "processes_functions.h"

// Latest system state snapshot 
static sensor_packet_t latest_pkt;

// Mutex protecting latest_pkt 
static pthread_mutex_t latest_lock = PTHREAD_MUTEX_INITIALIZER;

/*
 * p2_update_latest
 *
 * Updates the stored system state with a new packet.
 * Called by the IPC receive thread.
 */
void p2_update_latest(const sensor_packet_t *pkt)
{
    pthread_mutex_lock(&latest_lock);
    memcpy(&latest_pkt, pkt, sizeof(sensor_packet_t));
    pthread_mutex_unlock(&latest_lock);
}

/*
 * p2_get_latest
 *
 * Retrieves the most recent system state snapshot.
 * Used by logic, and LED threads.
 */
void p2_get_latest(sensor_packet_t *out)
{
    pthread_mutex_lock(&latest_lock);
    memcpy(out, &latest_pkt, sizeof(sensor_packet_t));
    pthread_mutex_unlock(&latest_lock);
}
