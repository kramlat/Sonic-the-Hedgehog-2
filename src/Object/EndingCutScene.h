#ifndef _ENDINGCUTSCENE_H
#define _ENDINGCUTSCENE_H

#include <stdbool.h>
#include <stdint.h>

#include "Sst.h"

// The final game's cut scene at the end of the game (object $CA, "the conductor" of the ending): see EndingCutScene.c

/// The run the character and the emeralds pick (the final's Ending_Routine): Sonic, Super Sonic (seven emeralds, and not Tails alone), or Tails alone
enum { EndingRun_Sonic = 0, EndingRun_SuperSonic = 2, EndingRun_Tails = 4 };

extern uint16_t ending_routine;      // (EndingRun_*)
extern bool ending_credits_trigger;  // (the cut scene has finished: the credits come next)
extern bool ending_palcycle_flag;    // (the logo's palette cycle runs from the pictures' end)
extern bool ending_controls_locked;  // (the characters do not answer the pad)
extern bool ending_plane_arrived;    // (the plane has come to its place: the clouds go left; CutScene objoff_34)
extern bool ending_plane_stands;     // (the plane's status bit p1_standing: it has come to rest and Sonic and Tails jump off)
extern int16_t ending_hscroll;       // (Horiz_Scroll_Buf: plane A's scroll as the game moves it, which the plane's pieces follow)
extern int16_t ending_vscroll;       // (Vscroll_Factor_FG)

/// The ending's first object: the pictures' routine, as EndingSequence makes it (routine 6, the wait of $60 frames, or $100 and the pictures skipped for Tails alone)
Sst *EndingCutScene_Start(void);
/// Clears plane A and draws the plane's picture on it, below the screen (the rescue plane's start)
void EndingCutScene_DrawPlanePicture(void);
void Obj_EndingCutScene(Sst *self);

/// The picture the cut scene draws next (0-3); 4 when all are shown
int EndingCutScene_PicturesShown(const Sst *self);

#endif //_ENDINGCUTSCENE_H
