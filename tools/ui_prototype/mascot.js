// 小恒像素形象：API 站吉祥物（戴耳机的蓝白云朵）的像素版。
// 同一份数据之后用于生成固件的 RGB565 图像，原型与固件只有这一个来源。
// 画布 32x28，每个状态是一帧或多帧。
(function (root) {
  const W = 32, H = 28;
  const PAL = {
    K: "#26468c", // 描边
    H: "#2b55b4", // 头带
    B: "#1ea8fa", // 耳机
    L: "#a8ebff", // 耳机高光
    W: "#ffffff", // 身体
    S: "#d3f5ff", // 身体阴影
    E: "#081224", // 眼睛
    P: "#ffb3c7", // 腮红
    T: "#3b82f6", // 平板
    C: "#66ddff", // 平板屏幕
    G: "#7f93b0", // 离线灰
    Z: "#a8ebff", // 睡眠 z
  };

  function blank() {
    return Array.from({ length: H }, () => Array(W).fill("."));
  }
  function px(g, x, y, c) {
    if (x >= 0 && x < W && y >= 0 && y < H) g[y][x] = c;
  }
  function rect(g, x, y, w, h, c) {
    for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) px(g, x + i, y + j, c);
  }
  function ellipse(g, cx, cy, rx, ry, fill, edge) {
    for (let y = 0; y < H; y++)
      for (let x = 0; x < W; x++) {
        const d = ((x + 0.5 - cx) / rx) ** 2 + ((y + 0.5 - cy) / ry) ** 2;
        if (d <= 1) g[y][x] = fill;
      }
    if (!edge) return;
    const copy = g.map((r) => r.slice());
    for (let y = 0; y < H; y++)
      for (let x = 0; x < W; x++) {
        if (copy[y][x] !== fill) continue;
        const n = [[1, 0], [-1, 0], [0, 1], [0, -1]].some(([dx, dy]) => {
          const v = (copy[y + dy] || [])[x + dx];
          return v === undefined || v === ".";
        });
        if (n) g[y][x] = edge;
      }
  }

  // opts: eyes = open|blink|happy|flat|closed, tablet = 0..2 (箭头动画帧), gray, bob
  function draw(opts) {
    const o = Object.assign({ eyes: "open", tablet: 0, gray: false, bob: 0, z: 0 }, opts);
    const g = blank();
    const dy = o.bob;
    // 小脚
    ellipse(g, 11, 24.5 + dy, 3.2, 2, "W", "K");
    ellipse(g, 19, 24.5 + dy, 3.2, 2, "W", "K");
    // 身体
    ellipse(g, 15, 15 + dy, 10.5, 9.5, "W", "K");
    // 阴影
    for (let x = 7; x < 24; x++) if (g[22 + dy] && g[22 + dy][x] === "W") g[22 + dy][x] = "S";
    for (let y = 12 + dy; y < 22 + dy; y++) if (g[y] && g[y][23] === "W") g[y][23] = "S";
    // 头带
    for (let x = 6; x <= 24; x++) {
      const t = (x - 15) / 9;
      const y = Math.round(5.2 + dy - 3.2 * Math.sqrt(Math.max(0, 1 - t * t)));
      px(g, x, y, "H");
      px(g, x, y - 1, "K");
    }
    // 耳机
    rect(g, 2, 11 + dy, 4, 7, "B"); rect(g, 3, 12 + dy, 1, 4, "L");
    rect(g, 25, 11 + dy, 4, 7, "B"); rect(g, 26, 12 + dy, 1, 4, "L");
    for (let y = 11 + dy; y < 18 + dy; y++) { px(g, 1, y, "K"); px(g, 29, y, "K"); }
    for (let x = 2; x < 6; x++) { px(g, x, 10 + dy, "K"); px(g, x, 18 + dy, "K"); }
    for (let x = 25; x < 29; x++) { px(g, x, 10 + dy, "K"); px(g, x, 18 + dy, "K"); }
    for (let y = 5 + dy; y < 11 + dy; y++) { px(g, 5, y, "H"); px(g, 25, y, "H"); }
    // 眼睛
    const ey = 13 + dy;
    const eye = (x) => {
      if (o.eyes === "open") { rect(g, x, ey, 2, 3, "E"); px(g, x, ey, "S"); }
      else if (o.eyes === "blink" || o.eyes === "closed") rect(g, x, ey + 2, 2, 1, "E");
      else if (o.eyes === "happy") { px(g, x - 1, ey + 1, "E"); px(g, x, ey, "E"); px(g, x + 1, ey, "E"); px(g, x + 2, ey + 1, "E"); }
      else if (o.eyes === "flat") rect(g, x - 1, ey + 1, 4, 1, "E");
    };
    eye(10); eye(19);
    // 嘴
    if (o.eyes === "happy") { rect(g, 14, ey + 4, 3, 2, "E"); px(g, 15, ey + 5, "P"); }
    else if (o.eyes === "flat") rect(g, 14, ey + 4, 3, 1, "G");
    else { px(g, 14, ey + 4, "K"); px(g, 15, ey + 5, "K"); px(g, 16, ey + 4, "K"); }
    // 腮红
    if (!o.gray) { rect(g, 7, ey + 3, 2, 1, "P"); rect(g, 21, ey + 3, 2, 1, "P"); }
    // 平板
    const tx = 23, ty = 17 + dy;
    rect(g, tx, ty, 7, 9, "K"); rect(g, tx + 1, ty + 1, 5, 7, "T"); rect(g, tx + 2, ty + 2, 3, 5, "C");
    const a = o.tablet % 3; // 箭头位置
    px(g, tx + 2 + (a === 2 ? 1 : 0), ty + 3 + (a === 1 ? 1 : 0), "W");
    px(g, tx + 3 + (a === 2 ? 1 : 0), ty + 4 + (a === 1 ? 1 : 0), "W");
    px(g, tx + 2 + (a === 2 ? 1 : 0), ty + 5 + (a === 1 ? 1 : 0), "W");
    // 睡眠 z
    if (o.z) {
      const zx = 25, zy = 2 + (o.z % 2);
      rect(g, zx, zy, 3, 1, "Z"); px(g, zx + 1, zy + 1, "Z"); rect(g, zx, zy + 2, 3, 1, "Z");
    }
    if (o.gray) for (const row of g) for (let i = 0; i < W; i++) if ("BLTCP".includes(row[i])) row[i] = "G";
    return g;
  }

  // 每个状态的帧序列与每帧时长（毫秒）。只由真实事件切换状态。
  const STATES = {
    IDLE: { ms: 500, frames: [
      { eyes: "open" }, { eyes: "open" }, { eyes: "open" }, { eyes: "open" },
      { eyes: "open" }, { eyes: "blink" }, { eyes: "open" }, { eyes: "open" } ] },
    SYNC: { ms: 180, frames: [ { tablet: 0, bob: 0 }, { tablet: 1, bob: 0 }, { tablet: 2, bob: 0 } ] },
    HAPPY: { ms: 200, frames: [ { eyes: "happy", bob: 0 }, { eyes: "happy", bob: -1 }, { eyes: "happy", bob: 0 }, { eyes: "happy", bob: -1 } ] },
    OFFLINE: { ms: 900, frames: [ { eyes: "flat", gray: true }, { eyes: "flat", gray: true } ] },
    SLEEP: { ms: 800, frames: [ { eyes: "closed", z: 1 }, { eyes: "closed", z: 2 } ] },
  };

  function toCanvas(canvas, grid, scale) {
    canvas.width = W * scale;
    canvas.height = H * scale;
    const ctx = canvas.getContext("2d");
    ctx.clearRect(0, 0, canvas.width, canvas.height);
    for (let y = 0; y < H; y++)
      for (let x = 0; x < W; x++) {
        const c = grid[y][x];
        if (c === ".") continue;
        ctx.fillStyle = PAL[c];
        ctx.fillRect(x * scale, y * scale, scale, scale);
      }
  }

  root.Mascot = { W, H, PAL, STATES, draw, toCanvas };
})(typeof window !== "undefined" ? window : globalThis);
