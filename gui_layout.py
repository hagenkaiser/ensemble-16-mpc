#!/usr/bin/env python3
"""gui_layout.py - writes assets/GUI-Popout.json and assets/GUI-ProgramEdit.json for Ensemble 16.

Run after a native build (so build/params.json exists):
    python3 "plugins/Ensemble 16/gui_layout.py"
"""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "..", "tools"))
from gui_builder import Layout  # noqa: E402
import make_ui_kit as kit  # noqa: E402

PARAMS = os.path.join(HERE, "build", "params.json")
ACCENT = "ffebb844"  # 4ms warm amber-gold
BG = "ff141518"
PANEL = "ff1c1e24"
RULE = "ff323642"
TEXT = "fff4f4f0"
DIM = "ffa3a8b5"

# Keep vertical fader filmstrip height under 16384 px (64 * 200 = 12800 px) for Open MPC catalog compliance.
FADER_V_FRAMES = 64
kit.write_png(
    os.path.join(HERE, "assets", "fader_v_uni_48x200.png"),
    48,
    kit.render_fader(200, 48, FADER_V_FRAMES, kit.make_theme("mpc-red", accent=ACCENT), False, True),
)

L = Layout(PARAMS, accent=ACCENT, text=TEXT, dim=DIM, background=BG, panel=PANEL, rule=RULE)
L.add_strip("fader_v_uni", "fader_v_uni_48x200.png", 48, 200, frames=FADER_V_FRAMES)
W, H = 2240, 1080  # 1120 x 540 on screen at 0.5 scale
M, G = 32, 24
C = L.PANEL_TOP
root = []

# Header: Title + Page Tabs (ENOSC | SHIFT | ENV | MOD) + MPE button + Volume
root += L.text("ENSEMBLE 16", 40, 24, 420, 64, L.TITLE, weight="Bold")
root += L.tabs("page", ["ENOSC", "SHIFT", "ENV", "MOD"], 480, 28, 160, 56)
root += L.mpe_button(1550, 28)
root += L.text("VOLUME", 1740, 36, 140, 40, None, L.dim, "SemiBold", just="right verticallyCentred")
root += L.knob("Volume", 1896, 20, "knob_small_uni")
root += L.value("Volume", 1980, 36, 200, 40, just="left verticallyCentred")

TOP, TOP_H = 120, 920

# --- Page 0: ENOSC (15 controls, Volume is in header) ---
p0 = []
p0 += L.panel(M, TOP, 512, TOP_H, "PITCH & SCALE")
p0 += L.group(
    L.knob_cell("Pitch", 0, 0, "knob_bi", label="PITCH") +
    L.knob_cell("Root", 236, 0, "knob_bi", label="ROOT") +
    L.combo_cell("Scale", 0, 260, 436, label="SCALE") +
    L.segmented("Bank", 0, 420, label="BANK"),
    M + 24, TOP + C, 464, 720,
)
p0 += L.panel(M + 536, TOP, 512, TOP_H, "ENSEMBLE")
p0 += L.group(
    L.knob_cell("Spread", 0, 0, label="SPREAD") +
    L.knob_cell("Balance", 236, 0, "knob_bi", label="BALANCE") +
    L.knob_cell("Detune", 0, 260, label="DETUNE") +
    L.toggle_cell("Freeze", 236, 300, label="FREEZE"),
    M + 560, TOP + C, 464, 720,
)
p0 += L.panel(M + 1072, TOP, 512, TOP_H, "TWIST & WARP")
p0 += L.group(
    L.knob_cell("Twist", 0, 0, label="TWIST") +
    L.knob_cell("Warp", 236, 0, label="WARP") +
    L.segmented("Twist Mode", 0, 260, label="TWIST MODE") +
    L.segmented("Warp Mode", 0, 420, label="WARP MODE"),
    M + 1096, TOP + C, 464, 720,
)
p0 += L.panel(M + 1608, TOP, 568, TOP_H, "FM & MODE")
p0 += L.group(
    L.knob_cell("Cross FM", 0, 0, label="CROSS FM") +
    L.toggle_cell("Drone", 252, 40, label="DRONE") +
    L.segmented("FM Mode", 0, 260, label="FM MODE"),
    M + 1632, TOP + C, 520, 720,
)
root += L.group(p0, 0, 0, W, H, when=L.on_tab("page", 0))

