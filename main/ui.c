// main/ui.c —— 见 ui.h。坐标与 tools/ui_prototype/index.html 一致（240×320 竖屏）。
#include "ui.h"

#include "gen/mascot_frames.h"
#include "lvgl.h"

#include <stdio.h>
#include <string.h>

LV_FONT_DECLARE(zh_px_12);
LV_FONT_DECLARE(zh_px_24);
LV_FONT_DECLARE(zh_px_36);
LV_FONT_DECLARE(zh_px_48);

#define F12 (&zh_px_12)
#define F24 (&zh_px_24)
#define F36 (&zh_px_36)
#define F48 (&zh_px_48)

#define GROUND_Y 232

// 配色
#define C_INK     0x081224
#define C_LINE    0x26468c
#define C_WHITE   0xffffff
#define C_DIM     0xa8ebff
#define C_GREY    0x7f93b0
#define C_BLUE    0x1677e6
#define C_RED     0xe0414f
#define C_AMBER   0xffc94a
#define C_GREEN   0x2fbf71
#define C_KEY_ON  0x1ea8fa
#define C_BAR     0x66ddff
#define C_SHADOW  0x0b1a3c
#define C_POLE    0x7a4a1f

static const uint32_t SKY[SKY_COUNT][6] = {
    [SKY_DAWN]  = { 0x5b8be0, 0x7a9de6, 0xa3b1e6, 0xd2bcd8, 0xf4c9b8, 0xffe0c0 },
    [SKY_DAY]   = { 0x3d8ef0, 0x4f9df4, 0x63acf7, 0x7bbcfa, 0x98cdfc, 0xbfe2ff },
    [SKY_DUSK]  = { 0x3a3f9e, 0x5f4aa6, 0x8d559f, 0xc2658f, 0xe98a7d, 0xffbf86 },
    [SKY_NIGHT] = { 0x070f33, 0x0a153f, 0x0f1c4c, 0x15245a, 0x1c2e6a, 0x25397b },
    [SKY_GREY]  = { 0x56637b, 0x5f6c83, 0x69758b, 0x737f94, 0x7e899d, 0x8a94a7 },
};
static const uint32_t GROUND[SKY_COUNT][2] = {
    [SKY_DAWN] = { 0x2b55b4, 0x66ddff }, [SKY_DAY] = { 0x2b55b4, 0x66ddff },
    [SKY_DUSK] = { 0x2d3f8f, 0xff9f7a }, [SKY_NIGHT] = { 0x142254, 0x3b5bb8 },
    [SKY_GREY] = { 0x3d4a63, 0x8a94a7 },
};

static const char *const SPR_SUN[] = { "..XXXX..", ".XXXXXX.", "XXXXXXXX", "XXXXXXXX",
                                       "XXXXXXXX", "XXXXXXXX", ".XXXXXX.", "..XXXX..", NULL };
static const char *const SPR_MOON[] = { "..XXX...", ".XXX....", "XXX.....", "XXX.....",
                                        "XXX.....", "XXX.....", ".XXX....", "..XXX...", NULL };
static const char *const SPR_CLOUD[] = { "....XXXX........", "..XXXXXXXX.XXX..", ".XXXXXXXXXXXXXX.",
                                         "XXXXXXXXXXXXXXXX", "XXXXXXXXXXXXXXXX", ".XXXXXXXXXXXXXX.", NULL };

/* ---------------- 动画状态 ---------------- */
static lv_timer_t *s_tick;
static lv_obj_t *s_mascot;
static mascot_scale_t s_mascot_scale;
static mascot_state_t s_mascot_state;
static uint32_t s_mascot_frame;
static uint32_t s_mascot_elapsed;
static lv_obj_t *s_pulse_tag;
static lv_obj_t *s_pulse_label;
static uint32_t s_pulse_elapsed;
static bool s_pulse_on;
#define TICK_MS 50

/* ---------------- 基础图元 ---------------- */
static lv_obj_t *box(lv_obj_t *p, int x, int y, int w, int h, uint32_t color) {
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    return o;
}

static lv_obj_t *frame_box(lv_obj_t *p, int x, int y, int w, int h, uint32_t border, int bw) {
    lv_obj_t *o = lv_obj_create(p);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_border_color(o, lv_color_hex(border), 0);
    lv_obj_set_style_border_width(o, bw, 0);
    lv_obj_set_style_border_opa(o, LV_OPA_COVER, 0);
    return o;
}

