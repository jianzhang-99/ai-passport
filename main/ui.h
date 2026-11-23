// main/ui.h —— 志恒 AI 伙伴的界面：像素小世界（天空、地面、告示牌、右侧按键牌）。
// 设计稿见 tools/ui_prototype/index.html；所有函数都要求调用方持有 bsp_lvgl_lock()。
#pragma once

#include "app_model.h"

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    SCR_BOOT = 0,
    SCR_WIFI_WAIT,
    SCR_WIFI_PHONE,
    SCR_WIFI_CONNECTING,
    SCR_WIFI_FAIL,
    SCR_BIND_CODE,
    SCR_BIND_REVOKED,
    SCR_BIND_CONFIRM,
    SCR_BIND_DONE,
    SCR_STAMP_DAY,
    SCR_UNREGISTERED,
    SCR_HOME,
    SCR_USAGE,
    SCR_PASSPORT,
    SCR_RECONFIG,
    SCR_COUNT,
} ui_screen_t;

#define UI_WEEK_DAYS 7

typedef struct {
    ui_screen_t screen;
    sky_phase_t sky;
    int hour;
    int minute;
    int battery;             // 0–100，-1 未知
    bool offline;
    bool syncing;            // 刷新中：OK 牌显示 ...
    bool happy;              // 刚刷新成功
    int plus;                // >0 时在小恒身边冒出 +N
    const char *bubble;      // NULL 时按数据决定小恒说什么

    bool balance_known;
    int64_t balance_cents;
    bool requests_known;
    int today_requests;
    int64_t today_tokens;
    int64_t today_cost_cents;
    int week[UI_WEEK_DAYS];  // 最后一个是今天
    const char *week_labels[UI_WEEK_DAYS];
    bool week_stamped[UI_WEEK_DAYS];
    int stamps_total;

    int updated_hour;        // -1 表示刚刚更新
    int updated_minute;
    int hold_pct;            // 护照页长按进度，-1 不显示
    int code_seconds_left;   // 绑定码剩余秒数
    const char *device_id;
    const char *ap_name;
    const char *ssid;
    const char *fw_version;
    const char *bind_code;   // "482 913"
    const char *mac_hex;
} ui_view_t;

// 清空当前屏幕并按 view 重画。
void ui_render(const ui_view_t *view);

// 动画节拍：小恒换帧、OK 牌闪烁。由 LVGL 定时器驱动，ui_render 后自动运行。
void ui_init(void);
