// The final game's palette changing handler (object $C9): see PaletteChanger.h. Three ways to move a colour one step: from black towards the target (one channel a call: blue, then green, then red: Pal_FadeFromBlack.UpdateColour),
// down towards the target (each channel by 2 while it is above it: loc_1344C), and up to white (each channel by 2 until $E: loc_1348A).
#include "Object/PaletteChanger.h"
#include "SstLoad.h"
#include "ObjectSst.h"
#include "Object.h"
#include "Constants.h"
#include "EnginePalette.h"

#include "Resource/S2Ending/PalSonic.h"
#include "Resource/S2Ending/PalTails.h"
#include "Resource/S2Ending/PalBackground.h"
#include "Resource/S2Ending/PalPhotos.h"
#include "Resource/S2Ending/PalSuperSonic.h"

extern const uint8_t S2TitleF_PalBack[], S2TitleF_PalEmblem[]; // (the title screen's: the resources define their tables once, in Object/TitleIntro.c)

#include <stdint.h>

enum { Mode_FromBlack, Mode_Down, Mode_Up };

typedef struct {
    uint8_t mode;
    const uint8_t *palette;  // the target's colours (big-endian words as the games have them)
    uint8_t offset;          // where they go in the palette, in bytes ($40 the third line, $60 the fourth)
    uint8_t length;          // how many colours, less one
    uint8_t time;            // the frames between steps
    uint8_t amount;          // the steps
} Change;

// PaletteChangerDataIndex (off_1338C and the seven after it)
static const Change changes[8] = {
    { Mode_FromBlack, S2TitleF_PalEmblem,       0x60, 0x0F, 2, 0x15 },
    { Mode_Down,      S2TitleF_PalBack,         0x40, 0x0F, 4, 7 },
    { Mode_Down,      S2Ending_PalPhotos,       0x00, 0x0F, 8, 7 },
    { Mode_Up,        S2Ending_PalPhotos,       0x00, 0x0F, 8, 7 },
    { Mode_Down,      S2Ending_PalSonic,        0x00, 0x1F, 4, 7 },
    { Mode_Down,      S2Ending_PalBackground,   0x40, 0x1F, 4, 7 },
    { Mode_Down,      S2Ending_PalSuperSonic,   0x00, 0x0F, 4, 7 },
    { Mode_Down,      S2Ending_PalTails,        0x00, 0x1F, 4, 7 },
};

typedef struct {
    int8_t time_left;   // 0x30
    uint8_t time;       // 0x31
    int8_t amount;      // 0x32
    uint8_t mode;       // 0x3A: which way a colour moves
    uint16_t start;     // 0x34: the first colour
    uint16_t length;    // 0x36: the colours, less one
} Own_PaletteChanger;

static uint16_t *Flat(uint16_t pal[4][16]) { return &pal[0][0]; }

// A colour is 0BGR with each channel in the even values 0 to $E: blue is bits 8-11, green 4-7, red 0-3
static uint16_t Channel(uint16_t c, int shift) { return (uint16_t)((c >> shift) & 0xE); }

static uint16_t StepFromBlack(uint16_t now, uint16_t target) {
    if (now == target)
        return now;
    if ((uint16_t)(now + 0x200) <= target)
        return (uint16_t)(now + 0x200);
    if ((uint16_t)(now + 0x20) <= target)
        return (uint16_t)(now + 0x20);
    return (uint16_t)(now + 2);
}

static uint16_t StepDown(uint16_t now, uint16_t target) {
    uint16_t r = now;
    for (int shift = 0; shift <= 8; shift += 4)
        if (Channel(now, shift) > Channel(target, shift))
            r = (uint16_t)(r - (2 << shift));
    return r;
}

static uint16_t StepUp(uint16_t now) {
    uint16_t r = now;
    for (int shift = 0; shift <= 8; shift += 4)
        if (Channel(now, shift) < 0xE)
            r = (uint16_t)(r + (2 << shift));
    return r;
}

void Obj_PaletteChanger(Sst *self) {
    Own_PaletteChanger *own = (Own_PaletteChanger *)self->own.u8;
    if (self->routine == 0) {
        const Change *c = &changes[(self->subtype >> 1) & 7];
        self->routine = 2;
        own->mode = c->mode;
        own->start = (uint16_t)(c->offset / 2);
        own->length = c->length;
        own->time = own->time_left = c->time;
        own->amount = (int8_t)c->amount;
        uint16_t *target = Flat(dry_palette_dup);
        for (int i = 0; i <= c->length; i++) {
            const uint16_t big = ((const uint16_t *)c->palette)[i];
            target[own->start + i] = LESWAP_16(big);
        }
        return;
    }
    if (--own->time_left >= 0)
        return;
    own->time_left = (int8_t)own->time;
    if (--own->amount < 0) {
        Sst_Delete(self);
        return;
    }
    uint16_t *now = Flat(dry_palette), *target = Flat(dry_palette_dup);
    for (int i = 0; i <= own->length; i++) {
        uint16_t *p = &now[own->start + i];
        switch (own->mode) {
        case Mode_FromBlack: *p = StepFromBlack(*p, target[own->start + i]); break;
        case Mode_Down: *p = StepDown(*p, target[own->start + i]); break;
        case Mode_Up: *p = StepUp(*p); break;
        }
    }
}
