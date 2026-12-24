// SPDX-License-Identifier: GPL-3.0-or-later
// The room of the Mixer's Stage ("Space"): its maths, shared by the sound (al_stage.h, the engine's devices in
// engine/core/dev_stage.h) and by the app's picture of the room, so the echoes the app draws are the echoes that sound.
// No state, no audio: sizes, materials, how long each room rings, and where the echoes of a sound come from.
//
// The methods are the published ones (docs/stage-space.md has the reading list):
//   - a box room and its mirror sources: Allen and Berkley, "Image method for efficiently simulating small-room acoustics" (1979);
//   - how long it rings: Eyring's formula with the air's own absorption (ISO 9613-1 at 20 degrees C, 50 % humidity);
//   - when single echoes turn into a tail: Lindau, Kosanke and Weinzierl's mixing time, 20 V/S + 12 ms (2012);
//   - how loud the tail is against the direct sound: the diffuse field of a room, 16 pi r^2 / A.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace al { namespace stage {

constexpr double kSpeed = 343.0;        // metres a second
constexpr double kEar = 1.2;            // the listener's ears above the floor, metres
constexpr int kOct = 6;                 // the octave bands the materials are known in: 125, 250, 500, 1000, 2000, 4000 Hz
constexpr int kMaxOrder = 3;            // echoes that met up to three walls are placed one by one
constexpr int kMaxImages = 62;          // how many that is in a box
constexpr double kMinDist = 0.3;        // a sound is never nearer to the ears than this
constexpr double kPi = 3.14159265358979323846;

// How much of the sound a surface swallows per octave band (0..1), and how much of the rest it scatters (mid and high sound)
struct Material { const char* id; const char* name; float a[kOct]; float scat; };

// the four materials a room's walls can be made of (the picture offers these)
inline const Material* wallMaterials(int& n) {
    static const Material M[] = {
        {"wood",     "Wood",     {0.27f, 0.23f, 0.22f, 0.15f, 0.10f, 0.07f}, 0.35f},   // wooden lining on battens
        {"concrete", "Concrete", {0.02f, 0.03f, 0.03f, 0.03f, 0.04f, 0.07f}, 0.25f},   // rough concrete
        {"curtains", "Curtains", {0.14f, 0.35f, 0.55f, 0.72f, 0.70f, 0.65f}, 0.50f},   // heavy curtains, draped
        {"glass",    "Glass",    {0.18f, 0.06f, 0.04f, 0.03f, 0.02f, 0.02f}, 0.20f},   // large panes in frames
    };
    n = 4; return M;
}
// floors and ceilings: each room has its own (a room made of one material alone does not sound like a room)
enum Surface { sCarpet, sWoodFloor, sTreated, sPlaster, sSeats, sCrowd, sStoneFloor, sVault, sWorkshop, sGround, sSky, sSurfaces };
inline const Material& surface(int i) {
    static const Material M[sSurfaces] = {
        {"carpet",    "Carpet",            {0.08f, 0.24f, 0.57f, 0.69f, 0.71f, 0.73f}, 0.35f},
        {"woodfloor", "Wooden floor",      {0.15f, 0.11f, 0.10f, 0.07f, 0.06f, 0.07f}, 0.35f},
        {"treated",   "Treated ceiling",   {0.30f, 0.45f, 0.60f, 0.70f, 0.70f, 0.65f}, 0.40f},
        {"plaster",   "Plaster",           {0.14f, 0.10f, 0.06f, 0.05f, 0.04f, 0.03f}, 0.20f},
        {"seats",     "Seats with people", {0.26f, 0.36f, 0.46f, 0.52f, 0.50f, 0.44f}, 0.65f},   // six tenths of the floor taken
        {"crowd",     "Dance floor",       {0.13f, 0.20f, 0.30f, 0.36f, 0.36f, 0.33f}, 0.60f},   // people on six tenths of it
        {"stone",     "Stone and benches", {0.18f, 0.16f, 0.16f, 0.18f, 0.20f, 0.22f}, 0.45f},
        {"vault",     "Stone vault",       {0.06f, 0.06f, 0.06f, 0.07f, 0.08f, 0.09f}, 0.40f},
        {"workshop",  "Pipes and beams",   {0.15f, 0.20f, 0.25f, 0.30f, 0.30f, 0.30f}, 0.55f},
        {"ground",    "Ground",            {0.11f, 0.26f, 0.60f, 0.69f, 0.92f, 0.99f}, 0.60f},
        {"sky",       "Sky",               {1, 1, 1, 1, 1, 1}, 0},
    };
    return M[i < 0 || i >= sSurfaces ? sPlaster : i];
}

