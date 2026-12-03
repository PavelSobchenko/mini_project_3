#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>
#include "esp_timer.h"

#define SEVDIG_DIGITS 4

typedef struct SevDigScreen SevDigScreen;

struct SevDigScreen {
    uint8_t digitPins[SEVDIG_DIGITS];
    uint8_t clckPin;
    uint8_t latchPin;
    uint8_t dataPin;
    bool isCommonAnode;

    volatile uint8_t segments[SEVDIG_DIGITS];
    uint8_t current;
    esp_timer_handle_t timer;
};

void sevDigScreenInit(SevDigScreen *s);
void sevDigSetDigit(SevDigScreen *s, size_t pos, uint8_t digit);
void sevDigSetChar(SevDigScreen *s, size_t pos, char c);
void sevDigSetText(SevDigScreen *s, const char *text);
void sevDigSetDot(SevDigScreen *s, size_t pos, bool on);
void sevDigClear(SevDigScreen *s);
