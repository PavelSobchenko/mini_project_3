#include "app.h"
#include "app_config.h"
#include "button.h"
#include "buzzer.h"
#include "encoder.h"
#include "logger.h"
#include "servo.h"
#include "seven_digit_screen.h"

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"

static const Note OPEN_NOTES[] = {
    { NOTE_C5, 16 },
    { NOTE_E5, 16 },
    { NOTE_G5, 16 },
    { NOTE_C6, 4 },
};
const Melody MEL_OPEN = MELODY(OPEN_NOTES, 120);

static const Note CLOSE_NOTES[] = {
    { NOTE_G5, 16 },
    { NOTE_C5, 8 },
};
const Melody MEL_CLOSE = MELODY(CLOSE_NOTES, 120);

static const Note LOCK_NOTES[] = {
    { NOTE_C5, 16 },
    { NOTE_G4, 16 },
    { NOTE_C4, 8 },
    { REST,    16 },
    { NOTE_C4, 16 },
};
const Melody MEL_LOCK = MELODY(LOCK_NOTES, 120);

static const Note BLOCK_NOTES[] = {
    { NOTE_G4,  4 },
    { NOTE_FS4, 4 },
    { NOTE_F4,  4 },
    { NOTE_E4, -2 },
};
const Melody MEL_BLOCK = MELODY(BLOCK_NOTES, 90);

static void onEncoderButtonPress(Button *b);
static void onEncoderButtonLongPress(Button *b);
static void resetInput(void);
static void checkPassword(void);
static void showPasswordInput(void);
static void logPasswordInput(void);
static uint8_t getCurrentDigit(void);
static uint32_t getNowMs(void);
static bool passwordEquals(const int8_t *a, const int8_t *b, size_t len);

typedef enum {
    APP_MODE_BLOCKED,
    APP_MODE_LOCKED,
    APP_MODE_INPUT,
    APP_MODE_CLOSED,
    APP_MODE_OPEN,
} AppMode;

typedef struct {
    // pherephiral
    Logger logger;
    Button encoderButton;
    Encoder encoder;
    Buzzer buzzer;
    Servo servo;
    SevDigScreen screen;

    // state
    AppMode mode;
    uint8_t triesCount;
    size_t carretIndex;
    uint8_t prevDigit;
    int8_t password[PASSWORD_LENGTH];
    int8_t prevPassword[PASSWORD_LENGTH];
    int8_t correctPassword[PASSWORD_LENGTH];
    uint32_t lastEncoderUpdateMs;
} AppState;

static AppState app = {
    .logger = { .tag = "mini_project_3" },
    .encoderButton = {
        .pin = ENCODER_BUTTON_PIN,
        .onPress = &onEncoderButtonPress,
        .onLongPress = &onEncoderButtonLongPress,
    },
    .encoder = {
        .pinA = ENCODER_A_PIN,
        .pinB = ENCODER_B_PIN,
    },
    .servo = {
        .pin = SERVO_PIN,
        .timer = LEDC_TIMER_0,
        .channel = LEDC_CHANNEL_0,
    },
    .screen = {
        .digitPins = { SCREEN_FIRST_DIGIT_PIN, SCREEN_SECOND_DIGIT_PIN,
                   SCREEN_THIRD_DIGIT_PIN, SCREEN_FOURTH_DIGIT_PIN },
        .clckPin = SCREEN_CLICK_PIN,
        .latchPin = SCREEN_LATCH_PIN,
        .dataPin  = SCREEN_DATA_PIN,
        .isCommonAnode = false,
    },
    .buzzer = {
        .pin = BUZZ_PIN,
        .timer = LEDC_TIMER_1,
        .channel = LEDC_CHANNEL_1,
        .res = LEDC_TIMER_10_BIT,
        .duty = (1 << (LEDC_TIMER_10_BIT - 1)),
        .mode = LEDC_LOW_SPEED_MODE
    },

    .mode = APP_MODE_LOCKED,
    .triesCount = MAX_TRIES_COUNT,
    .correctPassword = { 0, 0, 0, 0 },
};

static uint8_t getCurrentDigit(void) {
    return app.encoder.position % (MAX_NUM + 1);
}

static uint32_t getNowMs() {
    return esp_timer_get_time() / 1000;
}

static bool passwordEquals(const int8_t *a, const int8_t *b, size_t len) {
    uint8_t diff = 0;
    for (size_t i = 0; i < len; i++) {
        diff |= a[i] ^ b[i];
    }
    return diff == 0;
}

static void updateScreen(void) {
    switch (app.mode) {
        case APP_MODE_LOCKED:
            sevDigSetText(&app.screen, "----");
            return;

        case APP_MODE_BLOCKED:
            sevDigSetText(&app.screen, "BLOC");
            return;

        case APP_MODE_INPUT:
            for (size_t i = 0; i < SEVDIG_DIGITS; i++) {
                if (i == app.carretIndex) {
                    sevDigSetDigit(&app.screen, i, getCurrentDigit());
                    sevDigSetDot(&app.screen, i, true);
                } else if (app.password[i] == EMPTY_NUM) {
                    sevDigSetChar(&app.screen, i, '-');
                } else {
                    sevDigSetDigit(&app.screen, i, app.password[i]);
                }
            }
            return;

        case APP_MODE_CLOSED:
            sevDigSetText(&app.screen, "CLOS");
            return;

        case APP_MODE_OPEN:
            sevDigSetText(&app.screen, "OPEN");
            return;

        default:
            sevDigClear(&app.screen);
    }
}

