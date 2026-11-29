// The final game's ending plane pieces: object $CF, the plane's helixes (s2.asm ObjCF, line 14004), and object $CE, Sonic and Tails jumping off the plane (ObjCE, line 13851). Both sit on plane A's picture of the plane
// and follow its scroll (Horiz_Scroll_Buf and Vscroll_Factor_FG: ending_hscroll and ending_vscroll), from the place they have on the picture (objoff_30 and objoff_32).
#include "Object/EndingPlane.h"
#include "Object/EndingCutScene.h"
#include "Object.h"
#include "SstLoad.h"

#include "Resource/Animation/EndingHelix.h"
#include "Resource/Mappings/EndingHelix.h"

// The B3 sub-object data's: render on the level, width $30 (the priority 6 each object changes)
static void SubObjData(Sst *self, uint16_t art_tile, int priority) {
    self->mappings = Mappings_EndingHelix;
    self->art_tile = art_tile;
    self->render_flags |= SST_RENDER_LEVEL;
    self->width_pixels = 0x30;
    self->priority = (uint16_t)(priority * 0x80);
}

typedef struct {
    int16_t base_x;     // 0x30
    int16_t base_y;     // 0x32
    int16_t wait;       // 0x3C
    uint16_t step;      // 0x34
} Own_EndingPlane;

// loc_A90E: the piece goes with the plane's scroll
static void FollowScroll(Sst *self, const Own_EndingPlane *own) {
    self->x_pos.f.u = (int16_t)(own->base_x + ending_hscroll);
    self->y_pos.f.u = (int16_t)(own->base_y - ending_vscroll);
}

// The helixes' art tile is the level art's start (0) with the priority bit: the plane's own tiles are at $156 on and the mappings name them
#define PlaneTile(palette) TILE_MAP(1, palette, 0, 0, 0)

void Obj_EndingHelix(Sst *self) {
    Own_EndingPlane *own = (Own_EndingPlane *)self->own.u8;
    if (self->routine == 0) {
        SubObjData(self, PlaneTile(0), 3);
        self->mapping_frame = 5;
        self->anim = 2;
        own->base_x = 0x10F;
        own->base_y = 0x15E;
        self->x_pos.f.u = own->base_x;
        self->y_pos.f.u = own->base_y;
        self->routine = 2;
        return;
    }
    Sst_Animate(self, Animation_EndingHelix);
    FollowScroll(self, own);
    Sst_Draw(self);
}

void Obj_EndingJump(Sst *self) {
    static const int8_t sonic_steps[2][2] = { { -8, 0 }, { -0x44, -0x38 } };
    static const int8_t super_steps[2][2] = { { -8, 0 }, { -0x50, -0x40 } };
    Own_EndingPlane *own = (Own_EndingPlane *)self->own.u8;
    switch (self->routine) {
    case 0:
        SubObjData(self, PlaneTile(0), 1);
        self->mapping_frame = 0xC;
        if (ending_routine == EndingRun_Tails) { // (Tails: his own frame and the palette line 1)
            self->mapping_frame = 0xF;
            self->art_tile = PlaneTile(1);
        }
        own->base_x = 0xE8;
        own->base_y = 0x118;
        self->x_pos.f.u = own->base_x;
        self->y_pos.f.u = own->base_y;
        self->routine = 2;
        return;
    case 2:
        if (ending_plane_stands) { // (the plane has come to rest: they jump)
            self->routine = 4;
            own->wait = 0;
        } else {
            FollowScroll(self, own);
        }
        break;
    case 4:
        if (--own->wait < 0) {
            own->wait = 4;
            if (own->step >= 4) {
                self->routine = 6;
            } else {
                const int8_t *s = (ending_routine == EndingRun_SuperSonic ? super_steps : sonic_steps)[own->step / 2];
                own->step += 2;
                self->x_pos.f.u = (int16_t)(self->x_pos.f.u + s[0]);
                self->y_pos.f.u = (int16_t)(self->y_pos.f.u + s[1]);
                self->mapping_frame++;
            }
        }
        break;
    default:
        break;
    }
    Sst_Draw(self);
}
