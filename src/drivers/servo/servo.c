#include "servo.h"
#include "esp_err.h"

#define SERVO_FREQ_HZ 50
#define MIN_PULSE_US 500
#define MAX_PULSE_US 2400
#define SERVO_RESOLUTION LEDC_TIMER_13_BIT
#define SERVO_PWM_SPEED_MODE LEDC_LOW_SPEED_MODE

static uint32_t convertAngleToPWM(uint16_t angle) {
    if (angle > SERVO_MAX_ANGLE) angle = SERVO_MAX_ANGLE;
    float pulse_us = MIN_PULSE_US + ((float)angle / SERVO_MAX_ANGLE) * (MAX_PULSE_US - MIN_PULSE_US);
    return (uint32_t)((pulse_us / PERIOD_US) * (1 << SERVO_RESOLUTION));
}

void initServo(Servo *s) {
    ledc_timer_config_t timer_config = {
        .speed_mode = SERVO_PWM_SPEED_MODE,
        .duty_resolution = SERVO_RESOLUTION,
        .timer_num = s->timer,
        .freq_hz = SERVO_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer_config));

    ledc_channel_config_t channel_config = {
        .gpio_num = s->pin,
        .speed_mode = SERVO_PWM_SPEED_MODE,
        .channel = s->channel,
        .timer_sel = s->timer,
        .duty = 0,
        .hpoint = 0
    };
    ESP_ERROR_CHECK(ledc_channel_config(&channel_config));
}

void setServoAngle(Servo *s, uint16_t angle) {
    ledc_set_duty(SERVO_PWM_SPEED_MODE, s->channel, convertAngleToPWM(angle));
    ledc_update_duty(SERVO_PWM_SPEED_MODE, s->channel);
    s->angle = angle;
}