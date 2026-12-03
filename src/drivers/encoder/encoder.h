#pragma once

#include <stdbool.h>
#include "driver/pulse_cnt.h"

typedef struct Encoder Encoder;
typedef bool (*EncoderRevolutionCb)(Encoder *e, int direction, void *ctx);

struct Encoder {
    uint8_t pinA;
    uint8_t pinB;

    pcnt_unit_handle_t pcntUnit;
    pcnt_channel_handle_t pcntAChannel;
    pcnt_channel_handle_t pcntBChannel;

    int8_t direction; // -1 ccw; 1 cw; 0 dont move
    uint8_t position;
    int count;
    int lastCount;
    float rpm;
    uint32_t lastTimeMs;

    volatile int revolutions;
    EncoderRevolutionCb onRevolution;
    void *onRevolutionCtx;
};

void initEncoder(Encoder *e);
void resetEncoder(Encoder *e);
void updateEncoder(Encoder *e);
void encoderSetRevolutionCallback(Encoder *e, EncoderRevolutionCb cb, void *ctx);
