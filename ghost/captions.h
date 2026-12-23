#pragma once
// The header's captions, in real units, for display.cpp. Each fits its
// column on the device: values 53 px or less at 20 px, titles 56 at 10
// (tests/sound.cpp measures every one).
#include <opxy/ui/PageHeader.hpp>
#include <opxy/sampling/SampleOverview.hpp>
#include "ghost.h"

namespace ghost {
namespace captions {
using namespace opxy::draw;

const char* const vowel_names[vowel_count] = {"air", "oo", "oh", "ah", "eh", "ee"};   // air: breath alone

inline char* put(char* out, u32 value) {
    char digits[10];
    u32 n = 0;
    do { digits[n++] = char('0' + value % 10); value /= 10; } while (value);
    while (n) *out++ = digits[--n];
    *out = '\0';
    return out;
}
// value / 10^places as "1.5" or "0.03".
inline char* decimal(char* out, u32 value, u32 places) {
    u32 scale = 1;
    for (u32 i = 0; i < places; ++i) scale *= 10;
    out = put(out, value / scale);
    *out++ = '.';
    u32 rest = value % scale;
    for (u32 i = places; i; --i) { u32 s = 1; for (u32 k = 1; k < i; ++k) s *= 10; *out++ = char('0' + rest / s % 10); }
    *out = '\0';
    return out;
}
inline void append(char (&value)[header_capacity], const char* unit) {
    u32 at = 0;
    while (at < header_capacity - 1 && value[at]) ++at;
    for (u32 i = 0; unit[i] && at < header_capacity - 1; ++i) value[at++] = unit[i];
    value[at] = '\0';
}
inline void percent(char (&value)[header_capacity], u32 level16) {
    put(value, (level16 * 100 + 32768) >> 16);
    append(value, "%");
}

inline void fill(const opxy::SampleScreenInput& input, bool has_sample, char (&values)[8][header_capacity]) {
    const u32 ring = ring_ms(level(input.normalized(params::Id::Ring).toQ31()));
    // ring in seconds throughout: "150ms" runs into the next column on the
    // device, "0.15s" fits.
    if (ring < 995) decimal(values[kRing], (ring + 5) / 10, 2);
    else decimal(values[kRing], (ring + 50) / 100, 1);
    append(values[kRing], "s");
    const u32 position = vowel_position(level(input.normalized(params::Id::Voice).toQ31()));
    copy(values[kVoice], header_capacity, vowel_names[(position + 32768) >> 16]);
    percent(values[kSplit], level(input.normalized(params::Id::Split).toQ31()));
    // trade: seconds for the halves to swap and swap back.
    const u32 trade = trade_mhz(level(input.normalized(params::Id::Trade).toQ31()));
    if (!trade) copy(values[kTrade], header_capacity, "still");
    else if (trade >= 100) { decimal(values[kTrade], (10000 + trade / 2) / trade, 1); append(values[kTrade], "s"); }
    else { put(values[kTrade], (1000 + trade / 2) / trade); append(values[kTrade], "s"); }
    const u32 beat = beat_mhz(level(input.normalized(params::Id::Beat).toQ31()));
    if (!beat) copy(values[kBeat], header_capacity, "0Hz");
    else { decimal(values[kBeat], (beat + 50) / 100, 1); append(values[kBeat], "Hz"); }
    const u32 orbit = level(input.normalized(params::Id::Orbit).toQ31()), circle = orbit_mhz(orbit);
    if (!orbit) copy(values[kOrbit], header_capacity, "front");
    else if (!circle) percent(values[kOrbit], orbit_spread(orbit));
    else { decimal(values[kOrbit], (10000 + circle / 2) / circle, 1); append(values[kOrbit], "s"); }   // seconds a circle
    const u32 cm = near_cm(level(input.normalized(params::Id::Near).toQ31()));
    if (cm >= 100) { decimal(values[kNear], (cm + 5) / 10, 1); append(values[kNear], "m"); }
    else { put(values[kNear], cm); append(values[kNear], "cm"); }
    // bed: the sample's share, or without one the whisper's.
    percent(values[kBed], bed_share(level(input.normalized(params::Id::Bed).toQ31()), has_sample));
}

// Shift (resources.stockShift): encoders 1, 2 and 4 turn the stock sampler's
// start, both markers together (the window, keeping its length) and end, the
// stretch of the sample the bed plays; encoder 3 its gain.
const char* const shift_titles[4] = {"start", "window", "gain", "end"};

// The sample's gain as stock steps it (SampleOverview.gain, #400), signed:
// +0, -12, +20; nothing when unknown.
inline void gain_caption(char (&value)[header_capacity], i32 gain) {
    value[0] = '\0';
    if (gain == gain_unavailable) return;
    value[0] = gain < 0 ? '-' : '+';
    put(value + 1, u32(gain < 0 ? -gain : gain));
}

// Frames as seconds: 0.62s, 12.4s, 123s, and from 1000 s whole minutes, 17m.
inline void seconds(char (&value)[header_capacity], u32 frames, u32 rate) {
    const u32 per = rate / 100 ? rate / 100 : 1, hundredths = frames / per;
    if (hundredths < 1000) decimal(value, hundredths, 2);
    else if (hundredths < 10000) decimal(value, hundredths / 10, 1);
    else if (hundredths < 100000) put(value, hundredths / 100);
    else { put(value, hundredths / 6000); append(value, "m"); return; }
    append(value, "s");
}

// While Shift is held, the row the encoders turn names what Shift edits, as
// the stock header does: the start and end at their times in the sample, the
// window at its length, and the gain in stock's steps (with no gain known,
// its cell is blank). titles and values are indexed by slot.
inline void shift_row(const opxy::SampleScreenInput& input, const opxy::u8 (&pages)[2][4], const SampleOverview& o, const char* (&titles)[8],
                      char (&values)[8][header_capacity]) {
    if (!input.isShiftHeld()) return;
    u32 page = 0;   // as page_header finds it
    for (u32 col = 0; col < 4; ++col)
        if (pages[1][col] != pages[0][col] && input.shown(col) == pages[1][col]) page = 1;
    const bool known = o.assigned && o.loaded && o.frames && o.rate;
    const u32 end = o.end && o.end <= o.frames ? o.end : o.frames, begin = o.begin < end ? o.begin : 0;
    const u32 marks[4] = {begin, end - begin, 0, end};
    for (u32 col = 0; col < 4; ++col) {
        const u32 slot = pages[page][col];
        titles[slot] = shift_titles[col];
        if (col == 2) {
            gain_caption(values[slot], o.gain);
            if (o.gain == gain_unavailable) titles[slot] = "";
        } else if (known) seconds(values[slot], marks[col], o.rate);
        else copy(values[slot], header_capacity, "-");
    }
}
}
}
