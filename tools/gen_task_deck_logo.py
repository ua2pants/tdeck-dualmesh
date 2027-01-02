#!/usr/bin/env python3
"""Generate T.A.S.K. Deck original logo SVG, emblem PNG, 320x240 splash PNG, and RGB565 C header."""
import math
import os
from PIL import Image, ImageDraw, ImageFont

ROOT = "/workspace/tdeck-dualmesh-home"
os.makedirs(f"{ROOT}/docs/assets", exist_ok=True)
os.makedirs(f"{ROOT}/deliverables/v3/previews", exist_ok=True)
os.makedirs(f"{ROOT}/src/ui/logo", exist_ok=True)

# 1. Pure Vector SVG emblem (256x256)
SVG = '''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256" width="256" height="256">
  <defs>
    <linearGradient id="bg" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0%" stop-color="#132238"/>
      <stop offset="100%" stop-color="#09111E"/>
    </linearGradient>
    <linearGradient id="rim" x1="0" y1="0" x2="0" y2="1">
      <stop offset="0%" stop-color="#F8FAFC"/>
      <stop offset="100%" stop-color="#94A3B8"/>
    </linearGradient>
    <linearGradient id="mt" x1="0" y1="0" x2="1" y2="1">
      <stop offset="0%" stop-color="#4ADE80"/>
      <stop offset="100%" stop-color="#16A34A"/>
    </linearGradient>
    <linearGradient id="mc" x1="0" y1="0" x2="1" y2="1">
      <stop offset="0%" stop-color="#38BDF8"/>
      <stop offset="100%" stop-color="#0284C7"/>
    </linearGradient>
    <clipPath id="top-cross">
      <rect x="96" y="52" width="64" height="58"/>
    </clipPath>
    <clipPath id="bot-cross">
      <rect x="96" y="110" width="64" height="60"/>
    </clipPath>
  </defs>
  <!-- Outer tactical shield -->
  <path d="M128 14 L222 44 L222 122 C222 180 182 222 128 242 C74 222 34 180 34 122 L34 44 Z"
        fill="url(#bg)" stroke="url(#rim)" stroke-width="10" stroke-linejoin="round"/>
  <!-- Inner subtle bevel -->
  <path d="M128 26 L210 52 L210 121 C210 172 175 210 128 228 C81 210 46 172 46 121 L46 52 Z"
        fill="none" stroke="#1E3A5F" stroke-width="2.5" stroke-linejoin="round"/>
  <!-- Left ring: Meshtastic Green -->
  <circle cx="101" cy="112" r="40" fill="none" stroke="url(#mt)" stroke-width="15"/>
  <!-- Right ring: MeshCore Blue -->
  <circle cx="155" cy="112" r="40" fill="none" stroke="url(#mc)" stroke-width="15"/>
  <!-- Top weave: Green OVER Blue (with dark separator halo) -->
  <g clip-path="url(#top-cross)">
    <circle cx="101" cy="112" r="40" fill="none" stroke="#0C1728" stroke-width="23"/>
    <circle cx="101" cy="112" r="40" fill="none" stroke="url(#mt)" stroke-width="15"/>
  </g>
  <!-- Bottom weave: Blue OVER Green (with dark separator halo) -->
  <g clip-path="url(#bot-cross)">
    <circle cx="155" cy="112" r="40" fill="none" stroke="#0C1728" stroke-width="23"/>
    <circle cx="155" cy="112" r="40" fill="none" stroke="url(#mc)" stroke-width="15"/>
  </g>
  <!-- Wordmark inside lower shield -->
  <text x="128" y="191" text-anchor="middle" font-family="DejaVu Sans, Arial, Helvetica, sans-serif"
        font-weight="800" font-size="22" letter-spacing="2" fill="#F8FAFC">T.A.S.K.</text>
  <text x="128" y="211" text-anchor="middle" font-family="DejaVu Sans, Arial, Helvetica, sans-serif"
        font-weight="700" font-size="13" letter-spacing="4" fill="#94A3B8">DECK</text>
</svg>
'''

with open(f"{ROOT}/docs/assets/task-deck-logo.svg", "w") as f:
    f.write(SVG)

def load_font(size, bold=True):
    candidates = [
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" if bold else "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf" if bold else "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
    ]
    for p in candidates:
        if os.path.exists(p):
            return ImageFont.truetype(p, size)
    return ImageFont.load_default()

