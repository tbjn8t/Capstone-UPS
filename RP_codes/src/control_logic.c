
#include <stdio.h>
#include <unistd.h>
#include <stdint.h>
#include <math.h>
#include "processes_functions.h"
#include "ups_packets.h"

// ESP32 PWM header files
#include "driver/ledc.h" 
#include "esp_err.h" 
#include "esp_log.h" 

// Shared memory
extern sensor_packet_t *shared_packet;

// Cosntants used in logic_thread_2.c
// ===================================================================
#define VREG_MIN_THRESHOLD 12.0f
#define IBAT_DISCHARGE_THRESHOLD -0.1f

#define CHARGE_DISABLE        0
#define CHARGE_CV             1   
#define CHARGE_CC             2
#define CHARGE_FLOAT          3

#define CHARGE_LIMIT_A        1.0f   // CC current limit
#define V_CV_threshold        14.4f  // Stop charging above this
#define V_FLOAT               13.5f  // Stop CC->CV
#define A_FLOAT_threshold    0.25f  // Stop CV->Float
#define V_MAX                 15.0f  // Maximum battery voltage
// =====================================================================

// PWM limits
#define PWM_GPIO 25
#define DUTY_MAX 0.80f
#define DUTY_MIN 0.0f

// Voltage targets
#define V_CV_TARGET 14.4f
#define V_FLOAT     13.5f

// PI gains
#define KP_I 0.05f
#define KI_I 0.01f

#define KP_V 0.05f
#define KI_V 0.01f

// Control state
static float duty = 0.2f;
static float err_i_int = 0.0f;
static float err_v_int = 0.0f;
static int prev_mode = -1;

//PWM init
void pwm_init() {
    ledc_timer_config_t timer = {
        .speed_mode = LEDC_HIGH_SPEED_MODE,
        .timer_num = LEDC_TIMER_0,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .freq_hz = 31250, // 31.25 kHz
        .clk_cfg = LEDC_AUTO_CLK
    };
    esp_err_t ret = ledc_timer_config(&timer);
    if (ret != ESP_OK) {
        printf("[PWM] Timer config failed! err=%d\n", ret);
    }

    ledc_channel_config_t channel = {
        .gpio_num = PWM_GPIO,
        .speed_mode = LEDC_HIGH_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0
    };
    ret = ledc_channel_config(&channel);
    if (ret != ESP_OK) {
        printf("[PWM] Channel config failed! err=%d\n", ret)
    }
}

// ESP32 PWM output
void set_pwm_duty(float duty) {
    uint32_t pwm_val = (uint32_t)(duty * 1023); // 10-bit resolution
    ledc_set_duty(LEDC_HIGH_SPEED_MODE, LEDC_CHANNEL_0, pwm_val);
    ledc_update_duty(LEDC_HIGH_SPEED_MODE, LEDC_CHANNEL_0);
}

void* control_thread(void *arg)
{
    (void)arg;

    printf("[CTRL] Control thread started\n");

    sensor_packet_t pkt;

    while (1)
    { 
        p2_get_latest(&pkt);

        float v_bat = pkt.v_bat;
        float i_bat = pkt.i_bat;
        int mode = pkt.charge_mode;
        float current_limit = pkt.charge_current_limit;

        if (mode != prev_mode) {
            err_i_int = 0.0f;
            err_v_int = 0.0f;
            prev_mode = mode;
        }

// ================= CONTROL LOGIC ================= \\
        // CHARGE_DISABLE state
        if (mode == CHARGE_DISABLE)
        {
            duty = 0.0f;
            err_i_int = 0.0f;
            err_v_int = 0.0f;
        }

        // CC state
        else if (mode == CHARGE_CC)
        {
            float error = current_limit - i_bat;
            err_i_int += error;
            duty += KP_I * error + KI_I * err_i_int;
        }

        // CV state
        else if (mode == CHARGE_CV)
        {
            float error = V_CV_TARGET - v_bat;
            err_v_int += error;
            duty += KP_V * error + KI_V * err_v_int;
        }

        else if (mode == CHARGE_FLOAT) {
            float error = V_FLOAT - v_bat;
            err_v_int += error;
            duty += KP_V * error + KI_V * err_v_int;
        }

        // ================= CLAMP DUTY =================
        if (duty > DUTY_MAX) duty = DUTY_MAX;
        if (duty < DUTY_MIN) duty = DUTY_MIN;

        // ================= APPLY PWM =================
        set_pwm_duty(duty);

        // ================= DEBUG =================
        printf("[CTRL] Mode=%d V=%.2f I=%.2f Duty=%.3f\n",
               mode, v_bat, i_bat, duty);

        // Fast control loop (IMPORTANT)
        usleep(1000); // 1 kHz
    }

    return NULL;
}