# --- Page 1: SHIFT (12 controls) ---
p1 = []
p1 += L.panel(M, TOP, 700, TOP_H, "OSC & STEREO")
p1 += L.group(
    L.knob_cell("# Oscs", 0, 0, label="# OSCS") +
    L.knob_cell("Crossfade", 236, 0, label="CROSSFADE") +
    L.segmented("Stereo Mode", 0, 260, label="STEREO MODE") +
    L.segmented("Root Track", 0, 420, label="ROOT TRACK"),
    M + 24, TOP + C, 652, 720,
)
p1 += L.panel(M + 724, TOP, 700, TOP_H, "FREEZE & TUNE")
p1 += L.group(
    L.knob_cell("Fine Tune", 0, 0, "knob_bi", label="FINE TUNE") +
    L.knob_cell("Octave", 236, 0, "knob_bi", label="OCTAVE") +
    L.knob_cell("Out Drive", 472, 0, label="OUT DRIVE") +
    L.segmented("Freeze Mode", 0, 260, label="FREEZE MODE"),
    M + 748, TOP + C, 652, 720,
)
p1 += L.panel(M + 1448, TOP, 728, TOP_H, "VOICE & VELOCITY")
p1 += L.group(
    L.knob_cell("Glide", 0, 0, label="GLIDE") +
    L.knob_cell("Vel>Amp", 236, 0, label="VEL>AMP") +
    L.knob_cell("Vel>Warp", 472, 0, label="VEL>WARP") +
    L.segmented("Voices", 0, 260, label="VOICES"),
    M + 1472, TOP + C, 680, 720,
)
root += L.group(p1, 0, 0, W, H, when=L.on_tab("page", 1))

# --- Page 2: ENV (16 controls) ---
p2 = []
p2 += L.panel(M, TOP, 540, TOP_H, "AMP ENVELOPE")
p2 += L.group(
    L.fader_cell("Amp Attack", 0, 0, label="ATT") +
    L.fader_cell("Amp Decay", 124, 0, label="DEC") +
    L.fader_cell("Amp Sustain", 248, 0, label="SUS") +
    L.fader_cell("Amp Release", 372, 0, label="REL"),
    M + 24, TOP + C + 80, 492, 340,
)
p2 += L.panel(M + 564, TOP, 540, TOP_H, "MOD ENVELOPE")
p2 += L.group(
    L.fader_cell("Mod Attack", 0, 0, label="ATT") +
    L.fader_cell("Mod Decay", 124, 0, label="DEC") +
    L.fader_cell("Mod Sustain", 248, 0, label="SUS") +
    L.fader_cell("Mod Release", 372, 0, label="REL"),
    M + 588, TOP + C + 80, 492, 340,
)
p2 += L.panel(M + 1128, TOP, 512, TOP_H, "MOD -> ENOSC")
p2 += L.group(
    L.knob_cell("Env>Spread", 0, 0, "knob_bi", label="SPREAD") +
    L.knob_cell("Env>Twist", 236, 0, "knob_bi", label="TWIST") +
    L.knob_cell("Env>Warp", 0, 260, "knob_bi", label="WARP") +
    L.knob_cell("Env>FM", 236, 260, "knob_bi", label="CROSS FM"),
    M + 1152, TOP + C, 464, 720,
)
p2 += L.panel(M + 1664, TOP, 512, TOP_H, "FILTER")
p2 += L.group(
    L.knob_cell("LP Cutoff", 0, 0, label="LP CUT") +
    L.knob_cell("LP Reso", 236, 0, label="LP RESO") +
    L.knob_cell("Env>Cutoff", 0, 260, "knob_bi", label="ENV>CUT") +
    L.knob_cell("HP Cut", 236, 260, label="HP CUT"),
    M + 1688, TOP + C, 464, 720,
)
root += L.group(p2, 0, 0, W, H, when=L.on_tab("page", 2))

