// Resize-derived UI scaling, ported from CarCalc (C0m3b4ck/CarCalc).
//
// Window resizing policy: FLTK's proportional child stretching is disabled,
// then the UI is laid out from a snapshot of the original geometry. Every
// position, size and font is multiplied by one shared factor derived from
// the window size, so nothing outgrows anything else. CAPSIM_UI_SCALE
// overrides the derived factor (same idea as CARCALC_UI_SCALE).
#pragma once

#include <FL/Fl.H>

// Capture the design-time layout of every widget and keep the window in
// sync with its size. Call once after the window is built, before show().
void capsim_apply_scale(Fl_Window* window);

// Current font factor; use when setting label/text sizes at runtime.
int capsim_scaled_font_size(int size);

// Re-apply the snapshot layout (e.g. after runtime widget changes).
void capsim_relayout();