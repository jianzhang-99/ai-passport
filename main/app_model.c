// main/app_model.c —— 见 app_model.h。
#include "app_model.h"

#include <stdio.h>

sky_phase_t sky_phase_for_hour(int hour) {
    hour %= 24;
    if (hour < 0) hour += 24;
    if (hour >= 6 && hour < 8) return SKY_DAWN;
    if (hour >= 8 && hour < 17) return SKY_DAY;
    if (hour >= 17 && hour < 19) return SKY_DUSK;
    return SKY_NIGHT;
}

app_page_t page_next(app_page_t page) {
    return (app_page_t)(((int)page + 1) % PAGE_COUNT);
}

app_page_t page_prev(app_page_t page) {
    return (app_page_t)(((int)page + PAGE_COUNT - 1) % PAGE_COUNT);
}

bool refresh_allowed(bool has_refreshed, int64_t last_ms, int64_t now_ms) {
    if (!has_refreshed) return true;
    return now_ms - last_ms >= REFRESH_MIN_INTERVAL_MS;
}

int hold_percent(int64_t held_ms) {
    if (held_ms < HOLD_SHOW_MS) return -1;
    if (held_ms >= HOLD_DONE_MS) return 100;
    return (int)(((held_ms - HOLD_SHOW_MS) * 100) / (HOLD_DONE_MS - HOLD_SHOW_MS));
}

bool is_sleep_hour(int hour) {
    hour %= 24;
    if (hour < 0) hour += 24;
    return hour >= 23 || hour < 6;
}

mascot_line_t mascot_line_for(const mascot_context_t *ctx) {
    if (ctx->offline) return LINE_OFFLINE;
    if (is_sleep_hour(ctx->hour)) return LINE_NIGHT;
    if (ctx->balance_known && ctx->balance_cents < LOW_BALANCE_CENTS) return LINE_LOW_BALANCE;
    if (!ctx->requests_known) return LINE_UNKNOWN;
    if (ctx->today_requests <= 0) return LINE_NOT_STARTED;
    return LINE_TODAY_COUNT;
}

static size_t clamp_written(int n, size_t size) {
    if (n < 0) return 0;
    if ((size_t)n >= size) return size ? size - 1 : 0;
    return (size_t)n;
}

size_t format_usd(char *out, size_t size, bool known, int64_t cents) {
    if (!size) return 0;
    if (!known) return clamp_written(snprintf(out, size, "--"), size);
    const char *sign = cents < 0 ? "-" : "";
    int64_t v = cents < 0 ? -cents : cents;
    return clamp_written(snprintf(out, size, "%s$%lld.%02lld", sign,
                                  (long long)(v / 100), (long long)(v % 100)), size);
}

size_t format_count(char *out, size_t size, bool known, int64_t value) {
    if (!size) return 0;
    if (!known) return clamp_written(snprintf(out, size, "--"), size);
    if (value < 10000) return clamp_written(snprintf(out, size, "%lld", (long long)value), size);
    // 保留 1 位小数，四舍五入到 0.1 万。
    int64_t tenths = (value + 500) / 1000;
    if (tenths % 10 == 0) {
        return clamp_written(snprintf(out, size, "%lld 万", (long long)(tenths / 10)), size);
    }
    return clamp_written(snprintf(out, size, "%lld.%lld 万",
                                  (long long)(tenths / 10), (long long)(tenths % 10)), size);
}
