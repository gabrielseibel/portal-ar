// Writes the world and a few seconds of real physics to a folder, for Art/blender/preview.py:  dump_world OUT_DIR
#include "UptownScenery.h"
#include <cstdio>
#include <cstdlib>
#include <string>
using namespace uptown;
static std::string dir;
static void save(const char* name, const Mesh& m) { FILE* f = std::fopen((dir + "/" + name + ".mesh").c_str(), "wb"); const int n[2] = {int(m.P.size()), int(m.I.size())}; std::fwrite(n, 4, 2, f); std::vector<float> a; for (int i = 0; i < n[0]; i++) for (double v : {m.P[i].x, m.P[i].y, m.P[i].z, m.U[i], m.V[i]}) a.push_back(float(v)); std::fwrite(a.data(), 4, a.size(), f); std::fwrite(m.C.data(), 4, m.C.size(), f); std::fwrite(m.I.data(), 4, m.I.size(), f); std::fclose(f); std::printf("%s %d verts %d tris\n", name, n[0], n[1] / 3); }
static void pose(FILE* f, const char* k, const V3& p, const Quat& q, double a = 0) { std::fprintf(f, "%s %.4f %.4f %.4f %.5f %.5f %.5f %.5f %.4f\n", k, p.x, p.y, p.z, q.w, q.x, q.y, q.z, a); }
static void frame(const char* name, const Sim& s) { FILE* f = std::fopen((dir + "/" + name + ".frame").c_str(), "w"); pose(f, s.job == Job::House ? "hauler" : "truck", s.p, s.q, s.steer); for (const Wheel& w : s.wheel) std::fprintf(f, "wheel %.4f %.3f\n", w.ground ? w.comp : 0.0, w.spin); for (const Thing& c : s.cows) pose(f, "cow", c.p, c.q); if (s.job == Job::House) pose(f, "house", s.house.p, s.house.q); for (const Thing& b : s.bales) pose(f, "bale", b.p, b.q); for (const Car& c : s.cars) pose(f, "car", c.p, c.q, c.colour); std::fclose(f); std::printf("%s: v %.1f km/h, weight %.2f, h %.1f\n", name, s.speed() * 3.6, s.weight(), s.world.heightOf(s.p)); }
int main(int argc, char** argv) {
	dir = argc > 1 ? argv[1] : "."; World w; Scenery s(w); save("ground", s.ground(-w.halfLen, w.halfLen, 500, -Pi, Pi, 500)); save("road", s.road()); save("lines", s.lines()); save("decktop", s.deckTop()); save("deckstone", s.deckStone()); save("cables", s.cables()); save("bridge", s.ropeBridge()); save("water", s.water());
	const auto P = s.props(); FILE* f = std::fopen((dir + "/props.txt").c_str(), "w"); int n[Prop::COUNT] = {}; for (const Prop& p : P) { n[p.kind]++; std::fprintf(f, "%d %.3f %.3f %.3f %.5f %.5f %.5f %.5f %.3f\n", p.kind, p.p.x, p.p.y, p.p.z, p.q.w, p.q.x, p.q.y, p.q.z, p.s); } std::fclose(f); for (int i = 0; i < Prop::COUNT; i++) std::printf("prop %d: %d\n", i, n[i]);
	{ Sim a; while (World::thetaOf(a.p) > -.35) a.step(1 / 60., a.autopilot(15, -1)); frame("drive", a); while (std::fabs(World::wrap(World::thetaOf(a.p) - World::CanyonTheta)) > .02) a.step(1 / 60., a.autopilot(12, -1)); frame("bridge", a); }
	{ // full speed against the spin past the UPTOWN barn: the moment the herd is highest
		Sim a; double t = argc > 2 ? std::atof(argv[2]) : .30; a.place(World::roadX(t) - 1.8, t, World::roadH(t) + .1, w.at(World::roadX(t - .02), t - .02, 0) - w.at(World::roadX(t), t, 0)); a.load(); a.v = a.fwd() * 34.5; double best = 0; Sim keep = a;
		for (int i = 0; World::thetaOf(a.p) > .02 && i < 200; i++) { a.step(1 / 60., Input{1, 0, 0, false}); double z = 0; for (auto& c : a.cows) z += a.q.inv(c.p - a.p).z / 6; if (z > best && z < 2.7) { best = z; keep = a; } }
		std::printf("float: herd %.2f m above the ground of the truck, air %.2f s, theta %.2f\n", best, keep.airTime, World::thetaOf(keep.p)); frame("float", keep); }
	{ Sim a; a.startJob(Job::House); while (a.airTime < .45) a.step(1 / 60., a.autopilot(8.5, -1)); frame("gap", a); while (a.job == Job::House && a.targetDistance() > 9) a.step(1 / 60., a.autopilot(8.5, -1)); frame("town", a); }
}
