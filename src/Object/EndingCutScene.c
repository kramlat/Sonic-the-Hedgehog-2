// Object $CA of the final game: the cut scene at the end of the game (s2.asm ObjCA, line 13324). It is the conductor of the ending: it counts the frames (objoff_32) and, one routine after another, shows the four
// pictures (each fades in from white, waits and goes back to white: palette changers 4 and 6), then starts the character, the palette of the sky and the scrolling background, and finally sets the credits' trigger
// at frame $1140. This is the first half (the pictures); the rest (the characters, the scroll, the trigger objects) comes with their objects: the routines from $A are marked.
#include "Object/EndingCutScene.h"
#include "Object/PaletteChanger.h"
#include "Object/EndingRescue.h"
#include "Object/EndingScenery.h"
#include "Object/SuperSonic.h"
#include "EnginePalette.h"
#include "Level.h"
#include "Object/Sonic.h"
#include "Object/Tails.h"
#include "Object/CharControl.h"
#include <string.h>
#include "MathUtil.h"
#include "SstLoad.h"
#include "Object.h"
#include "Enigma.h"
#include "Video.h"
#include "Viewport.h"
#include "EngineConstants.h"

#define ArtTile_EndingPics 0x328

void LevelScroll_EndingDEZ(void); // (LevelScroll.c)
void LevelScroll_BackgroundOff(void);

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
#include "Resource/S2Ending/MapSonicPlane.h"
#include "Resource/S2Ending/MapTailsPlane.h"

enum { Pic_W = 12, Pic_H = 9, Pic_Col = 14, Pic_Row = 8 }; // (the pictures' size and place on plane A: PlaneMapToVRAM_H40 at planeLoc(64,14,8))

typedef struct {
    uint16_t picture;  // 0x2E: the next picture, in bytes (4 a picture)
    uint16_t frames;   // 0x32: the frames since the start
    int16_t wait;      // 0x3C
    int16_t clouds_timer; // 0x30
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

// The character, as loc_A2E0 and loc_A2F2 make him: Sonic (or Super Sonic) or Tails alone, in the player's slot with his control byte $81 (his own movement and his collisions with objects are off)
static void MakeCharacter(void) {
    memset(player, 0, sizeof(*player));
    if (ending_routine == EndingRun_Tails)
        Tails_BecomePlayer();
    else
        player->code = Obj_Sonic;
    OBJ_CONTROL(player) = 0x81;
}

// The plane's picture (what the vertical blank draws for Ending_VInt_Subrout 4): plane A is cleared and the picture, in the final Tornado's tiles, is put at column 22, row 33, 23 by 15. It is Sonic's plane for Tails alone, Tails' for the others
void EndingCutScene_DrawPlanePicture(void) {
    static uint8_t map[23 * 15 * 2];
    // The vertical blank's routine 4: the background (the stars) is wiped and the planes become 64 tiles tall, the rescue plane's picture being in the rows below the screen: in the scratch plane memory, A then B
    LevelScroll_BackgroundOff();
    Plane_UseScratchAt(&screen1p.plane_a, 0);
    Plane_UseScratchAt(&screen1p.plane_b, (size_t)PLANE_WIDTH * 64 * 2);
    Plane_Clear(&screen1p.plane_a);
    Plane_Clear(&screen1p.plane_b);
    Viewport_SetSize(SCREEN_WIDTH, SCREEN_HEIGHT, PLANE_WIDTH, 64);
    EniDec(ending_routine == EndingRun_Tails ? S2Ending_MapSonicPlane : S2Ending_MapTailsPlane, map, 0x8000 | 0x156);
    CopyTilemap(map, &screen1p.plane_a, PLANE_WIDEADD + PLANE_TALLADD + (size_t)33 * PLANE_ROW_BYTES + 22 * 2, 23, 15);
}

Sst *EndingCutScene_Start(void) {
    Sst *self = Sst_SpawnCode(Obj_EndingCutScene, 0, 0);
    if (self == NULL)
        return NULL;
    Own_EndingCutScene *own = (Own_EndingCutScene *)self->own.u8;
    self->routine = R_Wait2;
    own->wait = 0x60;
    own->clouds_timer = 1; // (objoff_30: the clouds' wait)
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
    if (ending_routine == EndingRun_SuperSonic) { // (the Super Sonic run: the flag and the rings each frame)
        super_sonic_flag = true;
        rings = 0x100;
    }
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
        // The pictures are over: plane A is cleared, the controls are locked and the logo's palette cycle runs; the character's palette comes in (changer 8, $C or $E by the run: $80 frames) and the routine moves on.
        // (The characters themselves are made here in the final: they come with their own stage.)
        MakeCharacter();
        Plane_Clear(&screen1p.plane_a);
        ending_controls_locked = true;
        ending_palcycle_flag = true;
        StartChanger(self, ending_routine == EndingRun_SuperSonic ? PalChange_SuperSonic : ending_routine == EndingRun_Tails ? PalChange_Tails : PalChange_Sonic, 0x80);
        own->wait = 0x40;
        break;
    case R_Character: { // the sky's palette comes in after the wait; the character floats at ($A0, $50) (Super Sonic: he runs)
        if (--own->wait < 0) {
            StartChanger(self, PalChange_Background, 0x80);
            own->wait = 0xC0;
        }
        player->anim = SonAnimId_Float2;
        player->x_pos.f.u = 0xA0;
        player->y_pos.f.u = 0x50;
        if (ending_routine == EndingRun_SuperSonic) {
            player->anim = SonAnimId_Walk;
            player->ground_vel = 0x1000;
        }
        break;
    }
    case R_Scroll: // the background falls for a while (SwScrl_DEZ, the camera still and a Y difference of $100); then the wait is $100 frames (Tails alone: $880)
        if (--own->wait >= 0) {
            LevelScroll_EndingDEZ();
            break;
        }
        self->routine += 2;
        own->wait = ending_routine == EndingRun_Tails ? 0x880 : 0x100;
        break;
    case R_Trigger: // the rescue plane comes when the wait is over; the clouds come all the while; at frame $1140 the credits
        if (own->frames == 0x1140) {
            self->routine += 2;
            ending_credits_trigger = true;
            break;
        }
        if (--own->wait == 0)
            Sst_SpawnCode(Obj_EndingRescue, 0, 0);
        if (--own->clouds_timer >= 0)
            break;
        own->clouds_timer = (int16_t)(random_seed.v & 0x1F);
        Sst_SpawnCode(Obj_EndingClouds, 0, 0);
        break;
    default:
        break;
    }
}
