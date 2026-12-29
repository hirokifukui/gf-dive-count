// SPDX-License-Identifier: GPL-2.0-only
// Repetitive-dive NDL with the Subsurface planner (commit 22804ae1), headless.
// Input lines: gfl gfh_last nprev d1 bt1 gfh1 ... si_min final_depth
//   Previous dives are planned with Subsurface's plan() at their own GF_high (gfh_i, GF_low = gfl or gfh_i if gfl<0),
//   recorded in the dive log as logged dives, separated by si_min minutes (end to start).
//   Then the final dive at final_depth is planned with bottom times up to 300 min (bisection, 1 s resolution)
//   and the largest bottom time (s, incl. descent at 18 m/min) whose plan has no stop is printed.
#include "core/deco.h"
#include "core/dive.h"
#include "core/divecomputer.h"
#include "core/divelog.h"
#include "core/divelist.h"
#include "core/equipment.h"
#include "core/gas.h"
#include "core/planner.h"
#include "core/pref.h"
#include "core/sample.h"
#include "core/units.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <vector>

static int SALINITY = 10300, SURFACE_MBAR = 1013;

static std::unique_ptr<dive> plan_one(timestamp_t when, double depth_m, int bt_s, int gfl, int gfh, bool *has_stop, double *sgf)
{
	prefs.gflow = gfl; prefs.gfhigh = gfh;
	auto d = std::make_unique<dive>();
	make_planner_dc(&d->dcs[0]);
	d->when = when;
	d->surface_pressure.mbar = SURFACE_MBAR;
	d->dcs[0].surface_pressure.mbar = SURFACE_MBAR;
	d->dcs[0].salinity = SALINITY;
	cylinder_t *cyl = d->get_or_create_cylinder(0);
	cyl->gasmix.o2.permille = 210; cyl->gasmix.he.permille = 0; cyl->cylinder_use = OC_GAS;
	reset_cylinders(d.get(), true);
	diveplan dp;
	dp.when = when;
	dp.surface_pressure.mbar = SURFACE_MBAR;
	dp.salinity = SALINITY;
	dp.gflow = gfl; dp.gfhigh = gfh;
	dp.bottomsac = prefs.bottomsac; dp.decosac = prefs.decosac;
	for (size_t i = 0; i < d->cylinders.size(); i++) {
		const cylinder_t &c = d->cylinders[i];
		if (c.depth.mm && c.cylinder_use == OC_GAS)
			plan_add_segment(dp, 0, c.depth, (int)i, 0, false, OC);
	}
	depth_t depth { .mm = (int)lrint(depth_m * 1000) };
	int droptime = depth.mm / prefs.descrate;
	plan_add_segment(dp, droptime, depth, 0, 0, true, OC);
	plan_add_segment(dp, bt_s - droptime, depth, 0, 0, true, OC);
	deco_state ds; deco_state_cache cache;
	planner_error_t err = plan(&ds, dp, d.get(), 0, 60, cache, true, false, nullptr);
	if (err != PLAN_OK) { fprintf(stderr, "plan error %d\n", (int)err); exit(2); }
	// stop = any two consecutive samples after the bottom at the same nonzero depth
	const divecomputer &dc = d->dcs[0];
	bool stop = false;
	for (size_t k = 0; k + 1 < dc.samples.size(); k++) {
		const sample &a = dc.samples[k], &b = dc.samples[k + 1];
		if (a.time.seconds >= bt_s && a.depth.mm > 0 && a.depth.mm == b.depth.mm && b.time.seconds > a.time.seconds)
			stop = true;
	}
	if (has_stop) *has_stop = stop;
	if (sgf) *sgf = surface_gradient_factor(&ds, SURFACE_MBAR / 1000.0) / 100.0;
	return d;
}

int main(int argc, char **argv)
{
	prefs = default_prefs;
	prefs.planner_deco_mode = BUEHLMANN;
	prefs.units.length = units::METERS;
	prefs.safetystop = false;
	prefs.problemsolvingtime = 0;
	prefs.drop_stone_mode = true;
	prefs.display_variations = false;
	prefs.last_stop = false;
	if (getenv("SS_SAL")) SALINITY = atoi(getenv("SS_SAL"));
	if (getenv("SS_SURF")) SURFACE_MBAR = atoi(getenv("SS_SURF"));
	printf("# Subsurface 22804ae1, ascent %d/%d/%d/%d mm/s, descent %d mm/s, salinity %d, surface %d mbar\n",
	       prefs.ascrate75, prefs.ascrate50, prefs.ascratestops, prefs.ascratelast6m, prefs.descrate, SALINITY, SURFACE_MBAR);
	int gfl, gfh_last, nprev;
	while (scanf("%d %d %d", &gfl, &gfh_last, &nprev) == 3) {
		divelog.clear();
		std::vector<double> dd(nprev); std::vector<int> bb(nprev), gg(nprev);
		for (int i = 0; i < nprev; i++) scanf("%lf %d %d", &dd[i], &bb[i], &gg[i]);
		double si; double fd; scanf("%lf %lf", &si, &fd);
		timestamp_t t = 1000000000;
		printf("GF_low %d | prev:", gfl);
		for (int i = 0; i < nprev; i++) {
			int gl = gfl < 0 ? gg[i] : gfl;
			bool st; double sgf;
			auto d = plan_one(t, dd[i], bb[i] * 60, gl, gg[i], &st, &sgf);
			d->dcs[0].model = "logged copy of plan";   // treat as a logged dive in init_decompression
			d->duration.seconds = d->dcs[0].samples.back().time.seconds;
			d->dcs[0].duration = d->duration;
			timestamp_t end = t + d->duration.seconds;
			divelog.dives.record_dive(std::move(d));
			printf(" %gm/%dmin(GF%d%s, SGF %.3f)", dd[i], bb[i], gg[i], st ? ",STOP" : "", sgf);
			t = end + (timestamp_t)lrint((i + 1 < nprev && getenv("SS_SIB") ? atof(getenv("SS_SIB")) : si) * 60);
		}
		int gl = gfl < 0 ? gfh_last : gfl;
		if (getenv("SS_TISSUE")) {
			dive probe; probe.when = t; probe.surface_pressure.mbar = SURFACE_MBAR;
			deco_state ds0; divelog.dives.init_decompression(&ds0, &probe, true);
			printf(" | N2:");
			for (int c = 0; c < 16; c++) printf(" %.5f", ds0.tissue_n2_sat[c]);
		}
		// bisection on bottom time (s): largest with no stop
		int lo = (int)(fd * 1000) / prefs.descrate + 1, hi = 300 * 60;
		bool st;
		plan_one(t, fd, lo, gl, gfh_last, &st, nullptr);
		if (st) { printf(" | next %gm GF%d: stop even at %d s\n", fd, gfh_last, lo); continue; }
		plan_one(t, fd, hi, gl, gfh_last, &st, nullptr);
		if (!st) { printf(" | next %gm GF%d: no stop even at 300 min, out of range\n", fd, gfh_last); continue; }
		while (hi - lo > 1) {
			int mid = (lo + hi) / 2;
			plan_one(t, fd, mid, gl, gfh_last, &st, nullptr);
			if (st) hi = mid; else lo = mid;
		}
		double sgf; plan_one(t, fd, lo, gl, gfh_last, &st, &sgf);
		printf(" | SI %g min | next %gm GF%d/%d: NDL %.2f min (incl. descent), SGF at NDL %.3f\n", si, fd, gl, gfh_last, lo / 60.0, sgf);
	}
	return 0;
}
