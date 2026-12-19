#!/usr/bin/env python3
"""art.py - Generate Bright Authentic 4ms Eurorack backgrounds, oscillator strip, and
custom kit widget film-strips for Ensemble 16 (by Tronje).

Run from SDK root:
    python3 "plugins/Ensemble 16/art.py"
"""
import math
import os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
SDK_ROOT = os.path.dirname(os.path.dirname(HERE))
FONT_DIR = os.path.join(SDK_ROOT, "tools", "fonts")
ASSETS = os.path.join(HERE, "assets")
os.makedirs(ASSETS, exist_ok=True)

PAGE_W, PAGE_H = 1280, 628
SLOT_X = [23, 343, 663, 983]
SLOT_Y = [45, 196, 346, 497]
SLOT_W, SLOT_H = 278, 107
QLINK_PAD = 10
S = 2  # 2x supersampling

# Bright Authentic 4ms Eurorack palette
BG = (236, 236, 231, 255)          # #ECECE7 satin off-white aluminum
PANEL = (246, 246, 242, 255)       # #F6F6F2 inner card
BORDER = (29, 30, 34, 255)         # #1D1E22 crisp faceplate linework
DIVIDER = (206, 206, 198, 255)     # #CECEC6 row separator
PILL_BG = (21, 22, 25, 255)        # #151619 jet-black pill header
PILL_FG = (255, 255, 255, 255)
GOLD = (235, 184, 68, 255)         # #EBB844 4ms warm amber-gold
GOLD_DARK = (217, 148, 0, 255)     # #D99400 high-contrast lit tick
TICK_OFF = (35, 37, 42, 255)       # #23252A bold black dashed ticks
KNOB_OUT = (12, 13, 15, 255)
KNOB_BODY = (27, 28, 32, 255)
KNOB_HI = (58, 61, 69, 255)
KNOB_PTR = (255, 255, 255, 255)
SHADOW = (201, 201, 192, 255)
SEG_OFF_BG = (225, 224, 217, 255)  # #E1E0D9
SEG_OFF_BD = (35, 37, 42, 255)
SEG_ON_BG = (235, 184, 68, 255)    # #EBB844
SEG_ON_BD = (21, 22, 25, 255)
TOG_OFF_BG = (216, 215, 207, 255)
TOG_OFF_THUMB = (54, 57, 64, 255)
TOG_ON_BG = (235, 184, 68, 255)
TOG_ON_THUMB = (21, 22, 25, 255)
TRACK_BG = (210, 209, 201, 255)
MUTED = (72, 75, 84, 255)
INK = (18, 19, 22, 255)

def font(weight, size):
    fn = {
        "regular": "TitilliumWeb-Regular.ttf",
        "semibold": "TitilliumWeb-SemiBold.ttf",
        "bold": "TitilliumWeb-Bold.ttf",
    }[weight]
    return ImageFont.truetype(os.path.join(FONT_DIR, fn), size * S)

def draw_page_bg(filename, col_titles, gold_cols=(), leave_mpe_room=False):
    img = Image.new("RGBA", (PAGE_W * S, PAGE_H * S), BG)
    draw = ImageDraw.Draw(img)

    for c, title in enumerate(col_titles):
        if not title:
            continue
        rx0 = SLOT_X[c] - QLINK_PAD
        ry0 = SLOT_Y[0] - QLINK_PAD  # 35
        rx1 = SLOT_X[c] + SLOT_W + QLINK_PAD
        ry1 = SLOT_Y[3] + SLOT_H + QLINK_PAD  # 614

        draw.rounded_rectangle(
            [rx0 * S, ry0 * S, rx1 * S, ry1 * S],
            radius=16 * S,
            fill=PANEL,
            outline=BORDER,
            width=int(2.0 * S),
        )
        # Subtle row dividers inside each column
        if not (filename == "page_shift.png" and c == 3):
            for r in range(3):
                dy = (SLOT_Y[r] + SLOT_H + SLOT_Y[r + 1]) * 0.5
                draw.line(
                    [(rx0 + 18) * S, dy * S, (rx1 - 18) * S, dy * S],
                    fill=DIVIDER,
                    width=int(1.2 * S),
                )

        # Jet-black (or gold Shift) rounded pill header cleanly at y = 6..30.
        # On Page 1, keep Col 4 pill strictly left of the SDK MPE button (x = 1141).
        pill_w = 180
        pill_cx = (rx0 + rx1) * 0.5
        if leave_mpe_room and c == 3:
            pill_w = 152
            pill_cx = rx0 + 82
        px0 = pill_cx - pill_w * 0.5
        bg = GOLD if c in gold_cols else PILL_BG
        fg = INK if c in gold_cols else PILL_FG
        draw.rounded_rectangle(
            [px0 * S, 6 * S, (px0 + pill_w) * S, 30 * S],
            radius=12 * S,
            fill=bg,
        )
        draw.text(
            (pill_cx * S, 17.5 * S),
            title,
            font=font("bold", 14),
            fill=fg,
            anchor="mm",
        )

    out = img.convert("RGB").resize((PAGE_W, PAGE_H), Image.Resampling.LANCZOS)
    out.save(os.path.join(ASSETS, filename), "PNG")
    print("Wrote", filename)

