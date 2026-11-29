#ifndef _BRASSEGGMAN_H
#define _BRASSEGGMAN_H

#include "Sst.h"

// Hidden Palace's Brass Eggman (object $FB), the mobile version's boss: Eggman in his pod with a brass horn, valves and a slide trombone. He rises, plays 3 random notes of the do re mi scale, hovers to the other side,
// turns round and plays 3 more; if the water has risen he then sinks (and can be hit once), and rises again, blasts a note and starts over. Each note does something to the arena (BrassEggman_Note): C an earthquake
// with spiked mines and loose rocks falling, D, E and F raise the water to a quarter, a half and all the way up the screen, G lowers it to where it was, A makes every mine blow up at once, B makes them sink
// when the water has risen. He takes Boss_Hits(8) hits. THE ARENA'S TRIGGER, ITS MUSIC AND ITS LIMITS ARE THE DYNAMIC LEVEL EVENTS' (not built): this object is placed in the arena at its middle and takes the
// camera's lower limit (limit_btm2) as the floor.
#define ObjId_BrassEggman 0xFB
void Obj_BrassEggman(Sst *self);

// Where its art goes (placeholder): one window of 151 tiles from ArtTile_BrassEggman on (so moving it is this one number): the body 0, the elbow 48, the valves 63, the cap 78, the slide 82, the face 94 (the face it
// shows), the horn 106 (the bell it shows), the flame 145 (the flame it shows); the spiked mines are HPZSpikeBall's (HPZObjects.h) and the rocks' eight tiles are at ArtTile_BrassRocks
#define ArtTile_BrassEggman 0x300
#define ArtTile_BrassRocks  0x5EC // (eight tiles, between the countdown numbers and the Jellygnite: the bubbles at $55B, the animals at $580 and the countdown at $5E8 stay)
#define BRASSEGGMAN_BODY   0
#define BRASSEGGMAN_ELBOW  48
#define BRASSEGGMAN_VALVES 63
#define BRASSEGGMAN_CAP    78
#define BRASSEGGMAN_SLIDE  82
#define BRASSEGGMAN_FACE   94
#define BRASSEGGMAN_HORN   106
#define BRASSEGGMAN_FLAME  145
#define BRASSEGGMAN_TILES  151

// What he is doing (BrassEggman_State)
enum { St_Rise, St_Note, St_Hover, St_Turn, St_Sink, St_Vulnerable, St_Rebound, St_Defeated };

// The notes: 0 to 6 are C, D, E, F, G, A, B. Plays the note's sound and does what it does (the boss's own call; the tests use it)
void BrassEggman_Note(Sst *boss, int note);

// For the tests: what he is doing (the enum in BrassEggman.c), whether he can be hit, how many mines there are
int BrassEggman_State(const Sst *boss);
int BrassEggman_Vulnerable(const Sst *boss);
int BrassEggman_Mines(void);
int BrassEggman_Played(const Sst *boss);               // notes played so far
void BrassEggman_PickNotes(int (*f)(void));             // the tests choose the notes (NULL: random)
void BrassEggman_LoadArt(void);                         // his art, the mines' and the rocks' to VRAM (the arena's PLC will call it)

#endif //_BRASSEGGMAN_H
