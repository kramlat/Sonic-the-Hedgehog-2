// Object $CC of the final game: the trigger for the rescue plane and the birds of the ending (s2.asm ObjCC, line 13530; it will be overhauled for the co-op ending). It is the Tornado that flies in from the left with
// the character in its cockpit, and its routine_secondary is the ending's middle: it stops at x $A0 (the clouds turn left and the birds come), then turns into the plane's picture frames (the characters seen from
// behind), flies off, makes the plane's helixes and the jump-off sprites, and shakes plane A into view (the plane's picture on plane A is scrolled in by ending_hscroll and ending_vscroll).
#include "Object/EndingRescue.h"
#include "Object/EndingCutScene.h"
#include "Object/EndingScenery.h"
#include "Object/EndingPlane.h"
#include "Object/SuperSonic.h"
#include "Object/Sonic.h"
#include "Object.h"
#include "SstLoad.h"
#include "MathUtil.h"
#include "Constants.h"
#include "EnginePalette.h"

extern const uint8_t Mappings_EndingHelix[]; // (Object/EndingPlane.c has it)
#include "Resource/Mappings/EndingTornado.h" // (Object/EndingPlane.c has it)

#define ArtTile_Tornado 0x500

typedef struct {
    int16_t bird_timer;   // 0x30
    uint8_t star_timer;   // 0x31
    uint16_t step;        // 0x32
    uint8_t birds_left;   // 0x35
    uint8_t pilot_index;  // 0x36
    uint8_t pilot_time;   // 0x37
    int16_t wait;         // 0x3C
    uint8_t tornado_frame;
} Own_EndingRescue;

enum { S_Fly = 0, S_Wait = 2, S_PlaneFrames = 4, S_Follow = 6, S_Scroll = 8, S_Stars = 0xA };

// word_A656: where the plane's frames are, one for each of the 28 steps (x, y)
static const int16_t plane_path[28][2] = {
    { 0xA0, 0x70 }, { 0xB0, 0x70 }, { 0xB6, 0x71 }, { 0xBC, 0x72 }, { 0xC4, 0x74 }, { 0xC8, 0x75 }, { 0xCA, 0x76 }, { 0xCC, 0x77 },
    { 0xCE, 0x78 }, { 0xD0, 0x79 }, { 0xD2, 0x7A }, { 0xD4, 0x7B }, { 0xD6, 0x7C }, { 0xD9, 0x7E }, { 0xDC, 0x81 }, { 0xDE, 0x84 },
    { 0xE1, 0x87 }, { 0xE4, 0x8B }, { 0xE7, 0x8F }, { 0xEC, 0x94 }, { 0xF0, 0x99 }, { 0xF5, 0x9D }, { 0xF9, 0xA4 }, { 0x100, 0xAC },
    { 0x108, 0xB8 }, { 0x112, 0xC4 }, { 0x11F, 0xD3 }, { 0x12C, 0xFA },
};

// off_A5FC: the mapping frame of each step, for the three runs
static const uint8_t plane_frames[3][28] = {
    { 7, 7, 7, 7, 8, 8, 8, 8, 8, 8, 8, 9, 9, 9, 0xA, 0xA, 0xA, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB },
    { 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4 },
    { 0x18, 0x18, 0x18, 0x18, 0x19, 0x19, 0x19, 0x19, 0x19, 0x19, 0x19, 9, 9, 9, 0xA, 0xA, 0xA, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB, 0xB },
};

// word_A766: where Super Sonic's frames fly, one for each of the 30 steps (x, y), and the frames they show (byte_A748)
static const int16_t super_path[30][2] = {
    { 0xC0, 0x90 }, { 0xB0, 0x91 }, { 0xA8, 0x92 }, { 0x9B, 0x96 }, { 0x99, 0x98 }, { 0x98, 0x99 }, { 0x99, 0x9A }, { 0x9B, 0x9C },
    { 0x9F, 0x9E }, { 0xA4, 0xA0 }, { 0xAC, 0xA2 }, { 0xB7, 0xA5 }, { 0xC4, 0xA8 }, { 0xD3, 0xAB }, { 0xDE, 0xAE }, { 0xE8, 0xB0 },
    { 0xEF, 0xB2 }, { 0xF4, 0xB5 }, { 0xF9, 0xB8 }, { 0xFC, 0xBB }, { 0xFE, 0xBE }, { 0xFF, 0xC0 }, { 0x100, 0xC2 }, { 0x101, 0xC5 },
    { 0x102, 0xC8 }, { 0x102, 0xCC }, { 0x101, 0xD1 }, { 0xFD, 0xD7 }, { 0xF9, 0xDE }, { 0xF9, 0x118 },
};
static const uint8_t super_frames[30] = {
    0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x12, 0x13, 0x13, 0x13, 0x13, 0x13, 0x13, 0x14, 0x14, 0x14,
    0x14, 0x15, 0x15, 0x15, 0x16, 0x16, 0x16, 0x16, 0x16, 0x16, 0x16, 0x16, 0x16, 0,
};

