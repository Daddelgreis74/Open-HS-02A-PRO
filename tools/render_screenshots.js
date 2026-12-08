#!/usr/bin/env node
'use strict';

const fs = require('fs');
const path = require('path');
const zlib = require('zlib');

const ROOT = path.resolve(__dirname, '..');
const OUT_DIR = path.join(ROOT, 'docs', 'screenshots');
const LCD_W = 160;
const LCD_H = 80;
const SCALE = 4;

/* Exact RGB565 palette from include/st7735s.h */
const COLORS = {
  BLACK:      0x0000,
  WHITE:      0xFFFF,
  RED:        0xF800,
  GREEN:      0x07E0,
  BLUE:       0x001F,
  CYAN:       0x07FF,
  YELLOW:     0xFFE0,
  ORANGE:     0xFD20,
  GRAY:       0x4208,
  PANEL:      0x4208,
  BORDER:     0x8410,
  PWR_BG:     0x026D,
  PWR_FG:     0x05BF,
  PRESET_ACT: 0xA8C6,
  MENU_SEL:   0x035F,
  MENU_BDR:   0x5EFF,
  VAL_GREEN:  0x8FE0,
  DC_CYAN:    0x76DF,
};

const THEMES = {
  classic: {
    panel: COLORS.PANEL, border: COLORS.BORDER, pwrBg: COLORS.PWR_BG, pwrFg: COLORS.PWR_FG,
    presetAct: COLORS.PRESET_ACT, menuSel: COLORS.MENU_SEL, menuBdr: COLORS.MENU_BDR,
    valGreen: COLORS.VAL_GREEN, accent: COLORS.DC_CYAN,
  },
  ice: {
    panel: 0x1947, border: 0x3C99, pwrBg: 0x098A, pwrFg: 0x36FF,
    presetAct: 0x03B7, menuSel: 0x02F7, menuBdr: 0x7F7F,
    valGreen: 0x5FFC, accent: 0x7FFF,
  },
};

function loadFont5x7() {
  const src = fs.readFileSync(path.join(ROOT, 'include', 'font5x7.h'), 'utf8');
  const glyphs = [];
  const rowRegex = /\{(0x[0-9A-Fa-f]{2}),\s*(0x[0-9A-Fa-f]{2}),\s*(0x[0-9A-Fa-f]{2}),\s*(0x[0-9A-Fa-f]{2}),\s*(0x[0-9A-Fa-f]{2})\}/g;
  let m;
  while ((m = rowRegex.exec(src)) !== null) {
    glyphs.push([
      parseInt(m[1], 16),
      parseInt(m[2], 16),
      parseInt(m[3], 16),
      parseInt(m[4], 16),
      parseInt(m[5], 16),
    ]);
  }
  if (glyphs.length < 95) {
    throw new Error(`Expected 95 glyphs in font5x7.h, got ${glyphs.length}`);
  }
  return glyphs;
}

const FONT = loadFont5x7();

