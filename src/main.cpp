// CapSim - simulate how a capacitor dies from overvoltage.
// Two pages: value input (with beginner mode) and the animation page with
// an event log and back/forward scrubbing. UI scaling follows the policy
// used by CarCalc (see src/scale.h).
#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Button.H>
#include <FL/Fl_Check_Button.H>
#include <FL/Fl_Choice.H>
#include <FL/Fl_Group.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Slider.H>
#include <FL/Fl_Text_Buffer.H>
#include <FL/Fl_Text_Display.H>
#include <FL/Fl_Window.H>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "canvas.h"
#include "scale.h"
#include "sim.h"

namespace {

// ---------------------------------------------------------------- state --

SimParams g_params;
SimResult g_result;
AnimState g_anim;

double g_duration = 0.0;
bool g_playing = false;
int g_log_shown = -1; // number of events currently in the log

Fl_Window* g_window = nullptr;
Fl_Group* g_page_input = nullptr;
Fl_Group* g_page_anim = nullptr;

Fl_Check_Button* g_beginner = nullptr;
Fl_Input* g_in_cap = nullptr;
Fl_Input* g_in_vr = nullptr;
Fl_Input* g_in_va = nullptr;
Fl_Choice* g_in_type = nullptr;
Fl_Input* g_in_esr = nullptr;
Fl_Input* g_in_amb = nullptr;
Fl_Input* g_in_cool = nullptr;
Fl_Group* g_advanced = nullptr;

CapCanvas* g_canvas = nullptr;
Fl_Choice* g_texture = nullptr;
Fl_Slider* g_slider = nullptr;
Fl_Button* g_play = nullptr;
Fl_Button* g_back_btn = nullptr;
Fl_Button* g_fwd_btn = nullptr;
Fl_Button* g_restart_btn = nullptr;
Fl_Button* g_edit_btn = nullptr;
Fl_Text_Display* g_log = nullptr;
Fl_Text_Buffer* g_log_buf = nullptr;

// ------------------------------------------------------------- helpers --

double read_value(Fl_Input* in, double fallback)
{
	const char* text = in->value();
	if (!text || !*text) return fallback;
	char* end = nullptr;
	const double v = std::strtod(text, &end);
	if (end == text) return fallback;
	return v;
}

void set_log_count(int count)
{
	if (count == g_log_shown) return;
	g_log_shown = count;

	// Rebuild the log with the first `count` events.
	std::string out;
	char line[256];
	for (int i = 0; i < count && i < static_cast<int>(g_result.events.size()); ++i) {
		const SimEvent& e = g_result.events[i];
		std::snprintf(line, sizeof(line), "[%6.2fs] %s\n", e.t, e.text.c_str());
		out += line;
	}
	if (count == 0) out = "(no events yet)\n";
	g_log_buf->text(out.c_str());
}

void update_slider()
{
	g_slider->value(g_anim.t);
}

void seek(double t)
{
	g_anim.t = std::max(0.0, std::min(t, g_duration));
	update_slider();

	// Log shows events up to the current time; scrubbing back removes them.
	int count = 0;
	for (const SimEvent& e : g_result.events) {
		if (e.t <= g_anim.t + 1e-9) ++count;
		else break;
	}
	set_log_count(count);
	g_canvas->redraw();
}

void stop_playing()
{
	g_playing = false;
	g_play->label("Play");
}

void play_tick(void*)
{
	if (!g_playing) return;
	const double next = g_anim.t + 1.0 / 30.0;
	if (next >= g_duration) {
		seek(g_duration);
		stop_playing();
		return;
	}
	seek(next);
	Fl::repeat_timeout(1.0 / 30.0, play_tick);
}

// ----------------------------------------------------------- callbacks --

void cb_beginner(Fl_Widget*, void*)
{
	const bool adv = !g_beginner->value();
	g_advanced->show();
	if (!adv) g_advanced->hide();
	g_window->redraw();
}

void cb_simulate(Fl_Widget*, void*)
{
	g_params.capacitance_uf = read_value(g_in_cap, 470.0);
	g_params.rated_voltage = read_value(g_in_vr, 200.0);
	g_params.applied_voltage = read_value(g_in_va, 450.0);
	g_params.esr_mohm = read_value(g_in_esr, 25.0);
	g_params.ambient_c = read_value(g_in_amb, 25.0);
	g_params.cooling = read_value(g_in_cool, 1.0);
	g_params.type = g_in_type->value();
	if (g_params.type < 0) g_params.type = 0;

	g_result = simulate(g_params);
	g_duration = g_result.duration;
	g_anim.result = &g_result;
	g_anim.cap_uf = g_params.capacitance_uf;
	g_anim.rated_v = g_params.rated_voltage;
	g_anim.t = 0.0;
	g_slider->range(0.0, std::max(0.001, g_duration));
	g_log_shown = -1;
	seek(0.0);

	g_page_input->hide();
	g_page_anim->show();
	g_window->redraw();

	// Auto-play from the start.
	g_playing = true;
	g_play->label("Pause");
	Fl::repeat_timeout(1.0 / 30.0, play_tick);
}

void cb_edit(Fl_Widget*, void*)
{
	stop_playing();
	g_page_anim->hide();
	g_page_input->show();
	g_window->redraw();
}

void cb_play(Fl_Widget*, void*)
{
	if (g_playing) {
		stop_playing();
		return;
	}
	if (g_anim.t >= g_duration) seek(0.0);
	g_playing = true;
	g_play->label("Pause");
	Fl::repeat_timeout(1.0 / 30.0, play_tick);
}

void cb_back(Fl_Widget*, void*)
{
	stop_playing();
	// Jump to the previous event strictly before the current time.
	double target = 0.0;
	for (const SimEvent& e : g_result.events) {
		if (e.t < g_anim.t - 1e-6) target = e.t;
		else break;
	}
	seek(target);
}

void cb_fwd(Fl_Widget*, void*)
{
	stop_playing();
	for (const SimEvent& e : g_result.events) {
		if (e.t > g_anim.t + 1e-6) {
			seek(e.t);
			return;
		}
	}
	seek(g_duration);
}

void cb_restart(Fl_Widget*, void*)
{
	stop_playing();
	seek(0.0);
}

void cb_slider(Fl_Widget*, void*)
{
	stop_playing();
	seek(g_slider->value());
}

void cb_texture(Fl_Widget*, void*)
{
	const int idx = g_texture->value();
	if (idx >= 0) {
		g_anim.texture = idx;
		g_canvas->redraw(); // texture change applies mid-animation
	}
}

// --------------------------------------------------------------- build --

Fl_Input* add_input(const char* label, const char* value,
                    int y, int label_w = 150)
{
	Fl_Box* box = new Fl_Box(10, y + 3, label_w, 20, label);
	box->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
	box->labelsize(13);
	Fl_Input* in = new Fl_Input(label_w + 16, y, 330 - label_w - 26, 26, nullptr);
	in->value(value);
	in->textsize(14);
	in->textfont(FL_COURIER);
	return in;
}

void build_input_page(Fl_Window* win)
{
	g_page_input = new Fl_Group(0, 0, 350, 560);

	Fl_Box* title = new Fl_Box(0, 12, 350, 30, "CapSim - overvoltage");
	title->labelsize(20);
	title->labelcolor(FL_FOREGROUND_COLOR);

	g_beginner = new Fl_Check_Button(10, 52, 330, 24,
	                                 "Beginner mode (advanced values pre-filled)");
	g_beginner->labelsize(13);
	g_beginner->value(1);
	g_beginner->callback(cb_beginner);

	g_in_cap = add_input("Capacitance (uF)", "470", 88);
	g_in_vr = add_input("Rated voltage (V)", "200", 124);
	g_in_va = add_input("Applied voltage (V)", "450", 160);

	Fl_Box* adv_title = new Fl_Box(10, 198, 330, 20, "Advanced");
	adv_title->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
	adv_title->labelsize(13);
	adv_title->labelcolor((Fl_Color)FL_GRAY);

	// The advanced block is a nested group so beginner mode can hide it as
	// one unit. Child coordinates are relative to the group origin.
	g_advanced = new Fl_Group(0, 220, 350, 250);
	{
		Fl_Box* type_label = new Fl_Box(10, 7, 150, 20, "Type");
		type_label->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
		type_label->labelsize(13);
		g_in_type = new Fl_Choice(166, 2, 164, 26);
		g_in_type->add("Electrolytic");
		g_in_type->add("Tantalum");
		g_in_type->add("Ceramic");
		g_in_type->add("Film");
		g_in_type->value(0);
		g_in_type->textsize(13);

		g_in_esr = add_input("ESR (mOhm)", "25", 38);
		g_in_amb = add_input("Ambient (C)", "25", 74);
		g_in_cool = add_input("Cooling (x)", "1.0", 110);

		Fl_Box* hint = new Fl_Box(10, 152, 330, 80,
			"Stored energy E = C*U^2/2.\n"
			"Above the rated voltage the dielectric\n"
			"conducts, heats up, vents and bursts.");
		hint->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP);
		hint->labelsize(12);
		hint->labelcolor((Fl_Color)FL_GRAY);
	}
	g_advanced->end();

