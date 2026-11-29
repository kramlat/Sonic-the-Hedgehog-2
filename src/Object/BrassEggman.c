// Hidden Palace's Brass Eggman: see BrassEggman.h. One object (routine 2) draws the pod, the face, the horn and the rest as the children of a multi-draw (none is the main sprite: they go front to back), a second one (routine
// 4) is the flame (the shared one of the bosses), and the spiked mines (routine 6) are objects of this code too. The rocks of the earthquake are Dust Hill's (DHZBoss_MakeRock).
#include "Object/BrassEggman.h"
#include "SstLoad.h"
#include "ObjectSst.h"
#include "Object.h"
#include "Constants.h"
#include "Game.h"
#include "Level.h"
#include "LevelScroll.h"
#include "MathUtil.h"
#include "Sound.h"
#include "Backend/VDP.h"
#include "Object/BossCommon.h"
#include "Object/DHZBoss.h"
#include "Object/HPZObjects.h"
#include "HTZQuake.h"

#include "Macros.h"

#include "Resource/Art/BrassEggman.h"
#include "Resource/Mappings/BrassEggman.h"
#include "Resource/Art/BossFlame.h"
#include "Resource/Mappings/BossFlame.h"
#include "Object/BrassEggmanFrames.h"
#include "Object/BossFlameFrames.h"

enum { Routine_Init = 0, Routine_Run = 2, Routine_Flame = 4, Routine_Mine = 6 };
// the sheet's frames
enum { F_None = 0, F_Pod = 1, F_PodVent = 2, F_Face1 = 3, F_Face2, F_Face3, F_Face4, F_Face5, F_Face6, F_HornBig = 9, F_HornSmall = 10, F_Elbow = 11, F_Valves = 12, F_Cap = 13, F_Slide = 14 };
enum { Face_Idle = F_Face1, Face_Blow = F_Face3, Face_Hurt = F_Face5, Face_Beaten = F_Face6 };

#define ARENA_HALF      0x80  // how far from the middle he hovers each way
#define HOVER_HEIGHT    0x70  // above the floor
#define SUNK_HEIGHT     0x28
#define RISE_FROM       0x50  // below the floor (out of sight) when he starts
#define RISE_SPEED      2
#define HOVER_SPEED     2
#define SINK_SPEED      2
#define NOTE_WIND_UP    24    // frames of the horn flaring before the note
#define NOTE_PAUSE      40    // after it
#define TURN_FRAMES     30
#define VULNERABLE_MAX  600   // frames he waits sunk to be hit before he rises again
#define HIT_FLASH       0x20
#define QUAKE_FRAMES    150
#define MINES_PER_QUAKE 4
#define SCREEN_HEIGHT_PX 224
#define WATER_RISEN_BY  0x10  // the target this far above where it began is "risen"

typedef struct {
    int16_t floor_y, left_x, right_x, normal_water;
    uint8_t state, notes_left, trio, flame;
    int16_t timer;
    int16_t quake;
    uint8_t blowing, flash, facing_right, one_note;
    uint8_t face_loaded, horn_loaded;
    uint16_t played;       // notes played (for the tests)
} Own_BrassEggman;

static int (*pick_note)(void); // (the tests choose the notes; the game leaves it NULL: random)
void BrassEggman_PickNotes(int (*f)(void)) { pick_note = f; }

typedef struct { int16_t x, y; } Offset;
// the parts, centres from the pod's centre when he faces left (the sheet's assembled picture); the order is front to back
static const struct { uint8_t frame; Offset at; } parts[7] = {
    { F_Face1, { -6, -14 } }, { F_Cap, { 15, -14 } }, { F_Valves, { 9, -32 } }, { F_Elbow, { 20, 2 } }, { F_HornSmall, { -16, -38 } }, { F_PodVent, { 0, 0 } }, { F_Slide, { -16, 8 } },
};
#define FLAME_AT_X 4
#define FLAME_AT_Y 40

