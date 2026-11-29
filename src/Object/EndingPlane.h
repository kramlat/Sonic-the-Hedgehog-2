#ifndef _ENDINGPLANE_H
#define _ENDINGPLANE_H

#include "Sst.h"

// The rescue plane's helixes ($CF) and Sonic and Tails jumping off the plane ($CE) in the final game's ending. See EndingPlane.c
#define ObjId_EndingHelix 0xCF
#define ObjId_EndingJump 0xCE

void Obj_EndingHelix(Sst *self);
void Obj_EndingJump(Sst *self);

#endif //_ENDINGPLANE_H
