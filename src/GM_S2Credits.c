// The final game's credits (EndgameCredits, s2.asm line 13147): see GM_S2Credits.h
#include "GM_S2Credits.h"
#include "Sonic2CreditsData.h"
#include "Constants.h"
#include "Sound.h"
#include "Game.h"
#include "Level.h"
#include "Enigma.h"
#include "Nemesis.h"
#include "Palette.h"
#include "Video.h"
#include "Viewport.h"
#include "SstLoad.h"
#include "SoundIds.h"
#include "EnginePalette.h"
#include "Backend/VDP.h"

#include "Resource/Art/EndingTitle.h"
#include "Resource/S2Ending/MapLogo.h"
#include "Resource/S2Ending/PalCycle.h"

#include <string.h>

void LevelScroll_BackgroundOff(void);
extern const uint8_t Art_TitleFCredit[]; // (the title's: the same credit text file)

// The font's tiles (the final's charset for the credit text): a capital's left tile, and a lower case letter is its right one
static const uint8_t left_tile[26] = { 2, 4, 6, 8, 0xA, 0xC, 0xE, 0x10, 0x12, 0x13, 0x15, 0x17, 0x19, 0x1B, 0x1D, 0x1F, 0x21, 0x23, 0x25, 0x27, 0x29, 0x2B, 0x2D, 0x2F, 0x31, 0x33 };
static const uint8_t right_tile[26] = { 3, 5, 7, 9, 0xB, 0xD, 0xF, 0x11, 0x12, 0x14, 0x16, 0x18, 0x1A, 0x1C, 0x1E, 0x20, 0x22, 0x24, 0x26, 0x28, 0x2A, 0x2C, 0x2E, 0x30, 0x32, 0x34 };

int S2Credits_Encode(const char *text, uint8_t *tiles, int max) {
    int n = 0;
#define PUT(code) do { if (n < max) tiles[n] = (uint8_t)(code); n++; } while (0)
    for (; *text != 0; text++) {
        const char c = *text;
        if (c >= 'A' && c <= 'Z') {
            PUT(left_tile[c - 'A']);
            PUT(c == 'I' ? 0x3D : right_tile[c - 'A']); // (the I's second tile is the narrow one's)
        } else if (c == '@') {
            PUT(0x3B);
        } else if (c == '.') {
            PUT(0x3A);
        } else if (c == '1') {
            PUT(0x3C); PUT(0x3D);
        } else if (c == '2') {
            PUT(0x35); PUT(0x36);
        } else if (c == '9') {
            PUT(0x3E); PUT(0x3F);
        } else if (c == '(') {
            PUT(0x37);
        } else if (c == ')') {
            PUT(0x38);
        } else if (c == '\'') {
            PUT(0x39);
        } else {
            PUT(0); // (a space)
        }
    }
#undef PUT
    return n;
}

static size_t Cell(int row, int col) {
    return (size_t)PLANE_WIDEADD + PLANE_TALLADD + (size_t)row * PLANE_ROW_BYTES + (size_t)col * 2;
}

// ShowCreditsScreen: each line's tiles along its row, the palette line in the tile words' high bits
static void ShowScreen(const CreditsScreen *screen) {
    for (int i = 0; i < screen->count; i++) {
        const CreditsLine *line = &screen->lines[i];
        uint8_t tiles[80];
        const int n = S2Credits_Encode(line->text, tiles, (int)sizeof(tiles));
        for (int t = 0; t < n && t < (int)sizeof(tiles); t++)
            Plane_Put(&screen1p.plane_a, Cell(line->row, line->column + t), (uint16_t)((line->palette << 13) | tiles[t]));
    }
}

static void Wait(int frames) {
    for (int f = 0; f < frames; f++) {
        vbla_routine = 0x04;
        WaitForVBla();
    }
}

// EndgameLogoFlash: the logo's colours (12 from the second) cycle through the nine sets of the table, every second frame of the first 36
static void LogoFlash(int index) {
    static const uint8_t order[18] = { 0, 1, 2, 3, 4, 3, 2, 1, 0, 5, 6, 7, 8, 7, 6, 5, 0, 0 };
    if (index >= 0x24 || (index & 1))
        return;
    const uint16_t *set = (const uint16_t *)(S2Ending_PalCycle + (size_t)order[index / 2] * 0x18);
    for (int i = 0; i < 12; i++)
        dry_palette[0][1 + i] = LESWAP_16(set[i]);
}

void S2Credits_Run(void) {
    const uint8_t mode = gamemode & 0x7F; // (the ending calls it with its own mode, and the credits' own mode is this one)
    PaletteFadeOut();
    VDPDisableWaterSplit();
    LevelScroll_BackgroundOff();
    ClearScreen();
    Viewport_UseOwnPlanes(&screen1p);
    Viewport_SetSize(SCREEN_WIDTH, SCREEN_HEIGHT, PLANE_WIDTH, PLANE_HEIGHT);
    VDP_SetBackgroundColour(0x00);
    Sst_ResetAll();
    scrpos_x.v = scrpos_y.v = 0;
    bg_scrpos_x.v = bg_scrpos_y.v = 0;
    vid_scrpos_y_dup = 0;
    memset(hscroll_buffer, 0, sizeof(hscroll_buffer));
    PlayMusic(mus_Credits);

    memset(dry_palette_dup, 0, sizeof(dry_palette_dup));
    dry_palette_dup[0][6] = 0x0EEE; // (the white of the names)
    dry_palette_dup[1][6] = 0x00EE; // (the yellow of the headings)
    VDP_SeekVRAM(ART_VRAM(1));
    NemDec(Art_TitleFCredit);

    for (int s = 0; s < CREDITS_SCREEN_COUNT; s++) {
        ClearScreen();
        ShowScreen(&credits_screens[s]);
        PaletteFadeIn();
        Wait(CREDITS_HOLD_FRAMES); // (the final holds each for $18F frames; two screens more, so a little less each: Sonic2CreditsData.h)
        if ((gamemode & 0x7F) != mode)
            return;
        PaletteFadeOut();
    }

    // "Sonic the Hedgehog 2": the end image, its palette cycling, until a button or about ten seconds later
    ClearScreen();
    VDP_SeekVRAM(0);
    NemDec(Art_EndingTitle);
    static uint8_t map[16 * 6 * 2];
    EniDec(S2Ending_MapLogo, map, 0);
    CopyTilemap(map, &screen1p.plane_a, Cell(11, 12), 16, 6);
    int index = 0;
    LogoFlash(index);
    Wait(0x3C);
    for (int f = 0; f < 0x258; f++) {
        vbla_routine = 0x04;
        WaitForVBla();
        index++;
        LogoFlash(index);
        if (index >= 0x5E && (jpad1_press1 & (JPAD_A | JPAD_B | JPAD_C | JPAD_START)))
            break;
    }
    gamemode = GameMode_Sega;
}
