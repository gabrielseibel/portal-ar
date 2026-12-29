// The look of the place, engine free like UptownSim.h: ground, road, viaducts, rope bridge, river and the position of every tree and house.
// Unreal draws it (UptownWorld.cpp), Blender renders the same data for previews (Art/blender/preview.py).
#pragma once
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4456 4457 4458 4459 4244 4267 4305)
#elif defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wshadow"
#endif
#include "UptownSim.h"

namespace uptown {

struct Mesh {                                         // counter-clockwise from outside, right handed
	std::vector<V3> P, N; std::vector<double> U, V; std::vector<float> C; std::vector<int> I;                // C = r g b (linear) and a mask
	int add(const V3& p, const V3& n, double u, double v, double r = 1, double g = 1, double b = 1, double a = 0) { P.push_back(p); N.push_back(n); U.push_back(u); V.push_back(v); C.push_back(float(r)); C.push_back(float(g)); C.push_back(float(b)); C.push_back(float(a)); return int(P.size()) - 1; }
	void tri(int a, int b, int c) { I.push_back(a); I.push_back(b); I.push_back(c); }
	// a b c d counter-clockwise seen from outside; texture in metres
	void quad(const V3& a, const V3& b, const V3& c, const V3& d, double r = 1, double g = 1, double bl = 1, double u0 = 0, double v0 = 0) {
		const V3 n = norm(cross(b - a, d - a)); const double w = len(b - a), h = len(d - a);
		const int i = add(a, n, u0, v0, r, g, bl); add(b, n, u0 + w, v0, r, g, bl); add(c, n, u0 + w, v0 + h, r, g, bl); add(d, n, u0, v0 + h, r, g, bl); tri(i, i + 1, i + 2); tri(i, i + 2, i + 3);
	}
	void box(const V3& c, const V3& x, const V3& y, const V3& z, double r = 1, double g = 1, double b = 1) {        // x y z = half axes, right handed
		const V3 q[8] = {c - x - y - z, c + x - y - z, c + x + y - z, c - x + y - z, c - x - y + z, c + x - y + z, c + x + y + z, c - x + y + z};
		static const int f[6][4] = {{0, 3, 2, 1}, {4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}}; for (const auto& s : f) quad(q[s[0]], q[s[1]], q[s[2]], q[s[3]], r, g, b);
	}
	void tube(const V3& a, const V3& b, double ra, double rb, int n = 6) {
		const V3 d = norm(b - a), s = norm(cross(d, std::fabs(d.x) < .9 ? V3{1, 0, 0} : V3{0, 1, 0})), t = cross(d, s); const int i0 = int(P.size()); const double L = len(b - a);
		for (int i = 0; i <= n; i++) { const double q = 2 * Pi * i / n; const V3 e = s * std::cos(q) + t * std::sin(q); add(a + e * ra, e, q * ra, 0); add(b + e * rb, e, q * ra, L); }
		for (int i = 0; i < n; i++) { const int k = i0 + i * 2; tri(k, k + 2, k + 3); tri(k, k + 3, k + 1); }
	}
};

struct Prop { enum Kind { TreeA, TreeB, Bush, Grass, Rock, HouseA, HouseB, HouseC, Church, Barn, Fence, Hay, Tower, Pole, Wanted, Farmhouse, COUNT } kind; V3 p; Quat q; double s; };

class Scenery {
public:
	const World& W; explicit Scenery(const World& w) : W(w) {}

