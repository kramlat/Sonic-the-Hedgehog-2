// The final game's ending sequence (EndingSequence, s2.asm line 13002): the setup (the run the character and the emeralds pick, the art, the palettes, the camera), the cut scene object ($CA) that conducts it,
// and the loop that runs the objects. See docs/Sonic2Ending.md for the stages: this has the pictures; the characters, the scroll and the credits come next.
#include "GM_S2Ending.h"
#include "Constants.h"
#include "Sound.h"
#include "Game.h"
#include "Level.h"
#include "LevelScroll.h"
#include "Nemesis.h"
#include "Palette.h"
#include "PaletteCycle.h"
#include "SpecialStage.h"
#include "Video.h"
#include "Viewport.h"
#include "SstLoad.h"
#include "SoundIds.h"
#include "GM_Options.h"
#include "Object.h"
#include "Backend/VDP.h"
#include "Object/EndingCutScene.h"

#include "Resource/Art/EndingFinalTornado.h"
#include "Resource/Art/EndingPics.h"
#include "Resource/Art/EndingMiniTornado.h"

#include <string.h>

void LevelScroll_BackgroundOff(void);

#define ENDING_PLANE_HEIGHT 64

enum { ArtTile_EndingFinalTornado = 0x156, ArtTile_EndingPics = 0x328, ArtTile_EndingMiniTornado = 0x493 };

extern const uint8_t S2Ending_PalSonic[], S2Ending_PalTails[], S2Ending_PalBackground[]; // (Object/PaletteChanger.c has them)

// EndingSequence's choice of run: Tails alone has his own; Super Sonic needs all seven emeralds
static uint16_t PickRun(void) {
    const bool tails_alone = Options_PlayerChoice() == 2;
    if (tails_alone)
        return EndingRun_Tails;
    return emeralds == 7 ? EndingRun_SuperSonic : EndingRun_Sonic;
}

static void LoadArt(uint16_t tile, const uint8_t *art) {
    VDP_SeekVRAM(ART_VRAM(tile));
    NemDec(art);
}

// The palette the final fades to first (Pal_AC7E for $80 bytes: Sonic's two lines, Tails' four... as the data lies in the ROM, one after the other); the colours now are white
static void LoadStartPalettes(void) {
    uint16_t *now = &dry_palette[0][0], *target = &dry_palette_dup[0][0];
    for (int i = 0; i < 64; i++)
        now[i] = 0x0EEE;
    uint8_t rom[0x80];
    memcpy(rom, S2Ending_PalSonic, 0x20);
    memcpy(rom + 0x20, S2Ending_PalTails, 0x40);
    memcpy(rom + 0x60, S2Ending_PalBackground, 0x20);
    for (int i = 0; i < 64; i++)
        target[i] = LESWAP_16(((const uint16_t *)rom)[i]);
}

// The scroll the objects have made (Horiz_Scroll_Buf and Vscroll_Factor_FG) is the picture's: plane A moves with it
static void ApplyScroll(void) {
    vid_scrpos_y_dup = ending_vscroll;
    for (int line = 0; line < SCREEN_HEIGHT; line++) {
        hscroll_buffer[line][0] = ending_hscroll;
        hscroll_buffer[line][1] = 0;
    }
}

void GM_S2Ending(void) {
    StopAllSound();
    ClearPLC();
    PaletteFadeOut();
    VDP_ClearVRAM();
    VDP_SetBackgroundColour(0x20); // (palette line 2, colour 0)
    VDPDisableWaterSplit();
    LevelScroll_BackgroundOff();
    ClearScreen();
    // The planes are 64 tiles tall here (the final sets it up with 64 by 64, and the rescue plane's picture is in the rows below the screen): in the scratch plane memory, A then B
    Plane_UseScratchAt(&screen1p.plane_a, 0);
    Plane_UseScratchAt(&screen1p.plane_b, (size_t)PLANE_WIDTH * ENDING_PLANE_HEIGHT * 2);
    Plane_Clear(&screen1p.plane_a);
    Plane_Clear(&screen1p.plane_b);
    Viewport_SetSize(SCREEN_WIDTH, SCREEN_HEIGHT, PLANE_WIDTH, ENDING_PLANE_HEIGHT);
    Sst_ResetAll();

    ending_routine = PickRun();
    ending_credits_trigger = false;
    ending_palcycle_flag = false;
    ending_controls_locked = false;

    LoadArt(ArtTile_EndingFinalTornado, Art_EndingFinalTornado);
    LoadArt(ArtTile_EndingPics, Art_EndingPics);
    LoadArt(ArtTile_EndingMiniTornado, Art_EndingMiniTornado);

    PlayMusic(mus_Ending);
    LoadStartPalettes();

    scrpos_x.v = 0;
    scrpos_y.v = 0;
    bg_scrpos_x.v = 0;
    bg_scrpos_y.v = 0;
    bg_scrpos_y.f.u = 0xC8;
    memset(hscroll_buffer, 0, sizeof(hscroll_buffer));
    Viewport_UploadHScroll(&screen1p, hscroll_buffer, sizeof(hscroll_buffer));
    frame_count = 0;

    EndingCutScene_Start();
    ExecuteObjects();
    BuildSprites(NULL);

    for (;;) {
        vbla_routine = 0x04;
        WaitForVBla();
        if ((gamemode & 0x7F) != GameMode_Ending) {
            Viewport_UseOwnPlanes(&screen1p);
            Viewport_SetSize(SCREEN_WIDTH, SCREEN_HEIGHT, PLANE_WIDTH, PLANE_HEIGHT);
            return;
        }
        frame_count++;
        ExecuteObjects();
        BuildSprites(NULL);
        ApplyScroll();
        if (ending_credits_trigger) { // (EndgameCredits: the credits' own screen is still Sonic 1's stand-in)
            Viewport_UseOwnPlanes(&screen1p); // (the other screens' planes and size again)
            Viewport_SetSize(SCREEN_WIDTH, SCREEN_HEIGHT, PLANE_WIDTH, PLANE_HEIGHT);
            gamemode = GameMode_Credits;
            return;
        }
    }
}
