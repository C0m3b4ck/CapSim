// CapSim - capacitor overvoltage explosion simulation model.
// The whole timeline is precomputed into fixed-rate sample curves so the
// animation can be scrubbed backwards and forwards deterministically.
#pragma once

#include <string>
#include <vector>

enum CapType {
	CAP_ELECTROLYTIC = 0,
	CAP_TANTALUM,
	CAP_CERAMIC,
	CAP_FILM,
	CAP_COUNT
};

struct SimParams {
	double capacitance_uf = 470.0;  // uF
	double rated_voltage = 200.0;   // V
	double applied_voltage = 450.0; // V
	double esr_mohm = 25.0;         // mOhm, advanced
	double ambient_c = 25.0;        // degC, advanced
	double cooling = 1.0;           // airflow/heatsink multiplier, advanced
	int type = CAP_ELECTROLYTIC;
};

struct SimEvent {
	double t = 0.0;
	std::string text;
};

struct SimResult {
	double dt = 1.0 / 240.0;
	double duration = 0.0;
	// Per-sample curves, duration/dt entries each.
	std::vector<float> volt;   // 0..1 applied voltage fraction
	std::vector<float> temp;   // degC case temperature
	std::vector<float> smoke;  // 0..1 smoke intensity
	std::vector<float> spark;  // 0..1 spark activity
	std::vector<float> flash;  // 0..1 explosion flash
	std::vector<SimEvent> events;

	double k = 0.0;             // applied/rated voltage ratio
	double energy_j = 0.0;      // stored energy at applied voltage
	bool exploded = false;
	double explode_t = -1.0;    // -1 when the capacitor survived
	double smoke_t0 = -1.0;     // when venting/smoke started
	double spark_t0 = -1.0;     // when arcing started
	double fail_temp = 0.0;     // vent/crack temperature of the type
	double ambient = 25.0;

	double volt_at(double t) const;
	double temp_at(double t) const;
	double smoke_at(double t) const;
	double spark_at(double t) const;
	double flash_at(double t) const;
};

SimResult simulate(const SimParams& p);
const char* cap_type_name(int type);