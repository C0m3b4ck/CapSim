#include "canvas.h"

#include <FL/fl_draw.H>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>

const char* cap_texture_name(int texture)
{
	switch (texture) {
	case TEX_ALU_BLUE: return "Aluminium (blue)";
	case TEX_ALU_BLACK: return "Aluminium (black)";
	case TEX_TANTALUM: return "Tantalum";
	case TEX_FILM_RED: return "Film (red)";
	case TEX_CERAMIC: return "Ceramic";
	}
	return "?";
}

namespace {

constexpr double kPi = 3.14159265358979323846;

struct Rgb {
	int r, g, b;
};

Rgb mix(Rgb a, Rgb b, double f)
{
	f = std::max(0.0, std::min(1.0, f));
	return { static_cast<int>(a.r + (b.r - a.r) * f),
	         static_cast<int>(a.g + (b.g - a.g) * f),
	         static_cast<int>(a.b + (b.b - a.b) * f) };
}

Fl_Color col(Rgb c) { return fl_rgb_color(c.r, c.g, c.b); }

uint32_t hash32(uint32_t x)
{
	x ^= x >> 16; x *= 0x7feb352dU;
	x ^= x >> 15; x *= 0x846ca68bU;
	x ^= x >> 16;
	return x;
}

double u01(uint32_t seed) { return (hash32(seed) & 0xffffff) / 16777216.0; }

struct Tex {
	Rgb lo, hi;        // body gradient
	Rgb stripe;        // polarity stripe
	Rgb band_bg;       // label band
	Rgb band_fg;       // label text
	const char* polarity;
};

const Tex kTex[TEX_COUNT] = {
	{ { 36,  64,150}, { 96,138,224}, {200,205,215}, { 20, 34, 80}, {235,240,250}, "-" },
	{ { 24,  24, 28}, { 84, 84, 92}, {190,190,196}, { 10, 10, 12}, {230,230,235}, "-" },
	{ {176, 128, 36}, {238,190, 84}, { 30, 26, 20}, {250,244,220}, { 40, 32, 16}, "+" },
	{ {140,  28, 28}, {222, 72, 60}, {230,220,210}, { 70, 12, 10}, {250,240,235}, "" },
	{ {196, 116, 40}, {240,170, 90}, {120, 70, 24}, { 80, 44, 12}, {255,240,220}, "" },
};

const Rgb kBgTop{ 22, 24, 32 };
const Rgb kBgBot{ 46, 50, 62 };

} // namespace

CapCanvas::CapCanvas(int X, int Y, int W, int H) : Fl_Widget(X, Y, W, H)
{
	box(FL_FLAT_BOX);
}