	Fl_Button* go = new Fl_Button(60, 490, 230, 44, "Simulate");
	go->labelsize(17);
	go->callback(cb_simulate);

	g_page_input->end();
	(void)win;
}

void build_anim_page(Fl_Window* win)
{
	g_page_anim = new Fl_Group(0, 0, 350, 560);
	g_page_anim->hide();

	g_canvas = new CapCanvas(10, 10, 330, 250);
	g_canvas->state = &g_anim;

	Fl_Box* tex_label = new Fl_Box(10, 268, 70, 22, "Texture");
	tex_label->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
	tex_label->labelsize(13);
	g_texture = new Fl_Choice(84, 264, 256, 26);
	for (int i = 0; i < TEX_COUNT; ++i) g_texture->add(cap_texture_name(i));
	g_texture->value(TEX_ALU_BLUE);
	g_texture->textsize(13);
	g_texture->callback(cb_texture);

	g_slider = new Fl_Slider(10, 298, 330, 24);
	g_slider->type(FL_HORIZONTAL);
	g_slider->range(0.0, 1.0);
	g_slider->step(0.0);
	g_slider->callback(cb_slider);

	g_back_btn = new Fl_Button(10, 330, 60, 32, "<<");
	g_back_btn->labelsize(14);
	g_back_btn->callback(cb_back);
	g_back_btn->tooltip("Previous event");

	g_restart_btn = new Fl_Button(76, 330, 60, 32, "|<");
	g_restart_btn->labelsize(14);
	g_restart_btn->callback(cb_restart);
	g_restart_btn->tooltip("Restart");

	g_play = new Fl_Button(142, 330, 66, 32, "Play");
	g_play->labelsize(14);
	g_play->callback(cb_play);

	g_fwd_btn = new Fl_Button(214, 330, 60, 32, ">>");
	g_fwd_btn->labelsize(14);
	g_fwd_btn->callback(cb_fwd);
	g_fwd_btn->tooltip("Next event");

	g_edit_btn = new Fl_Button(280, 330, 60, 32, "Edit");
	g_edit_btn->labelsize(14);
	g_edit_btn->callback(cb_edit);
	g_edit_btn->tooltip("Back to values");

	Fl_Box* log_title = new Fl_Box(10, 370, 330, 20, "Event log");
	log_title->align(FL_ALIGN_LEFT | FL_ALIGN_INSIDE);
	log_title->labelsize(13);

	g_log_buf = new Fl_Text_Buffer;
	g_log = new Fl_Text_Display(10, 392, 330, 158);
	g_log->buffer(g_log_buf);
	g_log->textsize(13);
	g_log->textfont(FL_COURIER);
	g_log_buf->text("(no events yet)\n");

	g_page_anim->end();
	(void)win;
}

} // namespace

int main(int argc, char** argv)
{
	Fl_Window win(350, 560, "CapSim");
	win.color(FL_BACKGROUND2_COLOR);
	g_window = &win;

	build_input_page(&win);
	build_anim_page(&win);
	win.end();

	capsim_apply_scale(&win);
	win.show(argc, argv);
	return Fl::run();
}