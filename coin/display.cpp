#include "display.h"
#include "plate.h"

// Coin's screen: the Euler's Disk toy, the whole of it, in a few greys and
// line weights (tools/make_panel.py): a heavy chrome-steel disk spinning on
// its concave mirror, seen low, at 16 degrees, with its reflection.
//
// The note's first disk is four reshaping outlines, projected here each
// frame: its face's rim, its edge, its reflection (the mirror flattens it) and
// what is engraved on its face. As it settles its tilt flattens, 2^(-2L) of
// its throw (Omega^2 x tilt is constant), its wobble quickens and its contact
// point races round the rim: a glint, with motion lines lit behind it along
// the contact path. The rates on screen are the sound's slowed to be seen:
// 0.6 turns a second at the throw, rising 0.55 octave an octave, at most 5;
// past 3 a second the lines blur into a ring. Its face turns slowly the other
// way and slows as the whirr rises, as a real disk's does. When it leaves the
// surface it falls flat in 0.15 s; its ring's ripples flare outward and fade
// over the ring's time; then it is still.
//
// Every control acts on the toy. Spin sets the lean the disk is thrown at;
// size its radius and thickness, a coin to a heavy disk; disk its metal (or
// glass, or wood) and what is engraved on it; base the reflection (glass),
// grain (wood) or specks (stone); wobble a dashed ghost of the rim hopped and
// rocked over, and the rattle; air the
// streaks of air squeezed from under the low edge; ring the ripples across
// the glass, more and wider as it rises; many the companion disks spinning
// beside it. Between notes, turning a control stands the disks up at their
// throw, still, to show it; after a note they lie flat until the next.
//
// The screen cannot hear the voices: it keeps its own disks' lives, stepped
// with the voices' own code (spin.h), for each 64 samples of time since the
// note. Integer arithmetic only.
//
// Where the OP-XY tells the screen its amp envelope (SDK 1.10, amp.h), the
// disks spin as long as the sound lasts, as the voice spins them until the
// envelope ends it (at hold, kept spinning until then), and what is seen is
// what is heard: the lean, the rattle, the ghost's rocking and the ripples'
// flare scaled by the envelope, swelling with its attack, holding at its
// sustain and fading over its release, when the disks lie flat. A disk that
// settles first still stops as it does. Without it, the screen keeps its own
// timing: at hold, spinning while keys are held and settling in 0.3 s after.
namespace coin {
// The SDK's draw::sine and draw::rotation, kept local to this machine: the
// Blackfin compiler emits an inline function it doesn't inline as a strong
// global symbol, so two machines using the SDK's copy can't link into one
// firmware. Same arithmetic, internal linkage.
static i32 sine(i32 tenths) {
    tenths %= 3600;
    if (tenths < 0) tenths += 3600;
    const i32 sign = tenths >= 1800 ? -1 : 1;
    tenths %= 1800;
    if (tenths > 900) tenths = 1800 - tenths;
    const i32 degree = tenths / 10, fraction = tenths % 10;
    const i32 low = opxy::draw::sine_q10[degree], high = opxy::draw::sine_q10[degree < 90 ? degree + 1 : 90];
    return sign * (low + (high - low) * fraction / 10);
}
static opxy::draw::Turn rotation(i32 tenths) {
    const opxy::draw::Turn turn = {sine(tenths + 900), sine(tenths)};
    return turn;
}

namespace screen {
using namespace opxy::draw;
const u32 budget = 4;           // the base's marks swapped a frame, at most
const i32 lean_away = 110;      // the most the disk leans away from the camera, tenths of a degree
const i32 stage_top = -94 * unit; // the highest a rim is drawn, about the mirror's centre: y 42, clear of the header with the rattle's 2 px
const i32 face_open = 213;      // the least the face is drawn open to the camera: sin 12 degrees, Q10
const i32 fade_step = 5190000;  // spin at hold with no note held: the disks settle in 0.3 s
// Each size's radius (px) and half its thickness (Q10 of the radius): a thin
// coin to the toy's own heavy disk, a third of its radius thick, and heavier.
const i32 radius_of[spin::sizes] = {44, 56, 70, 79, 88};
const i32 half_of[spin::sizes] = {82, 113, 154, 174, 195};
// The companions: each one's way round from the note's disk (tenths of a
// degree) and its size against it (Q10).
const i32 companion_at[3] = {1750, 50, 2330}, companion_size[3] = {451, 420, 389};
// Greys, few and used alike: the disk's rim brightest (and boldest, drawn at
// twice its size), its edge, face and the companions a step down,
// the effects a step further, the reflection last.
const u32 brightest = 15, second = 12, third = 9, faint = 6;

inline i32 magnitude(i32 v) { return v < 0 ? -v : v; }
inline u32 root(u32 v) {
    u32 r = 0, bit = 1u << 30;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) { v -= r + bit; r = (r >> 1) + bit; }
        else r >>= 1;
        bit >>= 2;
    }
    return r;
}
// atan2(y, x) in tenths of a degree, 0..3599 (to a tenth of a degree or so).
inline i32 angle_of(i32 x, i32 y) {
    if (!x && !y) return 0;
    const i32 ax = magnitude(x), ay = magnitude(y);
    const bool steep = ay > ax;
    const i32 low = steep ? ax : ay, high = steep ? ay : ax;
    const i32 z = (low >> 4 << 10) / ((high >> 4) + 1);
    i32 a = (450 * z >> 10) + ((156 * z >> 10) * (1024 - z) >> 10);
    if (steep) a = 900 - a;
    if (x < 0) a = 1800 - a;
    if (y < 0) a = 3600 - a;
    return a >= 3600 ? a - 3600 : a;
}
// The way along (dx, dy) as a Q10 unit vector. A short or foreshortened dash has
// few bits to divide by, so scale it up first: a turn that isn't a unit vector
// makes the whole frame invalid, and the screen holds still until a valid one.
inline Turn along_of(i32 dx, i32 dy) {
    if (!dx && !dy) { const Turn none = {unit, 0}; return none; }
    while (magnitude(dx) < 8192 && magnitude(dy) < 8192) { dx *= 2; dy *= 2; }
    while (magnitude(dx) >= 32768 || magnitude(dy) >= 32768) { dx /= 2; dy /= 2; }
    const i32 length = static_cast<i32>(root(static_cast<u32>(dx * dx + dy * dy)));
    const Turn t = {dx * unit / length, dy * unit / length};
    return t;
}
// A Q32 turn in tenths of a degree.
inline i32 tenths(u32 turn) { return static_cast<i32>((turn >> 16) * 3600u >> 16); }
// value eased toward target by `keep` (Q16: the share of the distance left).
inline i32 ease(i32 value, i32 target, u32 keep) {
    return target + static_cast<i32>((static_cast<i32>(value - target) >> 4) * static_cast<i32>(keep >> 4) >> 8);
}
// v x 2^(e / 65536) for small e of either sign.
inline u32 times(u32 v, i32 e) {
    const i32 k = spin::whole(e);
    const u32 m = (v >> 14) * (spin::exp2_mantissa(e) >> 16);
    return k >= 0 ? m << k : m >> -k;
}