// The rooms. Sizes in metres (left to right, back to front, floor to ceiling); the listener stands in the middle.
// things: what stands in the room (people, furniture, gear) as a share of the floor that swallows sound like an open window.
// mixDb: a trim of how much room is heard, on top of the physics (0 everywhere today: measured 2 m in front of the listener
// the tail sits 12 to 18 dB under the direct sound in every room, the bigger and longer the room the lower).
struct RoomDef { const char* id; const char* name; float w, d, h; int floor, ceil; float things; float mixDb; bool open; };
inline const RoomDef* rooms(int& n) {
    static const RoomDef R[] = {
        {"booth",  "Booth",    5,  5,  2.6f, sCarpet,     sTreated,  0.10f,  0.0f, false},
        {"studio", "Studio",   8,  9,  3.2f, sWoodFloor,  sTreated,  0.08f,  0.0f, false},
        {"club",   "Club",    12, 14,  4.0f, sCrowd,      sWorkshop, 0.05f,  0.0f, false},
        {"hall",   "Hall",    18, 24, 11.0f, sSeats,      sPlaster,  0.03f,  0.0f, false},
        {"church", "Church",  14, 30, 16.0f, sStoneFloor, sVault,    0.04f,  0.0f, false},
        {"open",   "Open air", 40, 40, 30.0f, sGround,    sSky,      0.0f,   0.0f, true},
    };
    n = 6; return R;
}
inline int roomIndex(const char* id) { int n; const RoomDef* R = rooms(n); for (int i = 0; i < n; i++) if (!std::strcmp(R[i].id, id)) return i; return 1; }
inline int wallIndex(const char* id) { int n; const Material* M = wallMaterials(n); for (int i = 0; i < n; i++) if (!std::strcmp(M[i].id, id)) return i; return 0; }

// Where a sound is, as an automation lane keeps it: 0..1 per axis. Left/right and front/back: the middle of the lane is the
// listener, and the lane is finer near them (a small room uses a good part of it, the open air its whole length);
// up/down: 0 is the floor. Metres from the listener's ears (x to the right, y to the front, z up).
constexpr double kLaneReach = 20, kLaneUp = 16;
inline double laneToMetres(int axis, double n) {
    n = n < 0 ? 0 : n > 1 ? 1 : n;
    if (axis == 2) return -kEar + kLaneUp * n * n;
    const double u = 2 * n - 1; return kLaneReach * u * std::fabs(u);
}
inline double metresToLane(int axis, double m) {
    if (axis == 2) { const double q = (m + kEar) / kLaneUp; return q <= 0 ? 0 : q >= 1 ? 1 : std::sqrt(q); }
    const double u = std::sqrt(std::min(1.0, std::fabs(m) / kLaneReach)); return 0.5 + (m < 0 ? -0.5 : 0.5) * u;
}

// the air's own absorption in dB a metre at the octave bands (ISO 9613-1, 20 degrees C, 50 % relative humidity), and at the
// three bands the sound is worked in: low (around 180 Hz), mid (around 1 kHz), high (around 6 kHz)
constexpr double kAirOct[kOct] = {0.00044, 0.00131, 0.00273, 0.00466, 0.00986, 0.0294};
constexpr double kAir8k = 0.104;
constexpr double kAir3[3] = {0.0009, 0.0058, 0.055};
// where the three bands meet: two first-order low passes (the same pair shapes an echo, a wall, the air and the tail's decay)
constexpr double kF1 = 400.0, kF2 = 3200.0;
// how much longer than the mids (500 Hz and 1 kHz) the lows (125 and 250 Hz) may ring
constexpr double kBassMax = 1.25;

