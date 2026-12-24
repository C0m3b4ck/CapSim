#include "sim.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

const char* cap_type_name(int type)
{
	switch (type) {
	case CAP_ELECTROLYTIC: return "Electrolytic";
	case CAP_TANTALUM: return "Tantalum";
	case CAP_CERAMIC: return "Ceramic";
	case CAP_FILM: return "Film";
	}
	return "?";
}

namespace {

struct TypeSpec {
	double fail_temp;             // degC where venting/cracking starts
	double spark_k, spark_energy; // arcing thresholds (ratio / joules)
	double burst_k, burst_energy; // explosion thresholds (ratio / joules)
	const char* heat_text;        // milestone before failure
	const char* vent_text;        // failure event text
};

static const TypeSpec kSpecs[CAP_COUNT] = {
	// electrolytic: boils, vents, rarely detonates
	{ 125.0, 1.6, 15.0, 2.0, 30.0,
	  "Electrolyte boiling - pressure building", "VENT OPEN - smoke released" },
	// tantalum: low-voltage parts that burn readily
	{ 130.0, 1.3, 5.0, 1.5, 10.0,
	  "Tantalum crystals growing - leakage rising", "IGNITION - burning electrolyte" },
	// ceramic: cracks and shorts instead of venting
	{ 150.0, 1.2, 4.0, 1.3, 8.0,
	  "Dielectric stress rising - micro-cracks", "CASE CRACKED - internal short" },
	// film: self-healing, survives moderate overvoltage
	{ 160.0, 2.5, 200.0, 3.0, 500.0,
	  "Self-healing arcs inside winding", "WINDING RUPTURED - smoke burst" },
};

static double clampd(double v, double lo, double hi)
{
	return std::max(lo, std::min(hi, v));
}

static std::string fmt_energy(double j)
{
	char buf[48];
	if (j >= 1000.0)
		std::snprintf(buf, sizeof(buf), "%.1f kJ", j / 1000.0);
	else
		std::snprintf(buf, sizeof(buf), "%.0f J", j);
	return buf;
}

static double sample_at(const std::vector<float>& v, double t, double dt)
{
	if (v.empty()) return 0.0;
	const double x = t / dt;
	if (x <= 0.0) return v.front();
	const std::size_t i = static_cast<std::size_t>(x);
	if (i + 1 >= v.size()) return v.back();
	const double f = x - static_cast<double>(i);
	return v[i] * (1.0 - f) + v[i + 1] * f;
}

} // namespace

double SimResult::volt_at(double t) const { return sample_at(volt, t, dt); }
double SimResult::temp_at(double t) const { return sample_at(temp, t, dt); }
double SimResult::smoke_at(double t) const { return sample_at(smoke, t, dt); }
double SimResult::spark_at(double t) const { return sample_at(spark, t, dt); }
double SimResult::flash_at(double t) const { return sample_at(flash, t, dt); }

