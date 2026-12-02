#include "Object/CCZPropeller.h"
#include <stdio.h>
#include "SstLoad.h"
#include "ObjectSst.h"
#include "Object.h"
#include "Constants.h"
#include "Macros.h"
#include "Game.h"
#include "Level.h"
#include "Backend/VDP.h"
#include "Object/CharControl.h"
#include "Object/Sonic.h"
#include "Object/Tails.h"
#include "Object/CCZPropellerArt.h"
#include "SoundIds.h"
#include "Sound.h"

#define BLADE_HALF_WIDTH 0x14 // (the air is as wide as the blades, which are 40 pixels across: small enough to sit in the base)
#define MAP_PIECES 2

// The blades are written to VRAM in the frame they are in (every blower shows the same one): 8 tiles for the one that blows up or down, 8 for the one that blows sideways. Mappings: frame 0 the 64 by 8 pixel
// blades (two pieces of 4 tiles across), frame 1 the 8 by 64 ones (two of 4 down), in the third palette line, above the level's planes
static void Propeller_Piece(uint8_t *piece, int y, int x, uint8_t size, int tile) {
    const uint16_t word = (uint16_t)(0xE000 | (ArtTile_CCZPropeller + tile));
    piece[0] = (uint8_t)(int8_t)y;
    piece[1] = size;
    piece[2] = (uint8_t)(word >> 8);
    piece[3] = (uint8_t)word;
    piece[4] = (uint8_t)(x >> 8);
    piece[5] = (uint8_t)x;
}

static const uint8_t *Propeller_Mappings(void) {
    static uint8_t map[4 + 2 * (2 + MAP_PIECES * SPRITE_PIECE_SIZE_S3)];
    if (map[1] == 0) {
        const int frame_size = 2 + MAP_PIECES * SPRITE_PIECE_SIZE_S3;
        map[1] = 4;
        map[3] = (uint8_t)(4 + frame_size);
        uint8_t *f0 = map + 4, *f1 = map + 4 + frame_size;
        f0[1] = MAP_PIECES;
        f1[1] = MAP_PIECES;
        Propeller_Piece(f0 + 2, -4, -32, 0x0C, 0);
        Propeller_Piece(f0 + 2 + SPRITE_PIECE_SIZE_S3, -4, 0, 0x0C, 4);
        Propeller_Piece(f1 + 2, -32, -4, 0x03, 8);
        Propeller_Piece(f1 + 2 + SPRITE_PIECE_SIZE_S3, 0, -4, 0x03, 12);
    }
    return map;
}

static int blades_shown = -1;

static void Propeller_Upload(void) {
    const int frame = (frame_count >> 1) & (CCZPROPELLER_FRAMES - 1);
    if (frame == blades_shown)
        return;
    blades_shown = frame;
    VDP_SeekVRAM((size_t)ArtTile_CCZPropeller * 32);
    VDP_WriteVRAM(CCZPropeller_V[frame], sizeof(CCZPropeller_V[frame]));
    VDP_WriteVRAM(CCZPropeller_H[frame], sizeof(CCZPropeller_H[frame]));
}

// The strength it blows with now: the subtype's, swelling and fading when bit 3 is set
static int Propeller_Strength(const Sst *self) {
    const int base = self->subtype & 7;
    if (!(self->subtype & 8))
        return base;
    const int phase = (frame_count >> 1) & 0x3F;
    const int swell = phase < 0x20 ? phase : 0x3F - phase; // 0 to 31 and back
    return base * (16 + swell) / 47;
}

static int16_t Approach(int16_t value, int target, int step) {
    if (value < target - step)
        return (int16_t)(value + step);
    if (value > target + step)
        return (int16_t)(value - step);
    return (int16_t)target;
}

