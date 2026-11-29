#ifndef _PALETTECHANGER_H
#define _PALETTECHANGER_H

#include "Sst.h"

// The final game's "palette changing handler" (object $C9: the title screen's, and the ending sequence's): its subtype picks one of eight changes (a palette to take the colours to, where it goes, how many colours, how
// many frames between steps and how many steps), it loads that palette as the fade's target and then moves the current palette towards it a step at a time, and goes when the steps are done. The ending's cut scene (object $CA)
// makes it for the pictures' palette (4 and 6: from white to the pictures' colours and back to white), Sonic's (8), the background's ($A), Super Sonic's ($C) and Tails' ($E); 0 and 2 are the title's emblem (from black) and background.
#define ObjId_PaletteChanger 0xC9

enum { PalChange_Emblem = 0, PalChange_TitleBackground = 2, PalChange_PhotosIn = 4, PalChange_PhotosOut = 6, PalChange_Sonic = 8, PalChange_Background = 0xA, PalChange_SuperSonic = 0xC, PalChange_Tails = 0xE };

void Obj_PaletteChanger(Sst *self);

#endif //_PALETTECHANGER_H
