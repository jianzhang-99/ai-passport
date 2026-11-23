// 自动生成，勿手改。来源 tools/ui_prototype/mascot.js，生成器 tools/gen_mascot_frames.mjs。
#pragma once

#include "lvgl.h"

#define MASCOT_W 32
#define MASCOT_H 28

typedef enum {
    MASCOT_IDLE,
    MASCOT_SYNC,
    MASCOT_HAPPY,
    MASCOT_OFFLINE,
    MASCOT_SLEEP,
    MASCOT_STATE_COUNT,
} mascot_state_t;

typedef enum {
    MASCOT_X4,
    MASCOT_X2,
    MASCOT_X1,
    MASCOT_SCALE_COUNT,
} mascot_scale_t;

typedef struct {
    uint16_t frame_ms;
    uint8_t count;
    const lv_image_dsc_t *const *frames;
} mascot_anim_t;

extern const mascot_anim_t MASCOT_ANIMS[MASCOT_SCALE_COUNT][MASCOT_STATE_COUNT];
