// ============================================================
// command_thread.c
// Command transmission to ESP nodes (Process 1)
//
// Description:
//   This thread is responsible for transmitting control commands
//   from Process 1 (Raspberry Pi) to ESP-based nodes via UDP broadcast.
//   It monitors shared IPC state (charge mode and current limit)
//   and only transmits commands when a state change is detected,
//   preventing unnecessary network traffic.
//
//   Commands supported:
//     - Disable charging
//     - Enable full charging
//     - Enable charging with a current limit
//
//   The thread operates continuously with pacing to ensure
//   deterministic behavior and network stability.
//
// Author: Noridel Herron
// ============================================================

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "ups_packets.h"
#include "ups_constants.h"

/* shared_packet is defined in ipc.c
 * This shared structure provides the latest control state
 * exchanged between Process 1 threads.
 */
extern sensor_packet_t *shared_packet;

/* ============================================================
 * command_thread
 *
 * Thread entry point responsible for:
 *   - Creating a UDP broadcast socket
 *   - Monitoring shared IPC state
 *   - Sending charge control commands to ESP nodes
 *   - Avoiding duplicate transmissions by tracking last state
 * ============================================================ */
void* command_thread(void *arg)
{
    (void)arg;
    // Track last transmitted state to prevent redundant sends
    int   last_mode   = -1;
    float last_limit  = -1.0f;
    int   last_source = -1;
    // Current charge control state (from shared IPC)
    int   mode;
    float limit;
    int   source;
    // Enable UDP broadcast capability
    int yes = 1;
    // state_changed
    int send = 0;
    int send_source = 0;

    // Create UDP socket for command transmission 
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) {
        perror("socket");
        return NULL;
    }
    
    setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &yes, sizeof(yes));

    //* Broadcast address for ESP command reception
    struct sockaddr_in baddr = {
        .sin_family      = AF_INET,
        .sin_port        = htons(CMD_PORT),
        .sin_addr.s_addr = inet_addr("192.168.4.255")
    };

    printf("[CMD] Command thread started\n");

    while (1) {

        // Ensure IPC shared memory is initialized
        if (!shared_packet) {
            usleep(100 * 1000);   // wait 100 ms
            continue;
        }

        // Safely read shared control state
        pthread_mutex_lock(&shared_packet->lock);
        mode   = shared_packet->charge_mode;
        limit  = shared_packet->charge_current_limit;
        source = shared_packet->source_state;
        pthread_mutex_unlock(&shared_packet->lock);

        // Detect state changes that require transmission
        if (mode != last_mode)
            send = 1;
        else if (mode == CHARGE_ENABLE_LIMITED && limit != last_limit)
            send = 1;

        // Detect source state changes
        if (source != last_source)
            send_source = 1;

        if (send) {
            // Disable charging command
            if (mode == CHARGE_DISABLE) {
                const char *msg = "CHARGE|DISABLE|2";
                sendto(sock, msg, strlen(msg), 0,
                       (struct sockaddr*)&baddr, sizeof(baddr));
                printf("[CMD] %s\n", msg);
            }
            // Enable full charging command
            else if (mode == CHARGE_ENABLE_FULL) {
                const char *msg = "CHARGE|ENABLE|2";
                sendto(sock, msg, strlen(msg), 0,
                       (struct sockaddr*)&baddr, sizeof(baddr));
                printf("[CMD] %s\n", msg);
            }
            // Enable charging with current limit
            else if (mode == CHARGE_ENABLE_LIMITED) {
                char msg[64];
                snprintf(msg, sizeof(msg),
                         "CHARGE|LIMIT|%.2f|2", limit);
                sendto(sock, msg, strlen(msg), 0,
                       (struct sockaddr*)&baddr, sizeof(baddr));
                printf("[CMD] %s\n", msg);
            }

            // Update last transmitted state
            last_mode  = mode;
            last_limit = limit;
            send = 0;
        }

        // Send SOURCE command to ESP3 (MOSFET node)
        if (send_source) {
            const char *src_cmd = (source == SRC_MAIN)
                ? "SOURCE|MAIN|3"
                : "SOURCE|BATTERY|3";
            sendto(sock, src_cmd, strlen(src_cmd), 0,
                   (struct sockaddr*)&baddr, sizeof(baddr));
            printf("[CMD] %s\n", src_cmd);

            last_source = source;
            send_source = 0;
        }

        usleep(100 * 1000);  // 100 ms pacing
    }

    close(sock);
    return NULL;
}
