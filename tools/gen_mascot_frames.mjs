#!/usr/bin/env node
// tools/gen_mascot_frames.mjs —— 从 tools/ui_prototype/mascot.js 生成固件用的小恒帧图。
// 原型和固件共用同一份像素数据。输出 main/gen/mascot_frames.{c,h}，
// 每帧是 LVGL RGB565A8 图像（先 RGB565 平面，再 A8 平面），按整数倍放大。
//
// 用法：node tools/gen_mascot_frames.mjs
import fs from "node:fs";
import path from "node:path";
import vm from "node:vm";
import { fileURLToPath } from "node:url";

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const ctx = { globalThis: {} };
ctx.window = ctx.globalThis;
vm.createContext(ctx);
vm.runInContext(fs.readFileSync(path.join(root, "tools/ui_prototype/mascot.js"), "utf8"), ctx);
const M = ctx.globalThis.Mascot;

const SCALES = [4, 2, 1];
const STATE_ORDER = ["IDLE", "SYNC", "HAPPY", "OFFLINE", "SLEEP"];

function rgb565(hex) {
  const v = parseInt(hex.slice(1), 16);
  const r = (v >> 16) & 0xff, g = (v >> 8) & 0xff, b = v & 0xff;
  return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
}

// 去重：同样的帧参数只生成一次。
const frames = [];
const frameIndex = new Map();
const states = STATE_ORDER.map((name) => {
  const st = M.STATES[name];
  const ids = st.frames.map((f) => {
    const key = JSON.stringify(f);
    if (!frameIndex.has(key)) {
      frameIndex.set(key, frames.length);
      frames.push(M.draw(f));
    }
    return frameIndex.get(key);
  });
  return { name, ms: st.ms, ids };
});

let c = `// 自动生成，勿手改。来源 tools/ui_prototype/mascot.js，生成器 tools/gen_mascot_frames.mjs。
#include "mascot_frames.h"

`;
for (const s of SCALES) {
  frames.forEach((grid, fi) => {
    const w = M.W * s, h = M.H * s;
    const color = new Uint8Array(w * h * 2), alpha = new Uint8Array(w * h);
    for (let y = 0; y < h; y++)
      for (let x = 0; x < w; x++) {
        const ch = grid[Math.floor(y / s)][Math.floor(x / s)];
        const i = y * w + x;
        if (ch === ".") continue;
        const v = rgb565(M.PAL[ch]);
        color[i * 2] = v & 0xff;
        color[i * 2 + 1] = v >> 8;
        alpha[i] = 0xff;
      }
    const bytes = Buffer.concat([Buffer.from(color), Buffer.from(alpha)]);
    const hex = [];
    for (let i = 0; i < bytes.length; i += 24)
      hex.push("    " + [...bytes.subarray(i, i + 24)].map((b) => "0x" + b.toString(16).padStart(2, "0")).join(","));
    c += `static const uint8_t s${s}_f${fi}_map[] = {\n${hex.join(",\n")}\n};\n`;
    c += `static const lv_image_dsc_t s${s}_f${fi} = {\n` +
      `    .header = { .magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565A8, .w = ${w}, .h = ${h}, .stride = ${w * 2} },\n` +
      `    .data_size = ${bytes.length},\n    .data = s${s}_f${fi}_map,\n};\n\n`;
  });
}
for (const s of SCALES) {
  for (const st of states) {
    c += `static const lv_image_dsc_t *const s${s}_${st.name.toLowerCase()}[] = { ${st.ids.map((i) => `&s${s}_f${i}`).join(", ")} };\n`;
  }
}
c += "\nconst mascot_anim_t MASCOT_ANIMS[MASCOT_SCALE_COUNT][MASCOT_STATE_COUNT] = {\n";
for (const s of SCALES) {
  c += "    {\n";
  for (const st of states) c += `        { ${st.ms}, ${st.ids.length}, s${s}_${st.name.toLowerCase()} },\n`;
  c += "    },\n";
}
c += "};\n";

const hdr = `// 自动生成，勿手改。来源 tools/ui_prototype/mascot.js，生成器 tools/gen_mascot_frames.mjs。
#pragma once

#include "lvgl.h"

#define MASCOT_W ${M.W}
#define MASCOT_H ${M.H}

typedef enum {
${STATE_ORDER.map((n) => `    MASCOT_${n},`).join("\n")}
    MASCOT_STATE_COUNT,
} mascot_state_t;

typedef enum {
${SCALES.map((s) => `    MASCOT_X${s},`).join("\n")}
    MASCOT_SCALE_COUNT,
} mascot_scale_t;

typedef struct {
    uint16_t frame_ms;
    uint8_t count;
    const lv_image_dsc_t *const *frames;
} mascot_anim_t;

extern const mascot_anim_t MASCOT_ANIMS[MASCOT_SCALE_COUNT][MASCOT_STATE_COUNT];
`;

const out = path.join(root, "main/gen");
fs.mkdirSync(out, { recursive: true });
fs.writeFileSync(path.join(out, "mascot_frames.c"), c);
fs.writeFileSync(path.join(out, "mascot_frames.h"), hdr);
const kb = SCALES.reduce((a, s) => a + frames.length * M.W * s * M.H * s * 3, 0) / 1024;
console.log(`mascot: ${frames.length} frames x ${SCALES.length} scales, ${kb.toFixed(0)} KiB image data`);
