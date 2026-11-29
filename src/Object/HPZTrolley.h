#ifndef _HPZTROLLEY_H
#define _HPZTROLLEY_H

#include "Sst.h"

// Hidden Palace's cable trolley (object $FC): a gold wheeled trolley on a diagonal cable (the cable is the level's own art), with a chain of round links and the grabber hook at the end of it. A character that takes
// hold of the hook sets it going: it rides down the cable the way it faces as far as the subtype says (the number of half chunks, 64 pixels each, it travels across), with a rocket flame while it is pulled; when
// everyone has let go it comes back up, gradually. The art as it is leans down to the LEFT, so a trolley that is not flipped (the object's x flip) goes down to the left and a flipped one down to the right. The body and
// the flame are one object (multi-draw: the flame is a child of the body), flipped for its facing; the chain and the hook are a second one, drawn the same whichever way it faces (they hang straight down) but placed
// by the facing as the physics is. Made by tools/import_hpz_trolley.pl.
void Obj_HPZTrolley(Sst *self);

// Where its art goes: from ArtTile_HPZTrolley on, one window of 57 tiles (so moving it is this one number). THE PLACE IS NOT SETTLED: $630 is where Hidden Palace's resident spiked ball is (HPZObjects.h), which this
// shares until a place is picked for both; the body's tiles are brought in for the pose it shows and the flame's for the size it shows, the link and the hook once
#define ArtTile_HPZTrolley 0x630
#define HPZTROLLEY_BODY  0   // the body's window, 43 tiles
#define HPZTROLLEY_FLAME 43  // the flame's, 4
#define HPZTROLLEY_LINK  47  // the chain's link, 1
#define HPZTROLLEY_HOOK  48  // the hook, 9
#define HPZTROLLEY_TILES 57

// The cable's grade is the one the cable is drawn at in the level's own art (the user: "the green part can give you the grade"): from their two crops of it it drops about 1.7 to 1.9 for each pixel across, so 2 down for 1 across (63 degrees),
// going down to the RIGHT in both; the body's own lean (71 degrees) is not it. Not measured from files (the crops were pictures only): change these two numbers if the cable is another grade
#define HPZTROLLEY_SLOPE_DOWN   2
#define HPZTROLLEY_SLOPE_ACROSS 1

#define HPZTROLLEY_HALF_CHUNK 64 // pixels along the cable (across) for each unit of the subtype

// Where the chain hangs from, across from the body's middle toward the way it faces (the physics follows the facing, the drawing does not): 0 until the art says otherwise
#define HPZTROLLEY_HANG_ACROSS 0

// Where it is along its cable, in 1/256 of a pixel across (for the tests), whether someone holds the hook, and the object that is the chain and the hook
int32_t HPZTrolley_Progress(const Sst *trolley);
int HPZTrolley_Holders(const Sst *trolley);
const Sst *HPZTrolley_Chain(const Sst *trolley);

#endif //_HPZTROLLEY_H
