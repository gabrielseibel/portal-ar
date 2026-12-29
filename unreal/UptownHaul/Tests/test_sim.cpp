// g++ -std=c++17 -O2 -I../Source/UptownHaul test_sim.cpp -o test_sim && ./test_sim
#include "UptownSim.h"
#include <cstdio>
#include <cstring>
using namespace uptown;
static int bad = 0;
#define CHECK(c, ...) do { const bool ok_ = (c); if (!ok_) bad++; std::printf("%s  ", ok_ ? "ok  " : "FAIL"); std::printf(__VA_ARGS__); std::printf("\n"); } while (0)

struct Run { double t = 0, minW = 9, maxW = 0, maxV = 0, air = 0, minBed = 9; int cows = 0, respawns = 0, crashes = 0; bool done = false; double maxStrap = 0; };
static Run drive(Sim& s, double cruise, int dir, double limit, bool verbose = false) {
	Run r; const Job j = s.job; double next = 0;
	while (r.t < limit && s.job == j) {
		r.cows = s.cowsAboard(); s.events.clear(); s.step(1 / 60.0, s.autopilot(cruise, dir)); r.t += 1 / 60.0;
		r.minW = std::min(r.minW, s.weight()); r.maxW = std::max(r.maxW, s.weight()); r.maxV = std::max(r.maxV, s.speed()); r.air = std::max(r.air, s.airTime);
		for (auto& e : s.events) { r.respawns += e.kind == Event::Respawn; r.crashes += e.kind == Event::Crash; }
		if (s.job == Job::House && !s.house.lost) r.maxStrap = std::max(r.maxStrap, len(s.q.inv(s.house.p - s.p) - s.houseRest()));
		if (verbose && r.t > next) { next += (s.job == Job::House && r.t > 80) ? 1 : 8; std::printf("     t%5.1f th%6.2f h%6.1f x%6.1f v%5.1f W%5.2f gr%d cows%d dist%5.0f\n", r.t, World::thetaOf(s.p), s.world.heightOf(s.p), s.p.x, s.speed(), s.weight(), s.grounded(), s.cowsAboard(), s.targetDistance()); }
	}
	r.done = s.job != j; return r;
}
int main(int argc, char** argv) {
	const bool vb = argc > 1 && !std::strcmp(argv[1], "-v"); World W;
	{   // physics of the place, against the formulas
		const V3 p = W.at(0, 0, 0), t = W.along(0); const double rim = W.floatSpeed(p);
		CHECK(std::fabs(W.weight(p, {}) - 1) < 1e-9, "standing still weighs 1 g");
		CHECK(std::fabs(W.weight(p, t * (rim * (std::sqrt(2.) - 1))) - 2) < 1e-9, "with the spin at %.0f km/h: double weight", rim * (std::sqrt(2.) - 1) * 3.6);
		CHECK(W.weight(p, t * -rim) < 1e-9, "against the spin at %.0f km/h: no weight", rim * 3.6);
		V3 a = W.at(5, .7, 60), v{1, -4, 6}; const V3 a0 = a, i0 = v + cross({W.omega, 0, 0}, a); const double dt = 1e-4; for (int i = 0; i < 20000; i++) { v += W.inertial(a, v) * dt; a += v * dt; }
		const V3 e = a0 + i0 * 2.0; const double c = std::cos(-W.omega * 2), s = std::sin(-W.omega * 2); const V3 expect{e.x, e.y * c - e.z * s, e.y * s + e.z * c};
		CHECK(len(a - expect) < .02, "free flight is a straight line seen from outside (error %.4f m)", len(a - expect));
	}
	{   double jump = 0; for (double th = -Pi; th < Pi; th += .002) for (double x = -500; x < 500; x += 83) jump = std::max(jump, std::fabs(W.terrain(x, th) - W.terrain(x, th + 2 * Pi))); CHECK(jump < 1e-6, "the land closes round the cylinder");
		double over = -9; for (double t = World::UpStart; t > -World::UpTurns; t -= .004) over = std::max(over, W.terrain(World::upX(t), t) - World::upH(t)); for (double t = World::DownStart; t > World::DownStop; t -= .004) over = std::max(over, W.terrain(World::downX(t), t) - World::downH(t)); CHECK(over < 0, "no ground pokes through the viaducts"); }
	{   Sim s; for (int i = 0; i < 180; i++) s.step(1 / 60., Input{}); CHECK(std::fabs(s.speed()) < .3 && s.grounded() == 4 && s.cowsAboard() == 6, "parked truck stands still on 4 wheels (v %.3f, comp %.2f)", s.speed(), s.wheel[0].comp); }
	const auto show = [](const Run& r) { std::printf("      %.0f s, top %.0f km/h, weight %.2f..%.2f, longest flight %.1f s, %d cows, %d respawns, %d hits\n", r.t, r.maxV * 3.6, r.minW, r.maxW, r.air, r.cows, r.respawns, r.crashes); };
	{   Sim s; Run r = drive(s, 12, -1, 200, vb); show(r); CHECK(r.done && !r.respawns && r.cows >= 5, "careful driver, against the spin over the rope bridge: delivered"); }
	{   Sim s; const V3 d = s.world.along(0); s.q = lookQuat(d, s.world.up(0)); s.p.x = World::roadX(0) + 1.8; s.load(); Run r = drive(s, 30, 1, 200, vb); show(r); CHECK(r.done && !r.respawns && r.maxW > 1.8, "with the spin, flat out: delivered, heavy"); }
	{   Sim s; Run r = drive(s, 40, -1, 60, vb); show(r); CHECK(r.minW < .25, "flat out against the spin: under a quarter of the weight"); CHECK(r.cows < 6 || r.respawns || r.crashes || r.air > 1, "and it has a price"); }
	{   Sim s; s.place(World::roadX(World::CanyonTheta - .3), World::CanyonTheta - .3, World::roadH(World::CanyonTheta - .3) + .1, s.world.along(World::CanyonTheta)); s.load(); bool broke = false; for (int i = 0; i < 900 && !broke; i++) { s.step(1 / 60., s.autopilot(9, 1)); broke = s.world.bridgeBroken; } CHECK(broke, "crossing the rope bridge the heavy way breaks it"); }
	{   const auto stop = [](double v0) { Sim s; const double th = -.5; s.place(World::roadX(th) - 1.8, th, World::roadH(th) + .02, -s.world.along(th)); s.load(); s.v = s.fwd() * v0; Input b; b.brake = 1; double t = 0; while (s.speed() > v0 - 4 && t < 20) { s.step(1 / 60., b); t += 1 / 60.; } return t; }; const double slow = stop(10), fast = stop(29); CHECK(fast > slow * 2.5, "losing 4 m/s by braking takes %.1f s at 36 km/h, %.1f s at 104 km/h", slow, fast); }
	for (double c : {7., 8.5, 10.}) { Sim s; s.startJob(Job::House); Run r = drive(s, c, -1, 400, vb); show(r); std::printf("      house: health %.2f, straps stretched to %.2f m\n", s.houseHealth, r.maxStrap); CHECK(r.done && !r.respawns, "house over the gap at %.0f km/h: delivered, paid $%.0f", c * 3.6, s.lastPay); }
	std::printf(bad ? "\n%d FAILED\n" : "\nall good\n", bad); return bad != 0;
}
