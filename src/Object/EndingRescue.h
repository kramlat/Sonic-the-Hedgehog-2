#ifndef _ENDINGRESCUE_H
#define _ENDINGRESCUE_H

#include <stdbool.h>
#include <stdint.h>

#include "Sst.h"

// The final game's trigger for the rescue plane and the birds ($CC): see EndingRescue.c
#define ObjId_EndingRescue 0xCC

void Obj_EndingRescue(Sst *self);

// (the Sky Fortress' Tornado code, which the rescue plane shares: Object/SFZObjects.c)
const uint8_t *SFZTornado_MappingsFor(bool tails_player);
void SFZTornado_PilotStep(bool tails_player, uint8_t *pilot_time, uint8_t *pilot_index);

#endif //_ENDINGRESCUE_H
