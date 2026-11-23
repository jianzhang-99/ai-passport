// tests/test_app_model.c —— main/app_model.c 的主机测试。
#include "app_model.h"

#include <stdio.h>
#include <string.h>

static int failures;
#define CHECK(cond) do { if (!(cond)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)
#define CHECK_STR(got, want) do { if (strcmp((got), (want)) != 0) { printf("FAIL %s:%d got \"%s\" want \"%s\"\n", __FILE__, __LINE__, (got), (want)); failures++; } } while (0)

static void test_sky(void) {
    CHECK(sky_phase_for_hour(0) == SKY_NIGHT);
    CHECK(sky_phase_for_hour(5) == SKY_NIGHT);
    CHECK(sky_phase_for_hour(6) == SKY_DAWN);
    CHECK(sky_phase_for_hour(7) == SKY_DAWN);
    CHECK(sky_phase_for_hour(8) == SKY_DAY);
    CHECK(sky_phase_for_hour(16) == SKY_DAY);
    CHECK(sky_phase_for_hour(17) == SKY_DUSK);
    CHECK(sky_phase_for_hour(18) == SKY_DUSK);
    CHECK(sky_phase_for_hour(19) == SKY_NIGHT);
    CHECK(sky_phase_for_hour(23) == SKY_NIGHT);
    CHECK(sky_phase_for_hour(24) == SKY_NIGHT);
    CHECK(sky_phase_for_hour(-1) == SKY_NIGHT);
    CHECK(sky_phase_for_hour(30) == SKY_DAWN);
}

static void test_pages(void) {
    CHECK(page_next(PAGE_HOME) == PAGE_USAGE);
    CHECK(page_next(PAGE_USAGE) == PAGE_PASSPORT);
    CHECK(page_next(PAGE_PASSPORT) == PAGE_HOME);
    CHECK(page_prev(PAGE_HOME) == PAGE_PASSPORT);
    CHECK(page_prev(PAGE_PASSPORT) == PAGE_USAGE);
    CHECK(page_prev(PAGE_USAGE) == PAGE_HOME);
}

static void test_refresh(void) {
    CHECK(refresh_allowed(false, 0, 0));
    CHECK(!refresh_allowed(true, 1000, 1000));
    CHECK(!refresh_allowed(true, 1000, 10999));
    CHECK(refresh_allowed(true, 1000, 11000));
}

static void test_hold(void) {
    CHECK(hold_percent(0) == -1);
    CHECK(hold_percent(499) == -1);
    CHECK(hold_percent(500) == 0);
    CHECK(hold_percent(1750) == 50);
    CHECK(hold_percent(2999) == 99);
    CHECK(hold_percent(3000) == 100);
    CHECK(hold_percent(9000) == 100);
}

static void test_lines(void) {
    mascot_context_t c = { .hour = 14, .balance_known = true, .balance_cents = 1250,
                           .requests_known = true, .today_requests = 128 };
    CHECK(mascot_line_for(&c) == LINE_TODAY_COUNT);
    c.today_requests = 0;
    CHECK(mascot_line_for(&c) == LINE_NOT_STARTED);
    c.requests_known = false;
    CHECK(mascot_line_for(&c) == LINE_UNKNOWN);
    c.requests_known = true;
    c.balance_cents = 99;
    CHECK(mascot_line_for(&c) == LINE_LOW_BALANCE);
    c.balance_cents = 100;
    CHECK(mascot_line_for(&c) != LINE_LOW_BALANCE);
    c.balance_known = false;
    c.balance_cents = 0;
    CHECK(mascot_line_for(&c) != LINE_LOW_BALANCE);  // 余额未知时不能说余额低
    c.hour = 23;
    CHECK(mascot_line_for(&c) == LINE_NIGHT);
    c.hour = 5;
    CHECK(mascot_line_for(&c) == LINE_NIGHT);
    c.hour = 6;
    CHECK(mascot_line_for(&c) != LINE_NIGHT);
    c.hour = 23;
    c.offline = true;
    CHECK(mascot_line_for(&c) == LINE_OFFLINE);  // 离线优先于夜里
}

static void test_format(void) {
    char b[24];
    format_usd(b, sizeof b, true, 1250); CHECK_STR(b, "$12.50");
    format_usd(b, sizeof b, true, 80); CHECK_STR(b, "$0.80");
    format_usd(b, sizeof b, true, 0); CHECK_STR(b, "$0.00");
    format_usd(b, sizeof b, true, -305); CHECK_STR(b, "-$3.05");
    format_usd(b, sizeof b, false, 1250); CHECK_STR(b, "--");
    format_count(b, sizeof b, true, 0); CHECK_STR(b, "0");
    format_count(b, sizeof b, true, 9999); CHECK_STR(b, "9999");
    format_count(b, sizeof b, true, 10000); CHECK_STR(b, "1 万");
    format_count(b, sizeof b, true, 12345); CHECK_STR(b, "1.2 万");
    format_count(b, sizeof b, true, 12500); CHECK_STR(b, "1.3 万");
    format_count(b, sizeof b, true, 1234567); CHECK_STR(b, "123.5 万");
    format_count(b, sizeof b, false, 5); CHECK_STR(b, "--");
    char small[4];
    size_t n = format_usd(small, sizeof small, true, 1250);
    CHECK(n == 3 && strlen(small) == 3);  // 截断仍以 NUL 结尾
}

int main(void) {
    test_sky();
    test_pages();
    test_refresh();
    test_hold();
    test_lines();
    test_format();
    if (failures) {
        printf("test_app_model: %d failure(s)\n", failures);
        return 1;
    }
    printf("test_app_model: OK\n");
    return 0;
}