static void updateServo(void) {
    // always wait until safe is changing its state
    uint8_t targetAngle = app.mode == APP_MODE_OPEN ? OPEN_ANGLE : CLOSE_ANGLE;
    if (app.servo.angle != targetAngle) {
        setServoAngle(&app.servo, targetAngle);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

static void handleAppMode(void) {
    updateScreen();
    updateServo();
}

static void showPasswordInput(void) {
    char buf[PASSWORD_LENGTH * 2 + 2 + 1];
    size_t pos = 0;

    for (size_t i = 0; i < PASSWORD_LENGTH; i++) {
        if (i == app.carretIndex) {
            buf[pos++] = '(';
            buf[pos++] = '0' + getCurrentDigit();
            buf[pos++] = ')';
        } else if (app.password[i] == EMPTY_NUM) {
            buf[pos++] = '*';
        } else {
            buf[pos++] = '0' + app.password[i];
        }
        buf[pos++] = ' ';
    }
    buf[pos - 1] = '\0';

    logInfo(&app.logger, "password input: %s", buf);
}

static void logPasswordInput(void) {
    uint8_t digit = getCurrentDigit();
    bool hasInputChandeg = !passwordEquals(app.password, app.prevPassword, PASSWORD_LENGTH);
    if (!hasInputChandeg && digit == app.prevDigit) {
        return;
    }

    showPasswordInput();
    memcpy(app.prevPassword, app.password, PASSWORD_LENGTH);
    app.prevDigit = digit;
}

static void checkPassword(void) {
    if (passwordEquals(app.correctPassword, app.password, PASSWORD_LENGTH)) {
        app.mode = APP_MODE_OPEN;
        logSuccess(&app.logger, "storage is open!");
        playMelody(&app.buzzer, &MEL_OPEN, getNowMs());
    } else {
        app.triesCount--;
        resetInput();
        if (app.triesCount > 0) {
            app.mode = APP_MODE_LOCKED;
            playMelody(&app.buzzer, &MEL_LOCK, getNowMs());
            logWarning(&app.logger, "Invalid password, you have %d more tries", app.triesCount);
        } else {
            app.mode = APP_MODE_BLOCKED;
            playMelody(&app.buzzer, &MEL_BLOCK, getNowMs());
            logError(&app.logger, "You tries is over!");
        }
    }
}

static void resetInput() {
    for (size_t i = 0; i < PASSWORD_LENGTH; i++) {
        app.password[i] = EMPTY_NUM;
        app.prevPassword[i] = EMPTY_NUM;
    }

    app.carretIndex = 0;
    showPasswordInput();
}

static void onEncoderButtonPress(Button *b) {
    if (app.mode == APP_MODE_INPUT) {
        app.password[app.carretIndex] = getCurrentDigit();
        app.carretIndex++;
        resetEncoder(&app.encoder);

        if (app.carretIndex == PASSWORD_LENGTH) {
            checkPassword();
        }
    } else if (app.mode == APP_MODE_CLOSED) {
        app.mode = APP_MODE_OPEN;
        playMelody(&app.buzzer, &MEL_OPEN, getNowMs());
    } else if (app.mode == APP_MODE_OPEN) {
        app.mode = APP_MODE_CLOSED;
        playMelody(&app.buzzer, &MEL_CLOSE, getNowMs());
    }
}
static void onEncoderButtonLongPress(Button *b) {
    if (app.mode == APP_MODE_INPUT) {
        if (app.carretIndex > 0) app.carretIndex--;
        else app.mode = APP_MODE_LOCKED;
        app.password[app.carretIndex] = EMPTY_NUM;
        resetEncoder(&app.encoder);
        return;
    }

    if (app.mode == APP_MODE_CLOSED || app.mode == APP_MODE_OPEN) {
        app.mode = APP_MODE_LOCKED;
        app.triesCount = MAX_TRIES_COUNT;
        resetInput();
        playMelody(&app.buzzer, &MEL_LOCK, getNowMs());
    }
}

void appInit(void) {
    initServo(&app.servo);
    initEncoder(&app.encoder);
    initButton(&app.encoderButton);
    initBuzzer(&app.buzzer);
    sevDigScreenInit(&app.screen);

    resetInput();
    setServoAngle(&app.servo, CLOSE_ANGLE);
    vTaskDelay(pdMS_TO_TICKS(1000));
}

void appStart(void) {
    while(1) {
        uint32_t nowMs = getNowMs();

        if (app.mode != APP_MODE_BLOCKED) {

            updateEncoder(&app.encoder);
            updateButton(&app.encoderButton, nowMs);

            if (app.mode == APP_MODE_LOCKED && app.encoder.direction != 0) {
                app.mode = APP_MODE_INPUT;
                resetEncoder(&app.encoder);
            }

            handleAppMode();
            logPasswordInput();
        }
        updateBuzzer(&app.buzzer, nowMs);
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}