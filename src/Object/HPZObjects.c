// Hidden Palace's own objects for Sonic 2 (Nick Arcade's 12, 13 and 1A): the emerald that is a block to stand on (12), the waterfall that follows the water's height (13), and the collapsing ledge that
// Green Hill's Sonic 1 one became (1A: Green Hill's and Hidden Palace's). All carry Sonic and Tails.
#include "Object/HPZObjects.h"
#include "Object/CPZObjects.h"
#include "SstLoad.h"
#include "ObjectSst.h"
#include "Object.h"
#include "Constants.h"

#include "Level.h"
#include "LevelScroll.h"
#include "Object/Sonic.h"
#include "Object/Tails.h"
#include "Solid.h"
#include "Sound.h"

#include "Macros.h"

#include "Resource/Mappings/HPZEmerald.h"
#include "Resource/Mappings/HPZWaterfall.h"
#include "Resource/Mappings/LedgeGHZ.h"
#include "Resource/Mappings/LedgeHPZ.h"
#include "Resource/Mappings/HPZSpikeBall.h"
#include "Resource/Art/HPZSpikeBall.h"
#include "Backend/VDP.h"
#include "Object/HPZWoodBlockArt.h"

static Sst *Character(int who) {
    return who == SolidChar_Sonic ? player : (TAILS_OBJ->code != NULL ? TAILS_OBJ : NULL);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// Object 12: the emerald (a solid block)
// ---------------------------------------------------------------------------------------------------------------------------------------
void Obj_HPZEmerald(Sst *self) {
    if (self->routine == 0) {
        self->routine += 2;
        self->mappings = Mappings_HPZEmerald;
        self->art_tile = TILE_MAP(0, 3, 0, 0, 0x392);
        self->render_flags = SST_RENDER_LEVEL;
        self->width_pixels = 0x20;
        self->priority = 4 * 0x80;
    }
    for (int who = SolidChar_Sonic; who <= SolidChar_Tails; who++) {
        Sst *chr = Character(who);
        if (chr != NULL)
            Solid_Character(self, chr, who, 0x20, 0x10, 0x10, self->x_pos.f.u, NULL);
    }
    SstOnScreenTest2(self, self->x_pos.f.u);
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// Object 13: the waterfall, one or two streams (child objects) that grow and shrink with the water's height
// ---------------------------------------------------------------------------------------------------------------------------------------
typedef struct {
    uint8_t subtype;   // 0x28: its length (a subtype of $10 or more has a second stream)
    uint8_t pad0[0xB]; // 0x29-0x33
    int16_t top_y;     // 0x34: where the first stream begins
    int16_t second_y;  // 0x36: where the second would
    uint8_t child1;    // 0x38: the slot of the first stream (an index, checked before it is used)
    uint8_t pad1[3];   // 0x39-0x3B
    uint8_t child2;    // 0x3C: ... of the second
} Own_HPZWaterfall;

enum { WaterfallRoutine_Init = 0, WaterfallRoutine_Main = 2, WaterfallRoutine_Stream = 4 };

static Sst *WaterfallStream(Sst *self) {
    Sst *stream = Sst_AllocateAfter(self);
    if (stream == NULL)
        return NULL;
    stream->code = self->code;
    stream->routine = WaterfallRoutine_Stream;
    stream->x_pos = self->x_pos;
    stream->y_pos = self->y_pos;
    stream->mappings = Mappings_HPZWaterfall;
    stream->art_tile = TILE_MAP(1, 3, 0, 0, 0x315);
    stream->render_flags = SST_RENDER_LEVEL;
    stream->width_pixels = 0x10;
    stream->priority = 1 * 0x80;
    return stream;
}

// A stream the parent still owns: in its slot, of its id, and not the parent itself
static Sst *Stream(const Sst *self, uint8_t slot) {
    Sst *stream = &sst[slot];
    return (slot != 0 && stream != self && stream->code == self->code && stream->routine == WaterfallRoutine_Stream) ? stream : NULL;
}

void Obj_HPZWaterfall(Sst *self) {
    Own_HPZWaterfall *own = (Own_HPZWaterfall *)self->own.u8;

    switch (self->routine) {
    case WaterfallRoutine_Init: {
        self->routine += 2;
        self->mappings = Mappings_HPZWaterfall;
        self->art_tile = TILE_MAP(1, 3, 0, 0, 0x315);
        self->render_flags = SST_RENDER_LEVEL;
        self->width_pixels = 0x10;
        self->priority = 1 * 0x80;
        self->mapping_frame = 0x12;

        own->child1 = own->child2 = 0;
        Sst *first = WaterfallStream(self);
        if (first == NULL) {
            Sst_Delete(self);
            return;
        }
        first->y_radius = (int8_t)0xA0;
        first->height_pixels = first->y_radius;
        own->child1 = (uint8_t)(first - sst);
        own->top_y = own->second_y = self->y_pos.f.u;
        if (self->subtype >= 0x10) {
            Sst *second = WaterfallStream(self);
            if (second != NULL) {
                own->child2 = (uint8_t)(second - sst);
                second->y_pos.f.u = self->y_pos.f.u + 0x98;
            }
        }
        // its length: it starts as many blocks of 16 lower as the subtype says
        own->top_y = (int16_t)(own->top_y - 0x78 + (self->subtype << 4));
        self->y_pos.f.u = own->top_y;
    }
        // Fallthrough
    case WaterfallRoutine_Main: {
        Sst *first = Stream(self, own->child1);
        Sst *second = own->child2 ? Stream(self, own->child2) : NULL;
        self->mapping_frame = 0x12;
        int16_t y = own->top_y;
        if ((uint16_t)wtr_pos1 < (uint16_t)y)
            y = wtr_pos1; // (the water is above its top)
        self->y_pos.f.u = y;
        int16_t d0 = y - own->second_y + 0x80;
        if (d0 < 0) { // no water in it at all
            self->mapping_frame = 0x13;
            if (first)
                first->mapping_frame = 0x13;
            SstDeleteIfNotInRange2(self, self->x_pos.f.u);
            return;
        }
        d0 >>= 4;
        int16_t d1 = d0;
        if (d0 >= 0xF)
            d0 = 0xF;
        if (first)
            first->mapping_frame = (uint8_t)d0;
        if (self->subtype >= 0x10 && second) {
            d1 -= 0xF;
            if (d1 < 0)
                d1 = 0;
            second->mapping_frame = (uint8_t)(d1 + 0x13);
        }
        SstOnScreenTest2(self, self->x_pos.f.u);
        break;
    }
    case WaterfallRoutine_Stream:
        SstOnScreenTest2(self, self->x_pos.f.u);
        break;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// Object 1A: the collapsing ledge
// ---------------------------------------------------------------------------------------------------------------------------------------
typedef struct {
    uint8_t subtype;   // 0x28: the frame
    uint8_t pad0[0xF]; // 0x29-0x37
    uint8_t timer;     // 0x38: from being touched to collapsing (and, in a piece, to falling)
    uint8_t pad1;      // 0x39
    uint8_t touched;   // 0x3A
} Own_Ledge;

enum { LedgeRoutine_Init = 0, LedgeRoutine_Main = 2, LedgeRoutine_Piece = 6 };

// Green Hill's slope: a height for each 2 pixel column; Hidden Palace's is flat
static const uint8_t ledge_slope_ghz[] = {
    0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x20, 0x21, 0x21, 0x22, 0x22, 0x23, 0x23, 0x24, 0x24, 0x25, 0x25, 0x26, 0x26, 0x27, 0x27, 0x28, 0x28,
    0x29, 0x29, 0x2A, 0x2A, 0x2B, 0x2B, 0x2C, 0x2C, 0x2D, 0x2D, 0x2E, 0x2E, 0x2F, 0x2F, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30, 0x30,
};
static const uint8_t ledge_slope_hpz[] = {
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
    0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10,
};
// When each piece begins to fall (byte_8EF2: Green Hill's 25 pieces, byte_8F0B: Hidden Palace's 12)
static const uint8_t ledge_delays_ghz[25] = { 0x1C, 0x18, 0x14, 0x10, 0x1A, 0x16, 0x12, 0x0E, 0x0A, 0x06, 0x18, 0x14, 0x10, 0x0C, 0x08, 0x04, 0x16, 0x12, 0x0E, 0x0A, 0x06, 0x02, 0x14, 0x10, 0x0C };
static const uint8_t ledge_delays_hpz[12] = { 0x18, 0x1C, 0x20, 0x1E, 0x1A, 0x16, 0x06, 0x0E, 0x14, 0x12, 0x0A, 0x02 };

static bool Ledge_IsHPZ(void) {
    return LEVEL_ZONE(level_id) == ZoneId_HPZ;
}

static void Ledge_Platform(Sst *self) {
    const uint8_t *slope = Ledge_IsHPZ() ? ledge_slope_hpz : ledge_slope_ghz;
    for (int who = SolidChar_Sonic; who <= SolidChar_Tails; who++) {
        Sst *chr = Character(who);
        if (chr != NULL)
            Solid_SlopedPlatform(self, chr, who, self->width_pixels, slope, self->x_pos.f.u);
    }
}

void Obj_CollapsingLedge(Sst *self) {
    Own_Ledge *own = (Own_Ledge *)self->own.u8;

    switch (self->routine) {
    case LedgeRoutine_Init:
        self->routine += 2;
        self->mappings = Mappings_LedgeGHZ;
        self->art_tile = TILE_MAP(0, 2, 0, 0, 0);
        self->render_flags |= SST_RENDER_LEVEL;
        self->priority = 4 * 0x80;
        own->timer = 7;
        self->mapping_frame = self->subtype;
        if (Ledge_IsHPZ()) {
            self->mappings = Mappings_LedgeHPZ;
            self->art_tile = TILE_MAP(0, 2, 0, 0, 0x34A);
            self->width_pixels = 0x30;
        } else {
            self->width_pixels = 0x34;
            self->y_radius = 0x38;
            self->height_pixels = self->y_radius;
        }
        // Fallthrough
    case LedgeRoutine_Main:
        if (own->touched) {
            if (own->timer == 0) { // it collapses
                self->mapping_frame += 2;
                SstFragmentatePlatform(self, Ledge_IsHPZ() ? 12 : 25, Ledge_IsHPZ() ? ledge_delays_hpz : ledge_delays_ghz);
                return;
            }
            own->timer--;
        }
        if (self->status & 0x18)
            own->touched = 1;
        Ledge_Platform(self);
        SstOnScreenTest(self);
        break;
    case LedgeRoutine_Piece:
        if (self->render_flags & SST_RENDER_MULTI_DRAW)
            self->y_radius = 0x38; // (a piece is not given its ledge's height by the fragmenting)
        if (own->timer == 0) { // falling
            Sst_MoveSprite(self);
            if (!(self->render_flags & SST_RENDER_ON_SCREEN))
                Sst_Delete(self);
            else
                Sst_Draw(self);
            break;
        }
        if (!own->touched) { // a piece that waits to fall
            own->timer--;
            Sst_Draw(self);
            break;
        }
        // the first piece (the ledge itself) is still a platform until it lets go
        Ledge_Platform(self);
        SstOnScreenTest(self);
        if (--own->timer == 0) {
            for (int who = SolidChar_Sonic; who <= SolidChar_Tails; who++) {
                Sst *chr = Character(who);
                if (chr != NULL && ((chr->status & SST_PSTATUS_OBJECT_STAND) != 0)) {
                    chr->status &= (uint8_t)~SST_PSTATUS_OBJECT_STAND;
                    chr->status &= (uint8_t)~SST_PSTATUS_PUSHING;
                    chr->prev_anim = 1;
                }
            }
        }
        break;
    }
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// Object 2C: the breakable wall (Sonic 1's smashable wall, Obj3C of Green Hill and Star Light, in Hidden Palace's own blocks). It is a wall of the gold stud block (block $29C: tiles $2B8-$2BB, row by row,
// the third line of the palette) with the width and height in blocks in its subtype (low nibble the width less one, high nibble the height less one; no more than 32 blocks). It is solid; a character
// who rolls into its side at $480 or faster (speed as it was before the solid stopped him) smashes it: it breaks into one fragment for each block that fly on in his direction, and he goes
// on through, as in Sonic 1, with his speed.
// ---------------------------------------------------------------------------------------------------------------------------------------
#define FOR_EACH_WALL_CHARACTER(chr, who) \
    for (int who = SolidChar_Sonic; who <= SolidChar_Tails; who++) \
        for (Sst *chr = Character(who); chr != NULL; chr = NULL)

#define WALL_TILE 0x42B8 // (block $29C's first tile, in the palette's third line; the object's own art tile is 0)
#define WALL_MAX_BLOCKS 32
#define WALL_MAP_SIZE (4 + SPRITE_PIECE_SIZE_S3 * 4 * WALL_MAX_BLOCKS)

// A wall's sprite, made when it starts: a one-frame mappings (the frame's offset, then its pieces), a piece to each tile: the art is stored for a block's four tiles one row after the other, and
// a larger piece takes its tiles one column after the other
static uint8_t wall_maps[SST_COUNT][WALL_MAP_SIZE];

// (a piece of the status table's mappings, Sonic 3 & Knuckles' format: y, size, the tile word, x as a word)
static void Wall_Piece(uint8_t *piece, int y, int x, uint16_t tile) {
    piece[0] = (uint8_t)(int8_t)y;
    piece[1] = 0; // one tile
    piece[2] = (uint8_t)(tile >> 8);
    piece[3] = (uint8_t)tile;
    piece[4] = (uint8_t)(x >> 8);
    piece[5] = (uint8_t)x;
}

// A fragment: one block, drawn in its own four pieces
static const uint8_t wall_block_map[2 + 2 + SPRITE_PIECE_SIZE_S3 * 4] = {
    0x00, 0x02, 0x00, 0x04,
    0xF8, 0x00, 0x42, 0xB8, 0xFF, 0xF8,
    0xF8, 0x00, 0x42, 0xB9, 0x00, 0x00,
    0x00, 0x00, 0x42, 0xBA, 0xFF, 0xF8,
    0x00, 0x00, 0x42, 0xBB, 0x00, 0x00,
};

typedef struct {
    uint8_t subtype; // 0x28
    uint8_t cols;    // 0x29: its width in blocks
    uint8_t rows;    // 0x2A: its height
    uint8_t pad0;
    int16_t speed;   // 0x2C: the character's speed from before the solid (it can change it)
} Own_HPZBreakWall;

// The sprite of cols by rows blocks, centred on the object, in this object's own buffer
static void Wall_BuildMap(Sst *self, int cols, int rows) {
    uint8_t *map = wall_maps[self - sst];
    map[0] = 0;
    map[1] = 2;
    map[2] = 0;
    map[3] = (uint8_t)(cols * rows * 4);
    uint8_t *piece = map + 4;
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < cols; c++)
            for (int k = 0; k < 4; k++, piece += SPRITE_PIECE_SIZE_S3)
                Wall_Piece(piece, -rows * 8 + r * 16 + (k >> 1) * 8, -cols * 8 + c * 16 + (k & 1) * 8, (uint16_t)(WALL_TILE + k));
    self->mappings = map;
    self->width_pixels = (uint8_t)(cols * 8);
    self->height_pixels = (uint8_t)(rows * 8);
}

static void Wall_Build(Sst *self, Own_HPZBreakWall *own) {
    int cols = (self->subtype & 0x0F) + 1, rows = (self->subtype >> 4) + 1;
    while (cols * rows > WALL_MAX_BLOCKS)
        rows--;
    own->cols = (uint8_t)cols;
    own->rows = (uint8_t)rows;
    Wall_BuildMap(self, cols, rows);
}

// The fragments' speeds (Smab_FragSpd1 and 2, for a wall of two blocks by four, for any size): they go away in the direction the character was going, the column nearest him slowest, the top and the
// bottom rows the highest and the middle ones the quickest across
static void Wall_Smash(Sst *self, const Own_HPZBreakWall *own, int dir) {
    const int cols = own->cols, rows = own->rows;
    for (int c = 0; c < cols; c++) {
        const int near = dir > 0 ? c : cols - 1 - c; // 0 for the column nearest the character
        for (int r = 0; r < rows; r++) {
            Sst *part = Sst_AllocateAfter(self);
            if (part == NULL)
                return;
            const int row_from_middle = 2 * r - (rows - 1); // -(rows-1) .. rows-1
            const bool inner = rows > 2 && (r > 0 && r < rows - 1);
            part->code = self->code;
            part->routine = 4;
            part->mappings = wall_block_map;
            part->art_tile = 0;
            part->render_flags = SST_RENDER_LEVEL;
            part->priority = self->priority;
            part->width_pixels = 8;
            part->x_pos.f.u = (int16_t)(self->x_pos.f.u - cols * 8 + c * 16 + 8);
            part->y_pos.f.u = (int16_t)(self->y_pos.f.u - rows * 8 + r * 16 + 8);
            part->x_vel = (int16_t)(dir * (0x400 + 0x200 * near + (inner ? 0x200 : 0)));
            part->y_vel = (int16_t)(rows > 1 ? row_from_middle * (0x500 + 0x100 * near) / (rows - 1) : -0x500);
        }
    }
    PlaySound(sfx_WallSmash);
}

void Obj_HPZBreakWall(Sst *self) {
    Own_HPZBreakWall *own = (Own_HPZBreakWall *)self->own.u8;
    if (self->routine == 0) {
        self->routine += 2;
        own->subtype = self->subtype;
        self->art_tile = TILE_MAP(0, 0, 0, 0, 0);
        self->render_flags = SST_RENDER_LEVEL;
        self->priority = 4 * 0x80;
        Wall_Build(self, own);
    }

    if (self->routine == 4) { // a fragment: it falls on double gravity and goes when it leaves the screen
        Sst_MoveSprite2(self);
        self->y_vel += 0x38 * 2;
        if (!(self->render_flags & SST_RENDER_ON_SCREEN))
            Sst_Delete(self);
        else
            Sst_Draw(self);
        return;
    }

    const int16_t hw = (int16_t)(own->cols * 8), hh = (int16_t)(own->rows * 8);
    int smash_dir = 0;
    int16_t smash_speed = 0;
    FOR_EACH_WALL_CHARACTER(chr, who) {
        const int16_t speed = chr->x_vel; // (before the solid changes it)
        Solid_Character(self, chr, who, (int16_t)(hw + 0xB), hh, (int16_t)(hh + 1), self->x_pos.f.u, NULL);
        const uint8_t push = (uint8_t)(0x20 << who);
        if (!(self->status & push) || chr->anim != SonAnimId_Roll)
            continue;
        if ((speed < 0 ? -speed : speed) < 0x480)
            continue;
        chr->x_vel = speed; // he goes on through
        chr->ground_vel = speed;
        chr->x_pos.f.u = (int16_t)(chr->x_pos.f.u + (speed < 0 ? -4 : 4));
        self->status &= (uint8_t)~push;
        chr->status &= (uint8_t)~SST_PSTATUS_PUSHING;
        smash_dir = speed < 0 ? -1 : 1;
        smash_speed = speed;
    }
    if (smash_dir == 0) {
        SstOnScreenTest(self);
        return;
    }
    (void)smash_speed;
    Wall_Smash(self, own, smash_dir);
    ObjectChainScore(self);
    Sst_Delete(self); // (the fragments are objects of their own; the wall is not loaded again: it keeps its mark)
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// The moving wooden block: Casino Night's blue box (object D4, Obj_CNZBlueBox) in Hidden Palace. It is the same object with its own mappings, 64 by 64 pixels in 8 by 8 tiles of the level's art, all in the
// third palette line: a beam above and below (tiles 1, 2, 4 and 5, flipped for the right half: the beams of the level's own ledges) and between them the vertical planks of blocks 25 and 26 ($3F-$42) with the post of block 401 ($191: tiles $14 and $15) on the left
// and the same, flipped across, on the right
// ---------------------------------------------------------------------------------------------------------------------------------------

// The block is 10 pieces: the beam row (4 by 1 tiles, a piece for each half) at the top and at the bottom, and between them the plank rows as 4 by 2 pieces, three high, one for each half. The tiles are made once from the
// level's art (HPZWoodBlockArt.h, tools/make_hpz_woodblock.pl) and written to the free tiles $5E2 to $5F9 whenever a block is made. It was 64 pieces of one tile before, which crowded the sprite table (it holds 120, and
// Hidden Palace's waterfalls use most of them): the block lost its lower rows where there were many sprites.
// (the status table's objects are drawn from Sonic 3 & Knuckles' mappings: a piece is six bytes, y, size, the tile word and x as a word; the resource mappings are converted to it, the ones made here are written in it)
static void WoodBlock_Piece(uint8_t *piece, int y, int x, uint8_t size, int tile) {
    const uint16_t word = (uint16_t)(0x4000 | (ArtTile_HPZWoodBlock + tile)); // (palette line 2)
    piece[0] = (uint8_t)(int8_t)y;
    piece[1] = size;
    piece[2] = (uint8_t)(word >> 8);
    piece[3] = (uint8_t)word;
    piece[4] = (uint8_t)(x >> 8);
    piece[5] = (uint8_t)x;
}

const uint8_t *HPZWoodBlockMappings(void) {
    static uint8_t map[4 + SPRITE_PIECE_SIZE_S3 * 10];
    VDP_SeekVRAM((size_t)ArtTile_HPZWoodBlock * 32);
    VDP_WriteVRAM(HPZWoodBlock_Tiles, sizeof(HPZWoodBlock_Tiles));
    if (map[3] == 0) {
        map[1] = 2; // (the frame's offset, then its pieces)
        map[3] = 10;
        uint8_t *piece = map + 4;
        for (int half = 0; half < 2; half++) {
            const int x = half * 32 - 32;
            WoodBlock_Piece(piece, -32, x, 0x0C, half * 4);        // the top beam row: 4 tiles across, 1 down
            piece += SPRITE_PIECE_SIZE_S3;
            for (int k = 0; k < 3; k++) {                            // the plank rows, two at a time: 4 across, 2 down
                WoodBlock_Piece(piece, -24 + k * 16, x, 0x0D, 8 + half * 8);
                piece += SPRITE_PIECE_SIZE_S3;
            }
            WoodBlock_Piece(piece, 24, x, 0x0C, half * 4);         // the bottom beam row
            piece += SPRITE_PIECE_SIZE_S3;
        }
    }
    return map;
}

// ---------------------------------------------------------------------------------------------------------------------------------------
// Hidden Palace's spiked ball (the end of a rotator's arm or of a swing's chain; the boss's later): three sizes, 32, 40 and 48 pixels (frames 0 to 2), raw tiles written to VRAM by whoever makes one
// ---------------------------------------------------------------------------------------------------------------------------------------
void HPZSpikeBall_Setup(Sst *obj) {
    VDP_SeekVRAM(ArtTile_HPZSpikeBall * 32);
    VDP_WriteVRAM(Art_HPZSpikeBall, 77 * 32);
    obj->mappings = Mappings_HPZSpikeBall;
    obj->art_tile = TILE_MAP(0, 0, 0, 0, ArtTile_HPZSpikeBall);
    obj->mapping_frame = 2;
    obj->collision_flags = 0x8E; // (hurts; $18 by $18 pixels from its middle)
}