// word_A822: how plane A is shaken into view: (h, v) added to the scroll, 7 steps
static const int16_t shake[7][2] = { { -0x3A, 0x88 }, { -0xC, 0x22 }, { -8, 0x10 }, { -4, 8 }, { -2, 4 }, { -1, 2 }, { -1, 2 } };

// word_A874: where Super Sonic's last frame rises to (x, y), 8 steps
static const int16_t star_path[8][2] = { { 0x60, 0x88 }, { 0x50, 0x68 }, { 0x44, 0x46 }, { 0x3C, 0x36 }, { 0x36, 0x2A }, { 0x33, 0x24 }, { 0x31, 0x20 }, { 0x30, 0x1E } };

static bool Super(void) { return super_sonic_flag; }

// loc_A594: the player is put out of the picture ($200, 0)
static void HidePlayer(void) {
    player->x_pos.f.u = 0x200;
    player->y_pos.f.u = 0;
}

// sub_A58C: ... except in the Super Sonic run, where he is the one in the frames
static void HidePlayerUnlessSuper(void) {
    if (!Super())
        HidePlayer();
}

// sub_ABBA: the birds, one every 0 to $F frames, $14 of them
static void MakeBirds(Sst *self, Own_EndingRescue *own) {
    if (--own->bird_timer >= 0 || own->birds_left == 0)
        return;
    own->birds_left--;
    own->bird_timer = (int16_t)(random_seed.v & 0xF);
    Sst_SpawnCode(Obj_EndingBird, 0, 0);
}

// sub_A524: the character sits in the cockpit (or, for Super Sonic, drifts down onto it)
static void PlacePlayer(Sst *self, Own_EndingRescue *own) {
    const uint16_t run = ending_routine;
    if (run == EndingRun_SuperSonic) {
        if (own->step != 0) {
            own->step--;
            player->x_pos.v += 0x8000;
            player->y_pos.f.u++;
        } else {
            player->x_pos.f.u = 0xC0;
            player->y_pos.f.u = 0x90;
        }
        return;
    }
    player->y_pos.f.u = (int16_t)(self->y_pos.f.u - (run == EndingRun_Sonic ? 0x1C : 0x18));
    player->x_pos.f.u = self->x_pos.f.u;
    player->mapping_frame = 1; // (the sitting frame: the wait animation, its frame 0, a duration of 1)
    player->anim_frame = 0;
    player->anim = player->prev_anim = SonAnimId_Wait;
    player->anim_frame_timer = 1;
}

static void AnimateTornado(Sst *self, Own_EndingRescue *own) {
    own->tornado_frame = (uint8_t)((own->tornado_frame + 1) & 3);
    self->mapping_frame = (uint8_t)((ending_routine == EndingRun_Tails ? 4 : 0) + own->tornado_frame); // (Ani_objB2_a: frames 0-3, or 4-7 for Tails alone, at a speed of 0)
}