struct Vec { double x = 0, y = 0, z = 0; };
inline double dot(const Vec& a, const Vec& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline double len(const Vec& a) { return std::sqrt(dot(a, a)); }

// One echo: the sound's mirror picture behind the walls it met. Walls: 0 left, 1 right, 2 back, 3 front, 4 floor, 5 ceiling.
struct Image {
    Vec at;                 // where the echo seems to come from, in metres from the listener's ears (x right, y front, z up)
    double dist = 0;        // how far that is
    int order = 0;          // how many walls it met
    uint8_t hit[6] = {};    // how often each
    int8_t flip[3] = {1, 1, 1};   // the direction it left the sound in, against the direction it arrives from (per axis)
};

struct Room {
    int room = 1, wall = 0;
    double w = 8, d = 9, h = 3.2;
    bool open = false;
    // the ears in the room, counted from the middle of the floor. A little off the exact middle: in the exact middle of a box
    // the echoes from left and right arrive together and colour the sound instead of widening it (no real room is that even).
    Vec ear;
    float alpha[6][kOct] = {};       // per wall and octave band
    float scat[6] = {};
    double V = 0, S = 0, mfp = 0;    // volume, surface, mean free path (4 V / S)
    double t60[kOct + 1] = {};       // seconds per octave band, and at 8 kHz
    double tMix = 0.03;              // seconds: from here on the echoes are a tail
    double tail = 1;                 // the user's tail length (1 = the room's own)
    double mixDb = 0;
    // per wall and working band: how much of an echo's pressure comes back, and how much of that is scattered
    float refl[6][3] = {}, sc3[6][3] = {};
    // the tail's decay as its filters play it: the walls' part as 1 / seconds at low, mid, high (see fitDecay)
    double dec3[3] = {2, 2, 2};
    double tMid() const { return tAt(1000); }

    static double band3(const float* a, int b) { return b == 0 ? (a[0] + a[1]) * 0.5 : b == 1 ? (a[2] + a[3] + a[4]) / 3.0 : a[5]; }

    // size: 0.5..2 scales the room's three sides; tailLen: 0.5..2 scales how long it rings
    void make(int roomI, int wallI, double size = 1, double tailLen = 1) {
        int nr, nw; const RoomDef* RD = rooms(nr); const Material* WM = wallMaterials(nw);
        room = std::max(0, std::min(nr - 1, roomI)); wall = std::max(0, std::min(nw - 1, wallI));
        const RoomDef& rd = RD[room]; const Material& wm = WM[wall];
        size = std::max(0.5, std::min(2.0, size)); tail = std::max(0.25, std::min(4.0, tailLen));
        w = rd.w * size; d = rd.d * size; h = rd.h * size; open = rd.open; mixDb = rd.mixDb;
        ear.x = open ? 0 : 0.027 * w; ear.y = open ? 0 : -0.041 * d; ear.z = kEar;
        for (int i = 0; i < 6; i++) {
            const Material& m = i == 4 ? surface(rd.floor) : i == 5 ? surface(rd.ceil) : wm;
            for (int b = 0; b < kOct; b++) alpha[i][b] = open && i != 4 ? 1.f : m.a[b];
            scat[i] = open && i != 4 ? 0.f : m.scat;
        }
        V = w * d * h; const double area[6] = {d * h, d * h, w * h, w * h, w * d, w * d};
        S = 2 * (w * d + w * h + d * h); mfp = 4 * V / S;
        tMix = (20.0 * V / S + 12.0) * 0.001;
        for (int b = 0; b <= kOct; b++) {
            const int bb = std::min(b, kOct - 1);
            double A = rd.things * w * d;   // what stands in the room
            for (int i = 0; i < 6; i++) A += area[i] * alpha[i][bb];
            const double am = std::min(0.98, A / S), air = (b == kOct ? kAir8k : kAirOct[b]) / 4.343;
            t60[b] = open ? 0 : tail * 0.161 * V / (-S * std::log(1 - am) + 4 * air * V);
        }
        // The lows never ring much longer than the mids. By the wall tables alone, curtains or bare concrete would let 125 Hz
        // boom two to three times as long as the mids (they hardly take any bass). A room music is made in has people,
        // furniture and bass traps that do; the halls known for a warm sound ring 1.1 to 1.25 times as long in the bass.
        { const double top = kBassMax * 0.5 * (t60[2] + t60[3]); t60[0] = std::min(t60[0], top); t60[1] = std::min(t60[1], top); }
        for (int i = 0; i < 6; i++) for (int b = 0; b < 3; b++) {
            const double a = std::min(1.0, band3(alpha[i], b));
            refl[i][b] = (float)std::sqrt(1 - a);
            sc3[i][b] = scat[i] * (b == 0 ? 0.15f : b == 1 ? 0.8f : 1.0f);   // long waves do not see a rough wall
        }
        fitDecay();
    }

    // The tail's decay in two parts, as in a room. The air: its loss grows with the square of the frequency, which is
    // what one gentle low pass per delay line does (airRate). The walls and what stands in the room: two first-order
    // slopes, 1/T(f) = m + (l - m) / (1 + (f/f1)^2) + (h - m) (f/f2)^2 / (1 + (f/f2)^2), fitted to the bands by least
    // squares on the relative error. Below 125 Hz the room is taken to ring as it does at 125 Hz.
    static double airRate(double f) { const double r8 = kAir8k * kSpeed / 60.0, q = f / 8000.0; return r8 * (q < 1 ? q * q : 2 * q - 1); }   // 1 / seconds
    void fitDecay() {
        if (open) { dec3[0] = dec3[1] = dec3[2] = 20; return; }
        static const double F[kOct + 1] = {62.5, 125, 250, 500, 1000, 2000, 4000};
        double M[3][3] = {}, y[3] = {};
        for (int b = 0; b < kOct + 1; b++) {
            const double T = t60[b == 0 ? 0 : b - 1], wgt = T * T * (b == 0 ? 2.0 : 1.0);
            const double a1 = 1 / (1 + (F[b] / kF1) * (F[b] / kF1)), q = (F[b] / kF2) * (F[b] / kF2), a2 = q / (1 + q);
            const double c[3] = {a1, 1 - a1 - a2, a2}, t = std::max(1 / 40.0, 1 / T - airRate(F[b]));
            for (int i = 0; i < 3; i++) { y[i] += wgt * c[i] * t; for (int j = 0; j < 3; j++) M[i][j] += wgt * c[i] * c[j]; }
        }
        // 3 x 3 by Cramer's rule
        auto det = [](double m[3][3]) { return m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]); };
        const double D = det(M);
        for (int k = 0; k < 3; k++) {
            double T[3][3]; for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) T[i][j] = j == k ? y[i] : M[i][j];
            dec3[k] = std::max(1.0 / 40.0, det(T) / D);
        }
    }
    // how long the fitted tail rings at f Hz (seconds)
    double tAt(double f) const {
        const double a1 = 1 / (1 + (f / kF1) * (f / kF1)), q = (f / kF2) * (f / kF2), a2 = q / (1 + q);
        return 1 / (dec3[1] + (dec3[0] - dec3[1]) * a1 + (dec3[2] - dec3[1]) * a2 + airRate(f));
    }

    // a sound's place, as the picture gives it (metres from the ears), kept inside the room and off the listener's head
    Vec inside(Vec p) const {
        const double m = 0.15;
        p.x = std::max(-w / 2 + m - ear.x, std::min(w / 2 - m - ear.x, p.x));
        p.y = std::max(-d / 2 + m - ear.y, std::min(d / 2 - m - ear.y, p.y));
        p.z = std::max(m - ear.z, std::min(h - m - ear.z, p.z));
        const double r = len(p);
        if (r < kMinDist) { if (r < 1e-6) { p.x = 0; p.y = kMinDist; p.z = 0; } else { const double k = kMinDist / r; p.x *= k; p.y *= k; p.z *= k; } }
        return p;
    }

    // The echoes of a sound at p (metres from the ears, already inside()): its mirror pictures up to maxOrder walls.
    // Returns how many were written (at most kMaxImages); the direct sound is not among them.
    int images(const Vec& p, int maxOrder, Image* out) const {
        int n = 0;
        if (open) {   // only the ground answers
            Image& im = out[n++]; im = Image();
            im.at = {p.x, p.y, -2 * ear.z - p.z}; im.dist = len(im.at); im.order = 1; im.hit[4] = 1; im.flip[2] = -1;
            return n;
        }
        maxOrder = std::max(1, std::min(kMaxOrder, maxOrder));
        const double side[3] = {w, d, h}, lo[3] = {-w / 2 - ear.x, -d / 2 - ear.y, -ear.z}, s[3] = {p.x, p.y, p.z};
        for (int nx = -maxOrder; nx <= maxOrder; nx++) for (int px = 0; px < 2; px++) {
            const int ox = std::abs(nx - px) + std::abs(nx); if (ox > maxOrder) continue;
            for (int ny = -maxOrder; ny <= maxOrder; ny++) for (int py = 0; py < 2; py++) {
                const int oy = std::abs(ny - py) + std::abs(ny); if (ox + oy > maxOrder) continue;
                for (int nz = -maxOrder; nz <= maxOrder; nz++) for (int pz = 0; pz < 2; pz++) {
                    const int oz = std::abs(nz - pz) + std::abs(nz), o = ox + oy + oz;
                    if (o == 0 || o > maxOrder || n >= kMaxImages) continue;
                    const int nn[3] = {nx, ny, nz}, pp[3] = {px, py, pz};
                    Image& im = out[n++]; im = Image(); double q[3];
                    for (int a = 0; a < 3; a++) {
                        q[a] = (pp[a] ? 2 * lo[a] - s[a] : s[a]) + 2 * nn[a] * side[a];
                        im.hit[a * 2] = (uint8_t)std::abs(nn[a] - pp[a]); im.hit[a * 2 + 1] = (uint8_t)std::abs(nn[a]);
                        im.flip[a] = pp[a] ? -1 : 1;
                    }
                    im.at = {q[0], q[1], q[2]}; im.dist = len(im.at); im.order = o;
                }
            }
        }
        return n;
    }

    // For the picture: where on each wall the first echo of a sound at p turns (metres from the ears), wall 0..5.
    // false: that wall gives no echo (open air has only the ground).
    bool firstEcho(const Vec& pIn, int wallI, Vec& turn, double* pathLen = nullptr) const {
        if (wallI < 0 || wallI > 5 || (open && wallI != 4)) return false;
        const Vec p = inside(pIn);
        const int a = wallI / 2; const double side[3] = {w, d, h}, lo[3] = {-w / 2 - ear.x, -d / 2 - ear.y, -ear.z};
        const double plane = wallI % 2 ? lo[a] + side[a] : lo[a];
        double q[3] = {p.x, p.y, p.z}; q[a] = 2 * plane - q[a];   // the mirror picture
        const double t = plane / q[a];                            // from the ears (0) towards it, where the wall is
        turn = {q[0] * t, q[1] * t, q[2] * t};
        if (pathLen) *pathLen = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
        return true;
    }

    // The whole tail's energy against the direct sound of a source 1 m away that sends the same in every direction
    // (the diffuse field: 16 pi / A, with A = 0.161 V / T). Times r squared for a sound r metres away.
    double tailEnergy() const { return open ? 0 : 16 * kPi * tMid() / (0.161 * V); }
};

}}  // namespace al::stage