# --- Page 3: MOD (16 controls) ---
p3 = []
for li, (lname, ox) in enumerate([("LFO 1", M), ("LFO 2", M + 1096)], start=1):
    pw = 1072
    p3 += L.panel(ox, TOP, pw, TOP_H, lname)
    p3 += L.group(
        L.knob_cell(f"LFO{li} Rate", 0, 0, label="RATE", when=L.when(f"LFO{li} Sync", "Off")) +
        L.combo_cell(f"LFO{li} Div", 0, 36, 200, label="DIVISION", when=L.when(f"LFO{li} Sync", "On")) +
        L.knob_cell(f"LFO{li} Depth", 236, 0, "knob_bi", label="DEPTH") +
        L.knob_cell(f"LFO{li} Fade", 472, 0, label="FADE") +
        L.combo_cell(f"LFO{li} Dest", 708, 36, 290, label="DESTINATION") +
        L.segmented(f"LFO{li} Shape", 0, 260, label="SHAPE") +
        L.toggle_cell(f"LFO{li} Sync", 0, 440, label="TEMPO SYNC") +
        L.toggle_cell(f"LFO{li} Retrig", 280, 440, label="RETRIGGER"),
        ox + 24, TOP + C, pw - 48, 720,
    )
root += L.group(p3, 0, 0, W, H, when=L.on_tab("page", 3))

# MPE popup MUST be last so it draws over everything.
root += L.mpe_popup(W, H)

L.save(os.path.join(HERE, "assets", "GUI-Popout.json"), "Ensemble 16", root, W, H, scale=0.5)

# ---- Program Edit panel (GUI-ProgramEdit.json): 1728 x 718 (864 x 359 on screen) ----
P = Layout(PARAMS, accent=ACCENT, text=TEXT, dim=DIM, background=BG, panel=PANEL, rule=RULE)
P.add_strip("fader_v_uni", "fader_v_uni_48x200.png", 48, 200, frames=FADER_V_FRAMES)
pe = []
pe += P.panel(16, 16, 680, 686, "ENOSC")
pe += P.group(
    P.knob_cell("Pitch", 0, 0, "knob_bi", label="PITCH") +
    P.knob_cell("Spread", 216, 0, label="SPREAD") +
    P.knob_cell("Balance", 432, 0, "knob_bi", label="BALANCE") +
    P.knob_cell("Twist", 0, 260, label="TWIST") +
    P.knob_cell("Warp", 216, 260, label="WARP") +
    P.knob_cell("Cross FM", 432, 260, label="CROSS FM"),
    40, 16 + P.PANEL_TOP, 632, 600,
)
pe += P.panel(712, 16, 464, 686, "TONE")
pe += P.group(
    P.knob_cell("Detune", 0, 0, label="DETUNE") +
    P.knob_cell("Volume", 216, 0, label="VOLUME") +
    P.knob_cell("LP Cutoff", 0, 260, label="LP CUT") +
    P.knob_cell("LP Reso", 216, 260, label="LP RESO"),
    736, 16 + P.PANEL_TOP, 416, 600,
)
pe += P.panel(1192, 16, 520, 686, "AMP ENV")
pe += P.group(
    P.fader_cell("Amp Attack", 0, 0, label="ATT") +
    P.fader_cell("Amp Decay", 120, 0, label="DEC") +
    P.fader_cell("Amp Sustain", 240, 0, label="SUS") +
    P.fader_cell("Amp Release", 360, 0, label="REL"),
    1216, 16 + P.PANEL_TOP + 80, 472, 340,
)
P.save(os.path.join(HERE, "assets", "GUI-ProgramEdit.json"), "Ensemble 16", pe, 1728, 718, scale=0.5)
print("Wrote desktop GUI layouts!")