	static double hash(int a, int b) { return World::hash(a, b, 77); }
	struct Field { int id; double edge; };                                       // which field, and metres to its hedge
	Field field(double x, double th) const {
		constexpr int N = 15; const double ca = 2 * Pi * W.R / N, cx = 58; const double a = (World::wrap(th) + Pi) * W.R / ca, b = x / cx + 50; const int i = int(std::floor(a)), j = int(std::floor(b)); double d1 = 1e9, d2 = 1e9; int id = 0;
		for (int u = -1; u <= 1; u++) for (int v = -1; v <= 1; v++) { const int ii = ((i + u) % N + N) % N, jj = j + v; const double px = i + u + .15 + .7 * hash(ii, jj), py = jj + .15 + .7 * hash(jj + 500, ii), d = std::hypot((px - a) * ca, (py - b) * cx); if (d < d1) { d2 = d1; d1 = d; id = ii * 1000 + jj; } else if (d < d2) d2 = d; }
		return {id, (d2 - d1) * .5};
	}
	bool inTown(double x, double th) const { return std::fabs(World::wrap(th - Pi)) * W.R < 74 && x > -46 && x < 146; }
	double river(double x, double th) const { return std::fabs(World::wrap(th) * W.R - W.riverArc(x)); }
	double viaduct(double x, double th, double maxH) const {                       // metres to the nearest low piece of viaduct
		double d = 1e9; for (int k = -3; k <= 1; k++) { const double t = World::wrap(th) + 2 * Pi * k; if (t <= World::UpStart + .1 && t >= -World::UpTurns && World::upH(t) < maxH) d = std::min(d, std::fabs(x - World::upX(t))); if (t <= World::DownStart && t >= World::DownStop - .1 && World::downH(t) < maxH) d = std::min(d, std::fabs(x - World::downX(t))); } return d;
	}
	bool free(double x, double th, double r) const { return std::fabs(x - World::roadX(th)) > 5.6 + r && river(x, th) > 21 + r && viaduct(x, th, 16) > 6.5 + r; }

	void colour(double x, double th, double slope, double* c) const {
		static const double F[8][3] = {{.070, .115, .026}, {.095, .130, .034}, {.250, .185, .062}, {.330, .240, .085}, {.048, .088, .024}, {.135, .090, .048}, {.150, .160, .045}, {.085, .105, .030}};
		const Field f = field(x, th); const int k = int(hash(f.id, 3) * 7.999); const double n = W.ring(x, th, 9, 4.4) * .5 + W.ring(x, th, 28, 6.6) * .5, m = .72 + .56 * n; double q[3] = {F[k][0] * m, F[k][1] * m, F[k][2] * m};
		const auto lay = [&](double r, double g, double b, double a) { q[0] = mixd(q[0], r, a); q[1] = mixd(q[1], g, a); q[2] = mixd(q[2], b, a); };
		lay(.055, .085, .022, 1 - smooth(1.5, 4.5, f.edge)); lay(.085, .115, .032, 1 - smooth(6, 15, std::fabs(x - World::roadX(th)) + 6 * n)); lay(.17, .135, .085, .8 * (1 - smooth(4.0, 5.8, std::fabs(x - World::roadX(th)) + n)));
		if (inTown(x, th)) lay(.10, .115, .045, .7);
		const double rv = river(x, th), rock = std::max(1 - smooth(14, 20, rv + 6 * (n - .5)), smooth(.75, 1.15, slope)); lay(.255, .235, .200, rock); lay(.10, .10, .085, 1 - smooth(6, 11, rv)); c[0] = q[0]; c[1] = q[1]; c[2] = q[2]; c[3] = rock;
	}
	// one piece of ground, x0..x1 by th0..th1
	Mesh ground(double x0, double x1, int nx, double th0, double th1, int nt) const {
		Mesh m; for (int j = 0; j <= nt; j++) for (int i = 0; i <= nx; i++) {
			const double x = mixd(x0, x1, double(i) / nx), t = mixd(th0, th1, double(j) / nt), h = W.terrain(x, t), e = .6, r = W.R - h; const double sx = (W.terrain(x + e, t) - W.terrain(x - e, t)) / (2 * e), st = (W.terrain(x, t + e / r) - W.terrain(x, t - e / r)) / (2 * e);
			double c[4]; colour(x, t, std::hypot(sx, st), c); m.add(W.at(x, t, h), norm(W.up(t) - V3{1, 0, 0} * sx - W.along(t) * st), x, t * W.R, c[0], c[1], c[2], c[3]);
		}
		const int s = nx + 1; for (int j = 0; j < nt; j++) for (int i = 0; i < nx; i++) { const int a = j * s + i; m.tri(a, a + 1, a + s + 1); m.tri(a, a + s + 1, a + s); } return m;
	}
	V3 onRoad(double t, double off, double lift = 0) const { const double r = W.R - World::roadH(t), e = .002; const V3 c = W.at(World::roadX(t), t, World::roadH(t) + lift), d = norm(W.at(World::roadX(t + e), t + e, World::roadH(t + e)) - W.at(World::roadX(t - e), t - e, World::roadH(t - e))); (void)r; return c + norm(cross(d, W.up(t))) * off; }   // off > 0 = right when driving with the spin
	bool isBridge(double t, double margin = 0) const { return std::fabs(World::wrap(t - World::CanyonTheta)) * W.R < World::BridgeSpan - .5 + margin; }

