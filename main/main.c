// main/main.c —— 志恒 AI 伙伴 V1 界面预览固件。
//
// 这一版不联网，数字是示例数据，用来在真屏上核对界面、动画和按键手感。
// 主页 / 用量 / 护照三页：上键、下键翻页，OK 刷新（模拟 1.2 秒）。
// 护照页长按 OK 3 秒进入重新配网确认。
// 预览专用：在主页或用量页长按 OK，切到下一个场景（傍晚、深夜、清晨、余额低、
// 离线，再依次是开机、配网、绑定、盖章、未登记各屏）；在这些单屏上按下键看下一屏、
// 上键看上一屏。
#include "app_model.h"
#include "key_guard.h"
#include "ui.h"

#include "bsp_battery.h"
#include "bsp_button.h"
#include "bsp_display.h"
#include "bsp_i2c.h"
#include "bsp_pins.h"

#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include <string.h>

static const char *TAG = "partner";

#define FW_VERSION "1.0.0-preview"
#define INPUT_QUEUE_DEPTH 8
#define LOOP_MS 50

typedef struct {
    bsp_btn_t btn;
    bsp_btn_ev_t event;
} input_event_t;

static QueueHandle_t s_queue;
static volatile bool s_input_ready;

// 按键唤醒时那颗键在启动期间还按着，先吞掉它的动作，松手后再响应（见 key_guard.h）。
#define KEY_GUARD_MAX_US (10LL * 1000 * 1000)
static key_guard_t s_key_guard;

/* ---------------- 预览场景 ---------------- */
typedef struct {
    ui_screen_t screen;   // SCR_HOME 表示三页可翻的主界面
    int hour, minute;
    bool offline;
    int64_t balance_cents;
    int today_requests;
} scene_t;

static const scene_t SCENES[] = {
    { SCR_HOME, 14, 32, false, 1250, 128 },
    { SCR_HOME, 17, 48, false, 1250, 128 },
    { SCR_HOME, 23, 40, false, 1250, 128 },
    { SCR_HOME, 7, 20, false, 1250, 0 },
    { SCR_HOME, 14, 32, false, 80, 128 },
    { SCR_HOME, 14, 32, true, 1250, 128 },
    { SCR_BOOT, 7, 0, false, 0, 0 },
    { SCR_WIFI_WAIT, 14, 32, false, 0, 0 },
    { SCR_WIFI_PHONE, 14, 32, false, 0, 0 },
    { SCR_WIFI_CONNECTING, 14, 32, false, 0, 0 },
    { SCR_WIFI_FAIL, 14, 32, false, 0, 0 },
    { SCR_BIND_CODE, 14, 32, false, 0, 0 },
    { SCR_BIND_REVOKED, 14, 32, false, 0, 0 },
    { SCR_BIND_CONFIRM, 14, 32, false, 0, 0 },
    { SCR_BIND_DONE, 14, 32, false, 0, 0 },
    { SCR_STAMP_DAY, 8, 2, false, 0, 0 },
    { SCR_UNREGISTERED, 14, 32, false, 0, 0 },
};
#define SCENE_COUNT (int)(sizeof SCENES / sizeof SCENES[0])

static const char *const WEEK_LABELS[UI_WEEK_DAYS] = { "四", "五", "六", "日", "一", "二", "三" };

typedef struct {
    int scene;
    app_page_t page;
    bool reconfig;
    int64_t scene_start_ms;
    // 刷新模拟
    bool syncing;
    int64_t sync_done_at;
    bool happy;
    int64_t happy_until;
    bool has_refreshed;
    int64_t last_refresh_ms;
    const char *toast;
    int64_t toast_until;
    int extra_requests;
    int updated_hour;
    int updated_minute;
    // 长按
    bool ok_down;
    int64_t ok_down_at;
    bool holding;
    int last_hold_pct;
} app_t;

static app_t s_app;

static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }

static void scene_clock(const scene_t *sc, int *h, int *m) {
    int64_t mins = (now_ms() - s_app.scene_start_ms) / 60000;
    int total = sc->hour * 60 + sc->minute + (int)mins;
    *h = (total / 60) % 24;
    *m = total % 60;
}