SimResult simulate(const SimParams& p)
{
	SimResult r;
	const int type = static_cast<int>(clampd(p.type, 0, CAP_COUNT - 1));
	const TypeSpec& sp = kSpecs[type];

	const double cap_uf = clampd(p.capacitance_uf, 0.001, 1.0e7);
	const double rated = std::max(1.0, p.rated_voltage);
	const double applied = std::max(0.0, p.applied_voltage);
	const double esr = clampd(p.esr_mohm, 0.0, 10000.0);
	const double ambient = clampd(p.ambient_c, -50.0, 200.0);
	const double cool = clampd(p.cooling, 0.05, 20.0);

	const double c_farads = cap_uf * 1.0e-6;
	r.k = applied / rated;
	r.energy_j = 0.5 * c_farads * applied * applied;
	r.fail_temp = sp.fail_temp;
	r.ambient = ambient;
	r.explode_t = -1.0;

	// Lumped thermal model: heat capacity grows with size, dissipation with
	// airflow. Overvoltage makes the dielectric conduct; loss power grows
	// very steeply with the ratio so the failure point is sensitive to it.
	const double size_f = 1.0 + std::log10(1.0 + cap_uf / 100.0);
	const double heat_cap = (1.5 + 0.02 * cap_uf) * size_f; // J/K
	const double p_base = 30.0 * size_f * (1.0 + esr / 200.0); // W at 1x
	const double tau = 25.0; // s, cooling time constant

	double temp = ambient;
	double t = 0.0;
	const double dt = r.dt;

	bool vented = false, exploded = false;
	double t_vent = -1.0, vent_until = -1.0;
	double t_spark = -1.0, t_explode = -1.0, t_end = -1.0;
	bool warm_done = false, heat_done = false, charge_done = false;

	auto add_event = [&r](double te, const std::string& text) {
		r.events.push_back(SimEvent{ te, text });
	};

	char buf[160];
	std::snprintf(buf, sizeof(buf), "Circuit closed - %.0f V on %.4g uF (%.2fx rated %.0f V)",
	              applied, cap_uf, r.k, rated);
	add_event(0.0, buf);
	if (r.k > 1.0) {
		std::snprintf(buf, sizeof(buf),
		              "OVERVOLTAGE! Dielectric conductance rising steeply");
		add_event(0.05, buf);
	}

	while (t < 60.0) {
		// Charging ramp, collapses when the part is destroyed.
		double volt = clampd(t / 0.4, 0.0, 1.0);

		double power;
		if (exploded) {
			volt = 0.0;
			power = 0.0;
		} else if (r.k <= 1.0) {
			power = 0.6 * size_f; // normal ripple heating
		} else {
			power = p_base * std::pow(r.k, 3.5);
			if (vented) power *= 0.35; // energy leaves as hot gas
		}
		const double diss = (temp - ambient) * cool / tau;
		temp += (power - diss) * dt / heat_cap;
		if (temp < ambient) temp = ambient;

		if (!charge_done && t >= 0.4) {
			charge_done = true;
			std::snprintf(buf, sizeof(buf), "Charged - %s stored", fmt_energy(r.energy_j).c_str());
			add_event(t, buf);
		}

		// Milestones before failure.
		if (!vented && !exploded) {
			const double warm = ambient + 0.5 * (sp.fail_temp - ambient);
			if (!warm_done && temp >= warm) {
				warm_done = true;
				std::snprintf(buf, sizeof(buf), "Case warming - %.0f C", temp);
				add_event(t, buf);
			}
			const double hot = sp.fail_temp - 20.0;
			if (!heat_done && temp >= hot) {
				heat_done = true;
				add_event(t, sp.heat_text);
			}
			if (temp >= sp.fail_temp) {
				vented = true;
				t_vent = t;
				r.smoke_t0 = t;
				vent_until = t + clampd(r.energy_j / 40.0, 1.0, 4.0);
				add_event(t, sp.vent_text);
				if (r.k >= sp.burst_k || r.energy_j >= sp.burst_energy) {
					t_explode = t + 0.35;
					std::snprintf(buf, sizeof(buf), "EXPLOSION - %s released through the case",
					              fmt_energy(r.energy_j).c_str());
					add_event(t_explode, buf);
				}
			}
		}

		// Arcing at the vent, just before the detonation window.
		if (vented && !exploded && t_spark < 0.0 && t > t_vent + 0.25 &&
		    (r.k >= sp.spark_k || r.energy_j >= sp.spark_energy)) {
			t_spark = t;
			r.spark_t0 = t;
			add_event(t, "Arcing at the vent - sparks!");
		}

		if (t_explode > 0.0 && !exploded && t >= t_explode) {
			exploded = true;
			r.exploded = true;
			r.explode_t = t_explode;
			t_end = t + 3.0;
		}

		// Levels used by the animation.
		double smoke = 0.0;
		if (vented && !exploded) {
			smoke = t < vent_until ? 1.0
			      : std::max(0.0, 1.0 - (t - vent_until) / 1.5);
		} else if (exploded) {
			smoke = std::max(0.0, 1.0 - (t - t_explode) / 2.0);
		}
		double spark = 0.0;
		if (t_spark > 0.0 && t >= t_spark && t < t_spark + 0.8) spark = 1.0;
		if (exploded && t < t_explode + 0.5) spark = 1.0;
		const double flash = exploded ? std::max(0.0, 1.0 - (t - t_explode) / 0.18) : 0.0;

		// End conditions.
		if (t_end < 0.0) {
			if (vented && !exploded && t > vent_until + 2.0) {
				t_end = t + 0.3;
				add_event(t, "Pressure released - capacitor survived (degraded)");
			} else if (!vented && r.k <= 1.0 && t > 8.0) {
				t_end = t;
				std::snprintf(buf, sizeof(buf),
				              "Stable - operating within rating at %.0f C", temp);
				add_event(t, buf);
			}
		}
		if (t_end > 0.0 && t >= t_end) break;

		r.volt.push_back(static_cast<float>(volt));
		r.temp.push_back(static_cast<float>(temp));
		r.smoke.push_back(static_cast<float>(smoke));
		r.spark.push_back(static_cast<float>(spark));
		r.flash.push_back(static_cast<float>(flash));
		t += dt;
	}

	r.duration = t;
	return r;
}