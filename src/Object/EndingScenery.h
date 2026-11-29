#ifndef _ENDINGSCENERY_H
#define _ENDINGSCENERY_H

#include "Sst.h"

// The ending's scenery objects of the final game: the clouds ($CB) and the birds ($CD). See EndingScenery.c
#define ObjId_EndingClouds 0xCB
#define ObjId_EndingBird 0xCD

void Obj_EndingClouds(Sst *self);
void Obj_EndingBird(Sst *self);

#endif //_ENDINGSCENERY_H
