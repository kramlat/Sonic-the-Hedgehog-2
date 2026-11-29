// Object $CA of the final game: the cut scene at the end of the game (s2.asm ObjCA, line 13324). It is the conductor of the ending: it counts the frames (objoff_32) and, one routine after another, shows the four
// pictures (each fades in from white, waits and goes back to white: palette changers 4 and 6), then starts the character, the palette of the sky and the scrolling background, and finally sets the credits' trigger
// at frame $1140. This is the first half (the pictures); the rest (the characters, the scroll, the trigger objects) comes with their objects: the routines from $A are marked.
#include "Object/EndingCutScene.h"
#include "Object/PaletteChanger.h"
#include "SstLoad.h"
#include "Object.h"
#include "Enigma.h"
#include "Video.h"
#include "Viewport.h"
#include "EngineConstants.h"

#define ArtTile_EndingPics 0x328

uint16_t ending_routine;
bool ending_credits_trigger;
bool ending_palcycle_flag;
bool ending_controls_locked;
bool ending_plane_arrived;
bool ending_plane_stands;
int16_t ending_hscroll, ending_vscroll;

#include "Resource/S2Ending/Map1.h"
#include "Resource/S2Ending/Map2.h"
#include "Resource/S2Ending/Map3.h"
#include "Resource/S2Ending/Map4.h"

enum { Pic_W = 12, Pic_H = 9, Pic_Col = 14, Pic_Row = 8 }; // (the pictures' size and place on plane A: PlaneMapToVRAM_H40 at planeLoc(64,14,8))

typedef struct {
    uint16_t picture;  // 0x2E: the next picture, in bytes (4 a picture)
    uint16_t frames;   // 0x32: the frames since the start
    uint16_t wait;     // 0x3C
} Own_EndingCutScene;

enum { R_Start = 0, R_Wait1 = 2, R_Pal6 = 4, R_Wait2 = 6, R_Picture = 8, R_Character = 0xA, R_Scroll = 0xC, R_Trigger = 0xE };

static void StartChanger(Sst *self, uint8_t subtype, uint16_t wait) {
    Own_EndingCutScene *own = (Own_EndingCutScene *)self->own.u8;
    Sst *changer = Sst_SpawnCode(Obj_PaletteChanger, 0, 0);
    if (changer != NULL)
        changer->subtype = subtype;
    self->routine += 2;
    own->wait = wait;
}

// loc_A256's body for a picture: its map decoded with the pictures' tile as base and put on plane A
static void DrawPicture(int number) {
    static const uint8_t *const maps[4] = { S2Ending_Map1, S2Ending_Map2, S2Ending_Map3, S2Ending_Map4 };
    static uint8_t map[Pic_W * Pic_H * 2];
    EniDec(maps[number], map, ArtTile_EndingPics);
    CopyTilemap(map, &screen1p.plane_a, PLANE_WIDEADD + PLANE_TALLADD + (size_t)Pic_Row * PLANE_ROW_BYTES + Pic_Col * 2, Pic_W, Pic_H);
}

Sst *EndingCutScene_Start(void) {
    Sst *self = Sst_SpawnCode(Obj_EndingCutScene, 0, 0);
    if (self == NULL)
        return NULL;
    Own_EndingCutScene *own = (Own_EndingCutScene *)self->own.u8;
    self->routine = R_Wait2;
    own->wait = 0x60;
    own->frames = 1; // (objoff_30)
    ending_plane_arrived = false;
    ending_plane_stands = false;
    ending_hscroll = ending_vscroll = 0;
    if (ending_routine == EndingRun_Tails) { // (Tails alone has no pictures: the fourth is already past, and he waits longer)
        own->picture = 0x10;
        own->wait = 0x100;
    }
    return self;
}

int EndingCutScene_PicturesShown(const Sst *self) {
    const Own_EndingCutScene *own = (const Own_EndingCutScene *)self->own.u8;
    return own->picture / 4;
}

void Obj_EndingCutScene(Sst *self) {
    Own_EndingCutScene *own = (Own_EndingCutScene *)self->own.u8;
    own->frames++;
    switch (self->routine) {
    case R_Start: // the pictures' palette comes in from white: a wait of $180 frames
        StartChanger(self, PalChange_PhotosIn, 0x180);
        break;
    case R_Wait1:
    case R_Wait2:
        if ((int16_t)--own->wait < 0)
            self->routine += 2;
        break;
    case R_Pal6: // ... and goes back to white
        StartChanger(self, PalChange_PhotosOut, 0x80);
        break;
    case R_Picture:
        if (own->picture < 0x10) {
            DrawPicture(own->picture / 4);
            own->picture += 4;
            self->routine = R_Start;
            break;
        }
        // The pictures are over: the plane is cleared, the controls are locked and the logo's palette cycle runs; the character's palette comes in (changer 8, $80 frames) and the routine moves on
        ending_controls_locked = true;
        ending_palcycle_flag = true;
        StartChanger(self, PalChange_Sonic, 0x80);
        own->wait = 0x40;
        break;
    default: // R_Character and after: the characters, the scroll and the trigger (the next stage)
        break;
    }
}