def draw_shield_points(cx, cy, w, h):
    """Return smooth polygon points for a bold tactical shield centered at (cx, cy)."""
    top_y = cy - h * 0.50
    sh_y = cy - h * 0.36
    mid_y = cy + h * 0.02
    bot_y = cy + h * 0.50
    hw = w * 0.50
    pts = [
        (cx, top_y),
        (cx + hw, sh_y),
        (cx + hw, mid_y),
    ]
    # Smooth cubic curve from right-mid to bottom point
    steps = 18
    p0 = (cx + hw, mid_y)
    p1 = (cx + hw, cy + h * 0.28)
    p2 = (cx + hw * 0.52, cy + h * 0.43)
    p3 = (cx, bot_y)
    for i in range(1, steps + 1):
        t = i / steps
        u = 1 - t
        x = u**3*p0[0] + 3*u**2*t*p1[0] + 3*u*t**2*p2[0] + t**3*p3[0]
        y = u**3*p0[1] + 3*u**2*t*p1[1] + 3*u*t**2*p2[1] + t**3*p3[1]
        pts.append((x, y))
    # Mirror from bottom to left-mid
    q0 = (cx, bot_y)
    q1 = (cx - hw * 0.52, cy + h * 0.43)
    q2 = (cx - hw, cy + h * 0.28)
    q3 = (cx - hw, mid_y)
    for i in range(1, steps + 1):
        t = i / steps
        u = 1 - t
        x = u**3*q0[0] + 3*u**2*t*q1[0] + 3*u*t**2*q2[0] + t**3*q3[0]
        y = u**3*q0[1] + 3*u**2*t*q1[1] + 3*u*t**2*q2[1] + t**3*q3[1]
        pts.append((x, y))
    pts.append((cx - hw, sh_y))
    return pts

def draw_ring_arc(draw, cx, cy, r, width, color, start_deg=0, end_deg=360):
    bbox = [cx - r, cy - r, cx + r, cy + r]
    if start_deg == 0 and end_deg == 360:
        draw.ellipse(bbox, outline=color, width=width)
    else:
        draw.arc(bbox, start=start_deg, end=end_deg, fill=color, width=width)

def draw_emblem(img, cx, cy, size, with_inner_text=False):
    """Draw high-contrast shield + interlocking green/blue rings at supersampled resolution."""
    draw = ImageDraw.Draw(img)
    w = size * 0.84
    h = size * 0.94
    # Outer white/silver border shield
    outer_pts = draw_shield_points(cx, cy, w, h)
    draw.polygon(outer_pts, fill=(226, 232, 240, 255))
    # Inner dark navy shield
    bw = max(4, int(size * 0.048))
    inner_pts = draw_shield_points(cx, cy, w - bw * 2, h - bw * 2)
    draw.polygon(inner_pts, fill=(12, 23, 40, 255))
    # Subtle inner accent line
    acc_pts = draw_shield_points(cx, cy, w - bw * 3.4, h - bw * 3.4)
    draw.polygon(acc_pts, outline=(36, 62, 98, 255))

    # Interlocking rings with exact half-plane clipping (zero endcap artifacts)
    ring_y = cy - (size * 0.08 if with_inner_text else size * 0.03)
    r = size * (0.168 if with_inner_text else 0.188)
    dx = r * 0.72
    rw = max(6, int(size * (0.058 if with_inner_text else 0.068)))
    halo_w = rw + max(4, int(size * 0.026))

    lx, rx = cx - dx, cx + dx
    green = (34, 197, 94, 255)      # Meshtastic green #22C55E
    blue = (56, 189, 248, 255)      # MeshCore blue #38BDF8
    bg = (12, 23, 40, 255)

    # Full left (green) and right (blue) rings
    draw_ring_arc(draw, lx, ring_y, r, rw, green)
    draw_ring_arc(draw, rx, ring_y, r, rw, blue)

    # Top weave: Green OVER Blue, clipped cleanly to top half of the overlap box
    top_layer = img.copy()
    td = ImageDraw.Draw(top_layer)
    draw_ring_arc(td, lx, ring_y, r, halo_w, bg)
    draw_ring_arc(td, lx, ring_y, r, rw, green)
    top_mask = Image.new("L", img.size, 0)
    ImageDraw.Draw(top_mask).rectangle([cx - r*0.55, ring_y - r - rw, cx + r*0.55, ring_y], fill=255)
    img.paste(top_layer, (0, 0), top_mask)

    # Bottom weave: Blue OVER Green, clipped cleanly to bottom half of the overlap box
    bot_layer = img.copy()
    bd = ImageDraw.Draw(bot_layer)
    draw_ring_arc(bd, rx, ring_y, r, halo_w, bg)
    draw_ring_arc(bd, rx, ring_y, r, rw, blue)
    bot_mask = Image.new("L", img.size, 0)
    ImageDraw.Draw(bot_mask).rectangle([cx - r*0.55, ring_y, cx + r*0.55, ring_y + r + rw], fill=255)
    img.paste(bot_layer, (0, 0), bot_mask)

    if with_inner_text:
        f1 = load_font(int(size * 0.095), bold=True)
        f2 = load_font(int(size * 0.056), bold=True)
        t1 = "T.A.S.K."
        t2 = "D E C K"
        b1 = draw.textbbox((0, 0), t1, font=f1)
        b2 = draw.textbbox((0, 0), t2, font=f2)
        draw.text((cx - (b1[2] - b1[0]) / 2, cy + size * 0.16), t1, font=f1, fill=(248, 250, 252, 255))
        draw.text((cx - (b2[2] - b2[0]) / 2, cy + size * 0.275), t2, font=f2, fill=(148, 163, 184, 255))

