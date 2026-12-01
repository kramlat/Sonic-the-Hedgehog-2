// Hidden Palace's cable trolley: see HPZTrolley.h. The taking hold of the hook is the Sky Fortress hang bar's (Obj_SFZHang): a character in the air comes into the box, is held by it (his control is the
// object's, his animation the hanging one), and a jump lets go (a wait before he can take hold again, longer if he holds a direction).
#include "Object/HPZTrolley.h"
#include "SstLoad.h"
#include "ObjectSst.h"
#include "Object.h"
#include "Constants.h"
#include "Game.h"
#include "Backend/VDP.h"
#include "Object/CharControl.h"
#include "Object/Tails.h"
#include "Level.h"

#include "Macros.h"

#include "Resource/Art/HPZTrolley.h"
#include "Resource/Mappings/HPZTrolley.h"
#include "Object/HPZTrolleyFrames.h"

enum { TrolleyRoutine_Init = 0, TrolleyRoutine_Run = 2, TrolleyRoutine_Chain = 4 };
enum { Frame_None = 0, Frame_Body1 = 1, Frame_Body2 = 2, Frame_FlameBig = 3, Frame_FlameSmall = 4, Frame_Link = 5, Frame_Hook = 6 };

#define PULL_SPEED   0x200 // 1/256 of a pixel across, a frame: 2 pixels across while it is pulled
#define RETURN_SPEED 0x080 // and half a pixel back up while it comes back: gradually
#define LINKS        5
#define CHAIN_TOP    14    // from the body's middle down to the first link
#define LINK_STEP    8
#define FLAME_BACK   10    // the flame leaves the body this far back (across) and up
#define FLAME_UP     18
#define WHEEL_FRAMES 4     // frames of each wheel pose while it moves
#define HANG_BELOW   0x1C  // a hanging character's middle is this far below the hook: the hanging frames have the hands this far above it (their top piece starts at -$20), so that he holds the hook, not the chain above it

typedef struct {
    int16_t start_x, start_y;
    int32_t progress;       // along the cable, 1/256 of a pixel across
    int16_t max_across;     // how far it goes: the subtype's half chunks
    uint8_t holding[2];     // the first character, Tails
    uint8_t wait[2];
    uint8_t pose, pose_timer;
    uint8_t body_loaded, flame_loaded;
    uint8_t chain;          // the slot of the object that draws the chain and the hook
} Own_HPZTrolley;

static void Load(int dest, int src, int tiles) {
    VDP_SeekVRAM((size_t)(ArtTile_HPZTrolley + dest) * 0x20);
    VDP_WriteVRAM(Art_HPZTrolley + (size_t)src * 0x20, (size_t)tiles * 0x20);
}

static void LoadFrame(int dest, int frame) {
    Load(dest, HPZTrolley_Tiles[frame][0], HPZTrolley_Tiles[frame][1]);
}

static int16_t HookY(const Sst *self) {
    return (int16_t)(self->y_pos.f.u + CHAIN_TOP + LINKS * LINK_STEP + 2);
}

// Across, the way it goes while it is pulled: not flipped is to the left and flipped to the right, and either way it goes UP (the cable rises that way: it falls back when let go)
static int Direction(const Sst *self) {
    return (self->render_flags & SST_RENDER_X_FLIP) ? 1 : -1;
}

// The hook's place across: the chain hangs from the body, a little toward the way it faces
static int16_t HookX(const Sst *self) {
    return (int16_t)(self->x_pos.f.u + Direction(self) * HPZTROLLEY_HANG_ACROSS);
}

// A character that is held goes with the hook, wherever the cable has taken it this frame
static void Follow(const Sst *self, const Own_HPZTrolley *own, int who, Sst *chr) {
    if (!own->holding[who])
        return;
    chr->x_pos.f.u = self->x_pos.f.u;
    chr->y_pos.f.u = (int16_t)(HookY(self) + HANG_BELOW);
}

// The body's place along the cable
static void Place(Sst *self, const Own_HPZTrolley *own) {
    const int across = own->progress >> 8;
    self->x_pos.f.u = (int16_t)(own->start_x + Direction(self) * across);
    self->y_pos.f.u = (int16_t)(own->start_y - across * HPZTROLLEY_SLOPE_DOWN / HPZTROLLEY_SLOPE_ACROSS); // (it climbs while it is pulled, whichever way it faces, and comes back down)
}


