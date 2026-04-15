// ============================================================
// process1_utils.c
// Utilities for Process 1
//
// Description:
//   Helper utilities used by Process 1 for timing and
//   terminal configuration. These functions support
//   debugging, logging, and interactive behavior.
//
// Author: Noridel Herron
// ============================================================

#include <stdint.h>
#include <sys/time.h>
#include <termios.h>
#include <unistd.h>

/* ==================== TIMESTAMP ==================== */
/*
 * GET_TIMESTAMP_MS
 *
 * Returns the current system time in milliseconds.
 * Used for logging, timing measurements, and event ordering.
 */
uint64_t GET_TIMESTAMP_MS(void)
{
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (uint64_t)tv.tv_sec * 1000ULL +
           (uint64_t)tv.tv_usec / 1000ULL;
}

/* ==================== RAW TERMINAL ==================== */
/*
 * enable_raw_mode
 *
 * Configures the terminal to raw input mode by disabling:
 *   - Canonical input (line buffering)
 *   - Input echo
 *
 * Useful for non-blocking or character-based input handling.
 */
void enable_raw_mode(void)
{
    struct termios t;
    tcgetattr(STDIN_FILENO, &t);
    t.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &t);
}
