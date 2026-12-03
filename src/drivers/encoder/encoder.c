#include "encoder.h"
#include "esp_err.h"
#include "esp_timer.h"
#include "esp_attr.h"

#include <stdlib.h>

#define ENCODER_PPR 20
#define ENCODER_CPR 80

static bool IRAM_ATTR pcntOnReach(pcnt_unit_handle_t unit, const pcnt_watch_event_data_t *edata, void *user_ctx) {
    Encoder *e = (Encoder *)user_ctx;
    int dir = (edata->watch_point_value > 0) ? 1 : -1;

    e->revolutions += dir;

    if (e->onRevolution) {
        return e->onRevolution(e, dir, e->onRevolutionCtx);
    }
    return false;
}

void initEncoder(Encoder *e) {
    pcnt_unit_config_t unit_config = {
        .high_limit = 80,
        .low_limit = -80,
        .flags.accum_count = true,
    };
    ESP_ERROR_CHECK(pcnt_new_unit(&unit_config, &e->pcntUnit));

    pcnt_unit_add_watch_point(e->pcntUnit, unit_config.high_limit);
    pcnt_unit_add_watch_point(e->pcntUnit, unit_config.low_limit);

    pcnt_event_callbacks_t cbs = {
        .on_reach = pcntOnReach,
    };
    ESP_ERROR_CHECK(pcnt_unit_register_event_callbacks(e->pcntUnit, &cbs, e));

    pcnt_chan_config_t chan_config_0 = {
        .edge_gpio_num = e->pinA,
        .level_gpio_num = e->pinB,
    };
    ESP_ERROR_CHECK(pcnt_new_channel(e->pcntUnit, &chan_config_0, &e->pcntAChannel));

    ESP_ERROR_CHECK(pcnt_channel_set_edge_action(e->pcntAChannel,
        PCNT_CHANNEL_EDGE_ACTION_DECREASE,
        PCNT_CHANNEL_EDGE_ACTION_INCREASE
    ));
   
    ESP_ERROR_CHECK(pcnt_channel_set_level_action(e->pcntAChannel,
        PCNT_CHANNEL_LEVEL_ACTION_KEEP,
        PCNT_CHANNEL_LEVEL_ACTION_INVERSE
    ));

    pcnt_chan_config_t chan_config_1 = {
        .edge_gpio_num = e->pinB,
        .level_gpio_num = e->pinA,
    };
    ESP_ERROR_CHECK(pcnt_new_channel(e->pcntUnit, &chan_config_1, &e->pcntBChannel));

    ESP_ERROR_CHECK(pcnt_channel_set_edge_action(e->pcntBChannel,
        PCNT_CHANNEL_EDGE_ACTION_INCREASE,
        PCNT_CHANNEL_EDGE_ACTION_DECREASE
    ));
   
    ESP_ERROR_CHECK(pcnt_channel_set_level_action(e->pcntBChannel,
        PCNT_CHANNEL_LEVEL_ACTION_KEEP,
        PCNT_CHANNEL_LEVEL_ACTION_INVERSE
    ));

    pcnt_glitch_filter_config_t filter_config = {
        .max_glitch_ns = 1000,
    };
    ESP_ERROR_CHECK(pcnt_unit_set_glitch_filter(e->pcntUnit, &filter_config));
    ESP_ERROR_CHECK(pcnt_unit_enable(e->pcntUnit));
    ESP_ERROR_CHECK(pcnt_unit_clear_count(e->pcntUnit));
    ESP_ERROR_CHECK(pcnt_unit_start(e->pcntUnit));

    e->lastTimeMs = esp_timer_get_time() / 1000;
}

void updateEncoder(Encoder *e) {
    uint32_t currentTimeMs = esp_timer_get_time() / 1000;
    ESP_ERROR_CHECK(pcnt_unit_get_count(e->pcntUnit, &e->count));

    uint32_t timeDelta = currentTimeMs - e->lastTimeMs;
    int countDelta = e->count - e->lastCount;

    e->rpm = (float)countDelta / ENCODER_CPR * (60000.0f / timeDelta);
    e->direction = 0;
    if (e->count > e->lastCount) {
        e->direction = 1;
    } else if (e->count < e->lastCount) {
        e->direction = -1;
    }

    int8_t r = e->count % ENCODER_CPR;
    if (r < 0) r += ENCODER_CPR;
    e->position = r / 4;

    e->lastCount = e->count;
    e->lastTimeMs = currentTimeMs;
}

void resetEncoder(Encoder *e) {
    ESP_ERROR_CHECK(pcnt_unit_clear_count(e->pcntUnit));
    e->count = 0;
    e->lastCount = 0;
    e->position = 0;
    e->direction = 0;
    e->rpm = 0;
    e->revolutions = 0;
    e->lastTimeMs = esp_timer_get_time() / 1000;
}

void encoderSetRevolutionCallback(Encoder *e, EncoderRevolutionCb cb, void *ctx) {
    e->onRevolution = cb;
    e->onRevolutionCtx = ctx;
}