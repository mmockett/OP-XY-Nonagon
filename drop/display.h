#pragma once
#include <opxy/ui/PageHeader.hpp>
#include "amp.h"
#include "leidenfrost.h"

namespace drop {
// Matches resources.display in definition.json: paths, points, nodes, texts, palette.
using Frame = opxy::draw::Frame<3, 64, 48, 16, 16>;

// Nodes, as tools/make_panel.py writes them into panel.svg.fragment.
namespace node {
const u32 rim = 0,                      // each drop's rim: three reshaping outlines
          header = 3,                   // the two-page header's eight bar steps
          underside = 11,               // each drop's vapour layer, its bright underside
          spray = 14, sprays = 6,       // a boiling drop's spray
          spark = 20, sparks = 4,       // a floating drop's brief contacts
          stain = 24,                   // the water mark where the next drop lands
          teeth = 25,                   // the ratchet's teeth
          heat = 26, heats = 4,         // the heat's tempered rings on the iron (or frost)
          steam = 30,                   // each drop's steam, a plume as tall as it evaporates fast
          shadow = 33,                  // each drop's shadow on the iron, which the vapour lifts it off
          mark = 36, marks = 12;        // spatter dried on the iron, as many as the crackle
}

// The scene (make_panel.py has the same): X right, Y away, Z up, mm about the
// floor's centre; the camera 30 degrees above, parallel projection.
namespace scene {
const i32 cx = 188, cy = 148;           // px: the floor's centre
const i32 scale = 922;                  // the skillet, px a mm, Q10 (0.9)
const i32 drop_scale = 2662;            // the drops, px a mm, Q10 (2.6): drawn 2.6 times larger
const i32 sin_e = 512, cos_e = 887;     // Q10: 30 degrees
const i32 track_y = 35, track_r = 50;   // the ratchet's track, mm: its centre's Y and its radius
const i32 ring = 20;                    // px: the radius the rings are authored at
const i32 most = 3;                     // drops on screen
}

// A drop as the screen keeps it: the same physics the voice keeps.
struct ScreenDrop {
    physics::Drop drop;
    u32 used;          // 1 from its landing until it is gone
    u32 order;         // the note count it landed at: a new note takes the oldest's place
    u32 breath;        // the star's breathing as drawn, slowed, Q32 turns
    u32 key;           // its outline's geometry key
    u32 pulse;         // its pulses' phase, Q32: the vapour flashes at each wrap
    i32 flash;         // Q10 s left of a flash
};
// A spark at a drop's edge, for a moment.
struct Spark {
    i32 left;          // Q10 s left to show
    u32 drop, angle;   // which drop, and where round it (tenths of a degree)
};
struct DisplayState {
    opxy::draw::PageHeader header;
    opxy::draw::NoteTracker notes;
    nonagon_amp::Follower amp;          // the track's amp envelope, as the screen follows it (amp.h)
    u32 initialized, track, serial;
    u32 count;                          // notes landed since reset
    i32 owed;                           // blocks not yet stepped, Q10
    ScreenDrop drops[scene::most];
    u32 dice;                           // the sparks' random numbers
    Spark sparks[node::sparks];
};
}