# Render 256x256 transparent emblem PNG (4x supersampled)
em_hi = Image.new("RGBA", (1024, 1024), (0, 0, 0, 0))
draw_emblem(em_hi, 512, 512, 920, with_inner_text=True)
em_256 = em_hi.resize((256, 256), Image.LANCZOS)
em_256.save(f"{ROOT}/docs/assets/task-deck-logo.png")

# Render 320x240 Boot Splash (4x supersampled -> 1280x960 -> 320x240)
S = 4
W, H = 320 * S, 240 * S
splash = Image.new("RGBA", (W, H), (7, 13, 25, 255))
sd = ImageDraw.Draw(splash)

# Subtle radial glow behind shield
for rad in range(440, 20, -14):
    frac = 1.0 - (rad / 440.0)
    r_c = int(7 + 16 * frac)
    g_c = int(13 + 30 * frac)
    b_c = int(25 + 52 * frac)
    sd.ellipse([W//2 - rad, int(H*0.36) - rad, W//2 + rad, int(H*0.36) + rad], fill=(r_c, g_c, b_c, 255))

# Clean outer corner ticks (tactical instrument frame)
tick_col = (36, 59, 88, 255)
m = 10 * S
tl = 18 * S
lw = 2 * S
sd.line([(m, m), (m + tl, m)], fill=tick_col, width=lw)
sd.line([(m, m), (m, m + tl)], fill=tick_col, width=lw)
sd.line([(W - m, m), (W - m - tl, m)], fill=tick_col, width=lw)
sd.line([(W - m, m), (W - m, m + tl)], fill=tick_col, width=lw)
sd.line([(m, H - m), (m + tl, H - m)], fill=tick_col, width=lw)
sd.line([(m, H - m), (m, H - m - tl)], fill=tick_col, width=lw)
sd.line([(W - m, H - m), (W - m - tl, H - m)], fill=tick_col, width=lw)
sd.line([(W - m, H - m), (W - m, H - m - tl)], fill=tick_col, width=lw)

# Shield emblem centered in upper portion
draw_emblem(splash, W // 2, int(H * 0.37), int(124 * S), with_inner_text=False)

# Wordmark "T.A.S.K. DECK"
f_title = load_font(27 * S, bold=True)
f_sub = load_font(11 * S, bold=False)
f_ver = load_font(10 * S, bold=True)

title = "T.A.S.K. DECK"
bt = sd.textbbox((0, 0), title, font=f_title)
sd.text(((W - (bt[2] - bt[0])) / 2, int(H * 0.67)), title, font=f_title, fill=(248, 250, 252, 255))

# Colored accent bar under title (left half green, right half blue)
bar_y = int(H * 0.815)
bar_hw = 64 * S
sd.rectangle([W//2 - bar_hw, bar_y, W//2 - 2*S, bar_y + 3*S], fill=(34, 197, 94, 255))
sd.rectangle([W//2 + 2*S, bar_y, W//2 + bar_hw, bar_y + 3*S], fill=(56, 189, 248, 255))

# Byline
sub = "CROSSMESH  •  RF SCAN  •  OFFLINE MAPS"
bs = sd.textbbox((0, 0), sub, font=f_sub)
sd.text(((W - (bs[2] - bs[0])) / 2, int(H * 0.855)), sub, font=f_sub, fill=(148, 163, 184, 255))

splash_320 = splash.convert("RGB").resize((320, 240), Image.LANCZOS)
splash_320.save(f"{ROOT}/deliverables/v3/previews/preview_splash.png")

# Convert 320x240 RGB -> native uint16_t RGB565 C header
px = list(splash_320.get_flattened_data())
vals = [((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3) for (r, g, b) in px]

hdr_lines = [
    "// SPDX-License-Identifier: MIT",
    "// T.A.S.K. Deck boot splash (320x240 native uint16_t RGB565) for LilyGo T-Deck Plus.",
    "// Generated by tools/gen_task_deck_logo.py — original artwork.",
    "#pragma once",
    "#include <stdint.h>",
    "",
    "#define TASK_DECK_SPLASH_W 320",
    "#define TASK_DECK_SPLASH_H 240",
    "",
    "static const uint16_t task_deck_splash[76800] = {",
]
for i in range(0, len(vals), 12):
    chunk = ", ".join(f"0x{v:04X}" for v in vals[i:i+12])
    hdr_lines.append(f"  {chunk},")
hdr_lines.append("};")
hdr_lines.append("")

with open(f"{ROOT}/src/ui/logo/task_deck_logo.h", "w") as f:
    f.write("\n".join(hdr_lines))

print(f"Generated logo SVG, emblem PNG, splash PNG, and task_deck_logo.h ({len(vals)} pixels)")