static void build_view(ui_view_t *v) {
    const scene_t *sc = &SCENES[s_app.scene];
    memset(v, 0, sizeof *v);
    scene_clock(sc, &v->hour, &v->minute);
    v->sky = sky_phase_for_hour(v->hour);
    v->battery = bsp_battery_soc();
    v->offline = sc->offline;
    v->balance_known = true;
    v->balance_cents = sc->balance_cents;
    v->requests_known = true;
    v->today_requests = sc->today_requests + s_app.extra_requests;
    v->today_tokens = 12000 + s_app.extra_requests * 90;
    v->today_cost_cents = 42;
    static const int week[UI_WEEK_DAYS] = { 40, 92, 18, 6, 140, 88, 0 };
    for (int i = 0; i < UI_WEEK_DAYS; i++) {
        v->week[i] = week[i];
        v->week_labels[i] = WEEK_LABELS[i];
        v->week_stamped[i] = i != 3;
    }
    v->week[UI_WEEK_DAYS - 1] = v->today_requests;
    v->stamps_total = 12;
    v->updated_hour = s_app.updated_hour;
    v->updated_minute = s_app.updated_minute;
    v->hold_pct = -1;
    v->code_seconds_left = 492;
    v->device_id = "ZH-0042";
    v->ap_name = "ZhSpace-0042";
    v->ssid = "Home-5G";
    v->fw_version = FW_VERSION;
    v->bind_code = "482 913";
    v->mac_hex = "4C11AE2F7F08";

    if (sc->screen != SCR_HOME) {
        v->screen = sc->screen;
        return;
    }
    if (s_app.reconfig) {
        v->screen = SCR_RECONFIG;
        return;
    }
    static const ui_screen_t PAGE_SCREENS[PAGE_COUNT] = { SCR_HOME, SCR_USAGE, SCR_PASSPORT };
    v->screen = PAGE_SCREENS[s_app.page];
    v->syncing = s_app.syncing;
    v->happy = s_app.happy;
    if (s_app.happy) {
        v->plus = 3;
        v->updated_hour = -1;
    }
    if (s_app.syncing) v->bubble = "我去看看新数据";
    else if (s_app.toast) v->bubble = s_app.toast;
    if (s_app.holding && s_app.page == PAGE_PASSPORT) {
        int pct = hold_percent(now_ms() - s_app.ok_down_at);
        v->hold_pct = pct < 0 ? 0 : pct;
    }
}

static void render(void) {
    ui_view_t v;
    build_view(&v);
    if (!bsp_lvgl_lock(500)) return;
    ui_render(&v);
    bsp_lvgl_unlock();
}

static void enter_scene(int idx) {
    s_app.scene = (idx % SCENE_COUNT + SCENE_COUNT) % SCENE_COUNT;
    s_app.page = PAGE_HOME;
    s_app.reconfig = false;
    s_app.syncing = s_app.happy = false;
    s_app.toast = NULL;
    s_app.extra_requests = 0;
    s_app.has_refreshed = false;
    s_app.scene_start_ms = now_ms();
    const scene_t *sc = &SCENES[s_app.scene];
    s_app.updated_hour = sc->hour;
    s_app.updated_minute = sc->minute > 2 ? sc->minute - 2 : sc->minute;
    ESP_LOGI(TAG, "场景 %d/%d", s_app.scene + 1, SCENE_COUNT);
    render();
}

static void start_refresh(void) {
    int64_t t = now_ms();
    if (SCENES[s_app.scene].offline) {
        s_app.toast = "网还没连上，连上我会自己更新";
        s_app.toast_until = t + 1500;
        render();
        return;
    }
    if (!refresh_allowed(s_app.has_refreshed, s_app.last_refresh_ms, t)) {
        s_app.toast = "刚更新过，10 秒后再试";
        s_app.toast_until = t + 1500;
        render();
        return;
    }
    s_app.has_refreshed = true;
    s_app.last_refresh_ms = t;
    s_app.syncing = true;
    s_app.sync_done_at = t + 1200;
    render();
}

static void handle_main(const input_event_t *in) {
    if (s_app.reconfig) {
        if (in->event == BSP_BTN_CLICK) {
            s_app.reconfig = false;
            render();
        }
        return;
    }
    if (s_app.syncing) return;  // 刷新期间不响应，避免重复触发

    if (in->btn == BSP_BTN_OK) {
        if (in->event == BSP_BTN_PRESS) {
            s_app.ok_down = true;
            s_app.ok_down_at = now_ms();
        } else if (in->event == BSP_BTN_LONG) {
            if (s_app.page == PAGE_PASSPORT) {
                s_app.holding = true;
                s_app.last_hold_pct = -2;
            } else {
                enter_scene(s_app.scene + 1);  // 预览：切下一个场景
            }
        } else if (in->event == BSP_BTN_RELEASE) {
            s_app.ok_down = false;
            if (s_app.holding) {
                s_app.holding = false;
                render();  // 松手取消
            }
        } else if (in->event == BSP_BTN_CLICK && s_app.page != PAGE_PASSPORT) {
            start_refresh();
        }
        return;
    }
    if (in->event != BSP_BTN_CLICK) return;
    s_app.toast = NULL;
    s_app.page = in->btn == BSP_BTN_UP ? page_prev(s_app.page) : page_next(s_app.page);
    render();
}