def draw_oscs_strip():
    """16-frame vertical film strip showing 1..16 lit oscillators & stereo spread."""
    w, h = 278, 408
    frames = 16
    strip = Image.new("RGBA", (w * frames * 0 + w, h * frames), (0, 0, 0, 0))
    # Draw each frame at 2x and paste
    for n in range(1, frames + 1):
        im = Image.new("RGBA", (w * S, h * S), PANEL)
        d = ImageDraw.Draw(im)
        # Header badge
        d.rounded_rectangle([14 * S, 8 * S, (w - 14) * S, 42 * S], radius=10 * S, fill=PILL_BG)
        d.text((w * 0.5 * S, 24.5 * S), f"{n} OSCILLATOR{'S' if n > 1 else ''}", font=font("bold", 17), fill=GOLD, anchor="mm")

        # 16 horizontal harmonic bars arranged bottom-to-top
        top_y, bot_y = 62, h - 42
        step = (bot_y - top_y) / 16.0
        bar_h = step - 4.0
        mid_x = w * 0.5
        for i in range(16):
            idx = 15 - i
            y0 = top_y + i * step
            y1 = y0 + bar_h
            active = idx < n
            # Alternate stereo pan indicators matching Alt mode
            half_w = 104 if active else 86
            side = -1 if (idx % 2 == 0) else 1
            if active:
                bx0 = mid_x + (side * 6 if side > 0 else -half_w)
                bx1 = mid_x + (half_w if side > 0 else -6)
                d.rounded_rectangle([bx0 * S, y0 * S, bx1 * S, y1 * S], radius=4 * S, fill=GOLD, outline=BORDER, width=int(1.2 * S))
                # Tiny opposite ghost bar
                gx0 = mid_x + (-28 if side > 0 else 6)
                gx1 = mid_x + (-6 if side > 0 else 28)
                d.rounded_rectangle([gx0 * S, (y0 + 3) * S, gx1 * S, (y1 - 3) * S], radius=3 * S, fill=(229, 224, 206, 255))
            else:
                d.rounded_rectangle([(mid_x - 74) * S, y0 * S, (mid_x + 74) * S, y1 * S], radius=4 * S, fill=(230, 229, 223, 255))

        # L / R legend at bottom
        d.text((54 * S, (h - 20) * S), "OUT A (L)", font=font("bold", 14), fill=MUTED, anchor="mm")
        d.text(((w - 54) * S, (h - 20) * S), "OUT B (R)", font=font("bold", 14), fill=MUTED, anchor="mm")
        d.line([mid_x * S, (top_y - 4) * S, mid_x * S, (bot_y + 4) * S], fill=BORDER, width=int(1.2 * S))

        frame_img = im.resize((w, h), Image.Resampling.LANCZOS)
        strip.paste(frame_img, (0, (n - 1) * h))

    out_path = os.path.join(ASSETS, "oscs_strip.png")
    strip.save(out_path, "PNG")
    print("Wrote oscs_strip.png", strip.size)