class Framebuffer {
  constructor() {
    this.fb = new Uint16Array(LCD_W * LCD_H);
  }
  fillRect(x, y, w, h, color) {
    if (x >= LCD_W || y >= LCD_H || w <= 0 || h <= 0) return;
    if (x + w > LCD_W) w = LCD_W - x;
    if (y + h > LCD_H) h = LCD_H - y;
    for (let row = 0; row < h; row++) {
      const base = (y + row) * LCD_W + x;
      for (let col = 0; col < w; col++) {
        this.fb[base + col] = color;
      }
    }
  }
  drawRect(x, y, w, h, color) {
    if (w <= 0 || h <= 0) return;
    this.fillRect(x, y, w, 1, color);
    this.fillRect(x, y + h - 1, w, 1, color);
    this.fillRect(x, y, 1, h, color);
    this.fillRect(x + w - 1, y, 1, h, color);
  }
  drawChar(x, y, ch, fg, bg, scale) {
    const code = ch.charCodeAt(0);
    const idx = (code >= 0x20 && code <= 0x7E) ? (code - 0x20) : 0;
    const glyph = FONT[idx];
    for (let col = 0; col < 6; col++) {
      const bits = col < 5 ? glyph[col] : 0;
      for (let row = 0; row < 7; row++) {
        const c = (bits & (1 << row)) ? fg : bg;
        this.fillRect(x + col * scale, y + row * scale, scale, scale, c);
      }
    }
  }
  drawString(x, y, str, fg, bg, scale) {
    for (let i = 0; i < str.length; i++) {
      this.drawChar(x + i * 6 * scale, y, str[i], fg, bg, scale);
    }
  }
  toPngBuffer(scale = SCALE) {
    const outW = LCD_W * scale;
    const outH = LCD_H * scale;
    const raw = Buffer.alloc((outW * 3 + 1) * outH);
    for (let y = 0; y < outH; y++) {
      const sy = Math.floor(y / scale);
      const rowOff = y * (outW * 3 + 1);
      raw[rowOff] = 0; // filter type None
      for (let x = 0; x < outW; x++) {
        const sx = Math.floor(x / scale);
        const rgb565 = this.fb[sy * LCD_W + sx];
        const r = ((rgb565 >> 11) & 0x1F) * 255 / 31;
        const g = ((rgb565 >> 5) & 0x3F) * 255 / 63;
        const b = (rgb565 & 0x1F) * 255 / 31;
        const p = rowOff + 1 + x * 3;
        raw[p] = Math.round(r);
        raw[p + 1] = Math.round(g);
        raw[p + 2] = Math.round(b);
      }
    }
    const idat = zlib.deflateSync(raw, { level: 9 });
    const ihdr = Buffer.alloc(13);
    ihdr.writeUInt32BE(outW, 0);
    ihdr.writeUInt32BE(outH, 4);
    ihdr[8] = 8; // bit depth
    ihdr[9] = 2; // RGB
    ihdr[10] = 0;
    ihdr[11] = 0;
    ihdr[12] = 0;

    return Buffer.concat([
      Buffer.from([137, 80, 78, 71, 13, 10, 26, 10]),
      pngChunk('IHDR', ihdr),
      pngChunk('IDAT', idat),
      pngChunk('IEND', Buffer.alloc(0)),
    ]);
  }
}

const CRC_TABLE = (() => {
  const t = new Uint32Array(256);
  for (let n = 0; n < 256; n++) {
    let c = n;
    for (let k = 0; k < 8; k++) {
      c = (c & 1) ? (0xEDB88320 ^ (c >>> 1)) : (c >>> 1);
    }
    t[n] = c >>> 0;
  }
  return t;
})();

function crc32(buf) {
  let c = 0xFFFFFFFF;
  for (let i = 0; i < buf.length; i++) {
    c = CRC_TABLE[(c ^ buf[i]) & 0xFF] ^ (c >>> 8);
  }
  return (c ^ 0xFFFFFFFF) >>> 0;
}

function pngChunk(type, data) {
  const len = Buffer.alloc(4);
  len.writeUInt32BE(data.length, 0);
  const typeBuf = Buffer.from(type, 'ascii');
  const crcBuf = Buffer.alloc(4);
  crcBuf.writeUInt32BE(crc32(Buffer.concat([typeBuf, data])), 0);
  return Buffer.concat([len, typeBuf, data, crcBuf]);
}

function segMask(ch) {
  switch (ch) {
    case '0': return 0x3F;
    case '1': return 0x06;
    case '2': return 0x5B;
    case '3': return 0x4F;
    case '4': return 0x66;
    case '5': return 0x6D;
    case '6': return 0x7D;
    case '7': return 0x07;
    case '8': return 0x7F;
    case '9': return 0x6F;
    case '-': return 0x40;
    case 'E': return 0x79;
    case 'r': return 0x50;
    default:  return 0x00;
  }
}