// width > 0 时按 align 在该宽度内对齐。
static lv_obj_t *text(lv_obj_t *p, int x, int y, const char *s, const lv_font_t *f, uint32_t color,
                      int width, lv_text_align_t align) {
    lv_obj_t *l = lv_label_create(p);
    lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_obj_set_style_pad_all(l, 0, 0);
    lv_label_set_text(l, s);
    if (width > 0) {
        lv_obj_set_width(l, width);
        lv_obj_set_style_text_align(l, align, 0);
    }
    lv_obj_set_pos(l, x, y);
    return l;
}

// 写在天空或地面上的字：下面垫一层 2px 硬阴影，保证在任何天色上都读得清。
static lv_obj_t *text_sh(lv_obj_t *p, int x, int y, const char *s, const lv_font_t *f, uint32_t color,
                         int width, lv_text_align_t align) {
    text(p, x + 2, y + 2, s, f, C_SHADOW, width, align);
    return text(p, x, y, s, f, color, width, align);
}

static void sprite(lv_obj_t *p, const char *const *rows, int scale, int x, int y, uint32_t color) {
    for (int r = 0; rows[r]; r++) {
        const char *row = rows[r];
        for (int c = 0; row[c];) {
            if (row[c] != 'X') { c++; continue; }
            int start = c;
            while (row[c] == 'X') c++;
            box(p, x + start * scale, y + r * scale, (c - start) * scale, scale, color);
        }
    }
}

static void card(lv_obj_t *p, int x, int y, int w, int h) {
    box(p, x, y + 2, w + 4, h + 4, C_INK);                // 投影
    box(p, x - 2, y - 2, w + 4, h + 4, C_LINE);            // 描边
    box(p, x, y, w, h, C_WHITE);
}

