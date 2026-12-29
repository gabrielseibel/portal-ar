// UPTOWN HAUL: world and physics, free of any engine type, so it can be tested with a plain C++ compiler (see Tests/).
//
// Everything is computed in the frame that turns with the cylinder. Nothing is scripted: the double weight, the floating
// cows and the useless brakes all come from two terms, centrifugal and Coriolis acceleration.
//
// Units: metres, seconds, kilograms. Right handed. X is the axis of the cylinder.
// theta = 0 is the farm, theta = Pi is Uptown. theta grows WITH the spin. "h" is height above the hull (towards the axis).
#pragma once
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4456 4457 4458 4459 4244 4267 4305)
#elif defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wshadow"
#endif
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace uptown {

constexpr double Pi = 3.14159265358979323846;

struct V3 {
	double x = 0, y = 0, z = 0;
	V3 operator+(const V3& o) const { return {x + o.x, y + o.y, z + o.z}; }
	V3 operator-(const V3& o) const { return {x - o.x, y - o.y, z - o.z}; }
	V3 operator-() const { return {-x, -y, -z}; }
	V3 operator*(double s) const { return {x * s, y * s, z * s}; }
	V3& operator+=(const V3& o) { x += o.x; y += o.y; z += o.z; return *this; }
	V3& operator-=(const V3& o) { x -= o.x; y -= o.y; z -= o.z; return *this; }
};
inline double dot(const V3& a, const V3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(const V3& a, const V3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline double len(const V3& a) { return std::sqrt(dot(a, a)); }
inline V3 norm(const V3& a) { const double l = len(a); return l > 1e-12 ? a * (1.0 / l) : V3{0, 0, 1}; }
inline double clampd(double v, double a, double b) { return v < a ? a : (v > b ? b : v); }
inline double mixd(double a, double b, double t) { return a + (b - a) * t; }
inline double smooth(double a, double b, double v) { const double t = clampd((v - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }

struct Quat {
	double x = 0, y = 0, z = 0, w = 1;
	Quat operator*(const Quat& b) const {
		return {w * b.x + x * b.w + y * b.z - z * b.y, w * b.y - x * b.z + y * b.w + z * b.x, w * b.z + x * b.y - y * b.x + z * b.w, w * b.w - x * b.x - y * b.y - z * b.z};
	}
	V3 rot(const V3& v) const { const V3 q{x, y, z}; const V3 t = cross(q, v) * 2.0; return v + t * w + cross(q, t); }
	V3 inv(const V3& v) const { const Quat c{-x, -y, -z, w}; return c.rot(v); }
	void normalize() { const double l = std::sqrt(x * x + y * y + z * z + w * w); x /= l; y /= l; z /= l; w /= l; }
	void integrate(const V3& omega, double dt) { const Quat d = Quat{omega.x, omega.y, omega.z, 0} * *this; x += d.x * dt * .5; y += d.y * dt * .5; z += d.z * dt * .5; w += d.w * dt * .5; normalize(); }
};
// rotation whose columns are forward (local X), left (local Y), up (local Z)
inline Quat basisQuat(const V3& f, const V3& l, const V3& u) {
	const double m00 = f.x, m10 = f.y, m20 = f.z, m01 = l.x, m11 = l.y, m21 = l.z, m02 = u.x, m12 = u.y, m22 = u.z, t = m00 + m11 + m22;
	Quat q;
	if (t > 0) { const double s = std::sqrt(t + 1) * 2; q = {(m21 - m12) / s, (m02 - m20) / s, (m10 - m01) / s, .25 * s}; }
	else if (m00 > m11 && m00 > m22) { const double s = std::sqrt(1 + m00 - m11 - m22) * 2; q = {.25 * s, (m01 + m10) / s, (m02 + m20) / s, (m21 - m12) / s}; }
	else if (m11 > m22) { const double s = std::sqrt(1 + m11 - m00 - m22) * 2; q = {(m01 + m10) / s, .25 * s, (m12 + m21) / s, (m02 - m20) / s}; }
	else { const double s = std::sqrt(1 + m22 - m00 - m11) * 2; q = {(m02 + m20) / s, (m12 + m21) / s, .25 * s, (m10 - m01) / s}; }
	q.normalize();
	return q;
}
inline Quat lookQuat(const V3& forward, const V3& up) { const V3 u = norm(up), l = norm(cross(u, forward)); return basisQuat(cross(l, u), l, u); }

// ------------------------------------------------------------------------------------------------ the world
struct World {
	double R = 160;            // radius of the cylinder
	double g = 7;              // weight when standing still on the ground
	double halfLen = 620;      // half the length
	double omega = std::sqrt(7.0 / 160.0);
	bool bridgeBroken = false;

	static constexpr double RoadHalf = 4.0, DeckHalf = 4.6, PadH = 2.5;
	static constexpr double CanyonTheta = -Pi / 2, BridgeSpan = 23.0;                                   // rope bridge: metres either side
	static constexpr double UpStart = .25, UpTurns = 2.5 * Pi, ApexR = 45.0, Gap = .40;                   // viaduct: from the depot up to the axis, a gap, and down to Uptown
	static constexpr double DownStart = -UpTurns - Gap, DownEnd = -5 * Pi, DownStop = -5 * Pi - .35, LandingDrop = .9;

	enum Layer { Ground = 0, Bridge = 1, Up = 2, Down = 3, Bed = 4 };

	static double hash(int i, int j, int k) { uint32_t h = uint32_t(i) * 374761393u + uint32_t(j) * 668265263u + uint32_t(k) * 1440670441u; h = (h ^ (h >> 13)) * 1274126177u; return double((h ^ (h >> 16)) & 0xffffffu) / 16777216.0; }
	static double noise(double x, double y, double z) {
		const double fx = std::floor(x), fy = std::floor(y), fz = std::floor(z); const int i = int(fx), j = int(fy), k = int(fz);
		auto s = [](double t) { return t * t * (3 - 2 * t); }; const double u = s(x - fx), v = s(y - fy), w = s(z - fz);
		auto L = [&](int c) { return mixd(mixd(hash(i, j, c), hash(i + 1, j, c), u), mixd(hash(i, j + 1, c), hash(i + 1, j + 1, c), u), v); };
		return mixd(L(k), L(k + 1), w);
	}
	static double wrap(double a) { a = std::fmod(a + Pi, 2 * Pi); if (a < 0) a += 2 * Pi; return a - Pi; }

	V3 up(double th) const { return {0, -std::sin(th), std::cos(th)}; }
	V3 along(double th) const { return {0, std::cos(th), std::sin(th)}; }                                 // direction of the spin
	V3 at(double x, double th, double h) const { const V3 u = up(th); const double r = R - h; return {x, -u.y * r, -u.z * r}; }
	static double thetaOf(const V3& p) { return std::atan2(p.y, -p.z); }
	double heightOf(const V3& p) const { return R - std::sqrt(p.y * p.y + p.z * p.z); }

	// noise that closes on itself round the cylinder
	double ring(double x, double th, double size, double seed) const { const V3 p = at(x, th, 0); return noise(p.x / size + seed, p.y / size + 40, p.z / size + 40); }

	static double roadX(double th) { return 14 * std::sin(2 * th) + 5 * std::sin(5 * th); }
	static double roadH(double th) { return PadH + 2.2 * std::sin(3 * th) + .9 * std::sin(7 * th); }
	double riverArc(double x) const { return CanyonTheta * R + 16 * std::sin(x / 70.0 + .07) + 7 * std::sin(x / 31.0 + .2); }

	static double ease(double s) { const double a = .15, k = 1 / (1 - a); s = clampd(s, 0, 1); if (s < a) return k * s * s / (2 * a); if (s > 1 - a) { const double q = 1 - s; return 1 - k * q * q / (2 * a); } return k * (s - a / 2); }
	static double apexH() { return 160.0 - ApexR; }
	// theta here is NOT wrapped: the viaducts go round more than once
	static double upX(double t) { return 40 + 40 * clampd(-t / UpTurns, 0, 1); }
	static double upH(double t) { return PadH + .05 + (apexH() - PadH) * ease(-t / UpTurns); }
	static double downX(double t) { return 80 + 40 * clampd((DownStart - t) / (DownStart - DownEnd), 0, 1); }
	static double downH(double t) { return PadH + .05 + (apexH() - LandingDrop - PadH) * ease(1 - (DownStart - t) / (DownStart - DownEnd)); }

	double terrain(double x, double th) const {
		th = wrap(th); const double arc = th * R;
		double h = 1 + 15 * (ring(x, th, 95, 3.1)) * ring(x, th, 41, 8.7) + 2.2 * ring(x, th, 17, 5.3);
		h += 26 * smooth(230, 600, std::fabs(x)) * ring(x, th, 60, 1.9);                                 // higher hills towards the ends
		const auto flat = [&](double cx, double ct, double ax, double aa) { const double dx = std::max(0.0, std::fabs(x - cx) - ax), da = std::max(0.0, std::fabs(wrap(th - ct)) * R - aa); return 1 - smooth(0, 34, std::sqrt(dx * dx + da * da)); };
		h = mixd(h, PadH - .02, std::max(flat(20, 0, 42, 46), flat(60, Pi, 78, 62)));                      // farm and town stand on level ground
		h = mixd(roadH(th) - .06, h, smooth(RoadHalf + 1.2, RoadHalf + 19, std::fabs(x - roadX(th))));
		for (int k = -3; k <= 1; k++) {                                                                      // ground stays below the viaducts
			const double t = th + 2 * Pi * k;
			if (t <= UpStart && t >= -UpTurns) h = std::min(h, std::max(upH(t) - .07, mixd(upH(t) - .07, h, smooth(DeckHalf + 1, DeckHalf + 10, std::fabs(x - upX(t))))));
			if (t <= DownStart && t >= DownStop) h = std::min(h, std::max(downH(t) - .07, mixd(downH(t) - .07, h, smooth(DeckHalf + 1, DeckHalf + 10, std::fabs(x - downX(t))))));
		}
		const double river = std::fabs(arc - riverArc(x)), rough = 2.6 * (ring(x, th, 6, 2.2) - .5) + 1.4 * (ring(x, th, 2.4, 9.2) - .5);
		return mixd(-15.5 + 1.2 * rough * .3, h, smooth(9.5, 16.5, river + rough));                          // the canyon
	}
	static constexpr double WaterH = -13.2;

	// height of one layer at a place, or -1e9 where it does not exist
	double layerH(int layer, double x, double th, int turn) const {
		switch (layer) {
		case Ground: return std::fabs(x - roadX(th)) < RoadHalf && std::fabs(wrap(th - CanyonTheta)) * R > BridgeSpan - .5 ? roadH(th) : terrain(x, th);
		case Bridge: return !bridgeBroken && std::fabs(wrap(th - CanyonTheta)) * R < BridgeSpan && std::fabs(x - roadX(th)) < 2.7 ? roadH(th) + .02 : -1e9;
		case Up: { const double t = wrap(th) + 2 * Pi * turn; return t <= UpStart && t >= -UpTurns && std::fabs(x - upX(t)) < DeckHalf ? upH(t) : -1e9; }
		case Down: { const double t = wrap(th) + 2 * Pi * turn; return t <= DownStart && t >= DownStop && std::fabs(x - downX(t)) < DeckHalf ? downH(t) : -1e9; }
		}
		return -1e9;
	}
	struct Hit { double h = -1e9; int layer = Ground; int turn = 0; V3 n; };
	// the highest surface that is not above `ref` (so you can also drive below the viaduct)
	Hit surface(const V3& p, double ref) const {
		const double th = thetaOf(p); Hit b; b.h = layerH(Ground, p.x, th, 0);
		const auto test = [&](int l, int k) { const double h = layerH(l, p.x, th, k); if (h > b.h && h <= ref) { b.h = h; b.layer = l; b.turn = k; } };
		test(Bridge, 0); for (int k = -3; k <= 1; k++) { test(Up, k); test(Down, k); }
		const double e = .25, r = R - b.h; const auto H = [&](double dx, double dt) { const double h = layerH(b.layer, p.x + dx, th + dt, b.turn); return h < -1e8 ? b.h : h; };
		const double sx = (H(e, 0) - H(-e, 0)) / (2 * e), st = (H(0, e / r) - H(0, -e / r)) / (2 * e);
		b.n = norm(up(th) - V3{1, 0, 0} * clampd(sx, -2.5, 2.5) - along(th) * clampd(st, -2.5, 2.5));
		return b;
	}
	// what a turning world does to anything that moves in it
	V3 inertial(const V3& p, const V3& v) const { const double w = omega; return V3{0, p.y, p.z} * (w * w) + V3{0, v.z, -v.y} * (2 * w); }
	// weight felt by something held at this distance from the axis while it moves with v, in units of g
	double weight(const V3& p, const V3& v) const { const double r = std::max(1.0, std::sqrt(p.y * p.y + p.z * p.z)), s = dot(v, along(thetaOf(p))) + omega * r; return s * s / r / g; }
	double floatSpeed(const V3& p) const { return omega * std::sqrt(p.y * p.y + p.z * p.z); }
};

// ------------------------------------------------------------------------------------------------ vehicles and things
struct Rig {                        // a truck. Local X forward, Y left, Z up, origin on the ground between the wheels
	double mass, front, rear, track, wheelR, rest, k, c, cg, power, force, steer, halfL, halfW, top, backL;
	double bedX0, bedX1, bedW, bedZ, railZ;
	double frontDrive;               // share of the engine that goes to the front wheels
};
inline Rig cattleTruck() { return {5000, 2.35, -1.75, .95, .52, .42, 80000, 8200, .95, 250000, 24000, .55, 3.35, 1.18, 2.5, -3.45, -3.25, 1.05, 1.02, 1.12, 2.35, 0}; }
inline Rig houseHauler() { return {17000, 6.2, -5.6, 1.12, .52, .42, 300000, 34000, 1.15, 900000, 80000, .50, 7.6, 1.45, 2.4, -7.6, -7.4, 3.0, 1.6, 1.15, 0, .5}; }

struct Wheel { double comp = 0, spin = 0, load = 0, slip = 0; bool ground = false; int layer = 0; V3 contact; };
struct Thing { V3 p, v; Quat q; V3 w; bool loose = false, lost = false; double seed = 0; };                // a cow, a bale, the house
struct Car { double th = 0, speed = 0, lane = 0, stun = 0; int colour = 0; V3 p; Quat q; };
struct Input { double throttle = 0, brake = 0, steer = 0; bool hand = false; };                           // throttle -1..1, steer +1 = left
enum class Job { Cows, House, Free };
struct Event { enum Kind { Thump, Moo, CowLost, BridgeCreak, BridgeBreak, Paid, Respawn, Crash, StrapSnap } kind; V3 p; double power; };

class Sim {
public:
	World world; Rig rig = cattleTruck(); Job job = Job::Cows; double time = 0, money = 0, lastPay = 0, houseHealth = 1;
	V3 p, v, w; Quat q; Wheel wheel[4]; double steer = 0, throttle = 0, airTime = 0, bridgeLoad = 0; bool scraping = false;
	std::vector<Thing> cows, bales; Thing house; std::vector<Car> cars; std::vector<Event> events;
	double respawnTimer = 0;

	Sim() { startJob(Job::Cows); }

	V3 fwd() const { return q.rot({1, 0, 0}); } V3 left() const { return q.rot({0, 1, 0}); } V3 upv() const { return q.rot({0, 0, 1}); }
	double speed() const { return dot(v, fwd()); }
	double weight() const { return world.weight(p, v); }
	int grounded() const { int n = 0; for (const Wheel& a : wheel) n += a.ground; return n; }
	int cowsAboard() const { int n = 0; for (const Thing& c : cows) n += !c.lost; return n; }
	V3 target() const { return job == Job::House ? world.at(World::downX(-5 * Pi), Pi, World::PadH) : world.at(World::roadX(Pi), Pi, World::PadH); }
	double targetDistance() const {                                                                        // metres left, along the ground
		const V3 t = target(); const double r = std::sqrt(p.y * p.y + p.z * p.z), a = std::fabs(World::wrap(World::thetaOf(t) - World::thetaOf(p))) * (r + world.R) * .5;
		return std::sqrt(a * a + (t.x - p.x) * (t.x - p.x) + std::pow(world.heightOf(p) - World::PadH, 2));
	}
	bool inTargetZone() const { return job != Job::Free && targetDistance() < 13; }

	void startJob(Job j) { job = j; rig = j == Job::House ? houseHauler() : cattleTruck(); if (j != Job::House) house.lost = true; spawn(); }

	void place(double x, double th, double h, const V3& dir) { p = world.at(x, th, h); q = lookQuat(dir, world.up(th)); v = w = V3{}; steer = 0; airTime = 0; respawnTimer = 0; for (Wheel& a : wheel) a = Wheel{}; }

	void spawn() {
		world.bridgeBroken = false; bridgeLoad = 0;
		if (job == Job::House) place(World::upX(.18), .18, World::PadH + .15, -world.along(.18));
		else { const double th = job == Job::Free ? Pi + .12 : 0; place(World::roadX(th) - 1.8, th, World::roadH(th) + .15, -world.along(th)); }
		load(); resetBales(); if (cars.empty()) for (int i = 0; i < 6; i++) { Car c; c.th = .9 + i * 1.02; c.speed = 9 + 1.7 * (i % 3); c.lane = 1.9; c.colour = i; cars.push_back(c); }
	}
	void load() {
		cows.clear();
		if (job == Job::House) { house = Thing{}; house.p = p + q.rot(houseRest()); house.q = q; houseHealth = 1; }
		else for (int i = 0; i < 6; i++) { Thing c; c.seed = i * .61803 - std::floor(i * .61803); c.p = p + q.rot({-2.45 + 1.0 * (i / 2) * 1.35, (i % 2 ? .5 : -.5), rig.bedZ + CowR}); c.q = q; cows.push_back(c); }
	}
	V3 houseRest() const { return {-2.6, 0, rig.bedZ}; }

	void step(double dt, const Input& in) { const int n = std::max(1, int(std::ceil(dt * 240 - 1e-9))); for (int i = 0; i < n; i++) sub(dt / n, in); }
	void respawn(bool pay = true) { events.push_back({Event::Respawn, p, 1}); if (pay && job != Job::Free) money -= 500; spawn(); }

	// Drives by itself: used by the automatic test and by the demo mode of the game. cruise in m/s, dir -1 = against the spin
	Input autopilot(double cruise, int dir) const {
		Input in; const double th = World::thetaOf(p), h = world.heightOf(p), r = world.R - h, look = 7 + std::fabs(speed()) * .55, a = th + dir * look / r; double x = World::roadX(a) + dir * 1.8; const bool stop = inTargetZone();
		if (std::fabs(World::wrap(a - World::CanyonTheta)) * world.R < World::BridgeSpan + 14) x = World::roadX(a);
		if (job == Job::House) { double best = 1e9; for (int k = -3; k <= 1; k++) for (int l = 0; l < 2; l++) { const double t = World::wrap(th) + 2 * Pi * k, hh = l ? World::downH(t) : World::upH(t); const bool ok = l ? t <= World::DownStart + .5 && t >= World::DownStop : t <= World::UpStart && t >= -World::UpTurns - .3; if (ok && std::fabs(hh - h) < best) { best = std::fabs(hh - h); const double t2 = t + dir * look / r; x = l || t2 < -World::UpTurns ? World::downX(std::min(t2, World::DownStart)) : World::upX(t2); } } }
		const V3 goal = q.inv(world.at(x, a, h) - p); in.steer = clampd(std::atan2(2 * (rig.front - rig.rear) * goal.y, goal.x * goal.x + goal.y * goal.y) / maxSteer(), -1, 1);
		const double left = targetDistance(), want = stop ? 0 : std::min(cruise, std::sqrt(2 * 1.3 * std::max(0.0, left - 6)) + .8), e = want - speed(); if (e > 0) in.throttle = clampd(e * .6, 0, 1); else in.brake = clampd(-e * .35, 0, 1);
		return in;
	}
	double maxSteer() const { return rig.steer / (1 + std::fabs(speed()) * .055); }

private:
	static constexpr double CowR = .48, BaleR = .85, Mu = .95, RailPull = 2.2;
	double crashQuiet = 0, creakQuiet = 0, upside = 0;

	void resetBales() { bales.clear(); const double t0 = World::CanyonTheta - .36; for (int i = 0; i < 7; i++) { Thing b; const double x = World::roadX(t0) + 6.6 + i * 1.95 - 1.5; b.p = world.at(x, t0 - i * .004, 0); const double th = World::thetaOf(b.p); b.p = world.at(x, th, world.surface(b.p, 1e9).h + BaleR); b.q = lookQuat(world.along(th), world.up(th)); bales.push_back(b); } }
	V3 pointVel(const V3& at) const { return v + cross(w, at - com()); }
	V3 com() const { return p + q.rot({0, 0, rig.cg}); }

	void sub(double dt, const Input& in) {
		time += dt; crashQuiet -= dt; creakQuiet -= dt;
		throttle += (clampd(in.throttle, -1, 1) - throttle) * std::min(1.0, dt * 7); steer += (clampd(in.steer, -1, 1) * maxSteer() - steer) * std::min(1.0, dt * 6);
		const V3 F = fwd(), U = upv(), C = com(); V3 force = world.inertial(C, v) * rig.mass, torque; double onBridge = 0; scraping = false;
		const V3 I{rig.mass * (rig.halfW * rig.halfW + 1.2) * .45, rig.mass * rig.halfL * rig.halfL * .36, rig.mass * rig.halfL * rig.halfL * .38};
		const auto push = [&](const V3& f, const V3& where) { force += f; torque += cross(where - C, f); };
		int onGround = 0;
		for (int i = 0; i < 4; i++) {
			Wheel& a = wheel[i]; const bool front = i < 2; const V3 mount = p + q.rot({front ? rig.front : rig.rear, i % 2 ? -rig.track : rig.track, rig.rest + .06});
			const World::Hit s = world.surface(mount, world.heightOf(mount) + .7); const double cosu = std::max(.25, dot(s.n, U)), d = (world.heightOf(mount) - s.h) * dot(s.n, world.up(World::thetaOf(mount))) / cosu;   // distance to the ground along the leg
			a.comp = clampd(rig.rest + .06 - d + .10, 0, .6); a.ground = a.comp > 0 && dot(s.n, U) > .2; a.load = 0; a.slip = 0; a.layer = s.layer;
			// The viaduct has a steel rail and the hauler a magnet: it holds the truck, not the house. Over the gap there is no rail.
			if (job == Job::House && (s.layer == World::Up || s.layer == World::Down) && d < rig.rest + 3.5) push(s.n * (-RailPull * rig.mass * .25), mount);
			if (!a.ground) { a.comp = 0; a.spin += throttle * 40 * dt * (front ? .1 : 1); continue; }
			onGround++; a.contact = mount - U * d; const V3 vc = pointVel(a.contact); const double vn = dot(vc, s.n);
			double N = rig.k * a.comp + (a.comp > .32 ? rig.k * 5 * (a.comp - .32) : 0) - rig.c * clampd(vn, -6, 6); N = std::max(0.0, N); a.load = N; if (a.comp > .27) scraping = true; if (s.layer == World::Bridge) onBridge += N;
			V3 f = F; if (front) { const double c = std::cos(steer), z = std::sin(steer); f = F * c + left() * z; } f = norm(f - s.n * dot(f, s.n)); const V3 l = cross(s.n, f);
			const double vf = dot(vc, f), vl = dot(vc, l), grip = Mu * N;
			double drive = 0; const double share = front ? rig.frontDrive : 1 - rig.frontDrive; if (share > 0) { const double pw = rig.power * .5 * share / std::max(3.0, std::fabs(vf)); drive = throttle * std::min(rig.force * .5 * share, pw) * (throttle < 0 ? (vf > .5 ? 1.0 : (vf < -7 ? 0 : .5)) : 1); }
			const double br = (in.brake * .30 + (in.hand && !front ? .5 : 0)) * rig.mass * world.g, rollR = .085 * N, hold = std::fabs(throttle) < .05 ? .02 * N : 0;
			double fx = drive - clampd(vf * rig.mass * 6, -1, 1) * std::min(br + rollR + hold, std::fabs(vf) * rig.mass * .25 / dt * .5), fy = -clampd(vl * rig.mass * 9, -grip * 1.0, grip * 1.0); fy = clampd(fy, -std::fabs(vl) * rig.mass * .25 / dt * .5, std::fabs(vl) * rig.mass * .25 / dt * .5);
			const double tot = std::hypot(fx, fy); if (tot > grip) { a.slip = clampd((tot - grip) / (grip + 200), 0, 1); fx *= grip / tot; fy *= grip / tot; }     // light wheels have no grip: brakes and engine do nothing
			push(s.n * N + f * fx + l * fy, a.contact); a.spin += (a.slip > .3 && std::fabs(drive) > br ? throttle * 45 : vf / rig.wheelR) * dt;
		}
		airTime = onGround ? 0 : airTime + dt;
		{   // the body itself: corners hit the ground
			for (int i = 0; i < 8; i++) { const V3 c = p + q.rot({i & 1 ? rig.halfL : rig.backL, i & 2 ? rig.halfW : -rig.halfW, i & 4 ? rig.top : .42}); const World::Hit s = world.surface(c, world.heightOf(c) + .9); const double pen = s.h - world.heightOf(c); if (pen <= 0) continue; const V3 vc = pointVel(c); const double vn = dot(vc, s.n); const double N = std::max(0.0, rig.mass * (90 * std::min(pen, .5) - 7 * vn) * .5); const V3 t = vc - s.n * vn; push(s.n * N - norm(t) * (len(t) > .05 ? .45 * N : 0), c); if (-vn > 2.5) crash(c, -vn); }
		}
		force -= v * (1.4 * len(v) * rig.mass / 5000);
		if (!onGround) torque += (cross(U, world.up(World::thetaOf(p))) * 5.0 - (w - F * dot(w, F)) * 1.6 - F * (dot(w, F) * 2.2) + U * (steer * 1.2)) * (rig.mass * 2.2);   // a little help in the air
		v += force * (dt / rig.mass); { V3 t = q.inv(torque); t = {t.x / I.x, t.y / I.y, t.z / I.z}; w += q.rot(t) * dt; } w = w * (1 - .35 * dt);
		const V3 c2 = C + v * dt; q.integrate(w, dt); p = c2 - q.rot({0, 0, rig.cg});

		bridgeLoad += (onBridge - bridgeLoad) * std::min(1.0, dt * 3.5); const double cap = 5000 * world.g * .92;
		if (!world.bridgeBroken) { if (bridgeLoad > cap * .80 && creakQuiet < 0) { creakQuiet = 1.1; events.push_back({Event::BridgeCreak, p, bridgeLoad / cap}); } if (bridgeLoad > cap) { world.bridgeBroken = true; events.push_back({Event::BridgeBreak, p, 1}); } }

		for (Thing& b : bales) { ball(b, BaleR, dt, .5); const V3 l = q.inv(b.p - p), n{clampd(l.x, rig.backL, rig.halfL), clampd(l.y, -rig.halfW, rig.halfW), clampd(l.z, .3, rig.top)}; const V3 d = l - n; const double e = len(d); if (e < BaleR && e > 1e-6) { const V3 nw = q.rot(d * (1 / e)); const double rel = dot(b.v - pointVel(b.p), nw); b.p += nw * (BaleR - e); if (rel < 0) { b.v -= nw * (rel * 1.15); v += nw * (rel * 300 / rig.mass * 1.15); if (rel < -2) crash(b.p, -rel); } } }
		for (size_t i = 0; i < bales.size(); i++) for (size_t j = i + 1; j < bales.size(); j++) apart(bales[i], bales[j], BaleR * 2);
		if (job == Job::House) stepHouse(dt); else stepCows(dt);
		for (Car& c : cars) stepCar(c, dt);

		upside = dot(upv(), world.up(World::thetaOf(p))) < .15 && len(v) < 3 ? upside + dt : 0;
		if (respawnTimer > 0) { respawnTimer -= dt; if (respawnTimer <= 0) respawn(); } else if (world.heightOf(p) < -9.5 || upside > 2.5 || std::fabs(p.x) > world.halfLen - 15) respawnTimer = 1.6;
		if (inTargetZone() && std::fabs(speed()) < .8 && onGround >= 3) deliver();
	}
	void deliver() {
		if (job == Job::Cows) { lastPay = cowsAboard() * 800; money += lastPay; events.push_back({Event::Paid, p, lastPay}); startJob(Job::House); }
		else { lastPay = std::round(500000 * houseHealth / 100) * 100; money += lastPay; events.push_back({Event::Paid, p, lastPay}); startJob(Job::Free); }
	}
	void crash(const V3& at, double power) { if (crashQuiet > 0) return; crashQuiet = .35; events.push_back({Event::Crash, at, power}); }

	void ball(Thing& b, double r, double dt, double mu) {                                                   // anything loose in the world
		b.v += world.inertial(b.p, b.v) * dt; b.v = b.v * (1 - .04 * dt); b.p += b.v * dt; const World::Hit s = world.surface(b.p, world.heightOf(b.p) + r); const double pen = s.h + r - world.heightOf(b.p);
		if (pen > 0) { b.p += s.n * pen; const double vn = dot(b.v, s.n); if (vn < 0) b.v -= s.n * (vn * 1.25); V3 t = b.v - s.n * dot(b.v, s.n); const double l = len(t); if (l > 1e-6) b.v -= t * std::min(1.0, mu * world.g * dt / l); b.w = cross(s.n, t) * (1 / r); }
		if (len(b.w) > 1e-6) b.q.integrate(b.w, dt);
	}
	void apart(Thing& a, Thing& b, double d) { const V3 e = b.p - a.p; const double l = len(e); if (l >= d || l < 1e-6) return; const V3 n = e * (1 / l); const double pen = (d - l) * .5; a.p -= n * pen; b.p += n * pen; const double rel = dot(b.v - a.v, n); if (rel < 0) { a.v += n * (rel * .55); b.v -= n * (rel * .55); } }

	void stepCows(double dt) {
		const Quat home = q;
		for (Thing& c : cows) {
			if (c.loose) { ball(c, CowR, dt, .7); if (!c.lost && len(c.p - p) > 7) { c.lost = true; events.push_back({Event::CowLost, c.p, 1}); } const V3 l = q.inv(c.p - p); if (!c.lost && inBed(l) && l.z < rig.railZ) c.loose = false; continue; }
			c.v += world.inertial(c.p, c.v) * dt; c.p += c.v * dt; V3 l = q.inv(c.p - p); const V3 vb = pointVel(c.p); V3 rv = q.inv(c.v - vb); bool touch = false;
			if (l.z < rig.bedZ + CowR) { l.z = rig.bedZ + CowR; if (rv.z < -1.2) events.push_back({Event::Thump, c.p, -rv.z}); rv.z = std::max(0.0, -rv.z * .12); const double s = std::hypot(rv.x, rv.y), f = s > 1e-6 ? std::max(0.0, 1 - 9.0 * dt / s) : 0; rv.x *= f; rv.y *= f; touch = true;
				if (weight() < .16) rv.z = std::max(rv.z, .35 + .4 * c.seed); }        // hooves that find no weight push the cow off the floor
			if (l.z < rig.railZ) {                                                                             // stakes on all sides
				const double x0 = rig.bedX0 + .85, x1 = rig.bedX1 - .75, yy = rig.bedW - .42;
				if (l.x < x0) { l.x = x0; rv.x = std::max(rv.x, -rv.x * .2); } if (l.x > x1) { l.x = x1; rv.x = std::min(rv.x, -rv.x * .2); }
				if (std::fabs(l.y) > yy) { const double g2 = l.y > 0 ? 1 : -1; l.y = g2 * yy; if (rv.y * g2 > 0) rv.y *= -.2; }
			} else if (!inBed(l)) { c.loose = true; events.push_back({Event::Moo, c.p, 1}); }
			c.p = p + q.rot(l); c.v = pointVel(c.p) + q.rot(rv);
			if (touch) { Quat t = home; const double d = t.x * c.q.x + t.y * c.q.y + t.z * c.q.z + t.w * c.q.w, s = d < 0 ? -1 : 1, k = std::min(1.0, dt * 6); c.q = {mixd(c.q.x, t.x * s, k), mixd(c.q.y, t.y * s, k), mixd(c.q.z, t.z * s, k), mixd(c.q.w, t.w * s, k)}; c.q.normalize(); c.w = w; }
			else { c.w += q.rot(V3{c.seed - .5, .6 - c.seed, .3 * (c.seed - .4)}) * (.8 * dt); c.q.integrate(c.w, dt); }
		}
		for (size_t i = 0; i < cows.size(); i++) for (size_t j = i + 1; j < cows.size(); j++) apart(cows[i], cows[j], CowR * 2 - .02);
	}
	bool inBed(const V3& l) const { return l.x > rig.bedX0 - .1 && l.x < rig.bedX1 + .1 && std::fabs(l.y) < rig.bedW + .25; }

	void stepHouse(double dt) {
		Thing& h = house; h.v += world.inertial(h.p, h.v) * dt; h.p += h.v * dt; const V3 rest = houseRest(); V3 l = q.inv(h.p - p), rv = q.inv(h.v - pointVel(h.p));
		if (l.z < rest.z) { if (rv.z < -.9) { events.push_back({Event::Thump, h.p, -rv.z * 2}); houseHealth = std::max(.1, houseHealth - .02 * (-rv.z - .9)); } l.z = rest.z; rv.z = std::max(0.0, -rv.z * .1); const double f = std::max(0.0, 1 - 6 * dt); rv.x *= f; rv.y *= f; l.x += (rest.x - l.x) * dt * .8; l.y += (rest.y - l.y) * dt * .8; }
		const V3 d = l - rest; const double e = len(d); if (e > 1.1) { const V3 n = d * (1 / e); rv -= n * ((e - 1.1) * 60 * dt + std::max(0.0, dot(rv, n)) * 5 * dt); }                    // the orange straps
		rv.x *= 1 - .8 * dt; rv.y *= 1 - .8 * dt; h.p = p + q.rot(l); h.v = pointVel(h.p) + q.rot(rv);
		const Quat tilt{-d.y * .035, d.x * .035, 0, 1}; h.q = q * tilt; h.q.normalize();
	}
	void stepCar(Car& c, double dt) {                                                                         // oncoming traffic, drives with the spin
		c.stun -= dt; const double toBridge = World::wrap(World::CanyonTheta - c.th) * world.R, me = std::fabs(World::wrap(World::thetaOf(p) - World::CanyonTheta)) * world.R;
		const bool gap = toBridge > World::BridgeSpan + 6 && toBridge < World::BridgeSpan + 16 && (world.bridgeBroken || me < World::BridgeSpan + 55);      // one lane: they let the truck pass const double r = world.R - World::roadH(c.th);
		if (c.stun < 0 && !gap) { c.th = World::wrap(c.th + c.speed / (world.R - World::roadH(c.th)) * dt); }
		const double e = .01, x = World::roadX(c.th) + c.lane * (std::fabs(World::wrap(c.th - World::CanyonTheta)) * world.R < World::BridgeSpan + 10 ? .3 : 1);
		c.p = world.at(x, c.th, World::roadH(c.th)); c.q = lookQuat(world.at(World::roadX(c.th + e), c.th + e, World::roadH(c.th + e)) - world.at(World::roadX(c.th - e), c.th - e, World::roadH(c.th - e)), world.up(c.th));
		const V3 l = q.inv(c.p + world.up(c.th) * .7 - p); if (l.x > rig.backL - 1.9 && l.x < rig.halfL + 1.9 && std::fabs(l.y) < rig.halfW + .75 && l.z > -.9 && l.z < 2.2) {
			const V3 n = norm(p + upv() - c.p); const double rel = dot(v - world.along(c.th) * (c.stun < 0 ? c.speed : 0), n); if (rel < 0) { v -= n * (rel * .7); if (rel < -1.5) crash(c.p, -rel); } p += n * (.8 * dt); c.th = World::wrap(c.th - dot(n, world.along(c.th)) * 6 * dt / world.R); c.stun = .6; }
	}
};
} // namespace uptown
#ifdef _MSC_VER
#pragma warning(pop)
#elif defined(__clang__)
#pragma clang diagnostic pop
#endif