// A character at the hook: in the air, in its box, and free to be held
static void Hold(Sst *self, Own_HPZTrolley *own, int who, Sst *chr, uint8_t pressed, uint8_t held) {
    if (own->holding[who]) {
        if (chr->routine >= 6 || (OBJ_CONTROL(chr) & 0x80) || debug_use) { // (hurt, dead or taken: not held any more)
            own->holding[who] = 0;
            return;
        }
        if (pressed & (JPAD_A | JPAD_B | JPAD_C)) {
            OBJ_CONTROL(chr) = 0;
            own->holding[who] = 0;
            own->wait[who] = 0x12;
            if (held & (JPAD_UP | JPAD_DOWN | JPAD_LEFT | JPAD_RIGHT))
                own->wait[who] = 0x3C;
            chr->y_vel = (int16_t)0xFD00;
            return;
        }
        return; // (he goes with it: Follow, once it has moved)
    }
    if (own->wait[who] != 0 && --own->wait[who] != 0)
        return;
    if ((uint16_t)(chr->x_pos.f.u - HookX(self) + 0x10) >= 0x20)
        return;
    if ((uint16_t)(chr->y_pos.f.u - HANG_BELOW - HookY(self) + 0x10) >= 0x20)
        return;
    if ((int8_t)OBJ_CONTROL(chr) < 0 || chr->routine >= 6 || debug_use)
        return;
    chr->x_vel = 0;
    chr->y_vel = 0;
    chr->ground_vel = 0;
    chr->x_pos.f.u = HookX(self);
    chr->y_pos.f.u = (int16_t)(HookY(self) + HANG_BELOW);
    chr->status &= (uint8_t)~SST_PSTATUS_IN_BALL; // (he took hold rolling or not: he hangs by his hands, his own size)
    chr->status |= SST_PSTATUS_IN_AIR;
    chr->y_radius = 0x13;
    chr->x_radius = 9;
    chr->anim = 0x14; // (the hanging animation)
    chr->prev_anim = 0xFF; // (and it starts from its first frame whatever he was doing)
    OBJ_CONTROL(chr) = 1;
    own->holding[who] = 1;
}

// The body's only child is the flame (behind it, the way it came from), and it is flipped with the body
static void Children(Sst *self, bool pulled) {
    const int dir = Direction(self);
    self->children[0].x = (int16_t)(self->x_pos.f.u - dir * FLAME_BACK);
    self->children[0].y = (int16_t)(self->y_pos.f.u - FLAME_UP);
    self->children[0].frame = pulled ? (uint8_t)((frame_count & 2) ? Frame_FlameBig : Frame_FlameSmall) : Frame_None;
    self->child_count = 1;
}

// The chain and the hook: a part of its own with no flip, so that they are drawn the same whichever way the trolley faces; they hang from the body (the physics: where they are follows the facing)
static void ChainPart(const Sst *self, Sst *chain) {
    chain->x_pos.f.u = HookX(self);
    chain->y_pos.f.u = self->y_pos.f.u;
    for (int k = 0; k < LINKS; k++) {
        chain->children[k].x = HookX(self);
        chain->children[k].y = (int16_t)(self->y_pos.f.u + CHAIN_TOP + k * LINK_STEP);
        chain->children[k].frame = Frame_Link;
    }
    chain->children[LINKS].x = HookX(self);
    chain->children[LINKS].y = HookY(self);
    chain->children[LINKS].frame = Frame_Hook;
    chain->child_count = LINKS + 1;
}