static void handle_single(const input_event_t *in) {
    ui_screen_t scr = SCENES[s_app.scene].screen;
    if (scr == SCR_BIND_CONFIRM && in->btn == BSP_BTN_OK && in->event == BSP_BTN_CLICK) {
        enter_scene(s_app.scene + 1);  // 确认后进入绑定成功
        return;
    }
    if (in->event == BSP_BTN_LONG && in->btn == BSP_BTN_OK) {
        enter_scene(0);
        return;
    }
    if (in->event != BSP_BTN_CLICK) return;
    if (in->btn == BSP_BTN_DOWN) enter_scene(s_app.scene + 1);
    else if (in->btn == BSP_BTN_UP) enter_scene(s_app.scene - 1);
}

static void tick(void) {
    int64_t t = now_ms();
    bool dirty = false;
    if (s_app.syncing && t >= s_app.sync_done_at) {
        s_app.syncing = false;
        s_app.happy = true;
        s_app.happy_until = t + 1500;
        s_app.extra_requests += 3;
        dirty = true;
    }
    if (s_app.happy && t >= s_app.happy_until) {
        s_app.happy = false;
        int h, m;
        scene_clock(&SCENES[s_app.scene], &h, &m);
        s_app.updated_hour = h;
        s_app.updated_minute = m;
        dirty = true;
    }
    if (s_app.toast && t >= s_app.toast_until) {
        s_app.toast = NULL;
        dirty = true;
    }
    if (s_app.holding) {
        int pct = hold_percent(t - s_app.ok_down_at);
        if (pct >= 100) {
            s_app.holding = false;
            s_app.reconfig = true;
            dirty = true;
        } else if (pct / 10 != s_app.last_hold_pct / 10) {
            s_app.last_hold_pct = pct;
            dirty = true;
        }
    }
    if (dirty) render();
}

static void app_task(void *arg) {
    (void)arg;
    input_event_t in;
    for (;;) {
        if (xQueueReceive(s_queue, &in, pdMS_TO_TICKS(LOOP_MS)) == pdTRUE) {
            if (SCENES[s_app.scene].screen == SCR_HOME) handle_main(&in);
            else handle_single(&in);
        }
        tick();
    }
}

// 按键回调运行在共享 esp_timer 任务里：只入队，立即返回。
static void on_key(bsp_btn_t btn, bsp_btn_ev_t ev, void *user) {
    (void)user;
    if (key_guard_consume(&s_key_guard, ev == BSP_BTN_RELEASE, esp_timer_get_time())) return;
    if (!s_input_ready || !s_queue) return;
    const input_event_t in = { .btn = btn, .event = ev };
    (void)xQueueSend(s_queue, &in, 0);
}

void app_main(void) {
    ESP_LOGI(TAG, "ZhSpace AI 伙伴界面预览 %s", FW_VERSION);
    if (esp_sleep_get_wakeup_causes() & (1u << ESP_SLEEP_WAKEUP_GPIO)) {
        key_guard_arm(&s_key_guard, esp_timer_get_time(), KEY_GUARD_MAX_US);
    }
    bsp_i2c_init();
    if (bsp_display_init() != ESP_OK || !bsp_lvgl_init()) {
        ESP_LOGE(TAG, "显示初始化失败 (MOSI=%d SCLK=%d CS=%d DC=%d BL=%d)",
                 BSP_LCD_MOSI, BSP_LCD_SCLK, BSP_LCD_CS, BSP_LCD_DC, BSP_LCD_BL);
        return;
    }
    bsp_display_backlight(100);
    if (bsp_battery_init() != ESP_OK) ESP_LOGW(TAG, "电量计不可用，电量显示 --");

    s_queue = xQueueCreate(INPUT_QUEUE_DEPTH, sizeof(input_event_t));
    if (!s_queue) {
        ESP_LOGE(TAG, "按键队列创建失败");
        return;
    }
    if (bsp_lvgl_lock(1000)) {
        ui_init();
        bsp_lvgl_unlock();
    }
    enter_scene(6);  // 先放开机画面
    vTaskDelay(pdMS_TO_TICKS(1800));
    enter_scene(0);

    if (xTaskCreate(app_task, "partner_app", 6144, NULL, 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "界面任务创建失败");
        return;
    }
    esp_err_t err = bsp_button_init(on_key, NULL);
    if (err != ESP_OK) ESP_LOGE(TAG, "按键初始化失败: %s", esp_err_to_name(err));
    else if (s_key_guard.armed) {
        key_guard_sync_released(&s_key_guard, bsp_button_read_mv() >= BSP_BTN_MV_RELEASED_MIN);
    }
    s_input_ready = true;
    ESP_LOGI(TAG, "就绪");
}
