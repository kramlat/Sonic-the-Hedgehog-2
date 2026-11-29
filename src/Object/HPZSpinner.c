// Hidden Palace's spinner, as the mobile version has it: see HPZSpinner.h. The hub's object is the parent; its four children (the spiked ball, the green ball and an arm for each) are objects of this same code that only
// draw what the parent has set in them each step.
#include "Object/HPZSpinner.h"
#include "SstLoad.h"
#include "ObjectSst.h"
#include "Object.h"
#include "Constants.h"
#include "Backend/VDP.h"

#include "Macros.h"

#include "Resource/Art/HPZSpinner.h"
#include "Resource/Mappings/HPZSpinner.h"
#include "Object/HPZSpinnerSteps.h"

enum { SpinnerRoutine_Init = 0, SpinnerRoutine_Hub = 2, SpinnerRoutine_Part = 4 };
enum { Kid_Spike = 0, Kid_Orb = 1, Kid_SpikeArm = 2, Kid_OrbArm = 3 }; // (the balls before the arms: the arms are drawn behind their balls)

#define PRIORITY_FRONT 2
#define PRIORITY_ARCH  3
#define PRIORITY_BACK  4
#define ARM_FIRST_FRAME 8   // the arms' frames: 8 + length * 4 + (pointing down ? 2 : 0) + (shaded ? 1 : 0)
#define ARM_PIXELS_PER_LEVEL 3 // the distance from the hub's middle to a ball's middle for each of the 16 lengths
#define HURTS 0x8E          // the spiked ball's collision when it is in front ($18 by $18 from its middle)

typedef struct {
    uint8_t step;
    uint8_t timer;
    uint8_t kid[4];
} Own_HPZSpinner;

// One step's record of the table (HPZSpinnerSteps.h, made by tools/import_hpz_spinner.pl: 16 bytes, 2 byte numbers big endian)
typedef struct {
    uint16_t spike_src;
    uint8_t spike_tiles, spike_frame;
    uint16_t orb_src;
    uint8_t orb_tiles, orb_frame;
    uint16_t lit_src, shade_src;
    uint8_t spike_arm, orb_arm, front;
} StepRecord;

static StepRecord Step(int step) {
    const uint8_t *r = HPZSpinner_Steps[step];
    StepRecord s = {
        (uint16_t)((r[0] << 8) | r[1]), r[2], r[3], (uint16_t)((r[4] << 8) | r[5]), r[6], r[7],
        (uint16_t)((r[8] << 8) | r[9]), (uint16_t)((r[10] << 8) | r[11]), r[12], r[13], r[14],
    };
    return s;
}

static void Load(int dest, int src, int tiles) {
    VDP_SeekVRAM((size_t)(ArtTile_HPZSpinner + dest) * 0x20);
    VDP_WriteVRAM(Art_HPZSpinner + (size_t)src * 0x20, (size_t)tiles * 0x20);
}

// A ball's or an arm's end from the hub: up or down by the arm's length
static int16_t Reach(uint8_t arm_frame) {
    const int f = arm_frame - ARM_FIRST_FRAME;
    const int16_t d = (int16_t)((f >> 2) * ARM_PIXELS_PER_LEVEL);
    return (f & 2) ? d : (int16_t)-d;
}

static void Part(Sst *p, const Sst *hub, uint8_t frame, int in_front, int16_t dy) {
    p->mapping_frame = frame;
    p->x_pos.f.u = hub->x_pos.f.u;
    p->y_pos.f.u = (int16_t)(hub->y_pos.f.u + dy);
    p->priority = (uint16_t)((in_front ? PRIORITY_FRONT : PRIORITY_BACK) * 0x80);
}

// Brings in the step's tiles and tells the four parts what to draw
static void Apply(Sst *hub, const Own_HPZSpinner *own) {
    const StepRecord s = Step(own->step);
    Load(HPZSPINNER_SPIKE, s.spike_src, s.spike_tiles);
    Load(HPZSPINNER_ORB, s.orb_src, s.orb_tiles);
    Load(HPZSPINNER_LIT, s.lit_src, 12);
    Load(HPZSPINNER_SHADE, s.shade_src, 12);
    Sst *spike = &sst[own->kid[Kid_Spike]];
    Sst *orb = &sst[own->kid[Kid_Orb]];
    Part(spike, hub, s.spike_frame, s.front, Reach(s.spike_arm));
    Part(orb, hub, s.orb_frame, !s.front, Reach(s.orb_arm));
    Part(&sst[own->kid[Kid_SpikeArm]], hub, s.spike_arm, s.front, 0);
    Part(&sst[own->kid[Kid_OrbArm]], hub, s.orb_arm, !s.front, 0);
    spike->collision_flags = s.front ? HURTS : 0; // (it hurts only where it is drawn in front)
}

static Sst *MakePart(Sst *hub) {
    Sst *p = Sst_AllocateAfter(hub);
    if (p == NULL)
        return NULL;
    p->code = hub->code;
    p->routine = SpinnerRoutine_Part;
    p->mappings = Mappings_HPZSpinner;
    p->art_tile = TILE_MAP(0, 0, 0, 0, ArtTile_HPZSpinner);
    p->render_flags = SST_RENDER_LEVEL;
    p->width_pixels = 0x30;
    p->height_pixels = 0x40;
    p->x_pos.f.u = hub->x_pos.f.u;
    p->y_pos.f.u = hub->y_pos.f.u;
    p->parent = (uint16_t)(hub - sst + 1);
    return p;
}

void Obj_HPZSpinner(Sst *self) {
    Own_HPZSpinner *own = (Own_HPZSpinner *)self->own.u8;
    switch (self->routine) {
    case SpinnerRoutine_Init: {
        self->mappings = Mappings_HPZSpinner;
        self->art_tile = TILE_MAP(0, 0, 0, 0, ArtTile_HPZSpinner);
        self->render_flags = SST_RENDER_LEVEL;
        self->width_pixels = 0x30;
        self->height_pixels = 0x40;
        self->mapping_frame = 0;
        self->priority = PRIORITY_ARCH * 0x80;
        Load(HPZSPINNER_ARCH, 0, HPZSPINNER_ARCH_TILES);
        for (int k = 0; k < 4; k++) {
            Sst *p = MakePart(self);
            own->kid[k] = (uint8_t)(p != NULL ? p - sst : 0);
            if (p == NULL)
                return; // (no room: the spinner does not start; it tries again next frame)
        }
        self->routine = SpinnerRoutine_Hub; // (only once all four parts exist)
        own->step = 0;
        own->timer = HPZSPINNER_SPIN_FRAMES;
        Apply(self, own);
        break;
    }
    case SpinnerRoutine_Hub:
        if (--own->timer == 0) {
            own->timer = HPZSPINNER_SPIN_FRAMES;
            own->step = (uint8_t)((own->step + 1) % HPZSPINNER_STEPS);
            Apply(self, own);
        }
        break;
    case SpinnerRoutine_Part: // (what the hub set in it: drawn, and the spiked ball hurts through its collision)
        Sst_Draw(self);
        return;
    }
    Sst_Draw(self);
}

int HPZSpinner_SpikeInFront(const Sst *spinner) {
    const Own_HPZSpinner *own = (const Own_HPZSpinner *)spinner->own.u8;
    return sst[own->kid[Kid_Spike]].collision_flags == HURTS;
}