	template <class F> static void ribbon(Mesh& m, double t0, double t1, int n, int across, F at, const World& W) {  // F(t, k) -> place, k = 0..across from left to right when t grows
		const int i0 = int(m.P.size()); for (int j = 0; j <= n; j++) { const double t = mixd(t0, t1, double(j) / n); for (int k = 0; k <= across; k++) { const V3 p = at(t, double(k) / across); m.add(p, W.up(t), 8.0 * k / across, std::fabs(t) * W.R); } }
		const int s = across + 1; for (int j = 0; j < n; j++) for (int k = 0; k < across; k++) { const int a = i0 + j * s + k; m.tri(a, a + 1, a + s + 1); m.tri(a, a + s + 1, a + s); }
	}
	Mesh road() const { Mesh m; const double b = (World::BridgeSpan - .5) / W.R; ribbon(m, World::CanyonTheta + b, World::CanyonTheta + 2 * Pi - b, 760, 8, [&](double t, double k) { const double o = (k - .5) * 8; return onRoad(t, o, .035 - .05 * (o / 4) * (o / 4)); }, W); return m; }
	Mesh lines() const {                                                               // paint: dashes in the middle, thin worn lines at the edges
		Mesh m; const int N = 670; for (int i = 0; i < N; i++) { const double d = 2 * Pi / N, t = -Pi + i * d; if (isBridge(t, 3)) continue; const auto strip = [&](double o, double w, double part) { for (int k = 0; k < 2; k++) { const double a = t + d * part * k / 2, b = t + d * part * (k + 1) / 2; const auto L = [&](double off) { return .045 - .05 * off * off / 16; }; m.quad(onRoad(a, o - w, L(o)), onRoad(a, o + w, L(o)), onRoad(b, o + w, L(o)), onRoad(b, o - w, L(o))); } };
			if (i % 6 < 2) { strip(0, .06, 1); }
			if (hash(i, 5) > .06) { strip(-3.6, .05, 1); }
			if (hash(i, 6) > .06) { strip(3.6, .05, 1); } }
		return m;
	}
	V3 onDeck(bool down, double t, double off, double lift) const { const double e = .003; const auto c = [&](double s) { return down ? W.at(World::downX(s), s, World::downH(s)) : W.at(World::upX(s), s, World::upH(s)); }; const V3 d = norm(c(t + e) - c(t - e)), r = norm(cross(d, W.up(t))); return c(t) + r * off + norm(cross(r, d)) * lift; }
	Mesh deckTop() const { Mesh m; for (int d = 0; d < 2; d++) ribbon(m, d ? World::DownStop : -World::UpTurns, d ? World::DownStart : World::UpStart, 620, 4, [&](double t, double k) { return onDeck(d, t, (k - .5) * 8.6, .0); }, W); return m; }
	Mesh deckStone() const {                                                          // slab, parapets, arches, piers
		Mesh m; for (int d = 0; d < 2; d++) { const double a = d ? World::DownStop : -World::UpTurns, b = d ? World::DownStart : World::UpStart; double t = a;
			while (t < b - 1e-6) { const double h = d ? World::downH(t) : World::upH(t), r = W.R - h, span = std::min(18.0 / r, b - t); const int n = 10; const bool high = h > 9;
				for (int s = -1; s <= 1; s += 2) for (int i = 0; i < n; i++) { const double t0 = t + span * i / n, t1 = t + span * (i + 1) / n; const auto dip = [&](double q) { if (!high) return -1.0; const double z = std::fabs(q * 2 - 1) / .84; return z >= 1 ? -9.2 : -1.3 - 7.6 * (1 - std::sqrt(std::max(0.0, 1 - z * z))); }; const double d0 = dip(double(i) / n), d1 = dip(double(i + 1) / n); const auto D = [&](double tt, double o, double l) { return onDeck(d, tt, o * s, l); };
					const auto Q = [&](const V3& p0, const V3& p1, const V3& p2, const V3& p3, double v0) { const double c = .86 + .2 * hash(int(t * 977) + i, s + 3); if (s > 0) m.quad(p0, p1, p2, p3, c, c, c, t0 * r, v0); else m.quad(p1, p0, p3, p2, c, c, c, t0 * r, v0); };
					Q(D(t0, 4.75, d0), D(t1, 4.75, d1), D(t1, 4.75, .75), D(t0, 4.75, .75), d0); Q(D(t1, 4.3, 0), D(t0, 4.3, 0), D(t0, 4.3, .75), D(t1, 4.3, .75), 0); Q(D(t0, 4.75, .75), D(t1, 4.75, .75), D(t1, 4.3, .75), D(t0, 4.3, .75), 0);
					if (s > 0) m.quad(D(t1, 4.75, d1), D(t0, 4.75, d0), D(t0, -4.75, d0), D(t1, -4.75, d1), .7, .7, .7, t0 * r, 0); }
				if (high) { const double th = World::wrap(t), g = W.terrain(d ? World::downX(t) : World::upX(t), th), foot = h - g; if (foot < 48) { const V3 c0 = onDeck(d, t, 0, -9), dn = -W.up(t); const double L = foot - 8; const V3 al = W.along(t) * 1.5, c = c0 + dn * (L * .5); m.box(c, V3{1, 0, 0} * 4.75, al, W.up(t) * (L * .5), .92, .92, .92); } }
				t += span; }
			const double te = d ? b : a, sg = d ? -1 : 1; for (int i = 0; i < 14; i++) for (int s = 0; s < 2; s++) { const bool y = (i + s) % 2; const double o = -4.7 + i * 9.4 / 14, o2 = o + 9.4 / 14; const double l0 = -1.2 + s * .6, l1 = l0 + .6; const double tt = te + sg * -.0006; const V3 A = onDeck(d, tt, o, l0), B = onDeck(d, tt, o2, l0), C = onDeck(d, tt, o2, l1), D = onDeck(d, tt, o, l1); const double r = y ? .75 : .02, g = y ? .45 : .02, bl = y ? .02 : .02; if (d) m.quad(B, A, D, C, r, g, bl); else m.quad(A, B, C, D, r, g, bl); } }
		return m;
	}
	Mesh cables() const { Mesh m; for (int d = 0; d < 2; d++) { const double a = d ? World::DownStop : -World::UpTurns, b = d ? World::DownStart : World::UpStart; double t = a; while (t < b) { const double h = d ? World::downH(t) : World::upH(t); if (h > 45) for (int s = -1; s <= 1; s += 2) { const V3 p = onDeck(d, t, 4.9 * s, -.6); m.tube(p, V3{p.x, 0, 0}, .07, .07, 5); } t += 18.0 / (W.R - h); } } return m; }
	Mesh ropeBridge() const {
		Mesh m; const double L = World::BridgeSpan / W.R, c = World::CanyonTheta; const int N = 92; const auto sag = [](double q) { return 3.6 * std::pow(std::fabs(q), 2) + .95; };
		for (int i = 0; i < N; i++) { const double q = (i + .5) / N * 2 - 1, t = c + q * L; const double k = .75 + .5 * hash(i, 9); const V3 u = W.up(t), f = W.along(t), s = cross(f, u), p = onRoad(t, (hash(i, 8) - .5) * .25, -.05); m.box(p, s * (2.65 + .12 * hash(i, 7)), f * .215, u * .055, .30 * k, .20 * k, .115 * k); }
		for (int s = -1; s <= 1; s += 2) { for (int i = 0; i < 46; i++) { const double q0 = i / 46.0 * 2 - 1, q1 = (i + 1) / 46.0 * 2 - 1; const V3 a = onRoad(c + q0 * L, 2.75 * s, sag(q0)), b = onRoad(c + q1 * L, 2.75 * s, sag(q1)); m.tube(a, b, .075, .075, 6); m.tube(a, onRoad(c + q0 * L, 2.7 * s, -.05), .022, .022, 4); m.tube(onRoad(c + q0 * L, 2.75 * s, sag(q0) * .5), onRoad(c + q1 * L, 2.75 * s, sag(q1) * .5), .03, .03, 4); m.tube(onRoad(c + q0 * L, 2.1 * s, -.16), onRoad(c + q1 * L, 2.1 * s, -.16), .06, .06, 5); }
			for (int e = -1; e <= 1; e += 2) { const double t = c + e * (L + .3 / W.R); m.tube(onRoad(t, 2.9 * s, -1.5), onRoad(t, 2.75 * s, 5.0), .20, .15, 8); m.tube(onRoad(t, 2.75 * s, 4.5), onRoad(c + e * (L + 9 / W.R), 5.0 * s, -.4), .06, .06, 5); } }
		for (int e = -1; e <= 1; e += 2) { const double t = c + e * (L + .3 / W.R); m.tube(onRoad(t, -3.2, 4.75), onRoad(t, 3.2, 4.75), .12, .12, 7); }
		const size_t n = m.C.size() / 4; for (size_t i = 92 * 24; i < n; i++) { m.C[i * 4] = .24f; m.C[i * 4 + 1] = .165f; m.C[i * 4 + 2] = .095f; } return m;
	}
	Mesh water() const { Mesh m; const int N = 420; const double L = W.halfLen; for (int i = 0; i <= N; i++) { const double x = -L + 2 * L * i / N; for (int k = 0; k <= 4; k++) { const double t = (W.riverArc(x) + (k - 2) * 7) / W.R; m.add(W.at(x, t, World::WaterH), W.up(t), x, (k - 2) * 7.0); } } for (int i = 0; i < N; i++) for (int k = 0; k < 4; k++) { const int a = i * 5 + k; m.tri(a, a + 5, a + 6); m.tri(a, a + 6, a + 1); } return m; }

