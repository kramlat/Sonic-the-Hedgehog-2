#ifndef _HPZSPINNER_H
#define _HPZSPINNER_H

#include "Sst.h"

// Hidden Palace's spinner, the mobile version's (object $FE, near the end of the table where nothing else is): a static arch with a hub, and an axle that turns through it with a spiked ball on one end and a green ball
// on the other. The turn is faked with mapping frames (tools/import_hpz_spinner.pl): the balls and the sleeve and rod of each arm come in sizes and lengths, 32 steps for a full turn, and one table (the DPLC table,
// src/Object/HPZSpinnerSteps.h) says for each step which tiles the balls' and the arms' windows hold, which frames to draw and whether the spiked ball is in front, where it hurts. Whichever arm is in front is drawn in
// front of the arch (priority 2), the other behind it (4).
void Obj_HPZSpinner(Sst *self);

// Where the spinner's art goes: everything is an offset from ArtTile_HPZSpinner, so moving it is that one number (and the two runs' gap below). Hidden Palace's list keeps the oxygen bubbles at $55B, the animals at $580, the B-Bat at $5A8 and
// the countdown numbers at $5E8, so the art takes the two free runs between them: $51E to $55A (offsets 0 to 60) for the spiked ball's window, the green ball's and the lit strip, and $5C2 to $5E7 (offsets 164 to 201) for
// the shaded strip and the arch (19 tiles: its alike tiles, flipped or not, are one)
#define ArtTile_HPZSpinner 0x51E
#define HPZSPINNER_SPIKE  0   // the spiked ball's window, 36 tiles
#define HPZSPINNER_ORB    36  // the green ball's window, 9 tiles
#define HPZSPINNER_LIT    45  // the lit arm's strip window, 12 tiles
#define HPZSPINNER_SHADE  164 // the shaded arm's, 12
#define HPZSPINNER_ARCH   176 // the arch's tiles (loaded once)
#define HPZSPINNER_ARCH_TILES 19
#define HPZSPINNER_STEPS  32  // a full turn
#define HPZSPINNER_SPIN_FRAMES 4 // the frames each step lasts

// The spiked ball's state (for tests and the hurt rule): is it drawn in front of the arch and hurting?
int HPZSpinner_SpikeInFront(const Sst *spinner);

#endif //_HPZSPINNER_H