static void Load(int dest, int src, int tiles) {
    VDP_SeekVRAM((size_t)(ArtTile_BrassEggman + dest) * 0x20);
    VDP_WriteVRAM(Art_BrassEggman + (size_t)src * 0x20, (size_t)tiles * 0x20);
}
static void LoadFrame(int dest, int frame) {
    Load(dest, BrassEggman_Tiles[frame][0], BrassEggman_Tiles[frame][1]);
}

void BrassEggman_LoadArt(void) {
    LoadFrame(BRASSEGGMAN_BODY, F_PodVent);
    LoadFrame(BRASSEGGMAN_ELBOW, F_Elbow);
    LoadFrame(BRASSEGGMAN_VALVES, F_Valves);
    LoadFrame(BRASSEGGMAN_CAP, F_Cap);
    LoadFrame(BRASSEGGMAN_SLIDE, F_Slide);
    LoadFrame(BRASSEGGMAN_FACE, Face_Idle);
    LoadFrame(BRASSEGGMAN_HORN, F_HornSmall);
    HPZSpikeBall_Setup(&(Sst){0}); // (the mines' art, written to VRAM)
    DHZBoss_LoadRockArt(ArtTile_BrassRocks);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// The mines: spiked balls that fall from the top of the screen, float where the water has risen and sink when they are told
// ---------------------------------------------------------------------------------------------------------------------------------------
typedef struct { int16_t floor_y; uint8_t sink; } Own_Mine;

static Sst *MakeMine(const Own_BrassEggman *boss, int16_t x) {
    Sst *mine = Sst_Allocate();
    if (mine == NULL)
        return NULL;
    mine->code = sst_object_codes[ObjId_BrassEggman];
    mine->routine = Routine_Mine;
    mine->x_pos.f.u = x;
    mine->y_pos.f.u = (int16_t)(scrpos_y.f.u - 0x10);
    HPZSpikeBall_Setup(mine); // (the 48 pixel ball with its hurting box)
    mine->mapping_frame = 1;   // (the 40 pixel one)
    mine->collision_flags = 0x8E;
    mine->render_flags = SST_RENDER_LEVEL;
    mine->width_pixels = 0x18;
    mine->height_pixels = 0x18;
    mine->priority = 3 * 0x80;
    ((Own_Mine *)mine->own.u8)->floor_y = (int16_t)(boss->floor_y - 0x14);
    return mine;
}

static void Explode(Sst *at) {
    Sst *e = Sst_Allocate();
    if (e == NULL)
        return;
    e->code = sst_object_codes[ObjId_BossExplosionPiece];
    e->x_pos.f.u = at->x_pos.f.u;
    e->y_pos.f.u = at->y_pos.f.u;
}

static void Mine(Sst *self) {
    Own_Mine *own = (Own_Mine *)self->own.u8;
    const bool water_over = wtr_pos2 < self->y_pos.f.u; // (the surface is above it)
    if (water_over && !own->sink) {
        // in risen water a mine floats up to the surface
        if (self->y_pos.f.u > wtr_pos2 + 0x14)
            self->y_pos.f.u--;
        self->y_vel = 0;
    } else if (self->y_pos.f.u < own->floor_y) {
        self->y_vel = (int16_t)(self->y_vel + 0x18);
        if (water_over && self->y_vel > 0x100)
            self->y_vel = 0x100; // (sinking slowly)
        Sst_MoveSprite2(self);
        if (self->y_pos.f.u > own->floor_y)
            self->y_pos.f.u = own->floor_y;
    }
    Sst_Draw(self);
}

static void ForEachMine(void (*f)(Sst *)) {
    for (int i = 0; i < SST_COUNT; i++)
        if (sst[i].code == sst_object_codes[ObjId_BrassEggman] && sst[i].routine == Routine_Mine)
            f(&sst[i]);
}
static void Detonate(Sst *mine) { Explode(mine); Sst_Delete(mine); }
static void Sink(Sst *mine) { ((Own_Mine *)mine->own.u8)->sink = 1; }
int BrassEggman_Mines(void) {
    int n = 0;
    for (int i = 0; i < SST_COUNT; i++)
        n += sst[i].code == sst_object_codes[ObjId_BrassEggman] && sst[i].routine == Routine_Mine;
    return n;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// The notes
// ---------------------------------------------------------------------------------------------------------------------------------------
static void WaterTo(const Own_BrassEggman *own, int height) {
    int16_t y = (int16_t)(own->floor_y - height);
    wtr_pos3 = y < 0 ? 0 : y;
}

void BrassEggman_Note(Sst *boss, int note) {
    Own_BrassEggman *own = (Own_BrassEggman *)boss->own.u8;
    PlaySound((uint8_t)(sfx_BrassC + note));
    switch (note) {
    case 0: { // C: an earthquake: spiked mines and loose rocks come down at random places
        own->quake = QUAKE_FRAMES;
        for (int i = 0; i < MINES_PER_QUAKE; i++)
            MakeMine(own, (int16_t)(own->left_x + (int16_t)(RandomNumber() % (uint32_t)(own->right_x - own->left_x))));
        for (int i = 0; i < 6; i++)
            DHZBoss_MakeRock((int16_t)(own->left_x + (int16_t)(RandomNumber() % (uint32_t)(own->right_x - own->left_x))), (int16_t)(scrpos_y.f.u - 0x10), (i & 1) != 0, ArtTile_BrassRocks, (int16_t)(own->floor_y + 0x10));
        break;
    }
    case 1: WaterTo(own, SCREEN_HEIGHT_PX / 4); break;      // D: a quarter of the screen up
    case 2: WaterTo(own, SCREEN_HEIGHT_PX / 2); break;      // E: half
    case 3: WaterTo(own, SCREEN_HEIGHT_PX); break;          // F: all the way up
    case 4: wtr_pos3 = own->normal_water; break;            // G: back to where it was
    case 5: ForEachMine(Detonate); break;                   // A: every mine blows up
    case 6: if (wtr_pos3 < own->normal_water) ForEachMine(Sink); break; // B: the mines sink when the water has risen
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// The flame (a shared resource of the bosses: BossFlame)
// ---------------------------------------------------------------------------------------------------------------------------------------
static void FlameFrame(Sst *flame, int frame) {
    if (flame->mapping_frame == frame)
        return;
    flame->mapping_frame = (uint8_t)frame;
    VDP_SeekVRAM((size_t)(ArtTile_BrassEggman + BRASSEGGMAN_FLAME) * 0x20);
    VDP_WriteVRAM(Art_BossFlame + (size_t)BossFlame_Tiles[frame][0] * 0x20, (size_t)BossFlame_Tiles[frame][1] * 0x20);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// The boss
// ---------------------------------------------------------------------------------------------------------------------------------------
static bool WaterRisen(const Own_BrassEggman *own) { return wtr_pos3 < own->normal_water - WATER_RISEN_BY; }

static void Draw(Sst *self, Own_BrassEggman *own) {
    const int m = own->facing_right ? -1 : 1;
    for (int i = 0; i < 7; i++) {
        self->children[i].x = (int16_t)(self->x_pos.f.u + m * parts[i].at.x);
        self->children[i].y = (int16_t)(self->y_pos.f.u + parts[i].at.y);
        self->children[i].frame = parts[i].frame;
    }
    // the face and the horn follow what he is doing
    const uint8_t face = own->state == St_Defeated ? Face_Beaten : own->flash ? Face_Hurt : own->blowing ? Face_Blow : Face_Idle;
    self->children[0].frame = face;
    self->children[4].frame = own->blowing ? F_HornBig : F_HornSmall;
    self->child_count = 7;
    SST_RENDER_SET(self, SST_RENDER_X_FLIP, own->facing_right);
    // the tiles of the face and the bell that show, when they change
    const uint8_t horn = own->blowing ? F_HornBig : F_HornSmall;
    if (face != own->face_loaded) { LoadFrame(BRASSEGGMAN_FACE, face); own->face_loaded = face; }
    if (horn != own->horn_loaded) { LoadFrame(BRASSEGGMAN_HORN, horn); own->horn_loaded = horn; }
    Sst *flame = &sst[own->flame];
    if (own->flame && flame->code != NULL && flame->routine == Routine_Flame) {
        flame->x_pos.f.u = (int16_t)(self->x_pos.f.u + m * FLAME_AT_X);
        flame->y_pos.f.u = (int16_t)(self->y_pos.f.u + FLAME_AT_Y);
        SST_RENDER_SET(flame, SST_RENDER_X_FLIP, own->facing_right);
        if (own->state == St_Vulnerable || own->state == St_Defeated || own->state == St_Turn || own->state == St_Note) {
            flame->mapping_frame = 0; // (no fire: he is still, or sunk)
        } else {
            FlameFrame(flame, 1 + (int)((frame_count >> 2) % 3));
        }
    }
}

static void Start(Sst *self, Own_BrassEggman *own) {
    self->routine = Routine_Run;
    self->mappings = Mappings_BrassEggman;
    self->art_tile = TILE_MAP(0, 0, 0, 0, ArtTile_BrassEggman);
    self->render_flags = SST_RENDER_LEVEL | SST_RENDER_MULTI_DRAW;
    self->width_pixels = 0x50;
    self->height_pixels = 0x50;
    self->priority = 2 * 0x80;
    self->mapping_frame = F_None;
    own->floor_y = limit_btm2;
    own->left_x = (int16_t)(self->x_pos.f.u - ARENA_HALF);
    own->right_x = (int16_t)(self->x_pos.f.u + ARENA_HALF);
    own->normal_water = wtr_pos3;
    own->facing_right = 0;
    self->x_pos.f.u = own->right_x;                    // (he starts at the right, facing left)
    self->y_pos.f.u = (int16_t)(own->floor_y + RISE_FROM);
    self->collision_property = Boss_Hits(8);
    self->collision_flags = 0;
    own->state = St_Rise;
    BrassEggman_LoadArt();
    own->face_loaded = Face_Idle;
    own->horn_loaded = F_HornSmall;
    Sst *flame = Sst_AllocateAfter(self);
    if (flame != NULL) {
        flame->code = self->code;
        flame->routine = Routine_Flame;
        flame->mappings = Mappings_BossFlame;
        flame->art_tile = TILE_MAP(0, 0, 0, 0, ArtTile_BrassEggman + BRASSEGGMAN_FLAME);
        flame->render_flags = SST_RENDER_LEVEL;
        flame->width_pixels = 0x10;
        flame->height_pixels = 0x20;
        flame->priority = 3 * 0x80;
        own->flame = (uint8_t)(flame - sst);
    }
}

static void BeginTrio(Own_BrassEggman *own) {
    own->state = St_Note;
    own->notes_left = 3;
    own->timer = NOTE_WIND_UP;
    own->blowing = 1;
}

static void Run(Sst *self, Own_BrassEggman *own) {
    const int hover_y = own->floor_y - HOVER_HEIGHT;
    switch (own->state) {
    case St_Rise:
    case St_Rebound:
        self->y_pos.f.u = (int16_t)(self->y_pos.f.u - RISE_SPEED);
        if (self->y_pos.f.u <= hover_y) {
            self->y_pos.f.u = (int16_t)hover_y;
            if (own->state == St_Rebound) { // (he rose after a hit: one note, then the cycle again)
                own->one_note = 1;
                own->notes_left = 1;
                own->state = St_Note;
                own->timer = NOTE_WIND_UP;
                own->blowing = 1;
                own->trio = 0;
            } else {
                own->trio = 0;
                BeginTrio(own);
            }
        }
        break;
    case St_Note:
        if (--own->timer == 0) {
            if (own->blowing) { // the note
                BrassEggman_Note(self, pick_note ? pick_note() : (int)(RandomNumber() % 7));
                own->played++;
                own->blowing = 0;
                own->timer = NOTE_PAUSE;
            } else { // the pause is over
                if (--own->notes_left == 0) {
                    const bool single = own->one_note;
                    own->one_note = 0;
                    if (single) { // (the note after a hit: his cycle starts over)
                        own->trio = 0;
                        BeginTrio(own);
                    } else if (own->trio == 0) { // (the first three: over to the other side and round)
                        own->trio = 1;
                        own->state = St_Hover;
                    } else if (WaterRisen(own)) { // (the second three, and the water is up: he sinks)
                        own->state = St_Sink;
                    } else { // (the water is not up: back across and round, the cycle again)
                        own->trio = 0;
                        own->state = St_Hover;
                    }
                } else {
                    own->blowing = 1;
                    own->timer = NOTE_WIND_UP;
                }
            }
        }
        break;
    case St_Hover: {
        const int target = own->facing_right ? own->right_x : own->left_x; // (he goes the way he faces, to the other side, and turns round there)
        const int dx = target - self->x_pos.f.u;
        if (dx > HOVER_SPEED) self->x_pos.f.u = (int16_t)(self->x_pos.f.u + HOVER_SPEED);
        else if (dx < -HOVER_SPEED) self->x_pos.f.u = (int16_t)(self->x_pos.f.u - HOVER_SPEED);
        else { self->x_pos.f.u = (int16_t)target; own->state = St_Turn; own->timer = TURN_FRAMES; }
        break;
    }
    case St_Turn:
        if (--own->timer == 0) {
            own->facing_right ^= 1;
            BeginTrio(own);
        }
        break;
    case St_Sink:
        self->y_pos.f.u = (int16_t)(self->y_pos.f.u + SINK_SPEED);
        if (self->y_pos.f.u >= own->floor_y - SUNK_HEIGHT) {
            self->y_pos.f.u = (int16_t)(own->floor_y - SUNK_HEIGHT);
            own->state = St_Vulnerable;
            own->timer = VULNERABLE_MAX;
            self->collision_flags = 0xF; // (he can be hit)
        }
        break;
    case St_Vulnerable:
        if (own->flash) {
            if (--own->flash == 0) {
                self->collision_flags = 0;
                own->state = St_Rebound;
            }
        } else if (self->collision_flags == 0) { // (the touch code has counted a hit)
            if (self->collision_property == 0) {
                own->state = St_Defeated;
                own->timer = 0xB3;
            } else {
                own->flash = HIT_FLASH;
                QueueSound2(sfx_HitBoss);
            }
        } else if (--own->timer == 0) {
            self->collision_flags = 0;
            own->state = St_Rebound;
        }
        break;
    case St_Defeated:
        Boss_Defeated(self);
        if (--own->timer == 0) {
            if (own->quake) dhz_shake = 0;
            Sst_Delete(self);
            return;
        }
        break;
    }
    // the earthquake
    if (own->quake) {
        dhz_shake = 1;
        if (--own->quake == 0)
            dhz_shake = 0;
    }
}

void Obj_BrassEggman(Sst *self) {
    Own_BrassEggman *own = (Own_BrassEggman *)self->own.u8;
    switch (self->routine) {
    case Routine_Init:
        Start(self, own);
        // fallthrough
    case Routine_Run:
        Run(self, own);
        if (self->code == NULL)
            return;
        Draw(self, own);
        Sst_Draw(self);
        break;
    case Routine_Flame:
        Sst_Draw(self);
        break;
    case Routine_Mine:
        Mine(self);
        break;
    }
}

int BrassEggman_State(const Sst *boss) { return ((const Own_BrassEggman *)boss->own.u8)->state; }
int BrassEggman_Vulnerable(const Sst *boss) { return boss->collision_flags != 0; }
int BrassEggman_Played(const Sst *boss) { return ((const Own_BrassEggman *)boss->own.u8)->played; }