void Obj_HPZTrolley(Sst *self) {
    Own_HPZTrolley *own = (Own_HPZTrolley *)self->own.u8;
    if (self->routine == TrolleyRoutine_Chain) { // (the chain and the hook: set by the body each frame; gone with it)
        const Sst *body = self->parent ? &sst[self->parent - 1] : NULL;
        if (body == NULL || body->code != self->code || body->routine != TrolleyRoutine_Run || (sst + ((const Own_HPZTrolley *)body->own.u8)->chain) != self) {
            Sst_Delete(self);
            return;
        }
        Sst_Draw(self);
        return;
    }
    if (self->routine == TrolleyRoutine_Init) {
        self->mappings = Mappings_HPZTrolley;
        self->art_tile = TILE_MAP(0, 0, 0, 0, ArtTile_HPZTrolley);
        self->render_flags = (uint8_t)(SST_RENDER_LEVEL | SST_RENDER_MULTI_DRAW | (self->status & 1 ? SST_RENDER_X_FLIP : 0));
        self->width_pixels = 0x40;
        self->height_pixels = 0x50;
        self->priority = 2 * 0x80; // (the body is in front of the chain and the hook)
        own->start_x = self->x_pos.f.u;
        own->start_y = self->y_pos.f.u;
        own->max_across = (int16_t)((self->subtype & 0x0F) * HPZTROLLEY_HALF_CHUNK);
        own->pose = 0;
        own->pose_timer = WHEEL_FRAMES;
        LoadFrame(HPZTROLLEY_LINK, Frame_Link);
        LoadFrame(HPZTROLLEY_HOOK, Frame_Hook);
        LoadFrame(HPZTROLLEY_BODY, Frame_Body1);
        own->body_loaded = Frame_Body1;
        own->flame_loaded = 0;
        Sst *chain = Sst_AllocateAfter(self);
        if (chain == NULL)
            return; // (no room: it does not start; it tries again next frame)
        chain->code = self->code;
        chain->routine = TrolleyRoutine_Chain;
        chain->mappings = Mappings_HPZTrolley;
        chain->art_tile = self->art_tile;
        chain->render_flags = (uint8_t)(SST_RENDER_LEVEL | SST_RENDER_MULTI_DRAW); // (no flip)
        chain->width_pixels = 0x40;
        chain->height_pixels = 0x50;
        chain->priority = 3 * 0x80;
        chain->mapping_frame = Frame_None;
        chain->parent = (uint16_t)(self - sst + 1);
        own->chain = (uint8_t)(chain - sst);
        self->routine = TrolleyRoutine_Run;
    }

    Hold(self, own, 0, player, jpad1_press2, jpad1_hold2);
    if (TAILS_OBJ->code != NULL)
        Hold(self, own, 1, TAILS_OBJ, jpad2_press, jpad2_hold);

    const bool held = own->holding[0] || own->holding[1];
    bool pulled = false;
    const int32_t max = (int32_t)own->max_across << 8;
    if (held) {
        if (own->progress < max) {
            own->progress += PULL_SPEED;
            if (own->progress > max)
                own->progress = max;
            pulled = true;
        }
    } else if (own->progress > 0) {
        own->progress -= RETURN_SPEED; // (gradually back up)
        if (own->progress < 0)
            own->progress = 0;
    }
    Place(self, own);
    Follow(self, own, 0, player);
    if (TAILS_OBJ->code != NULL)
        Follow(self, own, 1, TAILS_OBJ);

    // the wheels turn while it moves, either way
    if (pulled || (!held && own->progress > 0)) {
        if (--own->pose_timer == 0) {
            own->pose_timer = WHEEL_FRAMES;
            own->pose ^= 1;
        }
    }
    const uint8_t body = own->pose ? Frame_Body2 : Frame_Body1;
    if (body != own->body_loaded) {
        LoadFrame(HPZTROLLEY_BODY, body);
        own->body_loaded = body;
    }
    self->mapping_frame = body;
    if (pulled) {
        const uint8_t flame = (frame_count & 2) ? Frame_FlameBig : Frame_FlameSmall;
        if (flame != own->flame_loaded) {
            LoadFrame(HPZTROLLEY_FLAME, flame);
            own->flame_loaded = flame;
        }
    }
    Children(self, pulled);
    ChainPart(self, &sst[own->chain]);

    // (the flame's frames are the window's: the big one's tiles and the small one's are both at its start)
    Sst_Draw(self);
    SstOnScreenTest2(self, own->start_x);
}

int32_t HPZTrolley_Progress(const Sst *trolley) {
    return ((const Own_HPZTrolley *)trolley->own.u8)->progress;
}

int HPZTrolley_Holders(const Sst *trolley) {
    const Own_HPZTrolley *own = (const Own_HPZTrolley *)trolley->own.u8;
    return own->holding[0] + own->holding[1];
}

const Sst *HPZTrolley_Chain(const Sst *trolley) {
    return &sst[((const Own_HPZTrolley *)trolley->own.u8)->chain];
}
