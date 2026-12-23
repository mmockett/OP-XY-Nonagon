#pragma once
#include <opxy/hardware/AudioFormat.hpp>
#include "chain.h"

namespace fermi {
// One note: its own chain, and a partial for each of the chain's lowest
// ten modes.
struct Voice {
    chain::Chain chain;
    u32 phase[chain::voiced];   // Q32 cycles
    i32 amp[chain::voiced];     // the partial's level now, Q16 << 15
    u32 level[chain::voiced];   // the mode's amplitude, sqrt of its share of the energy, eased, Q16
    u32 plain[chain::voiced];   // 1 while the partial reads a plain sine rather than the body
    u32 inc[chain::voiced];     // the partial's increment, Q32 cycles a sample (0: silent)
    u32 fade[chain::voiced];    // its fade toward Nyquist, Q15
    u32 key;                    // the pitch and dispersion the increments were set for
    i32 dispersion;             // the stretch and the springs they were set for
    i32 springs;
    u32 turn;                   // which third of the modes this block measures
    u32 fresh;                  // 1 until the note's first block loads the chain
    u32 quiet;                  // 1 once a damped note has died away, until the next load
};
// State shared by every voice: the latest starting shape, made once for a
// seed, masses and mode and copied by every note.
struct Shared {
    i32 start[chain::most + 2];
    u32 key;                    // the seed, masses and mode it was made for, plus 1 (0: none)
    u32 level[chain::voiced];   // its modes' levels, Q16: a note's first block sounds them
    // The figures a block's controls make, kept while the controls stay.
    chain::Setup setup;
    i32 controls[8];            // the controls they were made from
    u32 configured;             // 1 once they hold
};
}
