#include "scale.h"

#include <FL/Fl_Browser.H>
#include <FL/Fl_Group.H>
#include <FL/Fl_Input_.H>
#include <FL/Fl_Menu_.H>
#include <FL/Fl_Text_Display.H>
#include <FL/Fl_Window.H>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {

struct Geometry
{
	Fl_Widget* widget;
	int x, y, w, h;   // design-time snapshot
	int nx, ny, nw, nh; // last applied layout
	int label_base;
	int text_base;
};

Fl_Window* g_window = nullptr;
int g_base_width = 0;
int g_base_height = 0;
double g_font_factor = 1.0;
double g_applied_factor = 1.0;
bool g_poll_started = false;
// Flat list of every widget in the tree. Coordinates are parent-relative,
// which is exactly what resize() expects, so one list covers all depths.
std::vector<Geometry> g_snapshots;

int scaled_font_size(int size, double factor)
{
	if (size <= 0) return size;
	return std::max(1, static_cast<int>(std::lround(size * factor)));
}

double clamp_scale(double value)
{
	// No upper cap: a maximized window on a large display must scale all the
	// way to that screen instead of leaving the UI in the top-left corner.
	return std::max(0.5, value);
}

bool env_scale(double* result)
{
	const char* value = std::getenv("CAPSIM_UI_SCALE");
	if (!value || !*value || std::strcmp(value, "auto") == 0) return false;

	char* end = nullptr;
	const double parsed = std::strtod(value, &end);
	if (end == value || *end != '\0' || parsed <= 0.0) return false;

	*result = clamp_scale(parsed);
	return true;
}

int scale_dim(int value, double factor)
{
	if (value <= 0) return value;
	return std::max(1, static_cast<int>(std::lround(value * factor)));
}

int scale_offset(int value, double factor)
{
	return static_cast<int>(std::lround(value * factor));
}

int widget_text_size(Fl_Widget* widget)
{
	if (auto* input = dynamic_cast<Fl_Input_*>(widget)) return input->textsize();
	if (auto* browser = dynamic_cast<Fl_Browser*>(widget)) return browser->textsize();
	if (auto* display = dynamic_cast<Fl_Text_Display*>(widget)) return display->textsize();
	if (auto* menu = dynamic_cast<Fl_Menu_*>(widget)) return menu->textsize();
	return 0;
}

void set_widget_text_size(Fl_Widget* widget, int size)
{
	if (size <= 0) return;
	if (auto* input = dynamic_cast<Fl_Input_*>(widget)) input->textsize(size);
	else if (auto* browser = dynamic_cast<Fl_Browser*>(widget)) browser->textsize(size);
	else if (auto* display = dynamic_cast<Fl_Text_Display*>(widget)) display->textsize(size);
	else if (auto* menu = dynamic_cast<Fl_Menu_*>(widget)) menu->textsize(size);
}

Geometry snapshot_of(Fl_Widget* widget)
{
	const int label = widget->labelsize();
	const int text = widget_text_size(widget);
	return { widget, widget->x(), widget->y(), widget->w(), widget->h(),
	         widget->x(), widget->y(), widget->w(), widget->h(),
	         label, text };
}

void freeze_resize(Fl_Group* group)
{
	if (!group) return;
	group->resizable(nullptr);
	for (int i = 0; i < group->children(); ++i)
		freeze_resize(dynamic_cast<Fl_Group*>(group->child(i)));
}

void capture_widget(Fl_Widget* widget)
{
	g_snapshots.push_back(snapshot_of(widget));
	if (Fl_Group* group = dynamic_cast<Fl_Group*>(widget)) {
		for (int i = 0; i < group->children(); ++i)
			capture_widget(group->child(i));
	}
}

void capture_layout(Fl_Window* window)
{
	g_snapshots.clear();
	for (int i = 0; i < window->children(); ++i)
		capture_widget(window->child(i));
}

void apply_layout(double factor)
{
	for (Geometry& item : g_snapshots) {
		const int x = scale_offset(item.x, factor);
		const int y = scale_offset(item.y, factor);
		const int w = scale_dim(item.w, factor);
		const int h = scale_dim(item.h, factor);
		item.widget->resize(x, y, w, h);
		item.widget->labelsize(scaled_font_size(item.label_base, factor));
		set_widget_text_size(item.widget, scaled_font_size(item.text_base, factor));
		item.nx = x; item.ny = y; item.nw = w; item.nh = h;
	}
}

bool layout_drifted()
{
	for (const Geometry& item : g_snapshots) {
		if (item.widget->x() != item.nx || item.widget->y() != item.ny ||
		    item.widget->w() != item.nw || item.widget->h() != item.nh)
			return true;
	}
	return false;
}

double desired_scale(Fl_Window* window)
{
	if (!window) return 1.0;

	// An explicit override stays fixed, as before. Automatic scaling is only
	// reduced when the resized layout would otherwise overflow the window.
	double fixed = 1.0;
	if (env_scale(&fixed)) return fixed;

	if (g_base_width <= 0 || g_base_height <= 0) return 1.0;
	return clamp_scale(std::min(static_cast<double>(window->w()) / g_base_width,
	                            static_cast<double>(window->h()) / g_base_height));
}

void refresh_scale()
{
	if (!g_window) return;

	const double target = desired_scale(g_window);
	if (!layout_drifted() && std::fabs(target - g_applied_factor) < 0.001) return;

	g_font_factor = target;
	apply_layout(target);
	g_applied_factor = target;
	g_window->redraw();
}

void poll_scale(void*)
{
	refresh_scale();
	Fl::repeat_timeout(0.05, poll_scale);
}

} // namespace

int capsim_scaled_font_size(int size)
{
	if (size <= 0) return size;
	return scaled_font_size(size, g_font_factor);
}

void capsim_relayout()
{
	if (!g_window) return;
	apply_layout(g_font_factor);
	g_window->redraw();
}

void capsim_apply_scale(Fl_Window* window)
{
	if (!window) return;

	g_window = window;
	g_font_factor = 1.0;
	g_applied_factor = 1.0;

	capture_layout(window);

	// FLTK's proportional child stretching is disabled; refresh_scale()
	// relayouts everything from the snapshot after a resize instead.
	window->resizable(nullptr);
	for (int i = 0; i < window->children(); ++i)
		freeze_resize(dynamic_cast<Fl_Group*>(window->child(i)));

	g_base_width = window->w();
	g_base_height = window->h();

	// Keep the design size unless the screen is smaller than it.
	const int init_w = std::min(g_base_width, Fl::w() > 0 ? Fl::w() : g_base_width);
	const int init_h = std::min(g_base_height, Fl::h() > 0 ? Fl::h() : g_base_height);
	if (init_w != window->w() || init_h != window->h())
		window->size(init_w, init_h);

	if (Fl::w() > 0 && Fl::h() > 0)
		window->size_range(scale_dim(g_base_width, 0.5), scale_dim(g_base_height, 0.5),
		                   Fl::w(), Fl::h());
	else
		window->size_range(scale_dim(g_base_width, 0.5), scale_dim(g_base_height, 0.5));

	apply_layout(1.0);
	refresh_scale();

	if (!g_poll_started) {
		Fl::add_timeout(0.05, poll_scale);
		g_poll_started = true;
	}
}