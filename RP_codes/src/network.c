// ============================================================
// network.c
// UDP packet reception and aggregation (Process 1)
//
// Description:
//   Receives UDP packets from all ESP nodes and aggregates
//   them into a unified system state structure.
//
//   Responsibilities:
//     - Bind to DATA_PORT and receive UDP packets
//     - Identify packet source via node_id
//     - Update the corresponding fields in the combined packet
//     - Forward aggregated state to Process 2 via IPC
//
//   Thread safety is ensured via a mutex protecting the
//   combined packet during updates.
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
#include "processes_functions.h"

/* ==================== GLOBAL STATE ==================== */
/* Aggregated system packet containing data from all nodes */
static sensor_packet_t combined_pkt = {0};

/* Mutex protecting access to combined_pkt */
static pthread_mutex_t pkt_mutex = PTHREAD_MUTEX_INITIALIZER;

/* ==================== UDP RECEIVER THREAD ==================== */
void* udp_receiver_thread(void *arg)
{
    (void)arg;

    // Create UDP socket
    int sock = socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) {
        perror("socket");
        return NULL;
    }

    // Bind socket to data port
    struct sockaddr_in addr = {
        .sin_family      = AF_INET,
        .sin_port        = htons(DATA_PORT),
        .sin_addr.s_addr = INADDR_ANY
    };

    // Clear receive buffer to avoid stale data
    if (bind(sock, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(sock);
        return NULL;
    }

    printf("[NET] UDP receiver listening on port %d\n", DATA_PORT);

    uint8_t rx_buf[256];
    sensor_packet_t pkt_copy;

    while (1) {

        // Zero buffer to prevent stale data issues
        memset(rx_buf, 0, sizeof(rx_buf));

        ssize_t n = recv(sock, rx_buf, sizeof(rx_buf), 0);
        if (n < (ssize_t)sizeof(uint32_t))
            continue;

        // Extract node identifier
        uint32_t node_id = *(uint32_t*)rx_buf;
        int packet_updated = 0;

        pthread_mutex_lock(&pkt_mutex);

        // Ensure guard is always valid 
        combined_pkt.shm_magic = UPS_SHM_MAGIC;

        /* ==================== ESP1 (REGULATOR) ==================== */
        if (node_id == NODE_REGULATOR &&
            n == (ssize_t)sizeof(esp1_reg_packet_t)) {

            const esp1_reg_packet_t *p =
                (const esp1_reg_packet_t*)rx_buf;

            combined_pkt.node_active[0] = 1;
            combined_pkt.v_reg          = p->v_reg;
            combined_pkt.i_reg          = p->i_reg;
            combined_pkt.reg_fault      = p->reg_fault;

            printf("[REG] V=%.2f I=%.2f Fault=%d\n",
                   combined_pkt.v_reg,
                   combined_pkt.i_reg,
                   combined_pkt.reg_fault);

            packet_updated = 1;
        }

        /* ==================== ESP2 (BATTERY) ==================== */
        else if (node_id == NODE_BATTERY &&
                 n == (ssize_t)sizeof(esp2_bat_packet_t)) {

            const esp2_bat_packet_t *p =
                (const esp2_bat_packet_t*)rx_buf;

            combined_pkt.node_active[1] = 1;
            combined_pkt.v_bat     = p->v_bat;
            combined_pkt.i_bat     = p->i_bat;
            combined_pkt.temp_bat  = p->temp_bat;
            combined_pkt.bat_fault = p->bat_fault;

            printf("[BAT] V=%.2f I=%.2f T=%.1f Fault=%d\n",
                   combined_pkt.v_bat,
                   combined_pkt.i_bat,
                   combined_pkt.temp_bat,
                   combined_pkt.bat_fault);

            packet_updated = 1;
        }

        /* ==================== ESP3 (LOAD MONITOR) ==================== */
        else if (node_id == NODE_MOSFET &&
                 n == (ssize_t)sizeof(esp3_load_packet_t)) {

            const esp3_load_packet_t *p =
                (const esp3_load_packet_t*)rx_buf;

            combined_pkt.node_active[2] = 1;
            combined_pkt.v_load         = p->v_load;
            combined_pkt.i_load         = p->i_load;

            printf("[LOAD] V=%.2f I=%.2f P=%.2f\n",
                   combined_pkt.v_load,
                   combined_pkt.i_load,
                   combined_pkt.v_load * combined_pkt.i_load);

            packet_updated = 1;
        }
        else {
            // Unknown or malformed packet
            printf("[NET] Unknown packet: node_id=%u, size=%zd\n", 
                   node_id, n);
        }

        // Copy packet inside mutex to fix race condition 
        if (packet_updated) {
            memcpy(&pkt_copy, &combined_pkt, sizeof(sensor_packet_t));
        }

        pthread_mutex_unlock(&pkt_mutex);

        // Send IPC update OUTSIDE pkt_mutex to prevent deadlock 
        if (packet_updated) {
            ipc_send_packet(&pkt_copy);
        }
    }

    close(sock);
    return NULL;
}