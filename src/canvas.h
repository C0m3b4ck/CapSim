// Capacitor animation widget. All effects are pure functions of the
// animation time, so scrubbing backwards and forwards is deterministic.
#pragma once

#include <FL/Fl_Widget.H>

#include "sim.h"

enum CapTexture {
	TEX_ALU_BLUE = 0,
	TEX_ALU_BLACK,
	TEX_TANTALUM,
	TEX_FILM_RED,
	TEX_CERAMIC,
	TEX_COUNT
};

const char* cap_texture_name(int texture);

struct AnimState {
	const SimResult* result = nullptr;
	double t = 0.0;
	int texture = TEX_ALU_BLUE;
	double cap_uf = 470.0;   // printed on the body label
	double rated_v = 200.0;  // printed on the body label
};

class CapCanvas : public Fl_Widget {
public:
	CapCanvas(int X, int Y, int W, int H);

	AnimState* state = nullptr; // owned by the application, may be null

protected:
	void draw() override;
};