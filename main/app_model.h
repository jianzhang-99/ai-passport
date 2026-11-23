// main/app_model.h —— 志恒 AI 伙伴的纯逻辑：天空时段、翻页、刷新节流、长按进度、
// 小恒说的话和数字格式。不依赖 ESP-IDF 和 LVGL，由 tests/test_app_model.c 覆盖。
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    SKY_DAWN = 0,
    SKY_DAY,
    SKY_DUSK,
    SKY_NIGHT,
    SKY_GREY,   // 离线或出错
    SKY_COUNT,
} sky_phase_t;

// 北京时间小时（0–23）对应的天空：6–7 清晨，8–16 白天，17–18 傍晚，其余夜里。
sky_phase_t sky_phase_for_hour(int hour);

typedef enum {
    PAGE_HOME = 0,
    PAGE_USAGE,
    PAGE_PASSPORT,
    PAGE_COUNT,
} app_page_t;

app_page_t page_next(app_page_t page);  // 下键
app_page_t page_prev(app_page_t page);  // 上键

// 两次手动刷新至少间隔这么久。
#define REFRESH_MIN_INTERVAL_MS 10000
bool refresh_allowed(bool has_refreshed, int64_t last_ms, int64_t now_ms);

// 长按 OK：按住超过 HOLD_SHOW_MS 才显示进度，累计 HOLD_DONE_MS 完成。
#define HOLD_SHOW_MS 500
#define HOLD_DONE_MS 3000
// 返回 -1 表示还不显示进度，否则 0–100。
int hold_percent(int64_t held_ms);

typedef struct {
    int hour;               // 北京时间小时
    bool offline;
    bool balance_known;
    int64_t balance_cents;  // 美分
    bool requests_known;
    int today_requests;
} mascot_context_t;

typedef enum {
    LINE_NIGHT = 0,      // 夜深了
    LINE_OFFLINE,        // 连上网我会自己更新
    LINE_LOW_BALANCE,    // 余额快用完了
    LINE_NOT_STARTED,    // 今天还没开工
    LINE_TODAY_COUNT,    // 今天帮你跑了 N 次
    LINE_UNKNOWN,        // 数据还没取到
} mascot_line_t;

// 低于这个余额（美分）提醒充值。
#define LOW_BALANCE_CENTS 100
mascot_line_t mascot_line_for(const mascot_context_t *ctx);
bool is_sleep_hour(int hour);  // 23:00–05:59 小恒闭眼

// "$12.50"；未知写 "--"。返回写入长度（不含结尾 NUL）。
size_t format_usd(char *out, size_t size, bool known, int64_t cents);
// 小于 1 万写整数，否则 "1.2 万"；未知写 "--"。
size_t format_count(char *out, size_t size, bool known, int64_t value);
