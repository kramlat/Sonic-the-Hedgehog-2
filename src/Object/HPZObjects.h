#ifndef _HPZOBJECTS_H
#define _HPZOBJECTS_H

#include "Sst.h"

void Obj_HPZEmerald(Sst *self);
void Obj_HPZWaterfall(Sst *self);
void Obj_CollapsingLedge(Sst *self);
void Obj_HPZBreakWall(Sst *self);

const uint8_t *HPZWoodBlockMappings(void); // the wooden block's mappings: Casino Night's blue box (D4) in Hidden Palace

#endif //_HPZOBJECTS_H
