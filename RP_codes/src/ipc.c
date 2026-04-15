// ============================================================
// ipc.c
// POSIX shared memory and semaphore IPC implementation
// Used to pass aggregated UPS state from Process 1 to Process 2
//
// Description:
//   This module implements inter-process communication (IPC)
//   between Process 1 and Process 2 using POSIX shared memory
//   and named semaphores.
//
//   Design goals:
//     - Single shared packet containing the latest UPS state
//     - Mutex-protected access for data consistency
//     - Semaphore-based notification to signal new data
//     - Timeout detection to identify sender failure
//
//   Process roles:
//     - Process 1: Writes aggregated sensor data
//     - Process 2: Reads latest system state
//
// Author: Noridel Herron
// ============================================================

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <semaphore.h>
#include <pthread.h>
#include "ups_packets.h"
#include "ups_constants.h"

// POSIX shared memory and semaphore identifiers
#define SHM_NAME "/packet_shm"
#define SEM_NAME "/packet_sem"

// Shared memory pointer visible to all processes
sensor_packet_t *shared_packet = NULL;

// Semaphore used to signal availability of new data
static sem_t *data_ready = NULL;

/* ============================================================
 * ipc_init
 *
 * Initializes shared memory and semaphore resources.
 * Handles both first-time creation and attachment to
 * existing IPC objects.
 *
 * Responsibilities:
 *   - Create or open shared memory region
 *   - Resize shared memory to packet size
 *   - Map memory into process address space
 *   - Create or open semaphore
 *   - Initialize mutex and default state on first creation
 * ============================================================ */
int ipc_init(void)
{
    int fd;
    int created = 0;

    // Attempt exclusive creation to detect first process
    fd = shm_open(SHM_NAME, O_CREAT | O_EXCL | O_RDWR, 0666);
    if (fd >= 0) {
        created = 1;
    } else if (errno == EEXIST) {
        // Shared memory already exists, attach to it
        fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0666);
        if (fd < 0) {
            perror("shm_open(existing)");
            return -1;
        }
    } else {
        perror("shm_open");
        return -1;
    }

    // Resize shared memory to hold sensor packet
    if (ftruncate(fd, sizeof(sensor_packet_t)) < 0) {
        perror("ftruncate");
        close(fd);
        return -1;
    }

    // Map shared memory into process space
    shared_packet = mmap(NULL,
                         sizeof(sensor_packet_t),
                         PROT_READ | PROT_WRITE,
                         MAP_SHARED,
                         fd,
                         0);
    close(fd);

    if (shared_packet == MAP_FAILED) {
        perror("mmap");
        shared_packet = NULL;
        return -1;
    }

    // Create or open semaphore for data signaling
    data_ready = sem_open(SEM_NAME, O_CREAT, 0666, 0);
    if (data_ready == SEM_FAILED) {
        perror("sem_open");
        munmap(shared_packet, sizeof(sensor_packet_t));
        shared_packet = NULL;
        return -1;
    }

    /* Initialize shared memory only on first creation
       or if magic number is invalid */
    if (created || shared_packet->shm_magic != UPS_SHM_MAGIC) {

        // Clear shared memory
        memset(shared_packet, 0, sizeof(sensor_packet_t));
        
        // Initialize process-shared mutex
        pthread_mutexattr_t attr;
        pthread_mutexattr_init(&attr);
        pthread_mutexattr_setpshared(&attr, PTHREAD_PROCESS_SHARED);
        pthread_mutex_init(&shared_packet->lock, &attr);
        pthread_mutexattr_destroy(&attr);

        shared_packet->shm_magic            = UPS_SHM_MAGIC;
        shared_packet->charge_mode          = CHARGE_DISABLE;
        shared_packet->charge_current_limit = 0.0f;
    }

    return 0;
}

/* ============================================================
 * ipc_send_packet
 *
 * Writes a new sensor packet into shared memory and signals
 * the receiver via semaphore.
 *
 * Design considerations:
 *   - Mutex protects shared memory consistency
 *   - Semaphore overflow is prevented by checking its value
 *   - Only the most recent packet is preserved
 * ============================================================ */
void ipc_send_packet(const sensor_packet_t *pkt)
{
    if (!shared_packet || !data_ready) return;

    // Check semaphore value to prevent overflow
    int sem_val;
    if (sem_getvalue(data_ready, &sem_val) == 0) {
        /* If receiver has not consumed previous data,
           skip update to avoid semaphore buildup */
        if (sem_val > 0) {
            return;
        }
    }

    // Copy packet into shared memory
    pthread_mutex_lock(&shared_packet->lock);
    memcpy(shared_packet, pkt, sizeof(sensor_packet_t));
    shared_packet->shm_magic = UPS_SHM_MAGIC;
    pthread_mutex_unlock(&shared_packet->lock);

    // Signal receiver that new data is available
    sem_post(data_ready);
}

/* ============================================================
 * ipc_receive_packet
 *
 * Waits for new data from shared memory with timeout
 * protection to detect sender failure.
 *
 * Returns:
 *   0  - packet successfully received
 *  -1  - timeout or error condition
 * ============================================================ */
int ipc_receive_packet(sensor_packet_t *pkt)
{
    if (!shared_packet || !data_ready) return -1;

    // Configure timeout for semaphore wait
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    ts.tv_sec += 5;  // 5 second timeout

    if (sem_timedwait(data_ready, &ts) != 0) {
        if (errno == ETIMEDOUT) {
            // Timeout - possible sender failure
            fprintf(stderr, "[IPC] Timeout waiting for data\n");
            return -1;
        }
        perror("sem_timedwait");
        return -1;
    }

    pthread_mutex_lock(&shared_packet->lock);
    
    // Verify shared memory integrity
    if (shared_packet->shm_magic != UPS_SHM_MAGIC) {
        fprintf(stderr, "[IPC] Invalid magic number in shared memory\n");
        pthread_mutex_unlock(&shared_packet->lock);
        return -1;
    }
    
    // Copy packet to local buffer
    memcpy(pkt, shared_packet, sizeof(sensor_packet_t));
    pthread_mutex_unlock(&shared_packet->lock);

    return 0;
}

/* ============================================================
 * ipc_cleanup
 *
 * Releases IPC resources.
 * Intended to be called during orderly shutdown.
 * ============================================================ */
void ipc_cleanup(void)
{
    if (shared_packet) {
        munmap(shared_packet, sizeof(sensor_packet_t));
        shared_packet = NULL;
    }

    if (data_ready) {
        sem_close(data_ready);
        data_ready = NULL;
    }

    shm_unlink(SHM_NAME);
    sem_unlink(SEM_NAME);
}