// 小恒的对话气泡：宽度跟着字走。
static void bubble(lv_obj_t *p, int x, int y, const char *s) {
    lv_obj_t *probe = text(p, 0, 0, s, F12, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    lv_obj_update_layout(probe);
    int tw = lv_obj_get_width(probe);
    lv_obj_delete(probe);
    int w = tw + 16, h = 26;
    card(p, x, y, w, h);
    box(p, x + 24, y + h, 6, 6, C_WHITE);                 // 尾巴
    box(p, x + 30, y + h, 2, 8, C_LINE);
    box(p, x + 24, y + h + 6, 8, 2, C_LINE);
    text(p, x + 8, y + 7, s, F12, C_INK, 0, LV_TEXT_ALIGN_LEFT);
}

static void key_tag(lv_obj_t *p, int y, const char *label, bool on, bool pulse) {
    uint32_t bg = on ? C_KEY_ON : C_INK;
    box(p, 206, y + 4, 4, 12, bg);
    lv_obj_t *tag = box(p, 210, y, 30, 20, bg);
    lv_obj_t *l = text(p, 210, y + 4, label, F12, on ? C_INK : C_DIM, 30, LV_TEXT_ALIGN_CENTER);
    if (pulse) {
        s_pulse_tag = tag;
        s_pulse_label = l;
        s_pulse_elapsed = 0;
        s_pulse_on = false;
    }
}

static void keys(lv_obj_t *p, const char *up, const char *ok, const char *down, int on, int pulse) {
    if (up) key_tag(p, 34, up, on == 0, pulse == 0);
    if (ok) key_tag(p, 152, ok, on == 1, pulse == 1);
    if (down) key_tag(p, 272, down, on == 2, pulse == 2);
}

static void page_dots(lv_obj_t *p, int idx) {
    for (int j = 0; j < 3; j++) {
        int y = 146 + j * 9 + (j > idx ? 6 : 0);
        lv_obj_t *d = box(p, 8, y, 4, j == idx ? 10 : 4, C_WHITE);
        if (j != idx) lv_obj_set_style_bg_opa(d, LV_OPA_50, 0);
    }
}

static void pbar(lv_obj_t *p, int x, int y, int w, int pct) {
    box(p, x - 2, y - 2, w + 4, 12, C_INK);
    if (pct > 0) box(p, x, y, w * (pct > 100 ? 100 : pct) / 100, 8, C_BAR);
}

static void stamp(lv_obj_t *p, int x, int y, int w, int h, const char *l1, const char *l2) {
    frame_box(p, x, y, w, h, C_RED, 2);
    frame_box(p, x + 4, y + 4, w - 8, h - 8, C_RED, 1);
    int top = h / 2 - (l2 ? 14 : 6);
    text(p, x, y + top, l1, F12, C_RED, w, LV_TEXT_ALIGN_CENTER);
    if (l2) text(p, x, y + h / 2 + 2, l2, F12, C_RED, w, LV_TEXT_ALIGN_CENTER);
}

static void mini_stamp(lv_obj_t *p, int x, int y, const char *d, bool got, bool today) {
    if (today) box(p, x, y, 20, 20, C_RED);
    frame_box(p, x, y, 20, 20, got ? C_RED : 0xd4dbe6, 2);
    text(p, x, y + 4, d, F12, today ? C_WHITE : got ? C_RED : 0xb9c4d6, 20, LV_TEXT_ALIGN_CENTER);
}

static void mascot(lv_obj_t *p, mascot_state_t st, mascot_scale_t sc, int x, int y) {
    s_mascot = lv_image_create(p);
    s_mascot_state = st;
    s_mascot_scale = sc;
    s_mascot_frame = 0;
    s_mascot_elapsed = 0;
    lv_image_set_src(s_mascot, MASCOT_ANIMS[sc][st].frames[0]);
    lv_obj_set_pos(s_mascot, x, y);
}

/* ---------------- 场景 ---------------- */
typedef struct { bool no_sun; bool no_clouds; } world_opts_t;

static void world(lv_obj_t *p, sky_phase_t ph, world_opts_t o) {
    for (int i = 0; i < 6; i++) {
        int y0 = (i * GROUND_Y) / 6, y1 = ((i + 1) * GROUND_Y) / 6;
        box(p, 0, y0, 240, y1 - y0, SKY[ph][i]);
    }
    if (ph == SKY_NIGHT) {
        static const int16_t stars[][2] = { {24,44},{70,30},{118,58},{160,36},{52,92},{196,84},{100,22},{140,110},{30,130} };
        for (size_t i = 0; i < sizeof stars / sizeof stars[0]; i++) {
            int s = (i % 3) ? 2 : 3;
            lv_obj_t *st = box(p, stars[i][0], stars[i][1], s, s, C_WHITE);
            if (i % 2) lv_obj_set_style_bg_opa(st, LV_OPA_60, 0);
        }
        if (!o.no_sun) sprite(p, SPR_MOON, 2, 182, 80, 0xffe8a3);
    } else if (ph != SKY_GREY && !o.no_sun) {
        bool low = ph == SKY_DUSK || ph == SKY_DAWN;
        sprite(p, SPR_SUN, 2, 182, low ? 196 : 80, ph == SKY_DUSK ? 0xffd27a : 0xffe27a);
    }
    if (ph != SKY_NIGHT && !o.no_clouds) {
        uint32_t cc = ph == SKY_GREY ? 0xa7b0c0 : ph == SKY_DUSK ? 0xffd9c8 : C_WHITE;
        sprite(p, SPR_CLOUD, 2, 4, 92, cc);
        sprite(p, SPR_CLOUD, 1, 150, 104, cc);
        sprite(p, SPR_CLOUD, 1, 14, 120, cc);
        if (ph == SKY_GREY) {
            sprite(p, SPR_CLOUD, 2, 130, 50, cc);
            sprite(p, SPR_CLOUD, 2, 10, 110, cc);
        }
    }
    box(p, 0, GROUND_Y, 240, 320 - GROUND_Y, GROUND[ph][0]);
    box(p, 0, GROUND_Y, 240, 3, GROUND[ph][1]);
    lv_obj_t *edge = box(p, 0, GROUND_Y + 3, 240, 2, C_INK);
    lv_obj_set_style_bg_opa(edge, 90, 0);
}

static void status_bar(lv_obj_t *p, const ui_view_t *v) {
    char t[16];
    snprintf(t, sizeof t, "%02d:%02d", v->hour, v->minute);
    text_sh(p, 30, 12, t, F12, C_WHITE, 0, LV_TEXT_ALIGN_LEFT);
    if (v->offline) text_sh(p, 120, 12, "离线", F12, C_AMBER, 48, LV_TEXT_ALIGN_RIGHT);
    char b[16];
    if (v->battery >= 0) snprintf(b, sizeof b, "%d%%", v->battery);
    else snprintf(b, sizeof b, "--");
    text_sh(p, 168, 12, b, F12, v->battery >= 0 && v->battery <= 10 ? C_RED : C_WHITE, 40, LV_TEXT_ALIGN_RIGHT);
}

static void setup_head(lv_obj_t *p, int step, const char *title) {
    char s[32];
    snprintf(s, sizeof s, "第 %d 步，共 2 步", step);
    text_sh(p, 20, 14, s, F12, C_WHITE, 0, LV_TEXT_ALIGN_LEFT);
    text_sh(p, 20, 32, title, F24, C_WHITE, 0, LV_TEXT_ALIGN_LEFT);
}

static void updated_text(char *out, size_t n, const ui_view_t *v) {
    if (v->updated_hour < 0) snprintf(out, n, "刚刚更新");
    else snprintf(out, n, "%02d:%02d 更新", v->updated_hour, v->updated_minute);
}

/* ---------------- 各屏幕 ---------------- */
static void scr_boot(lv_obj_t *p, const ui_view_t *v) {
    world(p, SKY_DAWN, (world_opts_t){0});
    mascot(p, MASCOT_HAPPY, MASCOT_X4, 56, 110);
    card(p, 48, 40, 144, 52);
    text(p, 48, 48, "ZhSpace", F24, C_INK, 144, LV_TEXT_ALIGN_CENTER);
    text(p, 48, 76, "你的 AI 伙伴", F12, C_GREY, 144, LV_TEXT_ALIGN_CENTER);
    box(p, 118, 94, 4, 18, C_POLE);
    text_sh(p, 0, 268, "早上好", F12, C_DIM, 208, LV_TEXT_ALIGN_CENTER);
    char ver[24];
    snprintf(ver, sizeof ver, "v%s", v->fw_version);
    text(p, 0, 292, ver, F12, C_GREY, 208, LV_TEXT_ALIGN_CENTER);
}

static void scr_wifi_wait(lv_obj_t *p, const ui_view_t *v) {
    world(p, SKY_DAY, (world_opts_t){ .no_sun = true });
    setup_head(p, 1, "连上 Wi-Fi");
    card(p, 20, 72, 180, 92);
    text(p, 30, 82, "用手机连这个 Wi-Fi", F12, C_GREY, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 30, 100, v->ap_name, F24, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 30, 132, "没弹出设置页就打开", F12, C_GREY, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 30, 148, "192.168.4.1", F12, C_BLUE, 0, LV_TEXT_ALIGN_LEFT);
    mascot(p, MASCOT_IDLE, MASCOT_X2, 140, 176);
    bubble(p, 20, 186, "等你的手机来找我");
    text_sh(p, 20, 252, "手机设置页里选家里的 Wi-Fi", F12, C_DIM, 0, LV_TEXT_ALIGN_LEFT);
    text_sh(p, 20, 270, "填密码就好", F12, C_DIM, 0, LV_TEXT_ALIGN_LEFT);
}

static void scr_wifi_phone(lv_obj_t *p, const ui_view_t *v) {
    (void)v;
    world(p, SKY_DAY, (world_opts_t){ .no_sun = true });
    setup_head(p, 1, "选择 Wi-Fi");
    card(p, 20, 72, 180, 92);
    text(p, 30, 82, "手机已连上", F12, C_GREEN, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 30, 104, "在手机页面里选你家的", F12, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 30, 120, "Wi-Fi，填好密码点连接", F12, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 30, 146, "页面关了？打开 192.168.4.1", F12, C_GREY, 0, LV_TEXT_ALIGN_LEFT);
    mascot(p, MASCOT_HAPPY, MASCOT_X2, 140, 176);
    bubble(p, 20, 186, "看到你啦");
    text_sh(p, 20, 252, "这一步只在手机上操作", F12, C_DIM, 0, LV_TEXT_ALIGN_LEFT);
}

static void scr_wifi_connecting(lv_obj_t *p, const ui_view_t *v) {
    world(p, SKY_DAY, (world_opts_t){ .no_sun = true });
    setup_head(p, 1, "正在连接");
    card(p, 20, 72, 180, 52);
    text(p, 30, 82, "Wi-Fi", F12, C_GREY, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 30, 96, v->ssid, F24, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    mascot(p, MASCOT_SYNC, MASCOT_X2, 88, 168);
    pbar(p, 20, 256, 180, 55);
    text_sh(p, 20, 278, "大约 10 秒，手机可以放下了", F12, C_DIM, 0, LV_TEXT_ALIGN_LEFT);
}

static void scr_wifi_fail(lv_obj_t *p, const ui_view_t *v) {
    world(p, SKY_GREY, (world_opts_t){0});
    setup_head(p, 1, "没连上");
    card(p, 20, 72, 180, 92);
    text(p, 30, 84, "密码不对", F24, C_RED, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 30, 118, "回到手机页面", F12, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 30, 134, "重新填一次密码", F12, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    mascot(p, MASCOT_OFFLINE, MASCOT_X2, 140, 176);
    bubble(p, 20, 186, "再试一次吧");
    text_sh(p, 20, 252, "手机掉线了就重新连", F12, C_WHITE, 0, LV_TEXT_ALIGN_LEFT);
    text_sh(p, 20, 270, v->ap_name, F12, C_DIM, 0, LV_TEXT_ALIGN_LEFT);
}

static void scr_bind_code(lv_obj_t *p, const ui_view_t *v, bool revoked) {
    world(p, SKY_DAY, (world_opts_t){ .no_sun = true });
    int top = 66;
    if (revoked) {
        box(p, 0, 0, 240, 28, C_AMBER);
        text(p, 0, 12, "已在网页解绑，重新绑定即可", F12, C_INK, 240, LV_TEXT_ALIGN_CENTER);
        top = 40;
    } else {
        setup_head(p, 2, "绑定账号");
    }
    text_sh(p, 20, top, "打开 huaruns.com/passport", F12, C_WHITE, 0, LV_TEXT_ALIGN_LEFT);
    text_sh(p, 20, top + 16, "登录后填牌子上的两项", F12, C_WHITE, 0, LV_TEXT_ALIGN_LEFT);
    mascot(p, MASCOT_HAPPY, MASCOT_X2, 18, 176);
    box(p, 128, 198, 4, 34, C_POLE);
    card(p, 86, 106, 118, 92);
    text(p, 96, 116, "设备编号", F12, C_GREY, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 96, 130, v->device_id, F24, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 96, 160, "绑定码", F12, C_GREY, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 96, 174, v->bind_code, F24, C_BLUE, 0, LV_TEXT_ALIGN_LEFT);
    int pct = v->code_seconds_left * 100 / 600;
    pbar(p, 20, 252, 180, pct);
    char s[32];
    snprintf(s, sizeof s, "%d:%02d 后换新码", v->code_seconds_left / 60, v->code_seconds_left % 60);
    text_sh(p, 20, 274, s, F12, C_DIM, 0, LV_TEXT_ALIGN_LEFT);
}

static void scr_bind_confirm(lv_obj_t *p, const ui_view_t *v) {
    (void)v;
    world(p, SKY_DAY, (world_opts_t){ .no_sun = true });
    setup_head(p, 2, "确认绑定");
    card(p, 20, 72, 180, 86);
    text(p, 30, 82, "网页上刚提交了绑定码", F12, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 30, 100, "是你本人就按 OK", F12, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 30, 124, "按 OK 确认", F24, C_BLUE, 0, LV_TEXT_ALIGN_LEFT);
    mascot(p, MASCOT_IDLE, MASCOT_X2, 140, 176);
    bubble(p, 20, 186, "是你吗？");
    text_sh(p, 20, 250, "不是你？按上或下键忽略", F12, C_DIM, 0, LV_TEXT_ALIGN_LEFT);
    text_sh(p, 20, 268, "这个码会自动作废", F12, C_DIM, 0, LV_TEXT_ALIGN_LEFT);
    keys(p, "忽略", "确认", "忽略", -1, 1);
}

static void scr_bind_done(lv_obj_t *p, const ui_view_t *v) {
    world(p, SKY_DAY, (world_opts_t){0});
    card(p, 28, 36, 164, 150);
    text(p, 40, 48, "ZhSpace 护照", F12, C_GREY, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 40, 64, v->device_id, F24, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 40, 98, "签发日期", F12, C_GREY, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 40, 114, "2026.11.23", F12, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    stamp(p, 110, 118, 72, 56, "签发", "第 1 枚");
    mascot(p, MASCOT_HAPPY, MASCOT_X2, 24, 186);
    bubble(p, 84, 196, "从今天起我们是搭档");
    text_sh(p, 0, 268, "正在读取账户数据", F12, C_DIM, 208, LV_TEXT_ALIGN_CENTER);
}

static void scr_stamp_day(lv_obj_t *p, const ui_view_t *v) {
    world(p, SKY_DAWN, (world_opts_t){0});
    status_bar(p, v);
    card(p, 28, 40, 164, 140);
    text(p, 40, 52, "今天第一次同步", F12, C_GREY, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 40, 68, "11 月 23 日", F24, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    char n[16];
    snprintf(n, sizeof n, "第 %d 枚", v->stamps_total);
    stamp(p, 70, 102, 80, 64, "周一", n);
    mascot(p, MASCOT_HAPPY, MASCOT_X2, 24, 186);
    bubble(p, 84, 196, "又陪你一天");
    text_sh(p, 0, 268, "2 秒后回到主页", F12, C_DIM, 208, LV_TEXT_ALIGN_CENTER);
}

static void scr_unregistered(lv_obj_t *p, const ui_view_t *v) {
    world(p, SKY_GREY, (world_opts_t){0});
    card(p, 20, 36, 180, 120);
    text(p, 30, 48, "设备还没登记", F24, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 30, 84, "缺少出厂信息，暂时不能用。", F12, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 30, 108, "请联系志恒客服，提供", F12, C_GREY, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 30, 126, v->mac_hex, F12, C_BLUE, 0, LV_TEXT_ALIGN_LEFT);
    mascot(p, MASCOT_OFFLINE, MASCOT_X2, 88, 168);
}

static void scr_home(lv_obj_t *p, const ui_view_t *v) {
    sky_phase_t ph = v->offline ? SKY_GREY : v->sky;
    world(p, ph, (world_opts_t){0});
    status_bar(p, v);
    int by = 44;
    if (v->offline) {
        box(p, 0, 30, 240, 20, C_AMBER);
        char s[40];
        snprintf(s, sizeof s, "网断了，数据截至 %02d:%02d", v->updated_hour, v->updated_minute);
        text(p, 0, 34, s, F12, C_INK, 240, LV_TEXT_ALIGN_CENTER);
        by = 60;
    }
    char line[48];
    const char *say = v->bubble;
    if (!say) {
        mascot_context_t c = { .hour = v->hour, .offline = v->offline, .balance_known = v->balance_known,
                               .balance_cents = v->balance_cents, .requests_known = v->requests_known,
                               .today_requests = v->today_requests };
        switch (mascot_line_for(&c)) {
        case LINE_NIGHT: say = "夜深了，我先眯一会儿"; break;
        case LINE_OFFLINE: say = "连上网我会自己更新"; break;
        case LINE_LOW_BALANCE: say = "余额快用完了，记得充值"; break;
        case LINE_NOT_STARTED: say = "今天还没开工呢"; break;
        case LINE_UNKNOWN: say = "我去看看今天的数据"; break;
        case LINE_TODAY_COUNT:
        default:
            snprintf(line, sizeof line, "今天帮你跑了 %d 次", v->today_requests);
            say = line;
            break;
        }
    }
    bubble(p, 20, by, say);
    mascot_state_t st = v->offline ? MASCOT_OFFLINE : v->syncing ? MASCOT_SYNC : v->happy ? MASCOT_HAPPY
                      : is_sleep_hour(v->hour) ? MASCOT_SLEEP : MASCOT_IDLE;
    mascot(p, st, MASCOT_X4, 48, 120);
    if (v->plus > 0) {
        char plus[16];
        snprintf(plus, sizeof plus, "+%d", v->plus);
        text_sh(p, 150, 104, plus, F24, C_GREEN, 0, LV_TEXT_ALIGN_LEFT);
    }
    text_sh(p, 20, 244, "余额", F12, C_DIM, 0, LV_TEXT_ALIGN_LEFT);
    char up[24];
    updated_text(up, sizeof up, v);
    text_sh(p, 110, 244, up, F12, C_DIM, 90, LV_TEXT_ALIGN_RIGHT);
    char bal[24];
    format_usd(bal, sizeof bal, v->balance_known, v->balance_cents);
    bool low = v->balance_known && v->balance_cents < LOW_BALANCE_CENTS;
    text_sh(p, 18, 262, bal, F48, low ? C_AMBER : C_WHITE, 0, LV_TEXT_ALIGN_LEFT);
    page_dots(p, 0);
    keys(p, "护照", v->syncing ? "..." : "刷新", "用量", v->syncing ? 1 : -1, -1);
}

static void scr_usage(lv_obj_t *p, const ui_view_t *v) {
    world(p, v->sky, (world_opts_t){ .no_clouds = true });
    status_bar(p, v);
    int maxv = 1;
    for (int i = 0; i < UI_WEEK_DAYS; i++) if (v->week[i] > maxv) maxv = v->week[i];
    text_sh(p, 20, 32, "近 7 天", F24, C_WHITE, 0, LV_TEXT_ALIGN_LEFT);
    char sub[48];
    snprintf(sub, sizeof sub, "每栋楼是一天的请求，最高 %d", maxv);
    text_sh(p, 20, 62, sub, F12, C_WHITE, 0, LV_TEXT_ALIGN_LEFT);
    for (int i = 0; i < UI_WEEK_DAYS; i++) {
        bool today = i == UI_WEEK_DAYS - 1;
        int h = v->week[i] * 120 / maxv;
        if (h < 8) h = 8;
        int x = 18 + i * 26;
        uint32_t body = today ? 0x1ea8fa : v->sky == SKY_NIGHT ? 0x26468c : 0x2b55b4;
        box(p, x, GROUND_Y - h, 20, h, body);
        lv_obj_t *side = box(p, x + 17, GROUND_Y - h, 3, h, C_INK);
        lv_obj_set_style_bg_opa(side, 64, 0);
        if (today) box(p, x + 6, GROUND_Y - h - 6, 2, 6, C_WHITE);
        for (int wy = GROUND_Y - h + 6; wy < GROUND_Y - 6; wy += 8) {
            for (int wx = 4; wx < 16; wx += 8) {
                bool lit = today || (wx * 7 + wy * 3 + i * 11) % 5 < 2;
                if (lit) box(p, x + wx, wy, 4, 3, today ? 0xfff7c2 : 0xffd66b);
            }
        }
        text(p, x + 4, 240, v->week_labels[i], F12, today ? C_WHITE : C_DIM, 0, LV_TEXT_ALIGN_LEFT);
    }
    char n[16], tok[24], cost[24], s1[40], s2[40];
    format_count(n, sizeof n, v->requests_known, v->today_requests);
    format_count(tok, sizeof tok, v->requests_known, v->today_tokens);
    format_usd(cost, sizeof cost, v->requests_known, v->today_cost_cents);
    text_sh(p, 20, 262, "今天", F12, C_DIM, 0, LV_TEXT_ALIGN_LEFT);
    text_sh(p, 52, 256, n, F36, C_WHITE, 0, LV_TEXT_ALIGN_LEFT);
    text_sh(p, 122, 262, "次请求", F12, C_DIM, 0, LV_TEXT_ALIGN_LEFT);
    snprintf(s1, sizeof s1, "Token %s", tok);
    snprintf(s2, sizeof s2, "扣费 %s", cost);
    text_sh(p, 20, 296, s1, F12, C_DIM, 0, LV_TEXT_ALIGN_LEFT);
    text_sh(p, 110, 296, s2, F12, C_DIM, 0, LV_TEXT_ALIGN_LEFT);
    page_dots(p, 1);
    keys(p, "主页", v->syncing ? "..." : "刷新", "护照", v->syncing ? 1 : -1, -1);
}

static void scr_passport(lv_obj_t *p, const ui_view_t *v) {
    world(p, v->sky, (world_opts_t){0});
    status_bar(p, v);
    card(p, 20, 34, 180, 160);
    text(p, 32, 44, "ZhSpace 护照", F12, C_GREY, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 32, 60, v->device_id, F24, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 32, 92, "主人", F12, C_GREY, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 86, 92, "已绑定", F12, C_GREEN, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 32, 108, "Wi-Fi", F12, C_GREY, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 86, 108, v->ssid, F12, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 32, 124, "固件", F12, C_GREY, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 86, 124, v->fw_version, F12, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 32, 144, "这周的章", F12, C_GREY, 0, LV_TEXT_ALIGN_LEFT);
    char total[16];
    snprintf(total, sizeof total, "共 %d 枚", v->stamps_total);
    text(p, 120, 144, total, F12, C_RED, 68, LV_TEXT_ALIGN_RIGHT);
    for (int i = 0; i < UI_WEEK_DAYS; i++) {
        mini_stamp(p, 32 + i * 22, 162, v->week_labels[i], v->week_stamped[i], i == UI_WEEK_DAYS - 1);
    }
    if (v->hold_pct >= 0) {
        text_sh(p, 20, 246, "继续按住，重新配网", F12, C_WHITE, 0, LV_TEXT_ALIGN_LEFT);
        pbar(p, 20, 266, 180, v->hold_pct);
        text_sh(p, 20, 286, "松手就取消", F12, C_DIM, 0, LV_TEXT_ALIGN_LEFT);
    } else {
        text_sh(p, 20, 246, "要换 Wi-Fi？", F12, C_DIM, 0, LV_TEXT_ALIGN_LEFT);
        text_sh(p, 20, 266, "长按 OK 3 秒，重新配网", F12, C_WHITE, 0, LV_TEXT_ALIGN_LEFT);
        char up[24];
        updated_text(up, sizeof up, v);
        text_sh(p, 20, 286, up, F12, C_DIM, 0, LV_TEXT_ALIGN_LEFT);
    }
    mascot(p, MASCOT_IDLE, MASCOT_X1, 168, 200);
    page_dots(p, 2);
    keys(p, "用量", v->hold_pct >= 0 ? "按住" : "长按", "主页", v->hold_pct >= 0 ? 1 : -1, -1);
}

static void scr_reconfig(lv_obj_t *p, const ui_view_t *v) {
    world(p, SKY_DAY, (world_opts_t){ .no_sun = true });
    status_bar(p, v);
    card(p, 20, 40, 180, 120);
    text(p, 30, 52, "重新配网？", F24, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 30, 88, "会断开现在的 Wi-Fi，", F12, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 30, 104, "然后用手机重新设置。", F12, C_INK, 0, LV_TEXT_ALIGN_LEFT);
    text(p, 30, 132, "账号绑定和章都会保留", F12, C_GREY, 0, LV_TEXT_ALIGN_LEFT);
    mascot(p, MASCOT_IDLE, MASCOT_X2, 140, 176);
    bubble(p, 20, 186, "确定要换吗？");
    text_sh(p, 20, 256, "OK 确认，上或下键取消", F12, C_DIM, 0, LV_TEXT_ALIGN_LEFT);
    keys(p, "取消", "确认", "取消", -1, -1);
}

/* ---------------- 入口 ---------------- */
static void tick_cb(lv_timer_t *t) {
    (void)t;
    if (s_mascot) {
        const mascot_anim_t *a = &MASCOT_ANIMS[s_mascot_scale][s_mascot_state];
        s_mascot_elapsed += TICK_MS;
        if (a->count > 1 && s_mascot_elapsed >= a->frame_ms) {
            s_mascot_elapsed = 0;
            s_mascot_frame = (s_mascot_frame + 1) % a->count;
            lv_image_set_src(s_mascot, a->frames[s_mascot_frame]);
        }
    }
    if (s_pulse_tag) {
        s_pulse_elapsed += TICK_MS;
        if (s_pulse_elapsed >= 500) {
            s_pulse_elapsed = 0;
            s_pulse_on = !s_pulse_on;
            lv_obj_set_style_bg_color(s_pulse_tag, lv_color_hex(s_pulse_on ? C_KEY_ON : C_INK), 0);
            lv_obj_set_style_text_color(s_pulse_label, lv_color_hex(s_pulse_on ? C_INK : C_DIM), 0);
        }
    }
}

void ui_init(void) {
    lv_obj_t *scr = lv_screen_active();
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(scr, lv_color_hex(C_INK), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    if (!s_tick) s_tick = lv_timer_create(tick_cb, TICK_MS, NULL);
}

void ui_render(const ui_view_t *v) {
    lv_obj_t *p = lv_screen_active();
    s_mascot = NULL;
    s_pulse_tag = NULL;
    s_pulse_label = NULL;
    lv_obj_clean(p);
    switch (v->screen) {
    case SCR_BOOT: scr_boot(p, v); break;
    case SCR_WIFI_WAIT: scr_wifi_wait(p, v); break;
    case SCR_WIFI_PHONE: scr_wifi_phone(p, v); break;
    case SCR_WIFI_CONNECTING: scr_wifi_connecting(p, v); break;
    case SCR_WIFI_FAIL: scr_wifi_fail(p, v); break;
    case SCR_BIND_CODE: scr_bind_code(p, v, false); break;
    case SCR_BIND_REVOKED: scr_bind_code(p, v, true); break;
    case SCR_BIND_CONFIRM: scr_bind_confirm(p, v); break;
    case SCR_BIND_DONE: scr_bind_done(p, v); break;
    case SCR_STAMP_DAY: scr_stamp_day(p, v); break;
    case SCR_UNREGISTERED: scr_unregistered(p, v); break;
    case SCR_HOME: scr_home(p, v); break;
    case SCR_USAGE: scr_usage(p, v); break;
    case SCR_PASSPORT: scr_passport(p, v); break;
    case SCR_RECONFIG: scr_reconfig(p, v); break;
    default: break;
    }
}