// The disk's pose: its radius, half its thickness and its centre's height
// (Q10 px), and the sines and cosines of its tilt and of the contact's way round (Q10).
struct Pose { i32 radius, half, middle, sa, ca, st, ct; };
// A point about the mirror's centre on screen, Q10 px.
inline Point project(i32 x, i32 y, i32 z) {
    const i32 depth = (y * scene::cos_e - z * scene::sin_e) >> 14;
    const i32 k = (scene::distance << 20) / (scene::distance * unit + depth);
    const Point p = {x * k >> 10, -(((y * scene::sin_e + z * scene::cos_e) >> 14) * k >> 10)};
    return p;
}
// A point on the disk: at angle phi (tenths) round its axis from the contact,
// height s along it from the middle and radius r (Q10 px); or its reflection
// in the concave mirror, flattened.
inline Point lay(const Pose& p, i32 phi, i32 s, i32 r, bool mirrored) {
    const i32 cp = sine(phi + 900), sp = sine(phi);
    const i32 rc = r * cp >> 10, rs = r * sp >> 10;
    // Toward the contact (cos tilt, down sin tilt), across it, and the axis (sin tilt, up cos tilt).
    const i32 along = (rc * p.ca >> 10) + (s * p.sa >> 10);
    const i32 x = (along * p.ct >> 10) - (rs * p.st >> 10);
    const i32 y = (along * p.st >> 10) + (rs * p.ct >> 10);
    const i32 z = p.middle + (s * p.ca >> 10) - (rc * p.sa >> 10);
    return project(x, y, mirrored ? -(z * scene::mirrored >> 10) : z);
}
// How high a pose's upper rim reaches, Q10 px about the mirror's centre, up negative.
inline i32 rim_top(const Pose& p) {
    i32 top = 0;
    for (i32 phi = 0; phi < 3600; phi += 113) {
        const i32 y = lay(p, phi, p.half, p.radius, false).y;
        if (y < top) top = y;
    }
    return top;
}
// A pose leaning by `tilt`, tenths of a degree, resting on its low edge.
inline void lean_to(Pose& p, i32 tilt) {
    p.sa = sine(tilt);
    p.ca = sine(tilt + 900);
    p.middle = (p.half * p.ca >> 10) + (p.radius * p.sa >> 10);
}
// The OP-XY draws an outline with streaks or slivers where neighbouring
// points lie within an eighth of a pixel on both axes (its loader merges
// them), where it turns straight back at a point, or where its closing edge
// is under a quarter of a pixel (tests/frames.cpp checks every frame).
const i32 apart = unit / 8;
inline bool near(const Point& a, const Point& b) {
    return magnitude(a.x - b.x) < apart && magnitude(a.y - b.y) < apart;
}
// An edge's length on its longer axis.
inline i32 span(const Point& a, const Point& b) {
    const i32 dx = magnitude(b.x - a.x), dy = magnitude(b.y - a.y);
    return dx > dy ? dx : dy;
}
// Whether the way a-b-c turns back within 6 degrees of straight back (in
// 1/128 px: points lie within 64 px, so the products stay in 32 bits).
inline bool reverses(const Point& a, const Point& b, const Point& c) {
    const i32 ux = (b.x - a.x) >> 3, uy = (b.y - a.y) >> 3, vx = (c.x - b.x) >> 3, vy = (c.y - b.y) >> 3;
    const i32 dot = ux * vx + uy * vy, cross = ux * vy - uy * vx;
    return dot < 0 && magnitude(cross) < -dot / 10;
}
// Sets outline p (drawn at twice its points about the mirror's centre) when a
// point has moved `threshold` (Q10, in its own coordinates), or `force`. Reloading
// an outline is the dearest thing this screen does. Points that merge or turn back go;
// the longest edges are halved back to 64 points; and the outline starts
// where both its edges are longest, so it closes on a long edge.
inline void outline(Frame& frame, u32 p, Point* points, u32& key, bool force, i32 threshold) {
    const u32 count = Frame::point_count;
    Point q[Frame::point_count];
    u32 m = 0;
    for (u32 i = 0; i < count; ++i) {
        Point v = {points[i].x >> 1, points[i].y >> 1};
        if (m && near(v, q[m - 1])) continue;
        q[m++] = v;
    }
    while (m > 1 && near(q[m - 1], q[0])) --m;
    for (u32 pass = 0; pass < 8 && m > 3; ++pass) {
        bool dropped = false;
        for (u32 j = 0; j < m && m > 3;) {
            const Point& a = q[j ? j - 1 : m - 1];
            const Point& c = q[j + 1 < m ? j + 1 : 0];
            if (reverses(a, q[j], c) || near(q[j], c)) {
                for (u32 k = j; k + 1 < m; ++k) q[k] = q[k + 1];
                --m;
                dropped = true;
            } else {
                ++j;
            }
        }
        if (!dropped) break;
    }
    while (m < count && m > 1) {
        u32 at = 0;
        i32 longest = 0;
        for (u32 i = 0; i < m; ++i) {
            const i32 e = span(q[i], q[i + 1 < m ? i + 1 : 0]);
            if (e > longest) { longest = e; at = i; }
        }
        if (longest < 2 * apart) break;
        const Point& a = q[at];
        const Point& b = q[at + 1 < m ? at + 1 : 0];
        const Point mid = {a.x + (b.x - a.x) / 2, a.y + (b.y - a.y) / 2};
        for (u32 i = m; i > at + 1; --i) q[i] = q[i - 1];
        q[at + 1] = mid;
        ++m;
    }
    for (; m < count; ++m) q[m] = q[m - 1];   // too small to draw: it collapses
    u32 start = 0;
    i32 best = -1;
    for (u32 i = 0; i < count; ++i) {
        const i32 in = span(q[i ? i - 1 : count - 1], q[i]), out = span(q[i], q[i + 1 < count ? i + 1 : 0]);
        const i32 shorter = in < out ? in : out;
        if (shorter > best) { best = shorter; start = i; }
    }
    Frame::path_type& path = frame.paths[p];
    bool moved = force || !path.key;
    for (u32 i = 0; i < count; ++i) {
        points[i] = q[(start + i) % count];
        if (magnitude(points[i].x - path.points[i].x) >= threshold || magnitude(points[i].y - path.points[i].y) >= threshold)
            moved = true;
    }
    if (!moved) return;
    for (u32 i = 0; i < count; ++i) path.points[i] = points[i];
    key = key + 1 ? key + 1 : 1;
    path.key = key;
}
// Places a node upright when it is not already so; returns 1 if it changed.
inline u32 put(Frame& frame, u32 n, i32 x, i32 y, i32 scale, u32 grey, Paint paint) {
    const Node& d = frame.nodes[n];
    if (d.x == x && d.y == y && d.scale == scale && d.cos == unit && d.sin == 0 && d.shade == grey && d.paint == paint)
        return 0;
    place(frame, n, x, y, scale, grey, paint);
    return 1;
}
inline u32 conceal(Frame& frame, u32 n) {
    return put(frame, n, hidden_x * unit, hidden_y * unit, unit, 0, opxy::draw::Paint::keep);
}
// Places a node only when it has moved a pixel or changed shade.
inline void nudge(Frame& frame, u32 n, i32 x, i32 y, u32 grey, Paint paint) {
    const Node& d = frame.nodes[n];
    if (d.scale == unit && d.shade == grey && d.paint == paint && d.cos == unit &&
        magnitude(d.x - x) < unit && magnitude(d.y - y) < unit) return;
    place(frame, n, x, y, unit, grey, paint);
}

