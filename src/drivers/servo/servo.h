#pragma once

#include "driver/ledc.h"

#define PERIOD_US 20000
#define SERVO_MIN_ANGLE 0
#define SERVO_MAX_ANGLE 180

typedef struct Servo Servo;

struct Servo {
    uint8_t pin;
    ledc_timer_t timer;
    ledc_channel_t channel;

    uint8_t angle;
};

void initServo(Servo *s);
void setServoAngle(Servo *s, uint16_t angle);