	std::vector<Prop> props() const {
		std::vector<Prop> out; uint32_t seed = 12345; const auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return double(seed >> 8) / 16777216.0; };
		const auto put = [&](Prop::Kind k, double x, double th, double yaw, double s, double sink = 0) { const V3 u = W.up(th), f = V3{1, 0, 0} * std::cos(yaw) + cross(u, {1, 0, 0}) * std::sin(yaw); out.push_back({k, W.at(x, th, W.terrain(x, th) - sink), lookQuat(f, u), s}); };          // yaw 0 = along the axis
		// Uptown: rows along the axis, facing their street; the church on the square beside the road
		put(Prop::Church, World::roadX(Pi) + 25, Pi - .02, -Pi / 2, 1);
		for (int row = -3; row <= 3; row++) for (int i = 0; i < 17; i++) { const double x = -42 + i * 11.2 + (hash(row + 9, i) - .5) * 1.6, th = Pi + (row * 20 + (row >= 0 ? 9 : 5)) / W.R; if (!free(x, th, 6.5) || std::fabs(x - (World::roadX(Pi) + 25)) < 17) { if (std::fabs(row) < 2) continue; } if (!free(x, th, 6.5) || (std::fabs(x - 120) < 26 && std::fabs(World::wrap(th - Pi)) * W.R < 26)) continue; const int k = int(hash(i, row + 40) * 2.999); put(Prop::Kind(Prop::HouseA + k), x, th, (row & 1 ? Pi / 2 : -Pi / 2) + (hash(i, row) - .5) * .06, .92 + .2 * hash(i + 3, row)); }
		put(Prop::Wanted, 120 - 8.2, Pi + 7.5 / W.R, Pi / 2 + .12, 1);
		// the farm
		put(Prop::Barn, World::roadX(.07) + 17.5, .05, 0, 1); put(Prop::Barn, -27, -.13, Pi / 2, .8); put(Prop::Farmhouse, 23, -.19, Pi, 1); put(Prop::Tower, 14, .16, 0, 1); put(Prop::Tower, -22, .05, 0, .8);
		for (int i = 0; i < 13; i++) { const double x = -14 - rnd() * 22, t = .08 + rnd() * .16; if (free(x, t, 1)) put(Prop::Hay, x, t, rnd() * 6, 1); }
		// hamlets
		for (int v = 0; v < 34; v++) { const double cx = (rnd() - .5) * 1000, ct = (rnd() - .5) * 2 * Pi; const int n = 3 + int(rnd() * 7); for (int i = 0; i < n; i++) { const double x = cx + (rnd() - .5) * 60, t = ct + (rnd() - .5) * 60 / W.R; if (free(x, t, 7) && !inTown(x, t) && std::fabs(World::wrap(t)) * W.R + std::fabs(x) > 80) { bool ok = true; for (const Prop& o : out) if (o.kind >= Prop::HouseA && o.kind <= Prop::Barn && len(o.p - W.at(x, t, 2)) < 14) ok = false; if (ok) put(rnd() < .2 ? Prop::Barn : Prop::Kind(Prop::HouseA + int(rnd() * 2.99)), x, t, rnd() * 6.28, .9 + rnd() * .25, .15); } } }
		const size_t built = out.size(); const auto open = [&](double x, double t, double r) { if (!free(x, t, r)) return false; const V3 p = W.at(x, t, 2); for (size_t i = 0; i < built; i++) if (out[i].kind != Prop::Hay && len(out[i].p - p) < 9 + r) return false; return true; };
		// hedges between fields, woods where the noise says so, single trees near the road
		for (int i = 0; i < 90000; i++) { const double x = (rnd() - .5) * 2 * (W.halfLen - 15), t = (rnd() - .5) * 2 * Pi; const Field f = field(x, t); const double wood = W.ring(x, t, 52, 12.5); const bool hedge = f.edge < 1.6, w = wood > .67; if (!hedge && !(w && rnd() < .16) && rnd() > .006) continue; const bool tree = w ? rnd() < .85 : rnd() < .30; if (!open(x, t, tree ? 3.4 : 1)) continue; if (inTown(x, t) && rnd() < .6) continue; const double far = std::fabs(x) > 260 ? .55 : 1; if (rnd() > far) continue; if (tree) put(rnd() < .62 ? Prop::TreeA : Prop::TreeB, x, t, rnd() * 6.28, .65 + .6 * rnd(), .15); else put(Prop::Bush, x, t, rnd() * 6.28, .7 + rnd() * .8, .1); }
		for (int i = 0; i < 260000; i++) { const double x = (rnd() - .5) * 2 * (W.halfLen - 15), t = (rnd() - .5) * 2 * Pi; if (field(x, t).edge > .8 || inTown(x, t) || !open(x, t, 1)) continue; put(Prop::Bush, x, t, rnd() * 6.28, .8 + .7 * rnd()); }        // and the hedges close up
		for (int i = 0; i < 46000; i++) { const double t = (rnd() - .5) * 2 * Pi, o = 4.5 + 17 * rnd() * rnd(), x = World::roadX(t) + (rnd() < .5 ? -o : o); if (isBridge(t, 1) || river(x, t) < 17 || viaduct(x, t, 9) < 5.3) continue; put(Prop::Grass, x, t, rnd() * 6.28, .55 + .9 * rnd(), .02); }
		for (int i = 0; i < 9000; i++) { const double x = (rnd() - .5) * 2 * (W.halfLen - 20) * (rnd() < .5 ? .3 : 1), a = 9 + rnd() * 12, t = (W.riverArc(x) + (rnd() < .5 ? -a : a)) / W.R; if (rnd() < .82 || std::fabs(x - World::roadX(t)) < 6.5) continue; put(rnd() < .75 ? Prop::Rock : Prop::Bush, x, t, rnd() * 6.28, .35 + 1.6 * rnd() * rnd(), .2); }
		for (int i = 0; i < 335; i++) { const double t = -Pi + i * 2 * Pi / 335; for (int s = -1; s <= 1; s += 2) { const double x = World::roadX(t) + s * 8.4; if (hash(i / 9, s + 2) < .42 || isBridge(t, 7) || river(x, t) < 24 || viaduct(x, t, 9) < 7 || inTown(x, t)) continue; const double e = .004, yaw = std::atan2(2 * e * W.R, World::roadX(t + e) - World::roadX(t - e)); put(Prop::Fence, x, t, yaw + (hash(i, 1) - .5) * .05, 1); } }
		for (int i = 0; i < 28; i++) { const double t = -Pi + (i + .5) * 2 * Pi / 28, x = World::roadX(t) - 10.5; if (free(x, t, .5)) put(Prop::Pole, x, t, Pi / 2, 1); }
		return out;
	}
};
} // namespace uptown
#ifdef _MSC_VER
#pragma warning(pop)
#elif defined(__clang__)
#pragma clang diagnostic pop
#endif
