#include "Game.h"

#include "GM_Continue.h"
#ifdef SCP_COUNTDOWN
#include "GM_Countdown.h"
#endif
#include "GM_Ending.h"
#include "GM_S2Ending.h"
#include "GM_S2Credits.h"
#include "GM_Options.h"
#include "SpecialResults.h"
#include "GM_SpecialTrack.h"
#include "GM_VersusMenu.h"
#include "VersusFlow.h"
#include "SpecialStage.h"
#include "GM_Level.h"
#include "GM_Sega.h"
#ifdef SCP_SPLASH
#include "GM_SSRG.h"
#endif
#include "GM_Special.h"
#include "GM_SpecialTrack.h"
#include "VersusMatch.h"
#include <stdio.h>
#include <stdlib.h>
#include "Constants.h"
#include "Level.h"
#include "GM_Title.h"

#include "Backend/VDP.h"
#include "Camera.h"
#include "HTZQuake.h"
#include "Sprites.h"

// Sonic 2's screens, by game mode (the engine's Screen.h). They start as Sonic 1's -- the SEGA logo, the title, the level, the special stage, the continue screen, the ending
// and the credits -- and each is replaced by Sonic 2's own as it is written (the title first: Sonic 2's emblem over an Emerald Hill background).
// A level is where the shadow/highlight mode may be on (a level started with C held, see Game_LevelObjects): it ends with the level, and the split screen too
static void Screen_Level(void) {
    GM_Level();
    HTZQuake_Reset(); // (the sprites follow the camera again)
    VDP_SetShadowHighlight(false);
    VDP_SetSplitScreen(VDP_SPLIT_NONE);
    VDP_SetSplitWater(NULL, NULL, 0, 0);
    camera_split = false;
    VDP_ShowSecondView(false);
    sprite_split_screen = SPRITE_SPLIT_NONE;
}

// The special stage: the pre-beta's (docs/Sonic2SpecialStage.md). SONIC2_SS_SONIC1 in the environment gives Sonic 1's again (kept while the new one is played through); SONIC2_SS_TRACK is the track viewer
extern bool ss_sonic1_palette_cycle;
static void Screen_Special(void) {
    ss_sonic1_palette_cycle = getenv("SONIC2_SS_SONIC1") != NULL;
    if (ss_sonic1_palette_cycle)
        GM_Special();
    else
        GM_SpecialTrack();
    ss_sonic1_palette_cycle = true;
}

// SONIC2_START_SS=<stage> starts in the special stage (for the captures and the checks)
static void Screen_Sega(void) {
    int start_zone, start_act; // SONIC2_START_LEVEL=<zone>,<act>: starts that level straight away (for the captures and the editor's checks)
    if (getenv("SONIC2_START_LEVEL") != NULL && sscanf(getenv("SONIC2_START_LEVEL"), "%d,%d", &start_zone, &start_act) == 2) {
        level_id = (uint16_t)LEVEL_ID(start_zone, start_act);
        last_lamp = 0;
        lives = 3;
        rings = 0;
        score = 0;
        gamemode = GameMode_Level;
        return;
    }
    if (getenv("SONIC2_SS_RESULTS") != NULL) { // (the special stage's results at once, for a look: "Sonic's rings,Miles' rings,emerald won (0 or 1),perfect (0 or 1),the emeralds as a bit mask")
        int son = 50, mil = 40, won = 1, perf = 0, mask = 1;
        sscanf(getenv("SONIC2_SS_RESULTS"), "%d,%d,%d,%d,%d", &son, &mil, &won, &perf, &mask);
        for (int i = 0; i < 7; i++)
            ss4_emerald[i] = (mask >> i) & 1;
        SpecialResults_Run(son, mil, won != 0, perf != 0);
        gamemode = GameMode_Sega;
        return;
    }
    if (getenv("SONIC2_VS_RESULTS") != NULL) { // (a versus results page at once, for a look: the number is the page, 0 to 4)
        static VsFlow flow;
        VsFlow_Reset(&flow);
        VsFlow_Choose(&flow, 0);
        if (getenv("SONIC2_VS_DIRTY") != NULL) { VDP_SeekVRAM(0); VDP_FillVRAM(0x21, 0x10000); } // (a screen that was drawn on before: tiles of its art left in VRAM)
        VsPlayerStats a = { .score = 12340, .time = 3600, .rings = 87, .items = 3, .total_rings = 120 }, b = { .score = 9100, .time = 4200, .rings = 91, .items = 5, .total_rings = 110 };
        static const uint16_t ss[3] = { 40, 60, 80 };
        VersusResults_Show(&flow, (VsPage)atoi(getenv("SONIC2_VS_RESULTS")), &a, &b, ss, ss, 0);
        gamemode = GameMode_Sega;
        return;
    }
    if (getenv("SONIC2_START_CREDITS") != NULL) { // (the credits at once, for a look)
        gamemode = GameMode_Credits;
        return;
    }
    if (getenv("SONIC2_START_ENDING") != NULL) { // (the ending sequence at once, for a look: the number is the emeralds held)
        emeralds = (uint8_t)atoi(getenv("SONIC2_START_ENDING"));
        if (getenv("SONIC2_ENDING_CHARACTER") != NULL) // (0 Sonic and Tails, 1 Sonic alone, 2 Tails alone: the options screen's choice)
            options_player = (uint8_t)atoi(getenv("SONIC2_ENDING_CHARACTER"));
        gamemode = GameMode_Ending;
        return;
    }
    const char *start = getenv("SONIC2_START_SS");
    if (start != NULL) {
        ss4_stage = atoi(start);
        if (getenv("SONIC2_SS_VERSUS") != NULL) { // (the match's special stage: SONIC2_START_SS is its stage, 7 to 9)
            true_two_player = true;
            VersusMatch_BeginSpecial();
            ss4_stage = atoi(start);
        }
        gamemode = GameMode_Special;
        return;
    }
    GM_Sega();
}

const ScreenFunc game_screens[] = {
    [GameMode_Sega] = Screen_Sega,
    [GameMode_Title] = GM_Title,
    [GameMode_Demo] = Screen_Level,
    [GameMode_Level] = Screen_Level,
    [GameMode_Editor] = Screen_Level,
    [GameMode_Special] = Screen_Special,
    [GameMode_Continue] = GM_Continue,
    [GameMode_Ending] = GM_S2Ending,
    [GameMode_Credits] = S2Credits_Run,
#ifdef SCP_SPLASH
    [GameMode_SSRG] = GM_SSRG,
#endif
#ifdef SCP_COUNTDOWN
    [GameMode_Countdown] = GM_Countdown,
#endif
};
const int game_screen_count = (int)(sizeof(game_screens) / sizeof(game_screens[0]));
const uint8_t game_boot_screen = GameMode_Sega;