void Obj_EndingRescue(Sst *self) {
    Own_EndingRescue *own = (Own_EndingRescue *)self->own.u8;
    if (self->routine == 0) {
        self->mappings = Mappings_EndingTornado; // (the final's: frames 0-3 with Tails flying it, 4-7 with Sonic for Tails alone)
        self->art_tile = TILE_MAP(1, 0, 0, 0, ArtTile_Tornado);
        self->render_flags |= SST_RENDER_LEVEL;
        self->width_pixels = 0x60;
        self->priority = 3 * 0x80;
        if (ending_routine == EndingRun_Tails) {
            self->mapping_frame = 4;
        }
        self->x_pos.f.u = -0x10;
        self->y_pos.f.u = 0xC0;
        self->x_vel = 0x100;
        self->y_vel = -0x80;
        own->birds_left = 0x14;
        own->bird_timer = 0;
        EndingCutScene_DrawPlanePicture();
        dry_palette[2][0] = 0x0C00; // (the sky: the background colour, line 2 colour 0)
        self->routine = 2;
        Sst_Draw(self);
        return;
    }
    SFZTornado_PilotStep(ending_routine == EndingRun_Tails, &own->pilot_time, &own->pilot_index);
    switch (self->routine_secondary) {
    case S_Fly:
        if (self->x_pos.f.u != 0xA0) {
            Sst_MoveSprite2(self);
        } else {
            self->routine_secondary = S_Wait;
            own->wait = 0x480;
            own->step = 0x40;
            ending_plane_arrived = true;
            self->x_vel = self->y_vel = 0;
        }
        AnimateTornado(self, own);
        break;
    case S_Wait:
        MakeBirds(self, own);
        PlacePlayer(self, own);
        if (--own->wait >= 0) {
            AnimateTornado(self, own);
            break;
        }
        self->routine_secondary = S_PlaneFrames;
        own->wait = 2;
        own->step = 0;
        self->mapping_frame = 0;
        if (ending_routine != EndingRun_SuperSonic)
            self->mapping_frame = ending_routine == EndingRun_Tails ? 0x18 : 7;
        self->anim = 0;
        self->mappings = Mappings_EndingHelix;
        self->art_tile = TILE_MAP(0, 0, 0, 0, 0);
        self->x_pos.f.u = (int16_t)(self->x_pos.f.u - 0x14);
        self->y_pos.f.u = (int16_t)(self->y_pos.f.u + 0x14);
        HidePlayerUnlessSuper();
        break;
    case S_PlaneFrames:
        HidePlayerUnlessSuper();
        if (--own->wait >= 0)
            break;
        own->wait = 2;
        if (own->step >= 0x1C) {
            self->routine_secondary = S_Follow;
            own->wait = 0x60;
            own->star_timer = 0;
            own->step = 0;
            break;
        }
        self->mapping_frame = plane_frames[ending_routine / 2][own->step];
        self->x_pos.f.u = plane_path[own->step][0];
        self->y_pos.f.u = plane_path[own->step][1];
        own->step++;
        break;
    case S_Follow:
        if (--own->wait < 0) { // loc_A720: the plane's helixes and, but for Super Sonic, the jump-off sprites
            self->routine_secondary = S_Scroll;
            own->wait = 0;
            own->step = 0;
            Sst_SpawnCode(Obj_EndingHelix, 0, 0);
            if (!Super())
                Sst_SpawnCode(Obj_EndingJump, 0, 0);
            break;
        }
        if (!Super())
            break;
        if ((int8_t)--own->star_timer >= 0)
            break;
        own->star_timer = (uint8_t)(own->star_timer + 3);
        {
            const unsigned d0 = own->step; // (a byte offset: 4 for each step)
            own->step += 4;
            if (d0 >= 0x78)
                break;
            if (d0 < 0xC) { // (the first steps are Sonic's own sprite)
                player->x_pos.f.u = super_path[d0 / 4][0];
                player->y_pos.f.u = super_path[d0 / 4][1];
            } else {
                HidePlayer();
                self->x_pos.f.u = super_path[d0 / 4][0];
                self->y_pos.f.u = super_path[d0 / 4][1];
                self->mapping_frame = super_frames[d0 / 4];
            }
        }
        break;
    case S_Scroll:
        HidePlayer();
        if (--own->wait >= 0)
            break;
        own->wait = 2;
        if (own->step >= 0x1C) {
            self->routine_secondary = S_Stars;
            ending_plane_stands = true; // (the plane's status bit: Sonic and Tails jump off)
            own->star_timer = 0;
            own->step = 0;
            break;
        }
        ending_hscroll = (int16_t)(ending_hscroll + shake[own->step / 4][0]);
        ending_vscroll = (int16_t)(ending_vscroll + shake[own->step / 4][1]);
        own->step += 4;
        break;
    case S_Stars:
        if (!Super())
            break;
        self->mapping_frame = 0x17;
        if ((int8_t)--own->star_timer >= 0)
            break;
        own->star_timer = (uint8_t)(own->star_timer + 3);
        if (own->step >= 0x20)
            break;
        self->x_pos.f.u = star_path[own->step / 4][0];
        self->y_pos.f.u = star_path[own->step / 4][1];
        own->step += 4;
        break;
    }
    Sst_Draw(self);
}