def draw_knob_strip(filename, bipolar=False, size=90, frames=127):
    """4ms fluted black knob with bold black dashed tick ring & warm gold value arc."""
    strip = Image.new("RGBA", (size, size * frames), (0, 0, 0, 0))
    cx, cy = size * 0.5, size * 0.5
    r_ring = size * 0.455
    r_knob = size * 0.315
    start_ang = 135.0
    sweep = 270.0
    n_dashes = 15
    arc_gap = 4.5
    seg_span = (sweep - arc_gap * (n_dashes - 1)) / n_dashes

    for fi in range(frames):
        norm = fi / float(frames - 1)
        val_ang = start_ang + norm * sweep
        im = Image.new("RGBA", (size * S, size * S), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        cxs, cys = cx * S, cy * S
        rr_s = r_ring * S
        rk_s = r_knob * S
        bbox = [cxs - rr_s, cys - rr_s, cxs + rr_s, cys + rr_s]

        for i in range(n_dashes):
            a0 = start_ang + i * (seg_span + arc_gap)
            a1 = a0 + seg_span
            amid = (a0 + a1) * 0.5
            if bipolar:
                lit = (270.0 <= amid <= val_ang + 0.5) if norm >= 0.5 else (val_ang - 0.5 <= amid <= 270.0)
            else:
                lit = amid <= val_ang + 0.5
            col = GOLD_DARK if lit else TICK_OFF
            d.arc(bbox, start=a0, end=a1, fill=col, width=int((4.2 if lit else 3.2) * S))

        if bipolar:
            rad = math.radians(270.0)
            d.line(
                [
                    (cxs + (rr_s + 2 * S) * math.cos(rad), cys + (rr_s + 2 * S) * math.sin(rad)),
                    (cxs + (rr_s + 6 * S) * math.cos(rad), cys + (rr_s + 6 * S) * math.sin(rad)),
                ],
                fill=INK,
                width=int(2.0 * S),
            )

        # Subtle shadow
        d.ellipse([cxs - rk_s + 1.2 * S, cys - rk_s + 2.8 * S, cxs + rk_s + 1.2 * S, cys + rk_s + 2.8 * S], fill=SHADOW)

        # 8-flute Davies-style black skirt
        pts = []
        for i in range(120):
            th = 2.0 * math.pi * i / 120.0 + math.radians(val_ang)
            flute = 1.0 + 0.045 * math.cos(8 * (th - math.radians(val_ang)))
            rr = rk_s * flute
            pts.append((cxs + rr * math.cos(th), cys + rr * math.sin(th)))
        d.polygon(pts, fill=KNOB_OUT, outline=(0, 0, 0, 255))

        rc = rk_s * 0.78
        d.ellipse([cxs - rc, cys - rc, cxs + rc, cys + rc], fill=KNOB_BODY, outline=KNOB_HI, width=int(1.2 * S))
        ri = rc * 0.86
        d.arc([cxs - ri, cys - ri, cxs + ri, cys + ri], start=205, end=335, fill=KNOB_HI, width=int(1.8 * S))

        rad = math.radians(val_ang)
        px0, py0 = cxs + rc * 0.2 * math.cos(rad), cys + rc * 0.2 * math.sin(rad)
        px1, py1 = cxs + rc * 0.94 * math.cos(rad), cys + rc * 0.94 * math.sin(rad)
        d.line([(px0, py0), (px1, py1)], fill=KNOB_PTR, width=int(3.2 * S))
        dr = 1.6 * S
        d.ellipse([px1 - dr, py1 - dr, px1 + dr, py1 + dr], fill=KNOB_PTR)

        frame_img = im.resize((size, size), Image.Resampling.LANCZOS)
        strip.paste(frame_img, (0, fi * size))

    strip.save(os.path.join(OUT_KIT_DIR, filename), "PNG")
    print("Wrote kit override", filename)

def draw_fader_strip(filename, bipolar=False, w=248, h=48, frames=127):
    strip = Image.new("RGBA", (w, h * frames), (0, 0, 0, 0))
    for fi in range(frames):
        norm = fi / float(frames - 1)
        im = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        fx0, fx1, fy, th = 12, w - 12, h * 0.5, 10
        d.rounded_rectangle([fx0 * S, (fy - th / 2) * S, fx1 * S, (fy + th / 2) * S], radius=5 * S, fill=TRACK_BG, outline=BORDER, width=int(1.4 * S))
        cx = fx0 + norm * (fx1 - fx0)
        if bipolar:
            mid = (fx0 + fx1) * 0.5
            lx0, lx1 = min(mid, cx), max(mid, cx)
            if lx1 - lx0 > 1:
                d.rounded_rectangle([lx0 * S, (fy - th / 2) * S, lx1 * S, (fy + th / 2) * S], radius=4 * S, fill=GOLD)
        else:
            if cx - fx0 > 1:
                d.rounded_rectangle([fx0 * S, (fy - th / 2) * S, cx * S, (fy + th / 2) * S], radius=4 * S, fill=GOLD)
        cw, ch = 22, 34
        d.rounded_rectangle([(cx - cw / 2) * S, (fy - ch / 2) * S, (cx + cw / 2) * S, (fy + ch / 2) * S], radius=5 * S, fill=KNOB_BODY, outline=(0, 0, 0, 255), width=int(1.4 * S))
        d.line([(cx * S, (fy - ch / 2 + 6) * S), (cx * S, (fy + ch / 2 - 6) * S)], fill=GOLD, width=int(2.6 * S))
        strip.paste(im.resize((w, h), Image.Resampling.LANCZOS), (0, fi * h))
    strip.save(os.path.join(OUT_KIT_DIR, filename), "PNG")
    print("Wrote kit override", filename)

def draw_seg_pair(prefix, w, h=56):
    for state, bg, bd in (("off", SEG_OFF_BG, SEG_OFF_BD), ("on", SEG_ON_BG, SEG_ON_BD)):
        im = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        d.rounded_rectangle([1 * S, 1 * S, (w - 1) * S, (h - 1) * S], radius=10 * S, fill=bg, outline=bd, width=int((2.0 if state == "on" else 1.4) * S))
        im.resize((w, h), Image.Resampling.LANCZOS).save(os.path.join(OUT_KIT_DIR, f"{prefix}_{state}.png"), "PNG")
    print(f"Wrote kit override {prefix}_*.png")

def draw_toggle_pair(w=64, h=32):
    for on in (False, True):
        im = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        bg = TOG_ON_BG if on else TOG_OFF_BG
        thumb = TOG_ON_THUMB if on else TOG_OFF_THUMB
        d.rounded_rectangle([1 * S, 1 * S, (w - 1) * S, (h - 1) * S], radius=15 * S, fill=bg, outline=BORDER, width=int(1.6 * S))
        pad = 4
        dr = h - 2 * pad
        dx0 = w - pad - dr if on else pad
        d.ellipse([dx0 * S, pad * S, (dx0 + dr) * S, (pad + dr) * S], fill=thumb)
        im.resize((w, h), Image.Resampling.LANCZOS).save(os.path.join(OUT_KIT_DIR, f"toggle_{'on' if on else 'off'}.png"), "PNG")
    print("Wrote kit override toggle_*.png")

def draw_bright_mpe(out_dir):
    """Bright 4ms-themed touch MPE button & MPE settings page (TUI-only filenames)."""
    def save_img(im, w, h, name):
        im.resize((w, h), Image.Resampling.LANCZOS).save(os.path.join(out_dir, name), "PNG")

    # MPE open button (120 x 32) on Page 1 top-right
    w, h = 120, 32
    im = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([1 * S, 1 * S, (w - 1) * S, (h - 1) * S], radius=10 * S, fill=SEG_OFF_BG, outline=BORDER, width=int(1.6 * S))
    save_img(im, w, h, "mpe_open_off.png")

    # MPE panel (1260 x 538)
    w, h = 1260, 538
    im = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([1 * S, 1 * S, (w - 1) * S, (h - 1) * S], radius=16 * S, fill=PANEL, outline=BORDER, width=int(2.0 * S))
    save_img(im, w, h, "mpe_panel.png")

    # Rule (1200 x 2)
    im = Image.new("RGBA", (1200, 2), DIVIDER)
    im.save(os.path.join(out_dir, "mpe_rule.png"), "PNG")

    # Zone box (480 x 124)
    w, h = 480, 124
    im = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([1 * S, 1 * S, (w - 1) * S, (h - 1) * S], radius=12 * S, fill=BG, outline=BORDER, width=int(1.5 * S))
    save_img(im, w, h, "mpe_zonebox.png")

    # Zone segment buttons (464 x 54)
    w, h = 464, 54
    for state, bg, bd in (("off", SEG_OFF_BG, SEG_OFF_BD), ("on", SEG_ON_BG, SEG_ON_BD)):
        im = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        d.rounded_rectangle([1 * S, 1 * S, (w - 1) * S, (h - 1) * S], radius=10 * S, fill=bg, outline=bd, width=int((2.0 if state == "on" else 1.4) * S))
        save_img(im, w, h, f"mpe_zonev_{state}.png")

    # Menu box (696 x 58)
    w, h = 696, 58
    im = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([1 * S, 1 * S, (w - 1) * S, (h - 1) * S], radius=10 * S, fill=BG, outline=BORDER, width=int(1.5 * S))
    save_img(im, w, h, "mpe_menubox.png")

    # Chevron (24 x 14) dark ink for bright menubox
    w, h = 24, 14
    im = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.line([(4 * S, 3 * S), (12 * S, 11 * S), (20 * S, 3 * S)], fill=INK, width=int(2.4 * S), joint="curve")
    save_img(im, w, h, "mpe_chevron.png")

    # Param Lock buttons (205 x 54) with crisp padlock icon
    w, h = 205, 54
    for on in (False, True):
        im = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        bg = GOLD if on else SEG_OFF_BG
        d.rounded_rectangle([1 * S, 1 * S, (w - 1) * S, (h - 1) * S], radius=10 * S, fill=bg, outline=BORDER, width=int(1.6 * S))
        # Padlock glyph on right side
        lx, ly = 176, 27
        d.arc([(lx - 7) * S, (ly - 13) * S, (lx + 7) * S, (ly + 1) * S], start=180, end=360, fill=INK, width=int(2.6 * S))
        d.rounded_rectangle([(lx - 10) * S, (ly - 4) * S, (lx + 10) * S, (ly + 11) * S], radius=3 * S, fill=INK if on else MUTED)
        save_img(im, w, h, f"mpe_lock_{'on' if on else 'off'}.png")

    # MPE switch (88 x 44)
    w, h = 88, 44
    for on in (False, True):
        im = Image.new("RGBA", (w * S, h * S), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        bg = TOG_ON_BG if on else TOG_OFF_BG
        thumb = TOG_ON_THUMB if on else TOG_OFF_THUMB
        d.rounded_rectangle([1 * S, 1 * S, (w - 1) * S, (h - 1) * S], radius=21 * S, fill=bg, outline=BORDER, width=int(1.8 * S))
        pad = 5
        dr = h - 2 * pad
        dx0 = w - pad - dr if on else pad
        d.ellipse([dx0 * S, pad * S, (dx0 + dr) * S, (pad + dr) * S], fill=thumb)
        save_img(im, w, h, f"mpe_switch_{'on' if on else 'off'}.png")

    # Light translucent dim overlay (1258 x 474) so dimmed text still reads cleanly
    im = Image.new("RGBA", (1258, 474), (246, 246, 242, 165))
    im.save(os.path.join(out_dir, "mpe_dim_settings.png"), "PNG")
    print("Wrote bright MPE touch overrides")

def write_bright_widgets(out_dir):
    global OUT_KIT_DIR
    OUT_KIT_DIR = out_dir
    os.makedirs(out_dir, exist_ok=True)
    draw_knob_strip("knob_uni.png", bipolar=False)
    draw_knob_strip("knob_bi.png", bipolar=True)
    draw_fader_strip("fader_h_uni.png", bipolar=False)
    draw_fader_strip("fader_h_bi.png", bipolar=True)
    draw_seg_pair("seg2", 120)
    draw_seg_pair("seg3", 77)
    draw_seg_pair("seg4", 56)
    draw_toggle_pair()
    draw_bright_mpe(out_dir)

if __name__ == "__main__":
    draw_page_bg("page_enosc.png", ["PITCH & SCALE", "ENSEMBLE", "TWIST & WARP", "FM & OUTPUT"], leave_mpe_room=True)
    draw_page_bg("page_shift.png", ["OSC & STEREO", "FREEZE & TUNE", "VOICE & VEL", "16 OSCS"], gold_cols=(0, 1))
    draw_page_bg("page_env.png",   ["AMP ENV", "MOD ENV", "MOD -> ENOSC", "FILTER"])
    draw_page_bg("page_mod.png",   ["LFO 1", "LFO 1 ROUTE", "LFO 2", "LFO 2 ROUTE"])
    draw_oscs_strip()
    # If Plugin Skins already exists, also patch bright 4ms widgets into skins/
    import sys
    if len(sys.argv) > 1 and sys.argv[1] == "--skin-dir":
        write_bright_widgets(sys.argv[2])
