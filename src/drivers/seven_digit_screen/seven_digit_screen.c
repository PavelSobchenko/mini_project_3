#include "seven_digit_screen.h"
#include "driver/gpio.h"
#include "esp_err.h"

#define TIMER_INTRVAL_US 2000
#define SEG_A  (1 << 0)
#define SEG_B  (1 << 1)
#define SEG_C  (1 << 2)
#define SEG_D  (1 << 3)
#define SEG_E  (1 << 4)
#define SEG_F  (1 << 5)
#define SEG_G  (1 << 6)
#define SEG_DP (1 << 7)

static const uint8_t DIGIT_MASKS[10] = {
    [0] = SEG_A | SEG_B | SEG_C | SEG_D | SEG_E | SEG_F,
    [1] = SEG_B | SEG_C,
    [2] = SEG_A | SEG_B | SEG_G | SEG_E | SEG_D,
    [3] = SEG_A | SEG_B | SEG_G | SEG_C | SEG_D,
    [4] = SEG_F | SEG_G | SEG_B | SEG_C,
    [5] = SEG_A | SEG_F | SEG_G | SEG_C | SEG_D,
    [6] = SEG_A | SEG_F | SEG_G | SEG_E | SEG_D | SEG_C,
    [7] = SEG_A | SEG_B | SEG_C,
    [8] = SEG_A | SEG_B | SEG_C | SEG_D | SEG_E | SEG_F | SEG_G,
    [9] = SEG_A | SEG_B | SEG_C | SEG_D | SEG_F | SEG_G,
};

static uint8_t charToMask(char c) {
    if (c >= '0' && c <= '9') return DIGIT_MASKS[c - '0'];

    switch (c) {
        case 'A': case 'a': return SEG_A | SEG_B | SEG_C | SEG_E | SEG_F | SEG_G;
        case 'B': case 'b': return SEG_C | SEG_D | SEG_E | SEG_F | SEG_G;          
        case 'C':           return SEG_A | SEG_D | SEG_E | SEG_F;
        case 'c':           return SEG_D | SEG_E | SEG_G;
        case 'D': case 'd': return SEG_B | SEG_C | SEG_D | SEG_E | SEG_G;          
        case 'E': case 'e': return SEG_A | SEG_D | SEG_E | SEG_F | SEG_G;
        case 'F': case 'f': return SEG_A | SEG_E | SEG_F | SEG_G;
        case 'G': case 'g': return SEG_A | SEG_C | SEG_D | SEG_E | SEG_F;
        case 'H':           return SEG_B | SEG_C | SEG_E | SEG_F | SEG_G;
        case 'h':           return SEG_C | SEG_E | SEG_F | SEG_G;
        case 'I':           return SEG_E | SEG_F;                              
        case 'i':           return SEG_C;
        case 'J': case 'j': return SEG_B | SEG_C | SEG_D | SEG_E;
        case 'L': case 'l': return SEG_D | SEG_E | SEG_F;
        case 'N': case 'n': return SEG_C | SEG_E | SEG_G;                      
        case 'O':           return SEG_A | SEG_B | SEG_C | SEG_D | SEG_E | SEG_F;
        case 'o':           return SEG_C | SEG_D | SEG_E | SEG_G;
        case 'P': case 'p': return SEG_A | SEG_B | SEG_E | SEG_F | SEG_G;
        case 'Q': case 'q': return SEG_A | SEG_B | SEG_C | SEG_F | SEG_G;      
        case 'R': case 'r': return SEG_E | SEG_G;                              
        case 'S': case 's': return SEG_A | SEG_C | SEG_D | SEG_F | SEG_G;      
        case 'T': case 't': return SEG_D | SEG_E | SEG_F | SEG_G;              
        case 'U':           return SEG_B | SEG_C | SEG_D | SEG_E | SEG_F;
        case 'u':           return SEG_C | SEG_D | SEG_E;
        case 'Y': case 'y': return SEG_B | SEG_C | SEG_D | SEG_F | SEG_G;
        case 'Z': case 'z': return SEG_A | SEG_B | SEG_D | SEG_E | SEG_G;      

        case '-': return SEG_G;
        case '_': return SEG_D;
        case '=': return SEG_D | SEG_G;
        case '\'': return SEG_F;
        case '"': return SEG_B | SEG_F;
        case '[': return SEG_A | SEG_D | SEG_E | SEG_F;
        case ']': return SEG_A | SEG_B | SEG_C | SEG_D;
        case '?': return SEG_A | SEG_B | SEG_E | SEG_G;

        default:  return 0;
    }
}