function draw7SegDigit(fb, x, y, ch, fg, bg) {
  const mask = segMask(ch);
  const cA = (mask & 0x01) ? fg : bg;
  const cB = (mask & 0x02) ? fg : bg;
  const cC = (mask & 0x04) ? fg : bg;
  const cD = (mask & 0x08) ? fg : bg;
  const cE = (mask & 0x10) ? fg : bg;
  const cF = (mask & 0x20) ? fg : bg;
  const cG = (mask & 0x40) ? fg : bg;

  fb.fillRect(x + 4, y + 0,  14, 4, cA);
  fb.fillRect(x + 4, y + 15, 14, 4, cG);
  fb.fillRect(x + 4, y + 30, 14, 4, cD);
  fb.fillRect(x + 0,  y + 3,  4, 12, cF);
  fb.fillRect(x + 18, y + 3,  4, 12, cB);
  fb.fillRect(x + 0,  y + 19, 4, 12, cE);
  fb.fillRect(x + 18, y + 19, 4, 12, cC);
}

function drawDegUnit(fb, x, y, unit, fg, bg) {
  fb.fillRect(x, y, 3, 3, bg);
  fb.drawRect(x, y, 3, 3, fg);
  fb.drawChar(x + 4, y + 1, unit, fg, bg, 2);
}

function pad3(n) {
  return String(n).padStart(3, ' ');
}

function renderSplash() {
  const fb = new Framebuffer();
  fb.fillRect(0, 0, LCD_W, LCD_H, COLORS.BLACK);
  fb.fillRect(10, 12, 140, 2, COLORS.MENU_SEL);
  fb.fillRect(10, 64, 140, 2, COLORS.MENU_SEL);
  fb.drawString(14, 22, 'Open-HS-02A', COLORS.DC_CYAN, COLORS.BLACK, 2);
  fb.drawString(47, 46, 'PRO EDITION', COLORS.WHITE, COLORS.BLACK, 1);
  fb.drawString(128, 70, 'v1.1', COLORS.GRAY, COLORS.BLACK, 1);
  return fb;
}

function renderStandby() {
  const fb = new Framebuffer();
  fb.fillRect(0, 0, LCD_W, LCD_H, COLORS.BLACK);
  fb.drawString(4, 3, 'Open-HS-02A', COLORS.GRAY, COLORS.BLACK, 1);
  fb.drawString(86, 3, 'Hold OK:Menu', COLORS.GRAY, COLORS.BLACK, 1);

  fb.fillRect(56, 22, 48, 28, COLORS.MENU_SEL);
  fb.drawRect(56, 22, 48, 28, COLORS.MENU_BDR);
  fb.drawRect(57, 23, 46, 26, COLORS.MENU_BDR);
  fb.drawString(69, 29, 'OK', COLORS.WHITE, COLORS.MENU_SEL, 2);

  /* Animated arrows (step = 2 -> off = 8) */
  const off = 8;
  const lx = 20 + off;
  fb.fillRect(lx, 34, 10, 4, COLORS.DC_CYAN);
  fb.fillRect(lx + 10, 31, 2, 10, COLORS.DC_CYAN);
  fb.fillRect(lx + 12, 32, 2, 8, COLORS.DC_CYAN);
  fb.fillRect(lx + 14, 34, 2, 4, COLORS.DC_CYAN);
  fb.fillRect(lx + 16, 35, 1, 2, COLORS.DC_CYAN);

  const rx = 123 - off;
  fb.fillRect(rx, 35, 1, 2, COLORS.DC_CYAN);
  fb.fillRect(rx + 1, 34, 2, 4, COLORS.DC_CYAN);
  fb.fillRect(rx + 3, 32, 2, 8, COLORS.DC_CYAN);
  fb.fillRect(rx + 5, 31, 2, 10, COLORS.DC_CYAN);
  fb.fillRect(rx + 7, 34, 10, 4, COLORS.DC_CYAN);

  fb.fillRect(0, 62, LCD_W, 1, COLORS.PANEL);
  fb.drawString(4, 67, 'Set:', COLORS.GRAY, COLORS.BLACK, 1);
  fb.drawString(28, 67, '300C', COLORS.WHITE, COLORS.BLACK, 1);
  fb.drawString(106, 67, 'DC:', COLORS.GRAY, COLORS.BLACK, 1);
  fb.drawString(124, 67, '20.0V', COLORS.DC_CYAN, COLORS.BLACK, 1);
  return fb;
}