// The header's captions, in the controls' units.
// Hundredths of a second as 0.45s, 2.7s or 12s.
inline void caption_seconds(char* out, u32 h) {
    char t[8];
    u32 at = 0;
    if (h < 100) {
        t[at++] = '0'; t[at++] = '.';
        t[at++] = static_cast<char>('0' + h / 10); t[at++] = static_cast<char>('0' + h % 10);
    } else if (h < 995) {   // 9.95 s and over round to 10s
        const u32 tenths_of = (h + 5) / 10;
        t[at++] = static_cast<char>('0' + tenths_of / 10 % 10); t[at++] = '.';
        t[at++] = static_cast<char>('0' + tenths_of % 10);
    } else {
        const u32 s = (h + 50) / 100;
        t[at++] = static_cast<char>('0' + s / 10); t[at++] = static_cast<char>('0' + s % 10);
    }
    t[at++] = 's';
    t[at] = 0;
    copy(out, header_capacity, t);
}
inline void caption_spin(char* out, i32 spin) {
    if (spin::held(spin)) copy(out, header_capacity, "hold");
    else caption_seconds(out, spin::settle_hundredths(spin));
}
// Air as the rush: how long the whirr's last octave onto the note takes,
// as 0.18s or 25ms; with air it hangs low longer and rushes sooner. At hold
// there is no rush.
inline void caption_air(char* out, const i32* slots) {
    if (spin::held(slots[SPIN])) { copy(out, header_capacity, "-"); return; }
    const i32 n = spin::exponent(slots[AIR]), cut = spin::top(slots[SIZE]);
    const i32 from = spin::life_at_cut(cut - spin::octave, n), to = spin::life_at_cut(cut, n);
    const u32 ms = spin::settle_hundredths(slots[SPIN]) * 10u * (static_cast<u32>(from - to) >> 14) >> 16;
    if (ms >= 100) { caption_seconds(out, (ms + 5) / 10); return; }
    char t[5];
    u32 at = 0;
    if (ms < 1) { t[at++] = '<'; t[at++] = '1'; }
    else {
        if (ms >= 10) t[at++] = static_cast<char>('0' + ms / 10);
        t[at++] = static_cast<char>('0' + ms % 10);
    }
    t[at++] = 'm'; t[at++] = 's'; t[at] = 0;
    copy(out, header_capacity, t);
}
// The throw's lean, tenths of a degree: 4 degrees for the shortest spin to 28
// for the longest, and at hold.
inline i32 lean_of(i32 spin) {
    return spin::held(spin) ? 280 : 40 + static_cast<i32>(240u * spin::settle_position(spin) >> 16);
}
// A disk's lean as it settles: its throw's, falling as 2^(-2L).
inline i32 tilt_of(const ScreenDisk& d, i32 lean, i32 n) {
    return static_cast<i32>(times(static_cast<u32>(lean) << 14, -2 * spin::rise(d.life, n)) >> 14);
}
// Its contact's speed on screen, Q32 turns a Q10 second: 0.6 turns a second at
// the throw, rising 0.55 octave for each octave of the sound's, at most 5.
inline u32 laps_of(const ScreenDisk& d, i32 n) {
    i32 rise = spin::rise(d.life, n);
    rise = rise > 364000 ? 364000 : rise;
    return times(2516582u, rise * 9 / 16 - rise / 64);
}
}