// One character in the air: `dir` is +1 toward larger x or y, -1 toward smaller (up, or left)
static void Propeller_Blow(Sst *self, Sst *chr, bool horizontal, int dir, int strength) {
    if (chr->routine != 2 || OBJ_CONTROL(chr) != 0)
        return;
    const int reach = 0x50 + strength * 0x1C;
    const int16_t dx = (int16_t)(chr->x_pos.f.u - self->x_pos.f.u), dy = (int16_t)(chr->y_pos.f.u - self->y_pos.f.u);
    const int across = horizontal ? dy : dx;
    const int along = (horizontal ? dx : dy) * dir;
    if (across < -BLADE_HALF_WIDTH || across > BLADE_HALF_WIDTH || along < 8 || along > reach)
        return;
    const int speed = (0x800 + strength * 0x280) * (reach - along) / reach + 0x100; // the air thins out with the distance from the blades
    const int step = 0x120 + strength * 0x40; // (a powerful blower: it beats gravity, which takes $38 a frame, many times over, even at its gentlest)
    const bool in_air = (chr->status & SST_PSTATUS_IN_AIR) != 0;
    if (!horizontal || in_air) { // the pose WFZ's propellers put a character in: arms out, floating, turning
        Scratch_Sonic *sc = (Scratch_Sonic *)chr->own.u8;
        if (sc->flip_angle == 0) {
            sc->flip_angle = 1;
            chr->anim = 0x0F; // SonAnimId_Float2
            sc->flips_remaining = 0x7F;
            sc->flip_speed = 8;
        }
    }
    if (!horizontal) {
        if (!in_air) { // (it lifts a character off the ground at any strength)
            chr->status |= SST_PSTATUS_IN_AIR;
            chr->status &= (uint8_t)~SST_PSTATUS_OBJECT_STAND;
        }
        chr->y_vel = Approach(chr->y_vel, dir * speed, step);
    } else if (in_air) {
        chr->x_vel = Approach(chr->x_vel, dir * speed, step);
    } else {
        chr->ground_vel = Approach(chr->ground_vel, dir * (speed / 2), step / 4 + 4);
    }
}

void Obj_CCZPropeller(Sst *self) {
    if (self->routine == 0) {
        const bool horizontal = (self->subtype & 0x10) != 0;
        self->mappings = Propeller_Mappings();
        self->mapping_frame = horizontal ? 1 : 0;
        self->art_tile = 0;
        self->render_flags |= SST_RENDER_LEVEL;
        self->priority = 4 * 0x80;
        self->width_pixels = 0x14;
        self->collision_flags = 0;
        blades_shown = -1;
        self->routine += 2;
    }
    Propeller_Upload();
    const bool horizontal = (self->subtype & 0x10) != 0;
    const int dir = horizontal ? ((self->render_flags & SST_RENDER_X_FLIP) ? -1 : 1) : ((self->render_flags & SST_RENDER_Y_FLIP) ? 1 : -1);
    const int strength = Propeller_Strength(self);
    if (!debug_use)
        Propeller_Blow(self, player, horizontal, dir, strength);
    if (TAILS_OBJ->code != NULL)
        Propeller_Blow(self, TAILS_OBJ, horizontal, dir, strength);
    if ((frame_count & 0x1F) == 0 && (self->render_flags & SST_RENDER_ON_SCREEN))
        PlaySound(sfx_Helicopter); // (the Wing Fortress propellers' sound: every 32nd frame, while it is on the screen)
    SstOnScreenTest(self);
}

const char *CCZPropeller_SubtypeName(int subtype) {
    static char names[0x20][48];
    if (subtype < 0 || subtype >= 0x20)
        return (const char *)0;
    if (names[subtype][0] == 0) {
        static const char *const word[8] = { "draught", "light", "gentle", "steady", "firm", "strong", "very strong", "gale" };
        snprintf(names[subtype], sizeof(names[subtype]), "%s%s, %s", (subtype & 0x10) ? "Sideways, " : "Up/down, ", (subtype & 8) ? "swelling" : "constant", word[subtype & 7]);
    }
    return names[subtype];
}
