#include <string.h>

#include "test.h"
#include "Game.h"
#include "Level.h"
#include "Object.h"
#include "Object/PaletteChanger.h"
#include "EnginePalette.h"
#include "SstLoad.h"
#include "EngineMacros.h"

extern const uint8_t S2Ending_PalPhotos[], S2TitleF_PalEmblem[]; // (the resources define their tables: a test names them from here)

// The final game's ending sequence (docs/Sonic2Ending.md): the palette changing handler first (object $C9), which the cut scene uses to take the screen from white to the pictures' colours and back.

static void SstTestFiller(Sst *self) { (void)self; }

static Sst *Changer;

static void Reset(uint8_t subtype, uint16_t fill) {
    Sst_Reset();
    sst_load_everything_in_range = true;
    for (int i = 4; i < 0x20; i++)
        sst[i].code = SstTestFiller;
    static const SstObjectIndex index_ = {sst_object_codes, 0x100};
    SstLoadCamera camera = {0, 0, false, 0xFFF};
    SstLoad_Init(&index_, NULL, false, &camera);
    for (int l = 0; l < 4; l++)
        for (int i = 0; i < 16; i++)
            dry_palette[l][i] = fill;
    memset(dry_palette_dup, 0, sizeof(dry_palette_dup));
    Changer = &sst[0x30];
    memset(Changer, 0, sizeof(*Changer));
    Changer->code = sst_object_codes[ObjId_PaletteChanger];
    Changer->subtype = subtype;
}

static void Run(int frames) {
    for (int i = 0; i < frames && Changer->code != NULL; i++)
        Changer->code(Changer);
}

static uint16_t Target(const uint8_t *palette, int i) {
    return LESWAP_16(((const uint16_t *)palette)[i]);
}

static void PaletteChanger_PhotosFadeDownFromWhiteToTheirColoursAndGoWhenDone(void) {
    Reset(PalChange_PhotosIn, 0x0EEE);
    Run(1);
    for (int i = 0; i < 16; i++)
        CHECK_EQ(dry_palette_dup[0][i], Target(S2Ending_PalPhotos, i));   // (the target is in)
    CHECK_EQ(dry_palette[0][0], 0x0EEE);                                   // (nothing has moved yet)
    Run(9);                                                                // (a step every 8+1 frames, as the original counts: the first)
    int moved = 0;
    for (int i = 0; i < 16; i++)
        moved += dry_palette[0][i] != 0x0EEE;
    CHECK(moved > 0);
    CHECK(Changer->code != NULL);
    Run(9 * 8);                                                            // (seven steps in all, and the eighth round deletes it)
    for (int i = 0; i < 16; i++)
        CHECK_EQ(dry_palette[0][i], Target(S2Ending_PalPhotos, i));
    CHECK(Changer->code == NULL);
    CHECK_EQ(dry_palette[1][0], 0x0EEE);                                   // (only the first line: the photos' palette is 16 colours)
}

static void PaletteChanger_PhotosOutGoUpToWhite(void) {
    Reset(PalChange_PhotosOut, 0x0000);
    Run(1 + 9 * 8);
    for (int i = 0; i < 16; i++)
        CHECK_EQ(dry_palette[0][i], 0x0EEE);
    CHECK(Changer->code == NULL);
    CHECK_EQ(dry_palette[1][0], 0x0000);
}

static void PaletteChanger_TheEmblemComesUpFromBlackOneChannelAtATime(void) {
    Reset(PalChange_Emblem, 0x0000);
    Run(1);
    CHECK_EQ(dry_palette_dup[3][1], Target(S2TitleF_PalEmblem, 1));
    // one channel a step: after the first none has gained more than one channel by one step (blue when it can, else green, else red)
    Run(3);
    for (int i = 0; i < 16; i++) {
        const uint16_t v = dry_palette[3][i];
        CHECK(v == 0 || v == 0x200 || v == 0x20 || v == 2);
    }
    Run(3 * 22);
    for (int i = 0; i < 16; i++)
        CHECK_EQ(dry_palette[3][i], Target(S2TitleF_PalEmblem, i));
    CHECK(Changer->code == NULL);
}

void RegisterEndingTests(void) {
    RUN_TEST(PaletteChanger_PhotosFadeDownFromWhiteToTheirColoursAndGoWhenDone);
    RUN_TEST(PaletteChanger_PhotosOutGoUpToWhite);
    RUN_TEST(PaletteChanger_TheEmblemComesUpFromBlackOneChannelAtATime);
}
