#ifndef _HPZOBJECTS_H
#define _HPZOBJECTS_H

#include "Sst.h"

void Obj_HPZEmerald(Sst *self);
void Obj_HPZWaterfall(Sst *self);
void Obj_CollapsingLedge(Sst *self);
void Obj_HPZBreakWall(Sst *self);

#define ArtTile_HPZSpikeBall 0x630 // (77 tiles: Hidden Palace's art lists leave $5E2 to $67F free, and the Jellygnite has $600 to $627; drawn in palette line 0, Sonic's, see tools/import_hpz_spikeball.pl)
void HPZSpikeBall_Setup(Sst *obj); // makes the object a spiked ball (it hurts; the art is written to VRAM): frame 2, 48 pixels across
#define ArtTile_HPZWoodBlock 0x5E2 // (16 tiles: Hidden Palace's art lists leave $5E2 to $67F free; the Jellygnite has $600 on)
const uint8_t *HPZWoodBlockMappings(void); // the wooden block's mappings: Casino Night's blue box (D4) in Hidden Palace

#endif //_HPZOBJECTS_H
