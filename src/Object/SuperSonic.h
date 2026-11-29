#ifndef _SUPERSONIC_H
#define _SUPERSONIC_H

#include <stdbool.h>

// Super Sonic as the alpha has it (Sonic.c): a flag that changes his speeds, his balancing, his spin dash and his animations. The alpha's code never sets it (the transformation is not in it), so a debug build does
extern bool super_sonic_flag;

// Turns the flag on or off, with the speeds the alpha gives Super Sonic ($A00, $30, $100; $600, $C, $80 otherwise)
void SuperSonic_Set(bool on);

// The transformation in the levels (the user's design, as Sonic 3 & Knuckles does it: a second jump press in the air with 50 rings and all seven emeralds). It is for the levels only: the ending has its own, as the final game has it.
// A boss or miniboss beaten detransforms him and nothing transforms him until the next stage; Sonic 2's equivalent of that is the end zone, the signpost or the egg prison (SuperSonic_EndZone).
extern bool super_transform_locked;
bool SuperSonic_CanGo(void);
void SuperSonic_Go(void);
void SuperSonic_Detransform(void);   // (the one path out of it: the rings run out, or the end zone)
void SuperSonic_Tick(void);          // (once a frame while he is the player: a ring a second)
void SuperSonic_EndZone(void);
void SuperSonic_LevelStart(void);

#endif //_SUPERSONIC_H
