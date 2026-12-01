/*
 * Stringler - pedal artwork, drawn with cairo.
 *
 * Shared by the scalable plugin UI (UIStringler.cpp) and by the
 * modgui renderer (tools/render_modgui.cpp), so the desktop GUI and the
 * modgui look the same. Everything is drawn in a fixed design
 * space of W x H units; callers scale the cairo context.
 *
 * Layout (three stacked sections on a graphite faceplate):
 *   TRACK & GATE     live note display (mono: one big note, poly: four
 *                    voice cards), MONO/POLY and AUDIO/MIDI/BOTH
 *                    selectors, the GATE knob with a live input-level
 *                    meter and pass lamp, and the tracker knobs
 *   EXPRESSIVITY     bend / glide / legato / vibrato / stealing, octave
 *                    down and the bend-vs-trigger balance
 *   MIDI PROCESSING  scale + root, shift/transpose, chord wheel, the
 *                    split segmented display (note + MIDI number with a
 *                    spinner), channel routing and the CC dynamics
 *
 * Names and branding are our own.
 *
 * Copyright (C) 2026 Dataforte
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#pragma once

#include <cairo.h>
#include <cmath>
#include <cstdio>

#include "BrandPath.hpp"
#include "ParamNames.hpp"
#include <cstring>

namespace sl_art {

constexpr double W = 480.0;
constexpr double H = 840.0;

// ---- palette ---------------------------------------------------------
struct RGB { double r, g, b; };
constexpr RGB kBodyTop    { 0.165, 0.158, 0.145 };
constexpr RGB kBodyBottom { 0.095, 0.088, 0.078 };
constexpr RGB kPanel      { 0.050, 0.048, 0.045 };
constexpr RGB kPanelTop   { 0.088, 0.084, 0.077 };
constexpr RGB kInk        { 0.850, 0.800, 0.720 }; // warm light text
constexpr RGB kDimInk     { 0.520, 0.480, 0.420 };
constexpr RGB kAccent     { 0.780, 0.470, 0.250 }; // copper
constexpr RGB kBrassLight { 0.820, 0.600, 0.280 };
constexpr RGB kBrassDark  { 0.360, 0.220, 0.100 };
// display phosphor
constexpr RGB kScreen     { 0.030, 0.034, 0.030 };
constexpr RGB kScreenInk  { 0.960, 0.860, 0.620 };
constexpr RGB kSegOn      { 0.900, 0.560, 0.180 };
constexpr RGB kSegOff     { 0.130, 0.120, 0.105 };
constexpr RGB kGreen      { 0.360, 0.880, 0.480 };
constexpr RGB kRed        { 0.900, 0.280, 0.200 };

// ---- controls --------------------------------------------------------
enum Kind { kKnob, kToggle, kFootswitch, kSelect };

struct Control {
    int param;
    Kind kind;
    double x, y, r;   // centre and hit radius
    double w, h;      // hit box for toggles/selects
    double min, max;
};

// parameter indices (mirrors DistrhoPluginInfo.h)
enum {
    P_MODE, P_BEND, P_STEAL, P_GATE, P_LEGATO, P_GLIDE,
    P_VIBDEPTH, P_VIBRATE, P_SHIFT, P_WHEEL, P_TRANSPOSE,
    P_SCALE, P_ROOT, P_OCTDOWN, P_SPLIT, P_LOWS, P_HIGHCH,
    P_BRIGHT_AMT, P_BRIGHT_CC, P_LOUD_AMT, P_LOUD_CC,
    P_VELNORM, P_OUTCHAN, P_SOURCE,
    P_TRACK_LOW, P_TRACK_RES, P_TRACK_BRIGHT, P_TRACK_JITTER, P_BENDTRIG,
    P_BYPASS, P_COUNT
};

constexpr double MAIN_RING = 31.0, MAIN_KNOB = 22.0;
constexpr double SMALL_RING = 17.0, SMALL_KNOB = 12.0;
constexpr double MX[4] = { 55.0, 175.0, 295.0, 415.0 };

// section frames (just decoration; the controls below carry the layout)
constexpr double MAIN_X1 = 16.0, MAIN_Y1 = 80.0, MAIN_X2 = 464.0, MAIN_Y2 = 322.0;
constexpr double EXP_X1  = 16.0, EXP_Y1  = 340.0, EXP_X2  = 464.0, EXP_Y2  = 522.0;
constexpr double MIDI_X1 = 16.0, MIDI_Y1 = 542.0, MIDI_X2 = 464.0, MIDI_Y2 = 758.0;
constexpr double FOOT_X1 = 20.0, FOOT_Y1 = 774.0, FOOT_X2 = 460.0, FOOT_Y2 = 832.0;
constexpr double DISP_X = 28.0, DISP_Y = 96.0, DISP_W = 272.0, DISP_H = 146.0;
constexpr double FOOT_X = 240.0, FOOT_Y = 800.0;
constexpr double LED_X  = 175.0, LED_Y  = 800.0;

// Positions are snapped so that every modgui element (centre minus half
// its box) lands on a whole CSS pixel (1.25 design units): browsers
// place backgrounds at fractional offsets with sub-pixel blur otherwise.
// tools/render_modgui.cpp refuses to generate fractional positions.
constexpr Control kControls[] = {
    // ---- TRACK & GATE --------------------------------------------
    { P_MODE,      kToggle,  382.5,   112.5,  0, 140.0, 25.0,  0,   1 },
    { P_SOURCE,    kToggle,  382.5,   146.25, 0, 140.0, 25.0,  0,   2 },
    { P_GATE,      kKnob,    382.5,   200.0, MAIN_RING, 0, 0, 0, 1 },
    { P_TRACK_LOW, kKnob,    55.0,    268.75, SMALL_RING, 0, 0, 33,  60 },
    { P_TRACK_RES, kKnob,    127.5,   268.75, SMALL_RING, 0, 0, 0,    3 },
    { P_TRACK_BRIGHT, kKnob, 200.0,   268.75, SMALL_RING, 0, 0, 0,    4 },
    { P_TRACK_JITTER, kKnob, 272.5,   268.75, SMALL_RING, 0, 0, 0,    3 },

    // ---- EXPRESSIVITY --------------------------------------------
    { P_BEND,      kKnob,    55.0,    378.75, MAIN_RING, 0, 0,  0,   48 },
    { P_GLIDE,     kKnob,    175.0,   378.75, MAIN_RING, 0, 0,  0,  100 },
    { P_VIBDEPTH,  kKnob,    295.0,   378.75, MAIN_RING, 0, 0,  0,  200 },
    { P_VIBRATE,   kKnob,    415.0,   378.75, MAIN_RING, 0, 0,  0,   10 },
    { P_STEAL,     kKnob,    55.0,    466.25, MAIN_RING, 0, 0,  0,   12 },
    { P_LEGATO,    kToggle,  175.0,   466.25, 0, 125.0, 25.0, 0,    1 },
    { P_BENDTRIG,  kKnob,    295.0,   466.25, MAIN_RING, 0, 0,  0,  100 },
    { P_OCTDOWN,   kKnob,    415.0,   466.25, MAIN_RING, 0, 0,  0,    2 },

    // ---- MIDI PROCESSING -----------------------------------------
    { P_SCALE,     kSelect,  92.5,    580.0, 0, 125.0, 25.0,  0,   17 },
    { P_ROOT,      kSelect,  196.25,  580.0, 0, 62.5,  25.0,  0,   11 },
    { P_SHIFT,     kKnob,    295.0,   580.0, MAIN_RING, 0, 0, -12,  12 },
    { P_WHEEL,     kSelect,  400.0,   580.0, 0, 112.5, 25.0,  0,    3 },

    { P_SPLIT,     kSelect,  105.0,   656.25, 0, 150.0, 30.0, 0,   64 },
    { P_LOWS,      kSelect,  215.0,   656.25, 0, 62.5,  25.0,  1,   16 },
    { P_HIGHCH,    kSelect,  285.0,   656.25, 0, 62.5,  25.0,  1,   16 },
    { P_TRANSPOSE, kKnob,    355.0,   656.25, MAIN_RING, 0, 0, -24,  24 },
    { P_OUTCHAN,   kSelect,  430.0,   656.25, 0, 62.5,  25.0,  1,   16 },

    { P_BRIGHT_AMT,kKnob,    55.0,    720.0, SMALL_RING, 0, 0, 0,    2 },
    { P_BRIGHT_CC, kKnob,    140.0,   720.0, SMALL_RING, 0, 0, 0,  127 },
    { P_LOUD_AMT,  kKnob,    225.0,   720.0, SMALL_RING, 0, 0, 0,    2 },
    { P_LOUD_CC,   kKnob,    310.0,   720.0, SMALL_RING, 0, 0, 0,  127 },
    { P_VELNORM,   kKnob,    395.0,   720.0, SMALL_RING, 0, 0, 0,  127 },

    { P_BYPASS,    kFootswitch, 240.0, 800.0, 24.0, 0, 0, 0,         1 },
};
constexpr int kNumControls = sizeof(kControls) / sizeof(kControls[0]);

// live display data (filled by the UI from the plugin's read-only output
// parameters, idle for the static modgui/screenshot renders)
struct Display {
    int level = 0;        // input level as velocity 0..127
    bool gatePass = false;
    int rawNote = -1;     // detected / incoming note
    int rawCents = 0;     // tracker pitch offset in cents
    int count = 0;        // sounding voices 0..4
    int note[4] = { -1, -1, -1, -1 };
    int vel[4] = { 0, 0, 0, 0 };
};

struct State {
    float value[P_COUNT] = {
        0.0f, 12.0f, 1.0f, 0.1f, 1.0f, 30.0f,
        0.0f, 5.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 50.0f, 1.0f, 1.0f,
        0.0f, 1.0f, 0.0f, 7.0f,
        0.0f, 1.0f, 2.0f,
        40.0f, 0.0f, 2.0f, 0.0f, 50.0f,
        0.0f
    };
    Display disp;
};

// ---- helpers ---------------------------------------------------------
inline void set(cairo_t* cr, const RGB& c, double a = 1.0)
{
    cairo_set_source_rgba(cr, c.r, c.g, c.b, a);
}

inline void rounded_rect(cairo_t* cr, double x, double y, double w, double h,
                         double rtl, double rtr, double rbr, double rbl)
{
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - rtr, y + rtr, rtr, -M_PI / 2, 0);
    cairo_arc(cr, x + w - rbr, y + h - rbr, rbr, 0, M_PI / 2);
    cairo_arc(cr, x + rbl, y + h - rbl, rbl, M_PI / 2, M_PI);
    cairo_arc(cr, x + rtl, y + rtl, rtl, M_PI, 3 * M_PI / 2);
    cairo_close_path(cr);
}

enum Align { kLeft, kCenter, kRight };

// Draw text with its baseline at y. If maxw > 0 the text is squeezed
// horizontally to fit; if fitw > 0 it is stretched/squeezed to exactly fitw.
inline void text(cairo_t* cr, const char* s, double x, double y, double size,
                 const RGB& c, Align align = kCenter, bool bold = true,
                 const char* family = "DejaVu Sans Condensed",
                 double maxw = 0.0, double fitw = 0.0,
                 cairo_font_slant_t slant = CAIRO_FONT_SLANT_NORMAL)
{
    cairo_save(cr);
    cairo_select_font_face(cr, family, slant,
                           bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, size);
    cairo_text_extents_t e;
    cairo_text_extents(cr, s, &e);
    double sx = 1.0;
    if (fitw > 0.0 && e.x_advance > 0.0)
        sx = fitw / e.x_advance;
    else if (maxw > 0.0 && e.x_advance > maxw)
        sx = maxw / e.x_advance;
    const double w = e.x_advance * sx;
    double x0 = x;
    if (align == kCenter) x0 = x - w / 2;
    else if (align == kRight) x0 = x - w;
    cairo_translate(cr, x0, y);
    cairo_scale(cr, sx, 1.0);
    cairo_move_to(cr, 0, 0);
    set(cr, c);
    cairo_show_text(cr, s);
    cairo_restore(cr);
    cairo_new_path(cr);
}

// 0..1 -> angle (radians, cairo convention), 7 o'clock .. 5 o'clock
inline double knob_angle(double norm)
{
    const double deg = -150.0 + 300.0 * norm;      // 0 = 12 o'clock
    return (deg - 90.0) * M_PI / 180.0;
}

inline cairo_pattern_t* body_gradient()
{
    cairo_pattern_t* g = cairo_pattern_create_linear(0, 0, 0, H);
    cairo_pattern_add_color_stop_rgb(g, 0, kBodyTop.r, kBodyTop.g, kBodyTop.b);
    cairo_pattern_add_color_stop_rgb(g, 1, kBodyBottom.r, kBodyBottom.g, kBodyBottom.b);
    return g;
}

// "B5" / "C#4" / "--"
inline void note_name(const int note, char* buf, const size_t len)
{
    static const char* const names[12] = { "C", "C#", "D", "D#", "E", "F",
                                           "F#", "G", "G#", "A", "A#", "B" };
    if (note < 0)
        std::snprintf(buf, len, "--");
    else
        std::snprintf(buf, len, "%s%d", names[((note % 12) + 12) % 12], note / 12 - 1);
}

// ---- parts -----------------------------------------------------------
// Brass pointer knob for the main rows.
inline void brass_knob(cairo_t* cr, double cx, double cy, double r, double norm)
{
    const double a = knob_angle(norm);
    cairo_new_path(cr);

    // shadow
    cairo_pattern_t* sh = cairo_pattern_create_radial(cx + r * 0.12, cy + r * 0.18, r * 0.8,
                                                       cx + r * 0.12, cy + r * 0.18, r * 1.25);
    cairo_pattern_add_color_stop_rgba(sh, 0, 0, 0, 0, 0.45);
    cairo_pattern_add_color_stop_rgba(sh, 1, 0, 0, 0, 0.0);
    cairo_arc(cr, cx + r * 0.12, cy + r * 0.18, r * 1.25, 0, 2 * M_PI);
    cairo_set_source(cr, sh);
    cairo_fill(cr);
    cairo_pattern_destroy(sh);

    // bezel ring
    cairo_pattern_t* bz = cairo_pattern_create_linear(cx - r, cy - r, cx + r, cy + r);
    cairo_pattern_add_color_stop_rgb(bz, 0, 0.42, 0.28, 0.12);
    cairo_pattern_add_color_stop_rgb(bz, 0.5, 0.22, 0.14, 0.06);
    cairo_pattern_add_color_stop_rgb(bz, 1, 0.10, 0.07, 0.03);
    cairo_arc(cr, cx, cy, r, 0, 2 * M_PI);
    cairo_set_source(cr, bz);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(bz);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.9);
    cairo_set_line_width(cr, r * 0.03);
    cairo_stroke(cr);

    // pointer fin on the bezel
    cairo_save(cr);
    cairo_translate(cr, cx, cy);
    cairo_rotate(cr, a);
    cairo_move_to(cr, r * 1.06, 0);
    cairo_line_to(cr, r * 0.80, -r * 0.13);
    cairo_line_to(cr, r * 0.80,  r * 0.13);
    cairo_close_path(cr);
    set(cr, kAccent);
    cairo_fill(cr);
    cairo_restore(cr);

    // top face
    cairo_pattern_t* f = cairo_pattern_create_radial(cx - r * 0.3, cy - r * 0.35, r * 0.05,
                                                      cx, cy, r * 0.8);
    cairo_pattern_add_color_stop_rgb(f, 0, kBrassLight.r, kBrassLight.g, kBrassLight.b);
    cairo_pattern_add_color_stop_rgb(f, 0.6, 0.55, 0.38, 0.17);
    cairo_pattern_add_color_stop_rgb(f, 1, kBrassDark.r, kBrassDark.g, kBrassDark.b);
    cairo_arc(cr, cx, cy, r * 0.78, 0, 2 * M_PI);
    cairo_set_source(cr, f);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(f);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.8);
    cairo_set_line_width(cr, r * 0.04);
    cairo_stroke(cr);

    // pointer line
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_width(cr, r * 0.10);
    cairo_set_source_rgb(cr, 0.92, 0.88, 0.78);
    cairo_move_to(cr, cx + r * 0.22 * cos(a), cy + r * 0.22 * sin(a));
    cairo_line_to(cr, cx + r * 0.70 * cos(a), cy + r * 0.70 * sin(a));
    cairo_stroke(cr);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
}

// Black knurled pointer knob for the small rows, lit from top left.
inline void black_knob(cairo_t* cr, double cx, double cy, double r, double norm)
{
    const double a = knob_angle(norm);
    cairo_new_path(cr);

    // shadow
    cairo_pattern_t* sh = cairo_pattern_create_radial(cx + r * 0.12, cy + r * 0.18, r * 0.8,
                                                       cx + r * 0.12, cy + r * 0.18, r * 1.25);
    cairo_pattern_add_color_stop_rgba(sh, 0, 0, 0, 0, 0.45);
    cairo_pattern_add_color_stop_rgba(sh, 1, 0, 0, 0, 0.0);
    cairo_arc(cr, cx + r * 0.12, cy + r * 0.18, r * 1.25, 0, 2 * M_PI);
    cairo_set_source(cr, sh);
    cairo_fill(cr);
    cairo_pattern_destroy(sh);

    // knurled skirt (teeth rotate with the knob)
    const int teeth = 36;
    cairo_new_path(cr);
    for (int i = 0; i < teeth * 2; ++i) {
        const double t = a + i * M_PI / teeth;
        const double rr = (i % 2) ? r * 0.94 : r;
        if (i == 0) cairo_move_to(cr, cx + rr * cos(t), cy + rr * sin(t));
        else        cairo_line_to(cr, cx + rr * cos(t), cy + rr * sin(t));
    }
    cairo_close_path(cr);
    cairo_pattern_t* sk = cairo_pattern_create_linear(cx - r, cy - r, cx + r, cy + r);
    cairo_pattern_add_color_stop_rgb(sk, 0, 0.30, 0.30, 0.30);
    cairo_pattern_add_color_stop_rgb(sk, 0.5, 0.10, 0.10, 0.10);
    cairo_pattern_add_color_stop_rgb(sk, 1, 0.02, 0.02, 0.02);
    cairo_set_source(cr, sk);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(sk);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.9);
    cairo_set_line_width(cr, r * 0.03);
    cairo_stroke(cr);

    // pointer fin on the skirt
    cairo_save(cr);
    cairo_translate(cr, cx, cy);
    cairo_rotate(cr, a);
    cairo_move_to(cr, r * 1.06, 0);
    cairo_line_to(cr, r * 0.80, -r * 0.13);
    cairo_line_to(cr, r * 0.80,  r * 0.13);
    cairo_close_path(cr);
    set(cr, kAccent);
    cairo_fill(cr);
    cairo_restore(cr);

    // top face
    cairo_pattern_t* f = cairo_pattern_create_radial(cx - r * 0.3, cy - r * 0.35, r * 0.05,
                                                      cx, cy, r * 0.8);
    cairo_pattern_add_color_stop_rgb(f, 0, 0.36, 0.36, 0.36);
    cairo_pattern_add_color_stop_rgb(f, 0.6, 0.13, 0.13, 0.13);
    cairo_pattern_add_color_stop_rgb(f, 1, 0.06, 0.06, 0.06);
    cairo_arc(cr, cx, cy, r * 0.78, 0, 2 * M_PI);
    cairo_set_source(cr, f);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(f);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.8);
    cairo_set_line_width(cr, r * 0.04);
    cairo_stroke(cr);

    // pointer line
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_set_line_width(cr, r * 0.10);
    cairo_set_source_rgb(cr, 0.86, 0.86, 0.84);
    cairo_move_to(cr, cx + r * 0.22 * cos(a), cy + r * 0.22 * sin(a));
    cairo_line_to(cr, cx + r * 0.70 * cos(a), cy + r * 0.70 * sin(a));
    cairo_stroke(cr);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
}

inline void footswitch(cairo_t* cr, double cx, double cy)
{
    // hex nut
    const double rn = 19;
    cairo_new_path(cr);
    for (int i = 0; i < 6; ++i) {
        const double t = M_PI / 6 + i * M_PI / 3;
        if (i == 0) cairo_move_to(cr, cx + rn * cos(t), cy + rn * sin(t));
        else        cairo_line_to(cr, cx + rn * cos(t), cy + rn * sin(t));
    }
    cairo_close_path(cr);
    cairo_pattern_t* g = cairo_pattern_create_linear(cx - rn, cy - rn, cx + rn, cy + rn);
    cairo_pattern_add_color_stop_rgb(g, 0, 0.92, 0.92, 0.90);
    cairo_pattern_add_color_stop_rgb(g, 1, 0.38, 0.38, 0.37);
    cairo_set_source(cr, g);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(g);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.6);
    cairo_set_line_width(cr, 0.8);
    cairo_stroke(cr);
    // threaded collar
    cairo_arc(cr, cx, cy, 13.5, 0, 2 * M_PI);
    cairo_set_source_rgb(cr, 0.55, 0.55, 0.54);
    cairo_fill(cr);
    // plunger
    cairo_pattern_t* p = cairo_pattern_create_radial(cx - 3, cy - 4, 1, cx, cy, 10);
    cairo_pattern_add_color_stop_rgb(p, 0, 1.0, 1.0, 1.0);
    cairo_pattern_add_color_stop_rgb(p, 0.5, 0.80, 0.80, 0.79);
    cairo_pattern_add_color_stop_rgb(p, 1, 0.45, 0.45, 0.44);
    cairo_arc(cr, cx, cy, 9.5, 0, 2 * M_PI);
    cairo_set_source(cr, p);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(p);
    cairo_set_source_rgba(cr, 0, 0, 0, 0.5);
    cairo_stroke(cr);
}

inline void led(cairo_t* cr, double cx, double cy, bool lit)
{
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy, 6.0, 0, 2 * M_PI);
    cairo_set_source_rgb(cr, 0.25, 0.25, 0.25);
    cairo_fill(cr);
    if (lit) {
        cairo_pattern_t* glow = cairo_pattern_create_radial(cx, cy, 2, cx, cy, 14);
        cairo_pattern_add_color_stop_rgba(glow, 0, 1.0, 0.15, 0.1, 0.55);
        cairo_pattern_add_color_stop_rgba(glow, 1, 1.0, 0.15, 0.1, 0.0);
        cairo_arc(cr, cx, cy, 14, 0, 2 * M_PI);
        cairo_set_source(cr, glow);
        cairo_fill(cr);
        cairo_pattern_destroy(glow);
    }
    cairo_pattern_t* g = cairo_pattern_create_radial(cx - 1.3, cy - 1.5, 0.5, cx, cy, 4.5);
    if (lit) {
        cairo_pattern_add_color_stop_rgb(g, 0, 1.0, 0.85, 0.80);
        cairo_pattern_add_color_stop_rgb(g, 0.4, 1.0, 0.18, 0.10);
        cairo_pattern_add_color_stop_rgb(g, 1, 0.65, 0.03, 0.02);
    } else {
        cairo_pattern_add_color_stop_rgb(g, 0, 0.55, 0.25, 0.22);
        cairo_pattern_add_color_stop_rgb(g, 1, 0.22, 0.03, 0.02);
    }
    cairo_arc(cr, cx, cy, 4.5, 0, 2 * M_PI);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);
}

// Wordmark: "STRINGLER" in copper, with the caption "MIDI EXPRESSION".
inline void logo(cairo_t* cr)
{
    cairo_save(cr);
    cairo_select_font_face(cr, "DejaVu Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 30.0);
    cairo_text_extents_t e;
    cairo_text_extents(cr, "STRINGLER", &e);
    const double sx = 178.0 / e.width;
    cairo_translate(cr, W / 2 - (e.x_bearing + e.width / 2) * sx, 44.0);
    cairo_scale(cr, sx, 0.92);
    cairo_move_to(cr, 0, 0);
    cairo_text_path(cr, "STRINGLER");
    cairo_restore(cr);
    set(cr, kAccent);
    cairo_fill(cr);
}

// Mini chord symbol: three dots spaced by the chord intervals
// (root, third, fifth) in semitones.
inline void chord_icon(cairo_t* cr, double cx, double cy, int wheel)
{
    static const int iv[4][3] = { { 0, 0, 0 }, { 0, 4, 7 }, { 0, 3, 7 }, { 0, 3, 6 } };
    if (wheel < 1 || wheel > 3)
        return;
    set(cr, kInk, 0.85);
    for (int i = 0; i < 3; ++i) {
        const double y = cy + 7.0 - iv[wheel][i] * 2.0;
        cairo_arc(cr, cx, y, i == 0 ? 2.0 : 1.6, 0, 2 * M_PI);
        cairo_fill(cr);
    }
}

// Selector badge for named values: dark inset field, value text, caret.
// With an icon the text starts further right (used for the chord wheel).
inline void select_badge(cairo_t* cr, double cx, double cy, double w, double h,
                         const char* value, bool withIcon = false, int wheel = 0)
{
    const double x = cx - w / 2, y = cy - h / 2;
    cairo_new_path(cr);
    rounded_rect(cr, x, y, w, h, 5, 5, 5, 5);
    cairo_pattern_t* g = cairo_pattern_create_linear(0, y, 0, y + h);
    cairo_pattern_add_color_stop_rgb(g, 0, 0.085, 0.080, 0.072);
    cairo_pattern_add_color_stop_rgb(g, 1, 0.045, 0.042, 0.038);
    cairo_set_source(cr, g);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(g);
    set(cr, kAccent, 0.55);
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);
    if (withIcon)
        chord_icon(cr, x + 13, cy, wheel);
    if (value != nullptr && value[0] != 0)
        text(cr, value, x + (withIcon ? 26 : 8), cy + 3.2, 9.0, kInk, kLeft, true,
             "DejaVu Sans Condensed", w - (withIcon ? 44 : 26));
    // caret
    cairo_new_path(cr);
    cairo_move_to(cr, x + w - 14, cy - 2.5);
    cairo_line_to(cr, x + w - 8,  cy - 2.5);
    cairo_line_to(cr, x + w - 11, cy + 2.5);
    cairo_close_path(cr);
    set(cr, kInk, 0.75);
    cairo_fill(cr);
}

// Segmented selector: one dark field split into count cells, the active
// cell lit in copper. Also rendered as a film strip by the modgui, one
// frame per position.
inline void segmented(cairo_t* cr, double cx, double cy, double w, double h,
                      int index, int count, const char* const* labels,
                      double fontsize)
{
    if (count < 1)
        return;
    if (index < 0) index = 0;
    if (index >= count) index = count - 1;
    const double x = cx - w / 2, y = cy - h / 2;
    const double cellw = w / count;

    // field
    cairo_new_path(cr);
    rounded_rect(cr, x, y, w, h, 5, 5, 5, 5);
    cairo_pattern_t* g = cairo_pattern_create_linear(0, y, 0, y + h);
    cairo_pattern_add_color_stop_rgb(g, 0, 0.085, 0.080, 0.072);
    cairo_pattern_add_color_stop_rgb(g, 1, 0.045, 0.042, 0.038);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);

    // active cell
    cairo_save(cr);
    cairo_new_path(cr);
    rounded_rect(cr, x, y, w, h, 5, 5, 5, 5);
    cairo_clip(cr);
    cairo_pattern_t* ag = cairo_pattern_create_linear(0, y, 0, y + h);
    cairo_pattern_add_color_stop_rgb(ag, 0, 0.90, 0.62, 0.32);
    cairo_pattern_add_color_stop_rgb(ag, 1, 0.58, 0.32, 0.14);
    cairo_rectangle(cr, x + index * cellw, y, cellw, h);
    cairo_set_source(cr, ag);
    cairo_fill(cr);
    cairo_pattern_destroy(ag);
    cairo_restore(cr);

    // separators
    cairo_set_line_width(cr, 0.8);
    set(cr, kAccent, 0.45);
    for (int i = 1; i < count; ++i) {
        cairo_move_to(cr, x + i * cellw, y + 3);
        cairo_line_to(cr, x + i * cellw, y + h - 3);
    }
    cairo_stroke(cr);

    // border
    cairo_new_path(cr);
    rounded_rect(cr, x, y, w, h, 5, 5, 5, 5);
    set(cr, kAccent, 0.65);
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);

    // labels
    for (int i = 0; i < count; ++i) {
        const bool active = (i == index);
        text(cr, labels[i], x + cellw * (i + 0.5), y + h / 2 + fontsize * 0.36,
             fontsize, active ? RGB{ 0.16, 0.10, 0.05 } : kInk, kCenter, true,
             "DejaVu Sans Condensed", cellw - 8.0);
    }
}

inline const char* const* toggleLabels(const int param, int& count)
{
    static const char* const mode[2] = { "MONO", "POLY" };
    static const char* const source[3] = { "AUDIO", "MIDI", "BOTH" };
    static const char* const legato[2] = { "OFF", "ON" };
    switch (param) {
    case P_MODE:   count = 2; return mode;
    case P_SOURCE: count = 3; return source;
    case P_LEGATO: count = 2; return legato;
    default:       count = 0; return nullptr;
    }
}

// Horizontal segment bar (used by the per-voice velocity readouts).
inline void segments_h(cairo_t* cr, double x, double y, double w, double h,
                       int count, double frac, const RGB& on, const RGB& off)
{
    if (count < 1) return;
    const double gap = 1.2;
    const double sw = (w - gap * (count - 1)) / count;
    const int lit = static_cast<int>(std::lround(frac * count));
    for (int i = 0; i < count; ++i) {
        cairo_new_path(cr);
        rounded_rect(cr, x + i * (sw + gap), y, sw, h, 0.8, 0.8, 0.8, 0.8);
        set(cr, i < lit ? on : off);
        cairo_fill(cr);
    }
}

// Vertical segment bar (the big velocity readout in mono mode).
inline void segments_v(cairo_t* cr, double x, double y, double w, double h,
                       int count, double frac, const RGB& on, const RGB& off)
{
    if (count < 1) return;
    const double gap = 1.6;
    const double sh = (h - gap * (count - 1)) / count;
    const int lit = static_cast<int>(std::lround(frac * count));
    for (int i = 0; i < count; ++i) {
        cairo_new_path(cr);
        rounded_rect(cr, x, y + h - (i + 1) * sh - i * gap, w, sh, 0.8, 0.8, 0.8, 0.8);
        set(cr, i < lit ? on : off);
        cairo_fill(cr);
    }
}

// The inset display: dark glass, faint grid, warm glow.
inline void display_frame(cairo_t* cr)
{
    const double x = DISP_X, y = DISP_Y, w = DISP_W, h = DISP_H;
    cairo_new_path(cr);
    rounded_rect(cr, x, y, w, h, 7, 7, 7, 7);
    cairo_pattern_t* g = cairo_pattern_create_linear(0, y, 0, y + h);
    cairo_pattern_add_color_stop_rgb(g, 0, 0.052, 0.058, 0.050);
    cairo_pattern_add_color_stop_rgb(g, 1, 0.022, 0.026, 0.022);
    cairo_set_source(cr, g);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(g);
    set(cr, kAccent, 0.40);
    cairo_set_line_width(cr, 1.3);
    cairo_stroke(cr);
    // inner ring
    cairo_new_path(cr);
    rounded_rect(cr, x + 3, y + 3, w - 6, h - 6, 5, 5, 5, 5);
    set(cr, kInk, 0.06);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    // faint grid
    cairo_save(cr);
    cairo_new_path(cr);
    rounded_rect(cr, x + 4, y + 4, w - 8, h - 8, 4, 4, 4, 4);
    cairo_clip(cr);
    set(cr, kInk, 0.030);
    cairo_set_line_width(cr, 0.6);
    for (double gy = y + 12; gy < y + h - 6; gy += 8.0) {
        cairo_move_to(cr, x + 4, gy);
        cairo_line_to(cr, x + w - 4, gy);
    }
    for (double gx = x + 12; gx < x + w - 6; gx += 8.0) {
        cairo_move_to(cr, gx, y + 4);
        cairo_line_to(cr, gx, y + h - 4);
    }
    cairo_stroke(cr);
    cairo_restore(cr);
    // top glow
    cairo_pattern_t* gl = cairo_pattern_create_radial(x + w * 0.5, y + 8, 4,
                                                      x + w * 0.5, y + 8, w * 0.6);
    cairo_pattern_add_color_stop_rgba(gl, 0, 0.55, 0.34, 0.14, 0.18);
    cairo_pattern_add_color_stop_rgba(gl, 1, 0.55, 0.34, 0.14, 0.0);
    cairo_set_source(cr, gl);
    cairo_save(cr);
    cairo_new_path(cr);
    rounded_rect(cr, x + 2, y + 2, w - 4, h - 4, 6, 6, 6, 6);
    cairo_clip(cr);
    cairo_paint(cr);
    cairo_restore(cr);
    cairo_pattern_destroy(gl);
}

// Mono readout: the sounding note big, MIDI number, vertical velocity
// segments, and the raw detector note + cents underneath.
inline void draw_display_mono(cairo_t* cr, const State& s)
{
    const Display& d = s.disp;
    const bool live = d.count > 0;
    const int note = live ? d.note[0] : -1;
    const int vel = live ? d.vel[0] : 0;
    const double x = DISP_X, y = DISP_Y, w = DISP_W, h = DISP_H;

    const bool poly = s.value[P_MODE] > 0.5f;
    const int src = static_cast<int>(std::lround(s.value[P_SOURCE]));
    text(cr, src == 1 ? "MIDI IN" : "DETECTED", x + 14, y + 20, 7.5, kDimInk, kLeft, true,
         "DejaVu Sans Mono");
    text(cr, poly ? "POLY" : "MONO", x + w - 14, y + 20, 7.5, kDimInk, kRight, true,
         "DejaVu Sans Mono");

    char nb[16];
    note_name(note, nb, sizeof nb);
    text(cr, nb, x + 88, y + 88, 58.0, live ? kScreenInk : kDimInk, kCenter, true,
         "DejaVu Sans Mono", 150.0);

    char mb[24];
    if (live)
        std::snprintf(mb, sizeof mb, "MIDI %d", note);
    else
        std::snprintf(mb, sizeof mb, "MIDI --");
    text(cr, mb, x + 88, y + 108, 8.0, kDimInk, kCenter, true, "DejaVu Sans Mono");

    // velocity segments
    segments_v(cr, x + 218, y + 30, 26.0, 74.0, 11,
               live ? static_cast<double>(vel) / 127.0 : 0.0, kSegOn, kSegOff);
    char vb[8];
    if (live) std::snprintf(vb, sizeof vb, "%d", vel);
    else      std::snprintf(vb, sizeof vb, "--");
    text(cr, vb, x + 231, y + 120, 9.0, live ? kInk : kDimInk, kCenter, true,
         "DejaVu Sans Mono");

    // raw detector underneath
    char rb[40];
    if (d.rawNote >= 0) {
        char rn[16];
        note_name(d.rawNote, rn, sizeof rn);
        if (s.value[P_SOURCE] > 1.5f || s.value[P_SOURCE] < 0.5f) {
            int cents = d.rawCents;
            if (cents > 99) cents = 99;
            if (cents < -99) cents = -99;
            std::snprintf(rb, sizeof rb, "DET %s %+d\xc2\xa2", rn, cents);
        } else {
            std::snprintf(rb, sizeof rb, "IN  %s", rn);
        }
    } else {
        std::snprintf(rb, sizeof rb, "DET --");
    }
    text(cr, rb, x + 14, y + h - 12, 7.5, kDimInk, kLeft, true, "DejaVu Sans Mono");
}

// Poly readout: four voice cards, each with its note and velocity segments.
inline void draw_display_poly(cairo_t* cr, const State& s)
{
    const Display& d = s.disp;
    const double x = DISP_X, y = DISP_Y, w = DISP_W;
    text(cr, "VOICES", x + 14, y + 20, 7.5, kDimInk, kLeft, true, "DejaVu Sans Mono");
    char hd[16];
    std::snprintf(hd, sizeof hd, "POLY %d/4", d.count);
    text(cr, hd, x + w - 14, y + 20, 7.5, kDimInk, kRight, true, "DejaVu Sans Mono");

    const double rowY[4] = { y + 41, y + 69, y + 97, y + 125 };
    for (int i = 0; i < 4; ++i) {
        const bool on = i < d.count && d.note[i] >= 0;
        char idx[4];
        std::snprintf(idx, sizeof idx, "%d", i + 1);
        text(cr, idx, x + 15, rowY[i], 7.0, kDimInk, kLeft, true, "DejaVu Sans Mono");
        char nb[16];
        note_name(on ? d.note[i] : -1, nb, sizeof nb);
        text(cr, nb, x + 29, rowY[i], 15.0, on ? kScreenInk : kDimInk, kLeft, true,
             "DejaVu Sans Mono", 58.0);
        segments_h(cr, x + 90, rowY[i] - 11.5, 132.0, 7.0, 12,
                   on ? static_cast<double>(d.vel[i]) / 127.0 : 0.0, kSegOn, kSegOff);
        char vb[8];
        if (on) std::snprintf(vb, sizeof vb, "%d", d.vel[i]);
        else    std::snprintf(vb, sizeof vb, "--");
        text(cr, vb, x + w - 15, rowY[i], 8.5, on ? kInk : kDimInk, kRight, true,
             "DejaVu Sans Mono");
    }
}

inline void draw_display(cairo_t* cr, const State& s)
{
    if (s.value[P_MODE] > 0.5f)
        draw_display_poly(cr, s);
    else
        draw_display_mono(cr, s);
}

// The split readout: note + MIDI number + spinner arrows.
inline void split_display(cairo_t* cr, double cx, double cy, double w, double h,
                          const int value)
{
    const double x = cx - w / 2, y = cy - h / 2;
    cairo_new_path(cr);
    rounded_rect(cr, x, y, w, h, 5, 5, 5, 5);
    cairo_pattern_t* g = cairo_pattern_create_linear(0, y, 0, y + h);
    cairo_pattern_add_color_stop_rgb(g, 0, 0.085, 0.080, 0.072);
    cairo_pattern_add_color_stop_rgb(g, 1, 0.045, 0.042, 0.038);
    cairo_set_source(cr, g);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(g);
    set(cr, kAccent, 0.55);
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);

    text(cr, "SPLIT", x + 9, y + 9, 6.0, kDimInk, kLeft, true, "DejaVu Sans Mono");
    if (value > 0) {
        char nb[16];
        note_name(value, nb, sizeof nb);
        text(cr, nb, x + 42, y + h - 7, 14.0, kInk, kLeft, true, "DejaVu Sans Mono", 44.0);
        text(cr, "MIDI", x + 99, y + 9, 5.5, kDimInk, kLeft, true, "DejaVu Sans Mono");
        char mb[16];
        std::snprintf(mb, sizeof mb, "%d", value);
        text(cr, mb, x + 97, y + h - 7, 11.0, kInk, kLeft, true, "DejaVu Sans Mono", 26.0);
    } else {
        text(cr, "OFF", x + 42, y + h - 7, 14.0, kDimInk, kLeft, true, "DejaVu Sans Mono");
    }
    // spinner arrows on the right edge (up above the centre, down below)
    const double ax = x + w - 12;
    set(cr, value > 0 ? kInk : kDimInk, 0.8);
    cairo_new_path(cr);
    cairo_move_to(cr, ax - 4, cy - 4);
    cairo_line_to(cr, ax + 4, cy - 4);
    cairo_line_to(cr, ax, cy - 9);
    cairo_close_path(cr);
    cairo_fill(cr);
    cairo_new_path(cr);
    cairo_move_to(cr, ax - 4, cy + 4);
    cairo_line_to(cr, ax + 4, cy + 4);
    cairo_line_to(cr, ax, cy + 9);
    cairo_close_path(cr);
    cairo_fill(cr);
}

inline Kind kindOf(const int param)
{
    for (const Control& c : kControls)
        if (c.param == param)
            return c.kind;
    return kKnob;
}

inline const sl_names::Item* selectItems(const int param, int& count)
{
    using namespace sl_names;
    switch (param) {
    case P_WHEEL:  count = kWheelCount;   return kWheel;
    case P_SCALE:  count = kScaleCount;   return kScale;
    case P_ROOT:   count = kRootCount;    return kRoot;
    case P_SPLIT:  count = kSplitCount;   return kSplit;
    case P_LOWS:
    case P_HIGHCH:
    case P_OUTCHAN: count = kChannelCount; return kChannel;
    default:       count = 0;             return nullptr;
    }
}

inline const char* selectLabel(const int param, const float value)
{
    int count = 0;
    const sl_names::Item* const items = selectItems(param, count);
    if (items == nullptr)
        return nullptr;
    return sl_names::lookup(items, count, static_cast<int>(std::lround(value)));
}

// audio waveform (signal) icon
inline void icon_wave(cairo_t* cr, double cx, double cy, double s)
{
    cairo_save(cr);
    cairo_translate(cr, cx, cy);
    cairo_scale(cr, s, s);
    set(cr, kInk, 0.8);
    cairo_set_line_width(cr, 1.2);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(cr, -8.0, 0.0);
    cairo_line_to(cr, -5.0, 0.0);
    cairo_curve_to(cr, -3.4, -6.0, -1.6, -6.0, 0.0, 0.0);
    cairo_curve_to(cr, 1.6, 6.0, 3.4, 6.0, 5.0, 0.0);
    cairo_line_to(cr, 8.0, 0.0);
    cairo_stroke(cr);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_BUTT);
    cairo_restore(cr);
}

// five-pin DIN connector (MIDI) icon
inline void icon_din(cairo_t* cr, double cx, double cy, double s)
{
    cairo_save(cr);
    cairo_translate(cr, cx, cy);
    cairo_scale(cr, s, s);
    set(cr, kInk, 0.8);
    cairo_set_line_width(cr, 1.1);
    cairo_arc(cr, 0.0, -1.0, 6.2, 0.10 * M_PI, 0.90 * M_PI);
    cairo_stroke(cr);
    for (int i = 0; i < 5; ++i) {
        const double a = (0.18 + 0.16 * i) * M_PI;
        cairo_arc(cr, 3.6 * cos(a), -1.0 + 3.6 * sin(a), 0.95, 0, 2 * M_PI);
        cairo_fill(cr);
    }
    cairo_restore(cr);
}

// section panel with its caption above it
inline void section(cairo_t* cr, double x1, double y1, double x2, double y2,
                    const char* caption)
{
    cairo_new_path(cr);
    rounded_rect(cr, x1, y1, x2 - x1, y2 - y1, 10, 10, 10, 10);
    cairo_pattern_t* g = cairo_pattern_create_linear(0, y1, 0, y2);
    cairo_pattern_add_color_stop_rgba(g, 0, kPanelTop.r, kPanelTop.g, kPanelTop.b, 0.55);
    cairo_pattern_add_color_stop_rgba(g, 1, kPanel.r, kPanel.g, kPanel.b, 0.35);
    cairo_set_source(cr, g);
    cairo_fill_preserve(cr);
    cairo_pattern_destroy(g);
    set(cr, kInk, 0.13);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    text(cr, caption, (x1 + x2) / 2, y1 - 3.5, 7.5, kAccent, kCenter, true,
         "DejaVu Sans Condensed");
}

// caption used under small controls inside a section
inline void label(cairo_t* cr, const char* s, double x, double y, double size = 9.0)
{
    text(cr, s, x, y, size, kInk, kCenter, true, "DejaVu Sans Condensed", 110.0);
}

// ---- gate meter ------------------------------------------------------
inline void gate_meter(cairo_t* cr, const State& s)
{
    const double x = 314.0, y = 262.5, w = 138.0, h = 13.0;
    const double level = static_cast<double>(s.disp.level) / 127.0;
    const double gate = s.value[P_GATE];
    const bool pass = s.disp.gatePass;

    char vb[32];
    std::snprintf(vb, sizeof vb, "VEL %3d", s.disp.level);
    text(cr, "INPUT", x, y - 6, 6.5, kDimInk, kLeft, true, "DejaVu Sans Mono");
    text(cr, vb, x + w, y - 6, 7.0, kInk, kRight, true, "DejaVu Sans Mono");

    cairo_new_path(cr);
    rounded_rect(cr, x, y, w, h, 3, 3, 3, 3);
    cairo_set_source_rgb(cr, 0.020, 0.022, 0.020);
    cairo_fill(cr);
    segments_h(cr, x + 2, y + 2, w - 4, h - 4, 27, level, kSegOn, kSegOff);

    // threshold tick
    const double tx = x + 2 + gate * (w - 4);
    set(cr, kScreenInk, 0.95);
    cairo_set_line_width(cr, 1.6);
    cairo_move_to(cr, tx, y - 2);
    cairo_line_to(cr, tx, y + h + 2);
    cairo_stroke(cr);
    cairo_new_path(cr);
    cairo_move_to(cr, tx - 3, y - 2);
    cairo_line_to(cr, tx + 3, y - 2);
    cairo_line_to(cr, tx, y + 3);
    cairo_close_path(cr);
    cairo_fill(cr);

    cairo_new_path(cr);
    rounded_rect(cr, x, y, w, h, 3, 3, 3, 3);
    set(cr, pass ? kGreen : kRed, pass ? 0.85 : 0.55);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    // pass lamp and state
    cairo_arc(cr, x + 4, y + h + 12, 3.0, 0, 2 * M_PI);
    set(cr, pass ? kGreen : kRed, pass ? 1.0 : 0.75);
    cairo_fill(cr);
    text(cr, pass ? "GATE OPEN" : "BELOW GATE", x + 12, y + h + 15, 7.0,
         pass ? kGreen : kDimInk, kLeft, true, "DejaVu Sans Mono");
}

// ---- layers ----------------------------------------------------------
enum Layer {
    kLayerBody     = 1 << 0,   // box, sections, print, rings, display frame
    kLayerDisplay  = 1 << 1,   // live readouts
    kLayerKnobs    = 1 << 2,   // brass knobs
    kLayerSmall    = 1 << 3,   // small black knobs
    kLayerSwitches = 1 << 4,   // MONO/POLY, SOURCE, LEGATO
    kLayerLed      = 1 << 5,
    kLayerBodyStatic = kLayerBody | kLayerDisplay,
    kLayerAll      = 0xff
};

inline double norm(const State& s, int p)
{
    for (const Control& c : kControls)
        if (c.param == p)
            return (s.value[p] - c.min) / (c.max - c.min);
    return 0.0;
}

inline void draw(cairo_t* cr, const State& s, unsigned layers = kLayerAll)
{
    if (layers & kLayerBody) {
        // box
        cairo_new_path(cr);
        cairo_pattern_t* g = body_gradient();
        rounded_rect(cr, 1, 1, W - 2, H - 2, 9, 9, 9, 9);
        cairo_set_source(cr, g);
        cairo_fill_preserve(cr);
        cairo_pattern_destroy(g);
        cairo_set_source_rgba(cr, 0, 0, 0, 0.55);
        cairo_set_line_width(cr, 1.5);
        cairo_stroke(cr);
        // copper pinstripe inset
        rounded_rect(cr, 6, 6, W - 12, H - 12, 7, 7, 7, 7);
        set(cr, kAccent, 0.5);
        cairo_set_line_width(cr, 1.2);
        cairo_stroke(cr);

        logo(cr);

        // ---- section frames --------------------------------------
        section(cr, MAIN_X1, MAIN_Y1, MAIN_X2, MAIN_Y2, "TRACK & GATE");
        section(cr, EXP_X1, EXP_Y1, EXP_X2, EXP_Y2, "EXPRESSIVITY");
        section(cr, MIDI_X1, MIDI_Y1, MIDI_X2, MIDI_Y2, "MIDI PROCESSING");

        display_frame(cr);

        // split readout uses the parameter value, so it belongs to the
        // static body (the modgui overlays its <select> on top of it)
        for (const Control& k : kControls)
            if (k.param == P_SPLIT)
                split_display(cr, k.x, k.y, k.w, k.h,
                              static_cast<int>(std::lround(s.value[P_SPLIT])));

        // ---- knob rings and legends ------------------------------
        struct Legend { int param; double x, y; const char* name; };
        const Legend mains[] = {
            { P_GATE,     382.5, 200.0, "GATE" },
            { P_BEND,     55.0,  378.75, "BEND RANGE" },
            { P_GLIDE,    175.0, 378.75, "GLIDE TIME" },
            { P_VIBDEPTH, 295.0, 378.75, "VIB DEPTH" },
            { P_VIBRATE,  415.0, 378.75, "VIB RATE" },
            { P_STEAL,    55.0,  466.25, "NOTE STEAL" },
            { P_BENDTRIG, 295.0, 466.25, "BEND / TRIG" },
            { P_OCTDOWN,  415.0, 466.25, "OCT DOWN" },
            { P_SHIFT,    295.0, 580.0, "SHIFT" },
            { P_TRANSPOSE,355.0, 656.25, "TRANSPOSE" },
        };
        for (const Legend& l : mains) {
            cairo_new_path(cr);
            cairo_arc(cr, l.x, l.y, MAIN_RING, 0, 2 * M_PI);
            set(cr, kInk, 0.55);
            cairo_set_line_width(cr, 1.4);
            cairo_stroke(cr);
            label(cr, l.name, l.x, l.y + MAIN_RING + 12.0, 9.0);
        }

        struct Small { int param; double x, y; const char* name; double dy; };
        const Small smalls[] = {
            { P_TRACK_LOW,    55.0,  268.75, "LOWEST",     8.0 },
            { P_TRACK_RES,    127.5, 268.75, "PITCH RES",  8.0 },
            { P_TRACK_BRIGHT, 200.0, 268.75, "TILT",       8.0 },
            { P_TRACK_JITTER, 272.5, 268.75, "JITTER",     8.0 },
            { P_BRIGHT_AMT,   55.0,  720.0, "BRIGHT AMT", 12.0 },
            { P_BRIGHT_CC,    140.0, 720.0, "BRIGHT CC#", 12.0 },
            { P_LOUD_AMT,     225.0, 720.0, "LOUD AMT",   12.0 },
            { P_LOUD_CC,      310.0, 720.0, "LOUD CC#",   12.0 },
            { P_VELNORM,      395.0, 720.0, "VEL TARGET", 12.0 },
        };
        for (const Small& l : smalls) {
            cairo_new_path(cr);
            cairo_arc(cr, l.x, l.y, SMALL_RING, 0, 2 * M_PI);
            set(cr, kInk, 0.45);
            cairo_set_line_width(cr, 1.1);
            cairo_stroke(cr);
            label(cr, l.name, l.x, l.y + SMALL_RING + l.dy, 8.0);
        }

        // selector captions (the values are drawn on the knob layer)
        label(cr, "SCALE FILTER", 92.5, 605.0, 8.0);
        label(cr, "ROOT",   196.25, 605.0, 8.0);
        label(cr, "CHORD WHEEL", 400.0, 605.0, 8.0);
        label(cr, "LOW CH", 215.0, 681.25, 8.0);
        label(cr, "HIGH CH",285.0, 681.25, 8.0);
        label(cr, "OUT CH", 430.0, 681.25, 8.0);
        label(cr, "LEGATO", 175.0, 492.0, 8.0);

        // footswitch field with rounded bottom corners
        cairo_new_path(cr);
        rounded_rect(cr, FOOT_X1, FOOT_Y1, FOOT_X2 - FOOT_X1, FOOT_Y2 - FOOT_Y1,
                     2, 2, 26, 26);
        cairo_pattern_t* pg = cairo_pattern_create_linear(0, FOOT_Y1, 0, FOOT_Y2);
        cairo_pattern_add_color_stop_rgb(pg, 0, 0.07, 0.068, 0.063);
        cairo_pattern_add_color_stop_rgb(pg, 1, kPanel.r, kPanel.g, kPanel.b);
        cairo_set_source(cr, pg);
        cairo_fill(cr);
        cairo_pattern_destroy(pg);

        footswitch(cr, FOOT_X, FOOT_Y);
        text(cr, "BYPASS", LED_X, LED_Y + 21, 6.5, kDimInk, kCenter, true,
             "DejaVu Sans Condensed");

        // maker line: Bitcount Grid Double wordmark baked by tools/gen_brand.py
        set(cr, kAccent);
        sl_brand::draw(cr, 350, 807, 14.0);
    }

    if (layers & kLayerDisplay) {
        draw_display(cr, s);
        gate_meter(cr, s);
    }

    if (layers & kLayerKnobs) {
        const int mainParams[] = { P_GATE, P_BEND, P_GLIDE, P_VIBDEPTH, P_VIBRATE,
                                   P_STEAL, P_BENDTRIG, P_OCTDOWN, P_SHIFT, P_TRANSPOSE };
        for (const int param : mainParams) {
            const Control* c = nullptr;
            for (const Control& k : kControls)
                if (k.param == param) { c = &k; break; }
            if (c != nullptr)
                brass_knob(cr, c->x, c->y, MAIN_KNOB, norm(s, param));
        }
    }

    if (layers & kLayerSmall) {
        const int small[] = { P_TRACK_LOW, P_TRACK_RES, P_TRACK_BRIGHT, P_TRACK_JITTER,
                              P_BRIGHT_AMT, P_BRIGHT_CC, P_LOUD_AMT, P_LOUD_CC, P_VELNORM };
        for (const int param : small) {
            const Control* c = nullptr;
            for (const Control& k : kControls)
                if (k.param == param) { c = &k; break; }
            if (c != nullptr)
                black_knob(cr, c->x, c->y, SMALL_KNOB, norm(s, param));
        }
        // selector badges
        const int selects[] = { P_SCALE, P_ROOT, P_WHEEL, P_LOWS, P_HIGHCH, P_OUTCHAN };
        for (const int param : selects) {
            const Control* c = nullptr;
            for (const Control& k : kControls)
                if (k.param == param) { c = &k; break; }
            if (c == nullptr)
                continue;
            select_badge(cr, c->x, c->y, c->w, c->h, selectLabel(param, s.value[param]),
                         param == P_WHEEL,
                         static_cast<int>(std::lround(s.value[P_WHEEL])));
        }
    }

    if (layers & kLayerSwitches) {
        for (const Control& c : kControls) {
            if (c.kind != kToggle)
                continue;
            int count = 0;
            const char* const* const labels = toggleLabels(c.param, count);
            if (labels == nullptr)
                continue;
            segmented(cr, c.x, c.y, c.w, c.h,
                      static_cast<int>(std::lround(s.value[c.param])), count, labels,
                      c.param == P_SOURCE ? 8.0 : 9.0);
        }
    }

    if (layers & kLayerLed)
        led(cr, LED_X, LED_Y, s.value[P_BYPASS] < 0.5f);
}

} // namespace sl_art
