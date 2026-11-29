// The final game's ending scenery: object $CB, the clouds (s2.asm ObjCB, line 14041), and object $CD, the birds (ObjCD, 14138). Both are made by the cut scene ($CA) and read its flag objoff_34 (ending_plane_arrived):
// until the plane has come to its place the clouds rise up the screen, and after it they go left.
#include "Object/EndingScenery.h"
#include "Object/EndingCutScene.h"
#include "Object.h"
#include "MathUtil.h"
#include "SstLoad.h"

extern const uint8_t Mappings_SFZClouds[], Mappings_Animals[]; // (the Sky Fortress' clouds are the ending's: the same B3 sub-object data; the animals' frames 0 and 1 are the bird's)

#define ArtTile_Clouds 0x54F
#define ArtTile_Animal2 0x594

static uint32_t Ror(uint32_t v, int n) { return (v >> n) | (v << (32 - n)); }

// ---------------------------------------------------------------------------
// $CB, the clouds: a cloud of the three sizes (the random number's low two bits), at a place on the bottom edge, or on the right when the plane has arrived
// ---------------------------------------------------------------------------
void Obj_EndingClouds(Sst *self) {
    switch (self->routine) {
    case 0: {
        static const uint8_t frames[4] = { 0, 1, 2, 0 };
        static const int16_t y_speeds[4] = { -0x300, -0x200, -0x100, -0x300 };
        self->mappings = Mappings_SFZClouds;
        self->art_tile = TILE_MAP(0, 3, 0, 0, ArtTile_Clouds); // (the sub-object data's art with the palette line made 3)
        self->render_flags |= SST_RENDER_LEVEL;
        self->priority = 6 * 0x80;
        self->width_pixels = 0x30;
        random_seed.v = Ror(random_seed.v, 1);
        const uint16_t r = (uint16_t)random_seed.v;
        self->mapping_frame = frames[r & 3];
        self->y_vel = y_speeds[r & 3];
        if (ending_plane_arrived) {
            self->y_pos.f.u = (int16_t)(r & 0xFF);
            self->x_pos.f.u = 0x150;
        } else {
            self->x_pos.f.u = (int16_t)(r & 0x1FF);
            self->y_pos.f.u = 0x100;
        }
        self->routine = 2;
        return;
    }
    case 2:
        if (ending_plane_arrived) { // (they turn and go left at the speed they went up)
            self->routine = 4;
            self->x_vel = self->y_vel;
            self->y_vel = 0;
        }
        break;
    default:
        break;
    }
    Sst_MoveSprite2(self);
    if (ending_plane_arrived) {
        if (self->x_pos.f.u < -0x20) {
            Sst_Delete(self);
            return;
        }
    } else if (self->y_pos.f.u < 0) {
        Sst_Delete(self);
        return;
    }
    Sst_Draw(self);
}

// ---------------------------------------------------------------------------
// $CD, the birds: they fly in from the left, hover (bobbing about their height) and leave to the left. The final's priority is 2, which puts them behind Sonic but over the Tornado (its fixBugs build has 1)
// ---------------------------------------------------------------------------
typedef struct {
    int16_t saved_y_vel; // 0x2E
    uint16_t mark_y;     // 0x32
    int16_t delay;       // 0x3C
    uint8_t state;       // (routine_secondary)
    uint8_t frame_time;
} Own_EndingBird;

void Obj_EndingBird(Sst *self) {
    Own_EndingBird *own = (Own_EndingBird *)self->own.u8;
    if (self->routine == 0) {
        self->mappings = Mappings_Animals;
        self->art_tile = TILE_MAP(0, 0, 0, 0, ArtTile_Animal2);
        self->render_flags |= SST_RENDER_LEVEL;
        self->priority = 2 * 0x80;
        self->width_pixels = 8;
        random_seed.v = Ror(random_seed.v, 3);
        const uint32_t d0 = random_seed.v;
        uint32_t d1 = Ror(d0, 3);
        self->x_pos.f.u = (int16_t)(-0xA0 + (d0 & 0x7F));
        self->y_pos.f.u = (int16_t)(8 + (d1 & 0xFF));
        self->x_vel = 0x100;
        self->y_vel = (d1 & 0xFF) < 0x20 ? 0x20 : -0x20;
        own->delay = 0xC0;
        own->state = 0;
        own->frame_time = 0;
        self->routine = 2;
        return;
    }
    switch (own->state) {
    case 0: // flying in
        if (--own->delay < 0) {
            own->state = 2;
            own->saved_y_vel = self->y_vel;
            self->x_vel = 0;
            own->mark_y = (uint16_t)self->y_pos.f.u;
            self->y_vel = 0x80;
            own->delay = 0x180;
        }
        break;
    case 2: // hovering: the speed is pulled back to the height it began at
        if (--own->delay < 0) {
            own->state = 4;
            self->x_vel = -0x100;
            self->y_vel = own->saved_y_vel;
            own->delay = 0xC0;
        } else {
            self->y_vel = (int16_t)(self->y_vel + ((uint16_t)self->y_pos.f.u >= own->mark_y ? -4 : 4));
        }
        break;
    default: // leaving
        if (--own->delay < 0) {
            Sst_Delete(self);
            return;
        }
        break;
    }
    Sst_MoveSprite2(self);
    if (++own->frame_time > 5) { // (Ani_objCD: frames 0 and 1, every 6 frames)
        own->frame_time = 0;
        self->mapping_frame ^= 1;
    }
    Sst_Draw(self);
}