void CapCanvas::draw()
{
	const int W = w(), H = h();
	fl_push_clip(x(), y(), W, H);

	const double s = std::min(W / 340.0, H / 290.0); // design scale
	const SimResult* r = (state && state->result) ? state->result : nullptr;

	// Background bands.
	const int bands = 20;
	for (int i = 0; i < bands; ++i) {
		const double f = static_cast<double>(i) / (bands - 1);
		fl_color(col(mix(kBgTop, kBgBot, f)));
		const int y0 = y() + static_cast<int>(H * i / bands);
		fl_rectf(x(), y0, W, static_cast<int>(std::ceil(H / double(bands))) + 1);
	}

	const double yg = H * 0.86; // ground line (widget-local)
	fl_color(col(Rgb{ 14, 15, 20 }));
	fl_rectf(x(), y() + static_cast<int>(yg), W, H - static_cast<int>(yg));
	fl_color(col(Rgb{ 70, 74, 88 }));
	fl_line(x(), y() + static_cast<int>(yg), x() + W, y() + static_cast<int>(yg));

	if (!r || r->duration <= 0.0) {
		fl_color(col(Rgb{ 160, 165, 178 }));
		fl_font(FL_HELVETICA, static_cast<int>(std::max(9.0, 12 * s)));
		fl_draw("Set values and press Simulate", x() + W / 2.0, y() + H / 2.0,
		        W, 20, FL_ALIGN_CENTER);
		fl_pop_clip();
		return;
	}

	const double t = std::max(0.0, std::min(state->t, r->duration));
	const double smoke = r->smoke_at(t);
	const double spark = r->spark_at(t);
	const double flash = r->flash_at(t);
	const double temp = r->temp_at(t);
	double press = (r->fail_temp > r->ambient)
		? (temp - r->ambient) / (r->fail_temp - r->ambient) : 0.0;
	press = std::max(0.0, std::min(1.0, press));
	const bool exploded = r->exploded && t >= r->explode_t;
	const double edt = exploded ? t - r->explode_t : 0.0;

	// Screen shake while things get violent.
	double shake = flash * 3.0;
	if (exploded) shake += std::max(0.0, 1.0 - edt / 0.4) * 4.0;
	if (press > 0.6) shake += (press - 0.6) * 3.0;
	int sx = 0, sy = 0;
	if (shake > 0.05) {
		const uint32_t fr = static_cast<uint32_t>(t * 30.0);
		sx = static_cast<int>((u01(fr * 2u + 11u) - 0.5) * 2.0 * shake * s);
		sy = static_cast<int>((u01(fr * 2u + 12u) - 0.5) * 2.0 * shake * s);
	}

	const Tex& tex = kTex[std::max(0, std::min(TEX_COUNT - 1, state->texture))];
	const double cx = W * 0.5 + sx;
	const double bw = std::min(W * 0.30, H * 0.44);
	const double bh = H * 0.40;
	const double yb = yg - 16 * s + sy; // body bottom
	const double yt = yb - bh;          // body top
	const double ey = bw * 0.30;        // ellipse height
	const double lift = press * press * 8.0 * s; // bulging top
	const double vent_y = yt - lift - ey * 0.4;

	// Heat glow behind the body.
	if (press > 0.15 && !exploded) {
		for (int i = 3; i >= 1; --i) {
			const double rad = bw * (0.55 + 0.28 * i);
			const double a = press * 0.10 * i;
			fl_color(col(mix(kBgBot, Rgb{ 255, 90, 20 }, a)));
			fl_pie(cx - rad, yb - bh * 0.5 - rad, rad * 2, rad * 2, 0, 360);
		}
	}

	// Ground shadow.
	fl_color(col(mix(kBgBot, Rgb{ 8, 8, 10 }, 0.55)));
	fl_pie(cx - bw * 0.75, yg - 5 * s, bw * 1.5, 10 * s, 0, 360);

	// Leads.
	fl_line_style(FL_SOLID, std::max(2, static_cast<int>(3 * s)));
	fl_color(col(Rgb{ 170, 175, 185 }));
	fl_line(cx - bw * 0.22, yb, cx - bw * 0.22, yg);
	fl_line(cx + bw * 0.22, yb, cx + bw * 0.22, yg);
	fl_line_style(0);

	if (exploded) {
		// Scorched stub and burnt mark instead of the intact body.
		const double stub = bh * 0.18;
		fl_color(col(Rgb{ 28, 26, 24 }));
		fl_rectf(cx - bw * 0.30, yb - stub, bw * 0.60, stub);
		fl_color(col(mix(kBgBot, Rgb{ 8, 8, 10 }, std::min(0.75, edt))));
		fl_pie(cx - bw * 0.85, yg - 6 * s, bw * 1.7, 12 * s, 0, 360);
	} else {
		// Body with horizontal shading, heated toward red.
		const Rgb hot{ 215, 75, 25 };
		for (int i = 0; i < static_cast<int>(bw); ++i) {
			const double shade = std::sin(kPi * i / bw);
			Rgb c = mix(tex.lo, tex.hi, 0.20 + 0.80 * shade);
			c = mix(c, hot, press * 0.55);
			if (press > 0.85)
				c = mix(c, Rgb{ 255, 160, 60 },
				        std::max(0.0, std::sin(t * 30.0)) * 0.12);
			fl_color(col(c));
			fl_rectf(x() + static_cast<int>(cx - bw / 2) + i,
			         y() + static_cast<int>(yt), 1,
			         static_cast<int>(bh));
		}

		// Label band with rating.
		const double band_y = yb - bh * 0.62;
		fl_color(col(tex.band_bg));
		fl_rectf(x() + static_cast<int>(cx - bw / 2) + 2,
		         y() + static_cast<int>(band_y),
		         static_cast<int>(bw) - 4,
		         static_cast<int>(bh * 0.30));
		fl_color(col(tex.band_fg));
		fl_font(FL_HELVETICA, static_cast<int>(std::max(8.0, 10 * s)));
		char buf[48];
		std::snprintf(buf, sizeof(buf), "%.0f V", state->rated_v);
		fl_draw(buf, x(), y() + static_cast<int>(band_y), W,
		        static_cast<int>(bh * 0.16), FL_ALIGN_CENTER);
		fl_font(FL_HELVETICA, static_cast<int>(std::max(7.0, 8 * s)));
		std::snprintf(buf, sizeof(buf), "%.4g uF", state->cap_uf);
		fl_draw(buf, x(), y() + static_cast<int>(band_y + bh * 0.15), W,
		        static_cast<int>(bh * 0.14), FL_ALIGN_CENTER);

		// Polarity stripe.
		if (*tex.polarity) {
			const double sw = bw * 0.16;
			const double stx = (tex.polarity[0] == '-')
				? cx - bw / 2 + 3 : cx + bw / 2 - 3 - sw;
			fl_color(col(tex.stripe));
			fl_rectf(x() + static_cast<int>(stx), y() + static_cast<int>(yt + 4),
			         static_cast<int>(sw), static_cast<int>(bh - 8));
			fl_color(col(tex.band_bg));
			fl_font(FL_HELVETICA, static_cast<int>(std::max(9.0, 12 * s)));
			fl_draw(tex.polarity, x() + static_cast<int>(stx),
			        y() + static_cast<int>(yb - bh * 0.85),
			        static_cast<int>(sw), static_cast<int>(bh * 0.2),
			        FL_ALIGN_CENTER);
		}

		// Top ellipse (rises as the case bulges) and vent.
		fl_color(col(mix(mix(tex.lo, tex.hi, 0.8), Rgb{ 255, 255, 255 }, 0.18)));
		fl_pie(x() + static_cast<int>(cx - bw / 2),
		       y() + static_cast<int>(yt - lift - ey / 2),
		       static_cast<int>(bw), static_cast<int>(ey), 0, 360);
		fl_color(col(Rgb{ 40, 40, 46 }));
		fl_pie(cx - 4 * s, vent_y - 3 * s, 8 * s, 6 * s, 0, 360);
	}

	// Smoke: deterministic stream, alpha follows the smoke curve.
	if (smoke > 0.02) {
		const int ns = 34;
		for (int i = 0; i < ns; ++i) {
			const uint32_t seed = static_cast<uint32_t>(i) * 2654435761u + 7u;
			const double u1 = u01(seed), u2 = u01(seed + 1u),
			       u3 = u01(seed + 2u), u4 = u01(seed + 3u);
			const double life = 2.0 + u1 * 1.2;
			const double age = std::fmod(t + u2 * life, life);
			const double a = smoke * (1.0 - age / life) * 0.55;
			if (a <= 0.015) continue;
			const double rise = (26.0 + u1 * 40.0) * s;
			const double px = cx + (u3 - 0.5) * bw * 0.6
				+ std::sin(t * 1.7 + u4 * 6.283) * 7 * s
				+ (u3 - 0.5) * 18.0 * s * age;
			const double py = vent_y - rise * age * 0.55 - age * 14.0 * s;
			const double rad = (3.0 + u2 * 6.0) * s * (0.6 + age * 0.8);
			fl_color(col(mix(kBgBot, Rgb{ 158, 158, 166 }, a)));
			fl_pie(px - rad, py - rad, rad * 2, rad * 2, 0, 360);
		}
	}

	// Sparks: jagged flickering rays from the vent.
	if (spark > 0.05 && !exploded) {
		const uint32_t fr = static_cast<uint32_t>(t * 24.0);
		fl_line_style(FL_SOLID, std::max(1, static_cast<int>(2 * s)));
		for (int j = 0; j < 14; ++j) {
			const uint32_t sd = hash32(static_cast<uint32_t>(j) * 7919u + fr * 104729u);
			const double ang = -kPi / 2 + (u01(sd) - 0.5) * 2.6;
			const double len = (12.0 + u01(sd + 7u) * 30.0) * s * (0.4 + spark);
			double px = cx, py = vent_y;
			fl_color(col(mix(kBgBot, Rgb{ 255, 240, 170 }, 0.9 * spark)));
			for (int k = 0; k < 3; ++k) {
				const double bend = (u01(sd + 13u * k + 3u) - 0.5) * 0.9;
				const double a2 = ang + bend;
				const double nx = px + std::cos(a2) * len / 3.0;
				const double ny = py + std::sin(a2) * len / 3.0;
				fl_line(x() + static_cast<int>(px), y() + static_cast<int>(py),
				        x() + static_cast<int>(nx), y() + static_cast<int>(ny));
				px = nx; py = ny;
			}
		}
		fl_line_style(0);
		fl_color(col(mix(kBgBot, Rgb{ 255, 170, 60 }, 0.30 * spark)));
		fl_pie(cx - 10 * s, vent_y - 10 * s, 20 * s, 20 * s, 0, 360);
	}

	// Debris, shockwave and embers after the blast.
	if (exploded && edt < 2.6) {
		const int nd = 46;
		const double cy0 = yb - bh * 0.45;
		for (int i = 0; i < nd; ++i) {
			const uint32_t seed = static_cast<uint32_t>(i) * 40503u + 101u;
			const double u1 = u01(seed), u2 = u01(seed + 1u),
			       u3 = u01(seed + 2u), u4 = u01(seed + 3u);
			const double ang = -kPi / 2 + (u1 - 0.5) * 2.8;
			const double spd = (140.0 + u2 * 420.0) * s;
			double px = cx + std::cos(ang) * spd * edt;
			double py = cy0 + std::sin(ang) * spd * edt + 0.5 * 620.0 * s * edt * edt;
			if (py > yg) py = yg;
			const double fade = edt < 1.6 ? 1.0
				: std::max(0.0, 1.0 - (edt - 1.6) / 0.9);
			Rgb base = (u3 < 0.3)
				? mix(Rgb{ 255, 140, 40 }, Rgb{ 90, 90, 95 }, std::min(1.0, edt * 0.8))
				: Rgb{ 70, 72, 80 };
			fl_color(col(mix(kBgBot, base, 0.9 * fade)));
			const double rad = (2.0 + u4 * 4.0) * s;
			fl_pie(px - rad, py - rad, rad * 2, rad * 2, 0, 360);
		}
		if (edt < 0.6) {
			const double rad = edt * 700.0 * s;
			const double a = (1.0 - edt / 0.6) * 0.5;
			fl_line_style(FL_SOLID, std::max(1, static_cast<int>(3 * s)));
			fl_color(col(mix(kBgBot, Rgb{ 255, 220, 160 }, a)));
			const int seg = 40;
			double prev_x = cx + rad, prev_y = yb - bh * 0.45;
			for (int k = 1; k <= seg; ++k) {
				const double a2 = 2.0 * kPi * k / seg;
				const double nx = cx + std::cos(a2) * rad;
				const double ny = (yb - bh * 0.45) + std::sin(a2) * rad * 0.7;
				fl_line(x() + static_cast<int>(prev_x), y() + static_cast<int>(prev_y),
				        x() + static_cast<int>(nx), y() + static_cast<int>(ny));
				prev_x = nx; prev_y = ny;
			}
			fl_line_style(0);
		}
	}

	// Explosion flash over the whole scene.
	if (flash > 0.01) {
		fl_color(col(mix(kBgTop, Rgb{ 255, 255, 255 }, flash * 0.92)));
		fl_rectf(x(), y(), W, H);
	}

	// HUD.
	fl_font(FL_HELVETICA, static_cast<int>(std::max(9.0, 11 * s)));
	char buf[64];
	std::snprintf(buf, sizeof(buf), "U = %.0f V  (%.2fx rated)",
	              r->k * state->rated_v, r->k);
	fl_color(col(r->k > 1.0 ? Rgb{ 255, 96, 72 } : Rgb{ 200, 205, 215 }));
	fl_draw(buf, x() + 8, y() + 6, W - 16, static_cast<int>(14 * s), FL_ALIGN_LEFT_TOP);
	std::snprintf(buf, sizeof(buf), "T = %.0f C", temp);
	fl_color(col(mix(Rgb{ 200, 205, 215 }, Rgb{ 255, 120, 40 }, press)));
	fl_draw(buf, x() + 8, y() + static_cast<int>(6 + 15 * s), W - 16,
	        static_cast<int>(14 * s), FL_ALIGN_LEFT_TOP);
	{
		char ebuf[32];
		if (r->energy_j >= 1000.0)
			std::snprintf(ebuf, sizeof(ebuf), "%.1f kJ", r->energy_j / 1000.0);
		else
			std::snprintf(ebuf, sizeof(ebuf), "%.0f J", r->energy_j);
		std::snprintf(buf, sizeof(buf), "E = %s", ebuf);
	}
	fl_color(col(Rgb{ 200, 205, 215 }));
	fl_draw(buf, x() + 8, y() + static_cast<int>(6 + 30 * s), W - 16,
	        static_cast<int>(14 * s), FL_ALIGN_LEFT_TOP);

	if (exploded && edt > 0.5) {
		fl_color(col(Rgb{ 255, 80, 60 }));
		fl_font(FL_HELVETICA_BOLD, static_cast<int>(std::max(10.0, 13 * s)));
		fl_draw("DESTROYED", x(), y() + H - static_cast<int>(26 * s), W,
		        static_cast<int>(18 * s), FL_ALIGN_CENTER);
	}

	// Frame.
	fl_color(col(Rgb{ 80, 84, 96 }));
	fl_rect(x(), y(), W, H);
	fl_pop_clip();
}