static void setDigitPin(SevDigScreen *s, size_t index, bool on) {
    gpio_set_level(s->digitPins[index], s->isCommonAnode ? on : !on);
}

static void shiftOut(SevDigScreen *s, uint8_t mask) {
    if (s->isCommonAnode) mask = ~mask;
    gpio_set_level(s->latchPin, 0);

    for (int i = 7; i >= 0; i--) {
        gpio_set_level(s->dataPin, (mask >> i) & 1);
        gpio_set_level(s->clckPin, 1);
        gpio_set_level(s->clckPin, 0);
    }

    gpio_set_level(s->latchPin, 1);
}

static void sevDigSetSegments(SevDigScreen *s, size_t pos, uint8_t mask) {
    s->segments[pos] = mask;
}

static void onRefreshCallback(void *args) {
    SevDigScreen *s = (SevDigScreen *)args;
    setDigitPin(s, s->current, false);
    s->current = (s->current + 1) % SEVDIG_DIGITS;
    shiftOut(s, s->segments[s->current]);
    setDigitPin(s, s->current, true);
}

void sevDigScreenInit(SevDigScreen *s) {
    uint64_t bitMask = ((1ULL << s->clckPin)
        | (1ULL << s->dataPin)
        | (1ULL << s->latchPin));
    
    for (size_t i = 0; i < SEVDIG_DIGITS; i++) {
        bitMask |= (1ULL << s->digitPins[i]);
    }

    gpio_config_t conf = {
        .intr_type = GPIO_INTR_DISABLE,
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = bitMask,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .pull_up_en = GPIO_PULLUP_DISABLE
    };
    ESP_ERROR_CHECK(gpio_config(&conf));

    for (size_t i = 0; i < SEVDIG_DIGITS; i++) {
        setDigitPin(s, i, false);
        s->segments[i] = 0;
    }

    gpio_set_level(s->clckPin, 0);
    gpio_set_level(s->latchPin, 0);
    s->current = 0;
    shiftOut(s, 0);

    const esp_timer_create_args_t timerArgs = {
        .callback = &onRefreshCallback,
        .arg = s,
        .name = "sevdig"
    };

    ESP_ERROR_CHECK(esp_timer_create(&timerArgs, &s->timer));
    ESP_ERROR_CHECK(esp_timer_start_periodic(s->timer, TIMER_INTRVAL_US));

    // setDigitPin(s, 0, true);
    // shiftOut(s, 0x01); // a
    // shiftOut(s, 0x02); // b
    // shiftOut(s, 0x04); // c
    // shiftOut(s, 0x08); // d
    // shiftOut(s, 0x10); // e
    // shiftOut(s, 0x20); // f
    // shiftOut(s, 0x40); // g
    // shiftOut(s, 0x80); // dp
}

void sevDigSetDigit(SevDigScreen *s, size_t pos, uint8_t digit) {
    sevDigSetSegments(s, pos, DIGIT_MASKS[digit]);
}

void sevDigSetChar(SevDigScreen *s, size_t pos, char c) {
    sevDigSetSegments(s, pos, charToMask(c));
}

void sevDigSetDot(SevDigScreen *s, size_t pos, bool on) {
    if (on) {
        sevDigSetSegments(s, pos, s->segments[pos] | SEG_DP);
    } else {
        sevDigSetSegments(s, pos, s->segments[pos] & ~SEG_DP);
    }
}

void sevDigSetText(SevDigScreen *s, const char *text) {
    for (size_t pos = 0; pos < SEVDIG_DIGITS; pos++) {
        s->segments[pos] = text[pos] != '\0' ? charToMask(text[pos]) : 0;
    }
}

void sevDigClear(SevDigScreen *s) {
    for (size_t pos = 0; pos < SEVDIG_DIGITS; pos++) {
        s->segments[pos] = 0;
    }
}