function renderMain({ stateLabel, stateColor, tempC, targetC, duty, presetActiveIdx, vbusStr, watts, theme = THEMES.classic }) {
  const fb = new Framebuffer();
  fb.fillRect(0, 0, 100, 60, COLORS.BLACK);
  fb.drawRect(0, 0, 100, 60, theme.border);
  fb.fillRect(0, 60, 100, 20, theme.pwrBg);
  fb.drawRect(0, 60, 100, 20, theme.border);

  fb.fillRect(100, 0, 60, 40, theme.panel);
  fb.drawRect(100, 0, 60, 40, theme.border);
  fb.drawString(103, 4, 'Set TEMP:', COLORS.WHITE, theme.panel, 1);

  fb.fillRect(100, 40, 60, 20, theme.panel);
  fb.drawRect(100, 40, 60, 20, theme.border);

  fb.fillRect(100, 60, 60, 20, theme.panel);
  fb.drawRect(100, 60, 60, 20, theme.border);
  fb.drawString(103, 66, 'DC:', COLORS.WHITE, theme.panel, 1);

  fb.drawString(4, 4, stateLabel, stateColor, COLORS.BLACK, 1);
  fb.drawString(72, 4, pad3(watts) + 'W', theme.accent, COLORS.BLACK, 1);

  const tStr = pad3(tempC);
  let dcol = COLORS.WHITE;
  if (stateColor === COLORS.GREEN) dcol = COLORS.GREEN;
  else if (stateColor === COLORS.YELLOW) dcol = COLORS.YELLOW;
  for (let i = 0; i < 3; i++) {
    draw7SegDigit(fb, 6 + i * 25, 17, tStr[i], dcol, COLORS.BLACK);
  }
  drawDegUnit(fb, 81, 34, 'C', COLORS.WHITE, COLORS.BLACK);

  const pw = Math.floor((duty * 96) / 100);
  if (pw > 0) fb.fillRect(2, 62, pw, 16, theme.pwrFg);

  fb.drawString(105, 18, pad3(targetC), COLORS.WHITE, theme.panel, 2);
  fb.drawChar(145, 24, 'C', COLORS.WHITE, theme.panel, 1);

  for (let i = 0; i < 3; i++) {
    const bx = 103 + i * 19;
    const act = (i === presetActiveIdx);
    const fill = act ? theme.presetAct : theme.panel;
    fb.fillRect(bx, 42, 17, 16, fill);
    fb.drawRect(bx, 42, 17, 16, theme.border);
    fb.drawString(bx + 6, 46, String(i + 1), COLORS.WHITE, fill, 1);
  }

  fb.drawString(124, 66, vbusStr, theme.accent, theme.panel, 1);
  return fb;
}

function renderLiveGraph() {
  const th = THEMES.classic;
  const fb = new Framebuffer();
  fb.fillRect(0, 0, LCD_W, LCD_H, COLORS.BLACK);
  fb.fillRect(0, 0, LCD_W, 15, th.panel);
  fb.drawRect(0, 16, LCD_W, 64, th.border);

  fb.drawString(3, 4, '330C', COLORS.WHITE, th.panel, 1);
  fb.drawString(34, 4, 'S:330', COLORS.VAL_GREEN, th.panel, 1);
  fb.drawString(74, 4, ' 18W', th.accent, th.panel, 1);
  fb.drawString(124, 4, '20.0V', th.accent, th.panel, 1);

  const targetC = 330;
  const ySp = Math.floor(76 - (targetC * 58) / 450);

  for (let i = 0; i < 78; i++) {
    const x = 2 + i * 2;
    const p = i / 77;
    const temp = Math.round(35 + 295 * (1 - Math.exp(-4.5 * p)));
    const duty = Math.max(18, Math.round(55 - 37 * Math.min(1, p * 1.4)));

    const ph = Math.floor((duty * 26) / 100);
    if (ph > 0) fb.fillRect(x, 78 - ph, 2, ph, th.pwrBg);
    if ((i & 1) === 0) fb.fillRect(x, ySp, 2, 1, COLORS.GRAY);

    const ty = Math.floor(76 - (temp * 58) / 450);
    const pcol = Math.abs(targetC - temp) <= 3 ? COLORS.GREEN : COLORS.YELLOW;
    fb.fillRect(x, ty, 2, 2, pcol);
  }
  return fb;
}

