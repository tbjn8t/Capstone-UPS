// ============================================================
// ups_ipc.h
//
// Description:
//   Public IPC interface shared between Process 1 and Process 2.
//   Defines the API for initializing, sending, receiving,
//   and cleaning up shared-memory-based IPC.
//
// Author: Noridel Herron
// ============================================================

#ifndef UPS_IPC_H
#define UPS_IPC_H

#include "ups_packets.h"

// Initialize shared memory and semaphore
int  ipc_init(void);

// Publish a new system state packet
void ipc_send_packet(const sensor_packet_t *pkt);

// Block and receive next packet
int  ipc_receive_packet(sensor_packet_t *pkt);

// Release IPC resources
void ipc_cleanup(void);

#endif // UPS_IPC_H