namespace screen {
// Places a node turned, when it is not already so.
inline void put_turned(Frame& frame, u32 n, i32 x, i32 y, i32 scale, Turn t, u32 grey) {
    const Node& d = frame.nodes[n];
    if (d.x == x && d.y == y && d.scale == scale && d.cos == t.cos && d.sin == t.sin && d.shade == grey && d.paint == opxy::draw::Paint::stroke)
        return;
    place(frame, n, x, y, scale, grey, opxy::draw::Paint::stroke);
    turn(frame, n, t);
}
// A rough fingerprint of every control, to see one turn.
inline u32 fingerprint(const i32* slots) {
    u32 f = 0;
    for (u32 k = 0; k < 8; ++k) f = f * 131u + (static_cast<u32>(slots[k] < 0 ? 0 : slots[k]) >> 20);
    return f;
}
}

inline void display_reset(DisplayState& state) {
    state.header.reset();
    state.notes.reset();
    nonagon_amp::reset(state.amp);
    state.initialized = 0;   // the next frame snaps everything into place
}

inline void display(DisplayState& state, const opxy::SynthScreenInput& input, Frame& frame) {
    using namespace opxy::draw;
    using namespace screen;
    const i32* slots = input.slots().data();

    // The controls.
    const bool hand = spin::held(slots[SPIN]);
    const i32 n = spin::exponent(slots[AIR]);
    const u32 size = spin::choice(slots[SIZE], spin::sizes);
    const i32 cut = spin::top(slots[SIZE]);
    const i32 cut_life = spin::life_at_cut(cut, n);
    const u32 material = spin::choice(slots[DISK], 4), ground = spin::choice(slots[BASE], 3);
    const u32 wobble = spin::q16(slots[WOBBLE]);
    const u32 air = spin::q16(slots[AIR]), ring = spin::q16(slots[RING]);
    const i32 lean = lean_of(slots[SPIN]);

    // The header, in the controls' units.
    const char* const titles[8] = {"Spin", "Size", "Disk", "Base", "Wobble", "Air", "Ring", "Many"};
    const char* const sizes[5] = {"1:2", "1:4", "1:8", "1:16", "1:32"};
    const char* const disks[4] = {"steel", "brass", "glass", "wood"};
    const char* const bases[3] = {"glass", "wood", "stone"};
    char values[8][header_capacity];
    caption_spin(values[SPIN], slots[SPIN]);
    copy(values[SIZE], header_capacity, sizes[size]);
    copy(values[DISK], header_capacity, disks[material]);
    copy(values[BASE], header_capacity, bases[ground]);
    header_amount(values[WOBBLE], header_capacity, slots[WOBBLE]);
    caption_air(values[AIR], slots);
    caption_seconds(values[RING], spin::after_hundredths(slots[RING], material));
    const char many[2] = {static_cast<char>('0' + spin::count(slots[MANY])), 0};
    copy(values[MANY], header_capacity, many);
    const opxy::u8 pages[2][4] = {{0, 1, 2, 3}, {4, 5, 6, 7}};
    page_header(state.header, input, frame, titles, values, node::header, pages);

    // Time.
    state.notes.update(input);
    const bool fresh = !state.initialized || state.track != input.track().firmwareIndex();
    const bool reduced = input.reducedMotion() != 0;
    const i32 dt = fresh ? 0 : clamp(input.elapsed(), 0, 102);
    const u32 keep = fresh || reduced ? 0u : page_header_detail::remaining(static_cast<u32>(dt));
    const bool held = input.heldNotes().valueOr(opxy::draw::notes_unavailable) != 0 && input.heldNotes().valueOr(opxy::draw::notes_unavailable) <= 128;
    const i32 radius = radius_of[size] * unit;
    const u32 print = fingerprint(slots);
    if (fresh) {
        state.initialized = 1;
        state.track = input.track().firmwareIndex();
        state.serial = input.noteSerial();
        for (u32 k = 0; k < spin::most; ++k) {
            ScreenDisk& d = state.disk[k];
            d.rolling = 0;
            d.life = 0;
            d.precession = static_cast<u32>(k) * 0x51000000u;   // the first leans to the right
            d.tilt = lean;
        }
        state.count = spin::count(slots[MANY]);
        state.poised = 1;
        state.owed = 0;
        state.turn = 0;
        state.radius = radius;
        state.since = 1 << 20;
        state.seed = 0x2545f491u;
        state.frames = 0;
        state.breath = 0;
        if (!state.key) state.key = 1;
    }
    ++state.frames;

    // The track's amp envelope (amp.h): what is heard of the disks, Q15, all
    // of it without one. With it, the voice spins them until it ends.
    const bool started = !fresh && input.noteSerial() != state.serial;
    const bool follows = nonagon_amp::follow(state.amp, input, started);
    const i32 heard = follows ? nonagon_amp::level(state.amp) : 32768;
    const bool voiced = !follows || (nonagon_amp::sounding(state.amp) && heard > 0);

    // A note throws its disks, all their life left. Between notes, a turned
    // control stands them at their throw, to show it.
    bool any = false;
    for (u32 k = 0; k < spin::most; ++k) any = any || state.disk[k].rolling;
    if (started) {
        state.count = spin::count(slots[MANY]);
        for (u32 k = 0; k < spin::most; ++k) {
            state.disk[k].rolling = k < state.count;
            state.disk[k].life = k < state.count ? spin::one : 0;
        }
        state.poised = 0;
        state.owed = 0;
        state.since = 1 << 20;
        any = true;
    } else if (!fresh && !any && print != static_cast<u32>(state.spin)) {
        state.poised = 1;
        state.count = spin::count(slots[MANY]);
    }
    state.serial = input.noteSerial();
    state.spin = static_cast<i32>(print);

    // Their lives, a block of 64 samples at a time, as the voices step them.
    // Kept at hold while a note is held; with none held they settle in 0.3 s,
    // as the amp envelope's release takes the sound away. With the envelope
    // known, kept at hold while it sounds, and stopped when it ends. Lives catch up a
    // second a frame, so a slow screen keeps time with the voices; motion
    // eases on the frame's time, at most 0.1 s.
    state.owed += (fresh ? 0 : clamp(input.elapsed(), 0, 1024)) * 11025 / 16;
    const i32 blocks = state.owed >> 10;
    state.owed &= 1023;
    const bool kept = hand && (follows ? voiced : held);
    const i32 step = hand ? fade_step : spin::life_step(slots[SPIN]);
    const u32 was = state.disk[0].rolling;
    any = false;
    for (u32 k = 0; k < spin::most; ++k) {
        ScreenDisk& d = state.disk[k];
        if (!d.rolling) continue;
        const i32 own = spin::disk_step(step, k);
        if (!voiced) {
            d.life = 0;   // the envelope has ended the sound
            d.rolling = 0;
        } else if (kept) {
            for (i32 b = 0; b < blocks; ++b) d.life = spin::next_life(d.life, own, true);
        } else if (blocks && (spin::rise(d.life, n) >= cut || d.life <= cut_life ||
                              blocks >= (d.life - cut_life + own - 1) / own)) {
            d.life = 0;   // the step that reaches the cut, as the voice's
            d.rolling = 0;
        } else {
            d.life -= own * blocks;
        }
        any = any || d.rolling;
    }
    const ScreenDisk& lead = state.disk[0];
    if (was && !lead.rolling) state.since = 0;
    state.since = state.since + dt > 1 << 20 ? 1 << 20 : state.since + dt;

    // Each disk's lean and way round: settling (as loud as it is heard),
    // standing at its throw, or flat.
    for (u32 k = 0; k < spin::most; ++k) {
        ScreenDisk& d = state.disk[k];
        const i32 target = d.rolling ? tilt_of(d, lean, n) * heard >> 15 : state.poised ? lean : 0;
        // Rising with the envelope, it eases up as it eases down (ease()
        // rounds a rise to stop a degree short).
        const bool up = follows && d.tilt < target;
        d.tilt = !keep ? target : up ? 2 * target - ease(2 * target - d.tilt, target, keep) : ease(d.tilt, target, keep);
        if (magnitude(d.tilt - target) < 2) d.tilt = target;
        if (d.rolling && !reduced) d.precession += laps_of(d, n) * static_cast<u32>(dt);
    }
    state.radius = keep ? ease(state.radius, radius, keep) : radius;
    if (magnitude(state.radius - radius) < 64) state.radius = radius;
    const i32 rise = lead.rolling ? spin::rise(lead.life, n) : 0;
    const u32 laps = lead.rolling ? laps_of(lead, n) : 0;
    if (lead.rolling && !reduced) state.turn -= times(1048576u, -2 * rise) * static_cast<u32>(dt);
    // The rattle: the whole disk hops, +-2 px at full wobble, every other frame
    // in half pixels. It moves the disk's nodes and leaves its outlines alone.
    i32 jitter = 0;
    if (lead.rolling && !reduced && wobble > 600) {
        if (state.frames & 1) {
            state.seed ^= state.seed << 13;
            state.seed ^= state.seed >> 17;
            state.seed ^= state.seed << 5;
        }
        jitter = static_cast<i32>((state.seed >> 20) * wobble >> 16) - static_cast<i32>(2048u * wobble >> 16);
        jitter = jitter * heard >> 15;
        jitter = ((jitter + 256) >> 9) << 9;
    }

    Pose pose;
    pose.radius = state.radius;
    pose.half = state.radius * half_of[size] >> 10;
    const i32 way = tenths(lead.precession);
    pose.st = sine(way);
    pose.ct = sine(way + 900);
    // Leaning away from the camera (16 degrees up), the disk leans at most 11
    // degrees, so its face stays open to the camera by 5 and its rim never
    // collapses to a line (which the device draws as a streak).
    i32 drawn = pose.st > 0 && lead.tilt * pose.st > lean_away * unit ? lean_away * unit / pose.st : lead.tilt;
    lean_to(pose, drawn);
    // A big disk leaning far would reach the header: it leans only as far as the
    // stage lets it. Smaller disks and smaller leans never get here.
    const bool capped = rim_top(pose) < stage_top;
    if (capped) {
        i32 low = 0, high = drawn;
        while (high - low > 1) {
            const i32 middle = (low + high) / 2;
            lean_to(pose, middle);
            if (rim_top(pose) < stage_top) high = middle;
            else low = middle;
        }
        drawn = low;
        lean_to(pose, drawn);
    }
    const i32 face = tenths(state.turn);

    // The note's disk: its four outlines, two a frame. The rim and its edge
    // must meet, so they go together; the reflection and what is engraved on
    // the face take the other frames, and while it rolls wait for a whole
    // pixel's move, as they are fainter.
    const i32 cx = scene::cx * unit, cy = scene::cy * unit;
    const bool rim_now = fresh || !(state.frames & 1), rest_now = fresh || (state.frames & 1);
    const i32 fine = 256, coarse = lead.rolling ? 512 : fine;
    Point points[64];
    i32 a = 0, b = 0, front = 0;
    {
        // The edge: the side facing the camera, between its two rims, where the
        // rim's outward normal turns toward it.
        a = -(((pose.ca * pose.st >> 10) * scene::cos_e + pose.sa * scene::sin_e) >> 14);
        b = -((pose.ct * scene::cos_e) >> 14);
        front = angle_of(a, b);
    }
    if (rim_now) {
        for (u32 i = 0; i < 64; ++i) points[i] = lay(pose, static_cast<i32>(i * 225 / 4), pose.half, pose.radius, false);
        outline(frame, node::disk, points, state.key, fresh, fine);
        // Where the side meets the upper rim it turns straight back; outline()
        // drops that corner.
        for (u32 i = 0; i < 32; ++i) {
            const i32 phi = front - 900 + static_cast<i32>(i * 1800 / 31);
            points[i] = lay(pose, phi, -pose.half, pose.radius, false);
            points[63 - i] = lay(pose, phi, pose.half, pose.radius, false);
        }
        outline(frame, node::edge, points, state.key, fresh, fine);
    }
    if (rest_now) {
        // The reflection: the underside's rim, in the mirror.
        for (u32 i = 0; i < 64; ++i) points[i] = lay(pose, static_cast<i32>(i * 225 / 4), -pose.half, pose.radius, true);
        outline(frame, node::reflection, points, state.key, fresh, coarse);
        // The face: what is engraved on it; through glass, the underside's rim.
        for (u32 i = 0; i < 64; ++i)
            points[i] = material == 2 ? lay(pose, static_cast<i32>(i * 225 / 4), -pose.half, pose.radius, false)
                                      : lay(pose, plate::face_angle[material][i] + face, pose.half,
                                            pose.radius * plate::face_radius[material][i] >> 10, false);
        outline(frame, node::face, points, state.key, fresh, coarse);
    }
    const i32 hop = -jitter;   // up the screen, and down in the mirror at its flattening
    put(frame, node::disk, cx, cy + hop, 2 * unit, brightest, opxy::draw::Paint::stroke);
    put(frame, node::edge, cx, cy + hop, 2 * unit, second, opxy::draw::Paint::stroke);
    // The face, seen at under 12 degrees, is too thin to draw.
    const i32 open = (pose.ca * scene::sin_e - (pose.sa * pose.st >> 10) * scene::cos_e) >> 14;   // sin, Q10
    if (open >= face_open) put(frame, node::face, cx, cy + hop, 2 * unit, second, opxy::draw::Paint::stroke);
    else conceal(frame, node::face);
    if (ground == 0) put(frame, node::reflection, cx, cy - (hop * scene::mirrored >> 10), 2 * unit, faint, opxy::draw::Paint::stroke);
    else conceal(frame, node::reflection);

    // The contact point (hidden when the disk is in front of it).
    if (lead.rolling && pose.st < 300) {
        const Point p = lay(pose, 0, -pose.half, pose.radius, false);
        nudge(frame, node::glint, cx + p.x, cy + p.y + hop, brightest, opxy::draw::Paint::stroke);
    } else {
        conceal(frame, node::glint);
    }
    conceal(frame, node::unused);
    // Wobble's rattle: a dashed ghost of the face's rim, hopped up and rocked
    // further over, as far as wobble is felt in the sound, w(2 - w): none at
    // 0, 1 px and 1 degree at 5, 9 px and 7.5 degrees at 50, 12 px and 10
    // degrees at 100. It rattles with the disk, two of its eight dashes a
    // frame, rocking as far as it is heard; gone when the disk lies flat, or
    // rocks less than at wobble 2.
    const u32 felt = (static_cast<u32>(wobble) * (131071u - static_cast<u32>(wobble)) >> 16) *
                     static_cast<u32>(lead.rolling ? heard : 32768) >> 15;   // w(2 - w), Q16
    const bool rocking = wobble > 1300 && (lead.rolling || state.poised) && felt > 2574;
    if (rocking) {
        Pose ghost = pose;
        const i32 swing = static_cast<i32>(felt * 100u >> 16), lift = static_cast<i32>(felt * 12u >> 6);   // tenths, Q10 px
        lean_to(ghost, (capped ? drawn : lead.tilt) + swing);
        ghost.middle += lift;
        // The ghost stays on the stage too: it comes down by what it would reach over.
        for (i32 over = stage_top - rim_top(ghost); over > 64; over = stage_top - rim_top(ghost))
            ghost.middle -= over + (over >> 3);
        for (u32 j = 0; j < node::ghosts; ++j) {
            if (!fresh && (j + state.frames) % 4) continue;
            const i32 phi = static_cast<i32>(j) * 450;
            const Point p0 = lay(ghost, phi, ghost.half, ghost.radius, false),
                        p1 = lay(ghost, phi + 270, ghost.half, ghost.radius, false);
            const i32 dx = (p1.x - p0.x) >> 2, dy = (p1.y - p0.y) >> 2;
            const i32 length = static_cast<i32>(root(static_cast<u32>(dx * dx + dy * dy))) + 1;
            const Turn along = along_of(dx, dy);
            put_turned(frame, node::ghost + j, cx + ((p0.x + p1.x) >> 1), cy + ((p0.y + p1.y) >> 1) + hop,
                       clamp(4 * length / scene::dash, 64, 2 * unit), along, third);
        }
    } else {
        for (u32 j = 0; j < node::ghosts; ++j)
            if (fresh || (j + state.frames) % 4 == 0) conceal(frame, node::ghost + j);
    }

    // The contact path, as motion lines 7 px outside the rim, its back hidden
    // by the disk: three lit behind the contact point as it rolls, or a blur
    // past 3 turns a second; none when it is still.
    const i32 scale = (radius + 7 * unit) / scene::reference;
    const u32 head = static_cast<u32>(way / 150);
    const bool blur = laps > 3u * 4194304u;   // 3 turns a second
    for (u32 j = 0; j < node::trails; ++j) {
        const u32 n_ = node::trail + j;
        const u32 behind = (head + node::trails - j) % node::trails;
        const bool lit = lead.rolling && !reduced && (blur || behind < 3);
        if (!lit || (j >= 1 && j <= 10)) { conceal(frame, n_); continue; }   // 1 to 10 are behind the disk
        put(frame, n_, cx, cy, scale, blur ? third : behind == 0 ? brightest : behind == 1 ? second : third, opxy::draw::Paint::stroke);
    }
    // The base's own marks: wood's grain, stone's specks and veins. Swapping
    // them has a budget a frame.
    u32 spare = budget;
    for (u32 j = node::grain; j < node::speck + node::specks; ++j) {
        const bool show = (j < node::speck ? 1u : 2u) == ground;
        const Node& d = frame.nodes[j];
        const bool shown = d.scale == unit && d.x == 0 && d.y == 0;
        if (show == shown && d.scale) continue;
        if (!spare && d.scale) continue;
        if (d.scale) --spare;
        if (show) put(frame, j, 0, 0, unit, third, j >= node::speck && j < node::speck + 4 ? opxy::draw::Paint::fill_and_stroke : opxy::draw::Paint::stroke);
        else conceal(frame, j);
    }

    // Many's companions, beside it on the mirror, each a little smaller and
    // its own size: placed, scaled, rolled by their lean toward the camera's
    // left or right and lifted by it. While they spin, each moves on its own
    // third of the frames (and so does a change to them), never all at once.
    for (u32 k = 1; k < spin::most; ++k) {
        const bool step_now = fresh || (state.frames + k) % 3 == 0;
        const u32 at = node::companion + 4 * (k - 1);
        if (k >= state.count) {
            for (u32 j = 0; j < 4; ++j) conceal(frame, at + j);
            continue;
        }
        if (!step_now) continue;
        const ScreenDisk& d = state.disk[k];
        i32 rc = state.radius * companion_size[k - 1] >> 10;
        const i32 room = (190 * unit - state.radius - 8 * unit) / 2;
        rc = rc < room ? rc : room;
        const i32 reach = state.radius + rc + 8 * unit, angle = companion_at[k - 1];
        const i32 x = reach * sine(angle + 900) >> 10, y = reach * sine(angle) >> 10;
        const Point p = project(x, y, 0), q = project(x + rc, y, 0);
        const i32 across = q.x - p.x;   // its radius on screen, Q10 px
        const i32 scale_ = clamp(across / scene::companion, 16, 2 * unit);
        const i32 way_ = tenths(d.precession);
        // In whole degrees and pixels: they move when it shows.
        const i32 roll = ((d.tilt * sine(way_ + 900) >> 10) + 5) / 10 * 10;
        const i32 lift = (((across * sine(d.tilt) >> 10) * scene::cos_e >> 14) + 512) >> 10 << 10;
        const Turn tipped = rotation(roll), mirror = rotation(-roll);
        put_turned(frame, at, cx + p.x, cy + p.y - lift, scale_, tipped, second);
        put_turned(frame, at + 1, cx + p.x, cy + p.y - lift, scale_, tipped, third);
        if (ground == 0) put_turned(frame, at + 2, cx + p.x, cy + p.y + (lift * 2 >> 2), scale_, mirror, faint);
        else conceal(frame, at + 2);
        if (d.rolling && !reduced) {
            const Point c = project(x + (rc * sine(way_ + 900) >> 10), y + (rc * sine(way_) >> 10), 0);
            nudge(frame, at + 3, cx + c.x, cy + c.y, second, opxy::draw::Paint::stroke);
        } else {
            conceal(frame, at + 3);
        }
    }

    // Air squeezed from under the low edge: long streaks fanning out from the
    // contact, more and longer as air rises, drifting outward while it rolls,
    // one streak a frame, each on its own sixth; still at the throw; gone when it lies flat.
    const u32 streaks = (air * 5 + 32768) >> 16;
    const i32 gust = 768 + static_cast<i32>(air * 666u >> 16);   // 0.75 to 1.4, Q10
    const bool breathing = lead.rolling && !reduced;
    if (breathing) state.breath += laps * static_cast<u32>(dt) * 2u;
        for (u32 j = 0; j < node::airs; ++j) {
        const u32 n_ = node::air + j;
        if (j >= streaks || (!lead.rolling && !state.poised)) { conceal(frame, n_); continue; }
        if (!fresh && breathing && (state.frames + j) % 6) continue;
        const i32 drift = static_cast<i32>(((state.breath >> 16) * 6144u) >> 16);   // 0 to 6 px, round and round
        const i32 out = state.radius + (5 + 6 * static_cast<i32>(j)) * unit + drift;
        const i32 angle = way + (static_cast<i32>(j) - 2) * 190;
        const i32 c = sine(angle + 900), s = sine(angle);
        if (s > 300) { conceal(frame, n_); continue; }   // behind the disk
        const Point p = project(out * c >> 10, out * s >> 10, 0);
        const i32 dx = c, dy = -(s * scene::sin_e >> 14);
        const Turn outward = along_of(dx, dy);
        put_turned(frame, n_, cx + p.x, cy + p.y, gust, outward, breathing ? second : third);
    }

    // The ring's ripples across the mirror in front of the disk, as many as
    // ring sets, from just beyond its rim out to the mirror's edge: none for a
    // dead slap, eight reaching the glass's edge for a 4 s bell. As the disk
    // falls flat they flare, outward a frame a ripple, and fade over the
    // ring's time, as bright as the ring is heard; at most three change a frame.
    const u32 ripples = (ring * 8 + 32768) >> 16;
    const i32 ringing = static_cast<i32>(spin::after_hundredths(slots[RING], material) * 1024u / 100u);   // Q10 s
    const i32 gap = ((scene::reach - 16) * unit - radius) / 7;
    u32 moved = 0;
    for (u32 j = 0; j < node::ripples; ++j) {
        const u32 n_ = node::ripple + j;
        if (j >= ripples) { conceal(frame, n_); continue; }
        const i32 r = radius + 16 * unit + static_cast<i32>(j) * gap;
        const i32 authored = scene::ripple * unit + static_cast<i32>(j) * scene::ripple_step;
        const i32 since = state.since - 34 * static_cast<i32>(j);
        u32 grey = third;
        if (!lead.rolling && since >= 0 && since < ringing)
            grey += static_cast<u32>(static_cast<i32>(brightest - third) * (ringing - since) / ringing * heard >> 15);
        const i32 size_ = (r << 10) / authored;
        const Node& d = frame.nodes[n_];
        if (d.x == cx && d.y == cy && d.scale == size_ && d.shade == grey && d.paint == opxy::draw::Paint::stroke) continue;
        if (!fresh && moved >= 3) continue;
        ++moved;
        put(frame, n_, cx, cy, size_, grey, opxy::draw::Paint::stroke);
    }
}
}