function renderSettingsMenu() {
  const fb = new Framebuffer();
  fb.fillRect(0, 0, LCD_W, LCD_H, COLORS.BLACK);
  fb.fillRect(0, 0, LCD_W, 15, COLORS.PANEL);
  fb.drawString(48, 4, 'Settings  ', COLORS.WHITE, COLORS.PANEL, 1);

  const rows = [
    { label: 'PD Volt   ', val: ' 20V', sel: true },
    { label: 'Preset 1  ', val: '300C', sel: false },
    { label: 'Preset 2  ', val: '330C', sel: false },
  ];

  rows.forEach((r, row) => {
    const y = 17 + row * 21;
    const bg = r.sel ? COLORS.MENU_SEL : COLORS.BLACK;
    const bdr = r.sel ? COLORS.MENU_BDR : COLORS.PANEL;
    fb.fillRect(1, y, 150, 19, bg);
    fb.drawRect(1, y, 150, 19, bdr);
    fb.drawString(5, y + 6, r.label, COLORS.WHITE, bg, 1);
    fb.drawString(118, y + 6, r.val, COLORS.VAL_GREEN, bg, 1);
  });

  fb.fillRect(154, 17, 4, 61, COLORS.PANEL);
  fb.fillRect(154, 17, 4, 14, COLORS.WHITE);
  return fb;
}

function renderFaultLowVoltage() {
  const fb = new Framebuffer();
  fb.fillRect(0, 0, LCD_W, LCD_H, COLORS.BLACK);
  for (let row = 0; row <= 34; row++) {
    const halfW = Math.floor((row * 22) / 34);
    fb.fillRect(80 - halfW, 6 + row, halfW * 2 + 1, 1, COLORS.RED);
  }
  fb.fillRect(78, 15, 4, 14, COLORS.WHITE);
  fb.fillRect(78, 32, 4, 4, COLORS.WHITE);

  const title = 'Low voltage';
  const tx = Math.floor((LCD_W - title.length * 6) / 2);
  fb.drawString(tx, 48, title, COLORS.WHITE, COLORS.BLACK, 1);
  fb.drawString(4, 66, 'DC:', COLORS.GRAY, COLORS.BLACK, 1);
  fb.drawString(22, 66, ' 5.0V', COLORS.DC_CYAN, COLORS.BLACK, 1);
  fb.drawString(108, 66, 'OK:Reset', COLORS.GRAY, COLORS.BLACK, 1);
  return fb;
}

function main() {
  fs.mkdirSync(OUT_DIR, { recursive: true });
  const screens = [
    ['01_boot_splash.png', renderSplash()],
    ['02_standby_ok.png', renderStandby()],
    ['03_heating_active.png', renderMain({
      stateLabel: 'HEATING',
      stateColor: COLORS.YELLOW,
      tempC: 248,
      targetC: 330,
      duty: 55,
      presetActiveIdx: 1,
      vbusStr: '20.0V',
      watts: 55,
    })],
    ['04_ready_stable.png', renderMain({
      stateLabel: 'READY  ',
      stateColor: COLORS.GREEN,
      tempC: 330,
      targetC: 330,
      duty: 18,
      presetActiveIdx: 1,
      vbusStr: '20.0V',
      watts: 18,
    })],
    ['05_settings_menu.png', renderSettingsMenu()],
    ['06_fault_low_voltage.png', renderFaultLowVoltage()],
    ['07_live_graph.png', renderLiveGraph()],
    ['08_nordic_ice_theme.png', renderMain({
      stateLabel: 'READY  ',
      stateColor: COLORS.GREEN,
      tempC: 330,
      targetC: 330,
      duty: 18,
      presetActiveIdx: 1,
      vbusStr: '20.0V',
      watts: 18,
      theme: THEMES.ice,
    })],
  ];

  for (const [name, fb] of screens) {
    const outPath = path.join(OUT_DIR, name);
    fs.writeFileSync(outPath, fb.toPngBuffer(SCALE));
  }
  console.log(`Rendered ${screens.length} screenshots (${LCD_W * SCALE}x${LCD_H * SCALE}) to ${OUT_DIR}`);
}

main();
