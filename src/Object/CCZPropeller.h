#ifndef _CCZPROPELLER_H
#define _CCZPROPELLER_H

#include "Sst.h"

// Cyber City's blower (object $F0): just the fan blades, which sit on the purple bases' tops (the bases are the level's own blocks); they turn, play the helicopter sound as Wing Fortress' propellers do, and blow
// whoever is in the column of air they face. The subtype's bits: 0-2 the strength (0 a strong draught to 7 a gale: how far the air reaches and how hard it blows; even the gentlest lifts a character), 3 the strength swells and fades, 4 horizontal.
// The vertical blower blows up, and down when the object is flipped vertically; the horizontal one blows right, and left when it is flipped horizontally.
void Obj_CCZPropeller(Sst *self);
const char *CCZPropeller_SubtypeName(int subtype); // (what the level editor calls a subtype)

#define ArtTile_CCZPropeller 0x3A6 // (16 tiles: the blades' two sets of 8; Cyber City's art ends at $3A5)

#endif //_CCZPROPELLER_H
