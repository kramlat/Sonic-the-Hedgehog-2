#include "EditorLive.h"
#include "GameInterface.h"
#include "Level.h"
#include "SstLoad.h"
#include "Object/Ring.h"
#include "ScrollEngine.h"
#include "LevelSolids.h"
#include "BackgroundLayer.h"
#include "HTZQuake.h"
#include "Object/DHZBoss.h"
#include "Object/CNZBoss.h"
#include "VersusMatch.h"
#include "Object/OOZBoss.h"
#include "Object/MTZBoss.h"
#include "Object/DEZMetalSonic.h"
#include "Object/CPZBoss.h"
#include "Object/SFZObjects.h"
#include "Object/NGHZBoss.h"
#include "Object/BossCommon.h"
#include "Object/CNZObjects.h"
#include "Object/CNZSlots.h"
#include "HTZBackground.h"
#include "SandShower.h"

void S2_PrimeLevelArt(void); // AnimatedArt.c
bool TitleCard_ArtClashes(PlcId plc); // TitleCard.c

#include "Constants.h"
#include "Enigma.h"
#include "Game.h"
#include "Kosinski.h"
#include "LevelLayout.h"
#include "LevelDraw.h"
#include "LevelScroll.h"
#include "SplitScreen.h"
#include "VersusStats.h"
#include "PLC.h"
#include "Palette.h"
#include "Sound.h"

#include "Backend/VDP.h"

#include <string.h>

// Sets a 16.16 fixed-point position from a saved pixel value.
static void LampSetPos(dword_s *pos, uint16_t pixels) {
    pos->f.u = (int16_t)pixels;
    pos->f.l = 0;
}

void Obj_Checkpoint_LoadInfo(void) {
    last_lamp = prev_lamp;
    // The saved values are pixel positions (the high word of the 16.16 fixed point
    // fields); writing them into .v put them in the fractional word, i.e. position 0.
    LampSetPos(&player->x_pos, lamp_state.spawn.x);
    LampSetPos(&player->y_pos, lamp_state.spawn.y);
    rings = 0;
    life_count = 0; // the original reloads the saved value and then immediately clears it
    level_time.pad = lamp_state.time.pad;
    level_time.min = lamp_state.time.min;
    level_time.sec = lamp_state.time.sec;
    level_time.frame = lamp_state.time.frame;
    level_time.frame = 59;
    level_time.sec--;
    dle_routine = lamp_state.dle;
    wtr_routine = lamp_state.water_level.routine;
    limit_btm2 = lamp_state.limitbtm;
    limit_btm1 = lamp_state.limitbtm;
    LampSetPos(&scrpos_x, lamp_state.foreground.x);
    LampSetPos(&scrpos_y, lamp_state.foreground.y);
    LampSetPos(&bg_scrpos_x, lamp_state.background.x);
    LampSetPos(&bg_scrpos_y, lamp_state.background.y);
    LampSetPos(&bg2_scrpos_x, lamp_state.background2.x);
    LampSetPos(&bg2_scrpos_y, lamp_state.background2.y);
    LampSetPos(&bg3_scrpos_x, lamp_state.background3.x);
    LampSetPos(&bg3_scrpos_y, lamp_state.background3.y);

    if ((int8_t)last_lamp >= 0) {
        return;
    }

    uint16_t ds = lamp_state.spawn.x - 0xA0;
    limit_left2 = ds;
}

// Level state
uint16_t level_id;

uint8_t dle_routine;
static uint8_t dle_timer; // ($F73A: a count of frames the events keep)
// GHZ2-only: debounce timer for DynamicLevelEvents' own tube-exit
// boundary shrink (see its own comment). Not part of real hardware --
// added so the shrink doesn't apply the instant Sonic's X crosses the
// threshold while he may still be deep in the tube.
static uint16_t ghz2_tube_exit_timer;

uint16_t limit_left1, limit_right1, limit_top1, limit_btm1;
uint16_t limit_left2, limit_right2, limit_top2, limit_btm2;
uint16_t limit_left3;
uint16_t limit_top_db, limit_btm_db;

LevelAnim level_anim[6];

uint8_t last_lamp;
uint8_t prev_lamp;
CheckpointState lamp_state;

uint16_t restart;
uint16_t pause_state;
uint8_t time_over;

uint16_t frame_count;

// Player state
uint32_t score;
LevelTime level_time;
uint16_t rings;
uint8_t lives;
uint8_t continues;

uint32_t score_life;

uint16_t air;
uint8_t last_special;

uint8_t life_num;
uint8_t life_count;
uint8_t ring_count;
uint8_t time_count;
uint8_t score_count;

uint8_t shield;
uint8_t invincibility;
uint8_t shoes;
uint8_t debug_use;
uint8_t debug_item;
uint8_t debug_speed;
uint8_t debug_speed_timer;
uint8_t debug_subtype;

// Water state
int16_t wtr_pos1, wtr_pos2, wtr_pos3;
uint8_t water;
uint8_t wtr_routine;


// Loaded level data

// Object state

uint16_t opl_routine;


int16_t obj31_ypos;
uint8_t boss_status;
uint8_t lock_screen;
uint16_t gfx_big_ring;
uint8_t convey_rev;
uint8_t obj63[6];
uint8_t tunnel_mode;
uint8_t lock_multi;
uint8_t tunnel_allow;
uint8_t jump_only;
uint8_t obj6B;
uint8_t lock_ctrl;
uint8_t big_ring;
uint8_t ending_eggmobile_exploding;
uint16_t item_bonus;
uint16_t time_bonus;
uint16_t ring_bonus;
uint8_t endact_bonus;
uint8_t sonicend;
uint16_t lz_deform;
uint8_t f_switch[0x10];
bool f_wtunneldisallow = false;
bool f_lz1tunnel_open = false;
uint8_t obj63_loaded[0x80];
bool f_slidemode = false;


LevelAnim sprite_anim[4];
uint16_t sprite_anim_3buf;

// Game functions
void AddPoints(uint16_t points) {
    // Update HUD
    score_count = 1;

    // Increase score
    if ((score += points) >= 999999)
        score = 999999;

    // Check if we should be rewarded an extra life every 50000 points (the score counts in tens, so 5000).
    // Real REV01 hardware has this same mechanic (repurposed from an unused
    // REV00 high-score-copy value), but hard-gates the actual award to the
    // Japanese region only -- overseas carts silently update the
    // requirement and never get the life. Sonic 2 onward removed that
    // region gate, awarding it everywhere; matching that here instead.
    if (score >= score_life) {
        score_life += 5000;
        lives++;
        life_count++;
        PlayMusic(bgm_ExtraLife);
    }
}

// Sonic 2's level code: Sonic 1's Level.c (a copy; Sonic 1's stays as it was) with Nick Arcade's dynamic level events.

// Level loading
void LoadLevelMaps(void) {
    // Get header
    const LevelLoadBlock* header = LEVEL_LOAD_BLOCK(level_id);

    // Load chunk maps and tile map
    LevelLoadBlock_Unpack(header->map128, level_map128);
    LevelLoadBlock_Unpack(header->map16, level_map16);
}

void LoadLevelLayout(void) {
    // The layout file is the Sonic 3 & Knuckles format (LevelLayout.h: a header with the level's size, then the rows), Kosinski compressed; it fills level_layout
    // (the fixed buffer, zero where the file has no chunk) and level_layout_size
    LevelLayout_LoadKosinski(level_layouts[LEVEL_ZONE(level_id)][LEVEL_ACT(level_id)].layout);
    // (the layout load sets the wrap masks itself: by the layout's height, 32 rows at least, 16 for a level that loops vertically)
    LevelScroll_BackgroundReset(); // (the zone's background layer)
}

void LevelSizeLoad(void) {
    // Reset level state
    dle_routine = 0;
    boss_flag = 0; // (Boss_Flag: no boss yet)
    memset(&boss_move, 0, sizeof(boss_move)); // (the boss buffers are cleared with the rest of the RAM at the start of a level: a boss that never sets its horizontal speed starts at rest)
    memset(boss_anim, 0, sizeof(boss_anim));
    ghz2_tube_exit_timer = 0;
    HTZQuake_Reset();
    HTZBackground_Reset();
    NGHZBoss_Reset();
    CNZBoss_Reset();
    VersusMatch_LevelStart(); // (the versus play: both players' counters start at zero)
    OOZBoss_Reset();
    MTZBoss_Reset();
    DHZBoss_Reset();
    CNZ_ResetBumperGroups();
    SlotMachine_Reset();

    // Get sizes to load
    const int16_t* sizes = LevelSizes(LEVEL_ZONE(level_id), LEVEL_ACT(level_id));

    // Load sizes and other stuff
    /* FFFFF730 = */ sizes++;
    limit_left2 = *sizes;
    limit_left1 = *sizes++;
    limit_right2 = *sizes;
    limit_right1 = *sizes++;
    limit_top2 = *sizes;
    limit_top1 = *sizes++;
    limit_btm2 = *sizes;
    limit_btm1 = *sizes++;
    level_layout_loops = ScrollEngine_LevelLoops((int16_t)limit_top2); // (a level whose top limit is $FF00 wraps vertically, round 16 rows: the layout's masks, LevelLayout_Load)
    limit_left3 = limit_left2 + 0x240;
    look_shift = *sizes++;

    // Load player start
    int16_t x, y;
    if (last_lamp) {
        Obj_Checkpoint_LoadInfo();
        x = player->x_pos.f.u;
        y = player->y_pos.f.u;
    } else {
        if (demo < 0) {
            // In an ending (credits) demo: where each of them starts, indexed by the credits page after it
            static const uint16_t EndingStartLocArray[8][2] = {
                { 0x0050, 0x03B0 }, { 0x0EA0, 0x046C }, { 0x1750, 0x00BD }, { 0x0A00, 0x062C },
                { 0x0BB0, 0x004C }, { 0x1570, 0x016C }, { 0x01B0, 0x072C }, { 0x1400, 0x02AC },
            };
            int demo_index = (credits_num - 1) & 7;
            x = (int16_t)EndingStartLocArray[demo_index][0];
            y = (int16_t)EndingStartLocArray[demo_index][1];
        } else {
            // Level
            x = StartLocArray[LEVEL_ZONE(level_id)][LEVEL_ACT(level_id)][0];
            y = StartLocArray[LEVEL_ZONE(level_id)][LEVEL_ACT(level_id)][1];
        }

        player->x_pos.f.u = x;
        player->y_pos.f.u = y;
    }

    // CLI test hook: override Sonic's start position (e.g. to drop straight
    // into a boss fight instead of walking there).
    if (cli_start_x >= 0)
        x = (int16_t)cli_start_x;
    if (cli_start_y >= 0)
        y = (int16_t)cli_start_y;
    player->x_pos.f.u = x;
    player->y_pos.f.u = y;

    // Clip camera position against left and right
    if ((x -= (SCREEN_WIDTH / 2)) < 0) // 0 instead of limit_left
        x = 0;
    if (x >= limit_right2)
        x = limit_right2;
    scrpos_x.f.u = x;

    // Clip camera position against top and bottom
    if ((y -= (96 + SCREEN_TALLADD2)) < 0) // 0 instead of limit_top
        y = 0;
    if (y >= limit_btm2)
        y = limit_btm2;
    scrpos_y.f.u = y;

    // Load other level stuff
    BgScrollSpeed(x, y);

    const int16_t* scroll_size = BGScrollBlockSizes[LEVEL_ZONE(level_id)];
    scroll_block1_size = *scroll_size++;
    scroll_block2_size = *scroll_size++;
    scroll_block3_size = *scroll_size++;
    scroll_block4_size = *scroll_size++;
}

// Scratch RAM for decoding the main terrain tileset before it's copied to
// VRAM -- Kosinski has no VRAM-aware streaming decoder here (unlike NemDec),
// so it decodes to RAM first, same as every other Kosinski resource. Sized
// for the largest real zone (SYZ, 882 tiles / 0x6E40 bytes) with headroom;
// this buffer is purely transient, not read again once VDP_WriteVRAM runs.
static uint8_t level_art_scratch[0x8000]; // (Sonic 1's is 0x7000: Nick Arcade's Emerald Hill and Hill Top tilesets are 912 tiles, 0x7200 bytes)

void LevelDataLoad(void) {
    // Get header
    const LevelLoadBlock* header = LEVEL_LOAD_BLOCK(level_id);

    // Load chunk maps and tile map
    Editor_NoteChunks((size_t)(LevelLoadBlock_Unpack(header->map128, level_map128) - level_map128));
    Editor_NoteBlocks((size_t)(LevelLoadBlock_Unpack(header->map16, level_map16) - level_map16));

    // Load the main terrain tileset at VRAM tile 0 -- the block/chunk tile
    // indices read directly from here. Each zone's PLC decoration list
    // starts well clear of the real tile counts involved (checked against
    // SonLVL's real per-zone tile limits when this was wired up), so this
    // never collides with PLC_GHZ/PLC_LZ/etc's own art.
    uint8_t *art_end = LevelLoadBlock_Unpack(header->art, level_art_scratch);
    Editor_NoteArt(level_art_scratch, (size_t)(art_end - level_art_scratch));
    Editor_NoteArtCapacity(sizeof(level_art_scratch));
    VDP_SeekVRAM(0x0000);
    VDP_WriteVRAM(level_art_scratch, (size_t)(art_end - level_art_scratch));

    // A zone's sprite art may sit over the end of its terrain tiles (Hill Top: the alpha's list puts the Rexon at tile $37E, in the last tiles of a tileset of $390): the original loads the tileset first and
    // the list over it, but the list has been streamed in already here (during the title card), so it goes in again
    if (header->plc1 != 0 && plcs[header->plc1] != NULL) {
        const PLCList *list = plcs[header->plc1];
        const size_t art_size = (size_t)(art_end - level_art_scratch);
        for (size_t i = 0; i < list->plcs; i++) {
            if (list->plc[i].off < art_size) {
                QuickPLC(header->plc1);
                break;
            }
        }
    }

    // Load level layout
    LoadLevelLayout();

    // Load level palette
    PalLoad1(header->pal);

    // Load level art: the second list, now, as the pre-beta does (the badniks are in it: it streams in over the first seconds of the level). Only a list with art in the card's tiles waits until the card has
    // gone (TitleCard.c), since the card keeps them while it is on the screen: Neo Green Hill's and Chemical Plant's bubbles at $5E8, and the like
    if (header->plc2 != 0 && !(demo >= 0 && !game_info.no_title_card && TitleCard_ArtClashes(header->plc2)))
        AddPLC(header->plc2);

    // The animated art's first frames, at once (see S2_PrimeLevelArt): Hill Top's mountains are tiles that only its animated art puts in VRAM, and that otherwise runs once the level loop does, after the title
    // card: until then the sky would show the title screen's leftovers (its TM), a second or two
    S2_PrimeLevelArt();
}

void ColIndexLoad(void) {
    // The zone's solid index: one Kosinski compressed file for both paths (LevelSolids.h)
    int zone = LEVEL_ZONE(level_id);
    const size_t blocks = LevelSolids_LoadKosinski(level_solids[zone]);
    Editor_NoteSolids(0, blocks);
    Editor_NoteSolids(1, blocks);
    collision_path = 0;
}

// Death Egg's dynamic level events (DynResize_DEz): once the camera has passed X $140 the way to Metal Sonic's fight begins (its boss, $AF, is made here, with the explosions' art list $30); the step after is the boss's to take (it moves the events on when Metal Sonic is beaten); then the camera's left edge follows the camera, the giant Robotnik's art (list $31) is loaded at X $300, and at X $680 the
// arena is shut ($680 to $740)
static void DEZ_Events(void) {
	switch (dle_routine) {
	case 0:
		if (scrpos_x.f.u >= 0x140 - SCREEN_WIDEADD2) {
			dle_routine += 2;
			Sst *boss = Sst_Allocate(); // (Metal Sonic, at ($348,$A0), and list $30 only if there was a slot for him)
			if (boss != NULL) {
				boss->code = sst_object_codes[ObjId_DEZMetalSonic];
				boss->subtype = 0x48;
				boss->x_pos.f.u = 0x348;
				boss->y_pos.f.u = 0xA0;
				AddPLC(PlcId_DEZBoss);
			}
		}
		break;
	case 4:
		limit_left2 = scrpos_x.f.u;
		if (scrpos_x.f.u >= 0x300 - SCREEN_WIDEADD2) {
			dle_routine += 2;
			AddPLC(PlcId_DEZFinal);
		}
		break;
	case 6:
		limit_left2 = scrpos_x.f.u;
		if (scrpos_x.f.u >= 0x680 - SCREEN_WIDEADD2) {
			dle_routine += 2;
			limit_left2 = 0x680 - SCREEN_WIDEADD2;
			limit_right2 = 0x740;
		}
		break;
	}
}

// Dynamic level events: Nick Arcade's per-zone events (s2.asm, DynResize_*). Green Hill's are Sonic 1's own; Chemical Plant's, Emerald Hill's act 1 and Hidden Palace's act 1 have none
// (the Marble and Spring Yard code Sonic 1 puts in those slots is "leftover from Sonic 1" there and never runs), and the zones with a boss end in an arena whose boss Nick Arcade has
// but this port has not ported yet (the boss objects are empty, so the camera locks there and nothing else happens). The camera limits are named as in Sonic 1: limit_btm1 is
// Camera_Max_Y_pos_target, limit_btm2 Camera_Max_Y_pos, limit_top2 Camera_Min_Y_pos, limit_left2 Camera_Min_X_pos.
void SFZ_Events(void); // (LevelScroll.c)

void DynamicLevelEvents(void) {
    VsStats_Countdown(); // (the versus play: the minute the other player has once one has passed the end panel)
    VersusMatch_Poll(); // (the versus play: the results page when both have passed the end panel)
    // (The events follow the first camera and set limits for the whole level, which a split screen has two views of: its levels are the versus ones, without a boss, so the arena of Emerald Hill's act 2 is left out)
    if (camera_split && LEVEL_ZONE(level_id) == ZoneId_EHZ)
        return;
    if (LEVEL_ZONE(level_id) != ZoneId_SCZ)
        tornado_scroll_x = tornado_scroll_y = 0; // (the level does not scroll by itself: Sky Chase's does)
    switch (LEVEL_ZONE(level_id)) {
    case ZoneId_SCZ: // the pre-beta's DynResize_SCz: how fast the level goes, and where it goes down
        switch (dle_routine) {
        case 0:
            tornado_scroll_x = 1;
            tornado_scroll_y = 0;
            dle_routine += 2;
            break;
        case 2:
            if (scrpos_x.f.u >= 0x1180 - SCREEN_WIDEADD2) {
                tornado_scroll_x = -1;
                tornado_scroll_y = 1;
                limit_btm1 = 0x0500 - SCREEN_TALLADD;
                dle_routine += 2;
            }
            break;
        case 4:
            if (scrpos_y.f.u >= 0x0500 - SCREEN_TALLADD) {
                tornado_scroll_x = 1;
                tornado_scroll_y = 0;
                dle_routine += 2;
            }
            break;
        case 6:
            if (scrpos_x.f.u >= 0x1400 - SCREEN_WIDEADD2) { // (the final's; the pre-beta's was $1480)
                tornado_scroll_x = 0;
                tornado_scroll_y = 0;
                dle_routine += 2;
            }
            break;
        }
        break;
    case ZoneId_DEZ:
        DEZ_Events(); // (the pre-beta's DynResize_DEz, without Metal Sonic's boss yet)
        break;
    case ZoneId_SFZ:
        SFZ_Events(); // (the pre-beta's DynResize_SFz: it steers the background; the zone has no boss in its events)
        break;
    case ZoneId_SSZ:
        SandShower_LevelMisc(); // (the quicksand of its blocks)
        break;
    case ZoneId_EHZ:
        if (LEVEL_ACT(level_id) != 1)
            break; // (act 1 has none, and act 3 is a copy of it)
        switch (dle_routine) { // (Beta 4's DynResize_GHz, act 2)
        case 0: // the camera's coming to $2780 (the final's; Beta 4's was $2750): it cannot go back, and the lower limit is $390
            if (Boss_Behind((0x2780 - SCREEN_WIDEADD2)))
                break;
            limit_left2 = scrpos_x.f.u;
            limit_btm1 = 0x390 - SCREEN_TALLADD;
            dle_routine += 2;
            break;
        case 2: // at $28F0 the arena's walls ($28F0 and $2940), the boss's art, the music goes
            if (Boss_Behind((0x28F0 - SCREEN_WIDEADD2)))
                break;
            limit_left2 = 0x28F0 - SCREEN_WIDEADD2;
            limit_right2 = 0x2940 + SCREEN_WIDEADD2;
            dle_routine += 2;
            QueueSound1(bgm_Fade); // ($F9)
            dle_timer = 0;
            lock_screen = true;
            boss_flag = 2; // (Boss_Flag: which boss is there)
            AddPLC(PlcId_Boss);
            break;
        case 4: // the camera comes down to $388, and after $5A frames the boss comes in and its music starts
            if ((uint16_t)scrpos_y.f.u >= (0x388 - SCREEN_TALLADD))
                limit_top2 = 0x388 - SCREEN_TALLADD;
            if (++dle_timer >= 0x5A) {
                Sst *boss = Sst_Spawn(0x56, 0x29D0, 0x426); // the EHZ boss
                if (boss != NULL)
                    boss->subtype = 0x81;
                dle_routine += 2;
                QueueSound1(bgm_Boss);
            }
            break;
        case 6: // when it is beaten the camera can no longer go back (the capsule and the end of the act are the level's objects)
            if (boss_status == 1)
                limit_left2 = scrpos_x.f.u;
            break;
        }
        break;
    case ZoneId_HPZ:
        switch (LEVEL_ACT(level_id)) {
        case 1: // act 2
            limit_btm1 = 0x520 - SCREEN_TALLADD;
            if ((uint16_t)scrpos_x.f.u < (0x25A0 - SCREEN_WIDEADD2))
                break;
            limit_btm1 = 0x420 - SCREEN_TALLADD;
            if ((uint16_t)player->y_pos.f.u < 0x4D0)
                break;
            limit_btm1 = 0x520 - SCREEN_TALLADD;
            break;
        }
        break;
    case ZoneId_ARZ:
        if (LEVEL_ACT(level_id) == 1)
            NGHZBoss_Events(); // (the alpha's: Neo Green Hill's boss at the end of act 2; act 1 has none)
        break;
    case ZoneId_CPZ:
        if (LEVEL_ACT(level_id) == 1)
            CPZBoss_Events(); // (the pre-beta's: Chemical Plant's boss at the end of act 2; act 1 has none)
        break;
    case ZoneId_CNZ:
        SlotMachine_Process(); // (the pre-beta's DynResize_CNz starts with the reels)
        if (LEVEL_ACT(level_id) == 1)
            CNZBoss_Events(); // (the alpha's: Casino Night's boss at the end of act 2; act 1 has none)
        break;
    case ZoneId_MTZ:
        if (LEVEL_ACT(level_id) == 2)
            MTZBoss_Events(); // (the pre-beta's DynResize_Mz3: Metropolis's boss at the end of act 3)
        break;
    case ZoneId_OOZ:
        if (LEVEL_ACT(level_id) == 1)
            OOZBoss_Events(); // (the pre-beta's: Oil Ocean's boss at the end of act 2; act 1 has none)
        break;
    case ZoneId_MCZ:
        if (LEVEL_ACT(level_id) == 1) {
            DHZBoss_Events(); // (the alpha's: Dust Hill's boss at the end of act 2; act 1 has none)
            // The secret way into Hidden Palace: the pit of act 2 whose spikes were taken out (they were at $1540, $7F0) drops into it, as Sonic 1's Labyrinth act 4 (Scrap Brain act 3) is entered from Scrap Brain
            // act 2: no lamp post, the level restarts as the other. Not in the versus play, which has its own order
            if (!true_two_player && player->x_pos.f.u >= 0x14C0 && player->x_pos.f.u < 0x15C0 && player->y_pos.f.u >= 0x7C0) {
                last_lamp = 0;
                restart = true;
                level_id = LEVEL_ID(ZoneId_HPZ, 0);
            }
        }
        break;
    case ZoneId_HTZ:
        HTZQuake_Events(); // (the prototype's: Hill Top's earthquake; Nick Arcade's boss arenas are not in it)
        break;
    }
}

// Object animation
void SynchroAnimate(void) {
    // Spiked log
    if (--sprite_anim[0].time < 0) {
        sprite_anim[0].time = 11;
        sprite_anim[0].frame = (sprite_anim[0].frame - 1) & 7;
    }

    // Rings
    if (--sprite_anim[1].time < 0) {
        sprite_anim[1].time = 7;
        sprite_anim[1].frame = (sprite_anim[1].frame + 1) & 3;
        rings_frame = sprite_anim[1].frame; // (Rings_frame: the spinning frame the ring handler's rings show)
    }

    // Unused
    if (--sprite_anim[2].time < 0) {
        sprite_anim[2].time = 7;
        if (++sprite_anim[2].frame >= 6)
            sprite_anim[2].frame = 0;
    }

    // Bouncing rings
    if (sprite_anim[3].time != 0) {
        // WACKY!!
        sprite_anim_3buf += (uint8_t)sprite_anim[3].time;
        sprite_anim[3].frame = (sprite_anim_3buf >> 9) & 3;
        sprite_anim[3].time--;
    }
}

// Signpost loading
void SignpostArtLoad(void) {
    // Check if signpost should load (the prototype's End_Level_Art_Load: not in Emerald Hill's act 2, the boss's, where its art load would clear the queue of the art being loaded; every other act, Chemical
    // Plant's and Neo Green Hill's second too, has a signpost and loads its art. Nick Arcade skipped every second act.)
    if (debug_use)
        return;
    // (the ROM's Test_End_Level_Art_Load skips these levels, which are the bosses' acts and the zones without a signpost: loading the signpost's art clears the queue, and with it the boss's art that is still being loaded. Casino Night's act 2 is one: the boss's ship, body and explosions never came, and its pieces drew whatever art was at their places)
    switch (level_id) {
    case 0x0001: case 0x0500: case 0x0600: case 0x0701: case 0x0A01: case 0x0B01: case 0x0C01: case 0x0D01: case 0x0E00: case 0x0F01: case 0x1000:
        return;
    default:
        break;
    }
    // (Sky Chase has no signpost: its Tornado sets the camera's limits each frame, so that "the end" is always reached and the art would be queued afresh every frame, clearing the queue)
    if (LEVEL_ZONE(level_id) == ZoneId_SCZ)
        return;

    // Check if we've reached the end of the level
    int16_t end_x = limit_right2 - 0x100 - SCREEN_WIDEADD2;
    if (time_count && SplitScreen_ReachEnd(end_x))
        NewPLC(PlcId_Signpost);
}

// Level object loading: the loader of the status table of Sonic 3 & Knuckles (SstLoad.h) on the level's layouts; an id's routine is in the table (Sonic2Objects.c).
static const SstObjectIndex sst_object_index = {sst_object_codes, 0x100};

static SstLoadCamera SstCamera(void) {
    SstLoadCamera c = {Editor_Editing() && scrpos_x.f.u < 0 ? (int16_t)0 : scrpos_x.f.u, scrpos_y.f.u, (int16_t)limit_top1 < 0, level_screen_y_wrap};
    return c;
}

// The second player's camera (the split screen), for the loader's second window
static SstLoadCamera SstCamera2(void) {
    SstLoadCamera c = {scrpos_x_p2.f.u, scrpos_y_p2.f.u, (int16_t)limit_top1 < 0, level_screen_y_wrap};
    return c;
}

void ObjPosLoad(void) {
    if (Editor_TakeReload()) { // (the level editor changed the layouts: the level's objects are made again from them)
        Editor_ClearLevelObjects();
        opl_routine = 0;
    }
    if (opl_routine == 0) {
        opl_routine = 2;

        // Sonic 1's own resets at the start of a level
        memset(obj63_loaded, 0, sizeof(obj63_loaded));
        f_lz1tunnel_open = false; // doors respawn shut along with the remembered object state

        // (the slots were cleared as the level began, GM_Level: the objects made since, the title card above all, stay)
        SstLoadCamera sst_camera = SstCamera();
        SstLoad_Init(&sst_object_index, Editor_ObjectLayout(LEVEL_ZONE(level_id), LEVEL_ACT(level_id), level_obj[LEVEL_ZONE(level_id)][LEVEL_ACT(level_id)]), false, &sst_camera);
        if (SplitScreen_TwoCameras()) {
            SstLoadCamera sst_camera2 = SstCamera2();
            SstLoad_UpdateSecond(&sst_camera2);
        }
        Ring_StartLayout(Editor_RingLayout(LEVEL_ZONE(level_id), LEVEL_ACT(level_id), level_ring[LEVEL_ZONE(level_id)][LEVEL_ACT(level_id)]));
    } else {
        SstLoadCamera sst_camera = SstCamera();
        SstLoad_Update(&sst_camera);
        if (SplitScreen_TwoCameras()) {
            SstLoadCamera sst_camera2 = SstCamera2();
            SstLoad_UpdateSecond(&sst_camera2);
        } else {
            SstLoad_EndSecond();
        }
        Rings_Update();
    }
}

// The level's water: Hidden Palace's (Nick Arcade: Water_flag is set for zone 4). Sonic 1's Labyrinth code does the rest in LZWaterFeatures.c's place, as Sonic 2's own copy of it.
#include "Object/WaterSurface.h"

bool Level_HasWater(void) {
    return LEVEL_ZONE(level_id) == ZoneId_HPZ || LEVEL_ZONE(level_id) == ZoneId_ARZ || (LEVEL_ZONE(level_id) == ZoneId_CPZ && LEVEL_ACT(level_id) == 1); // (Chemical Plant's second act: the first has none; Neo Green Hill's both do)
}

// WaterHeight: the final game's full table (useFullWaterTables), a row for every zone slot, so any slot may have water: the final has two acts to a row, and the port's rows have four (the earlier design), the other two filled with $600; the lower the number the higher the water; Tails' pad moves it
static const int16_t water_height[ZoneId_Num][4] = {
    [ZoneId_EHZ]     = { 0x600, 0x600, 0x600, 0x600 },
    [ZoneId_Empty01] = { 0x600, 0x600, 0x600, 0x600 },
    [ZoneId_WZ]      = { 0x600, 0x600, 0x600, 0x600 },
    [ZoneId_SSZ]     = { 0x600, 0x600, 0x600, 0x600 },
    [ZoneId_MTZ]     = { 0x600, 0x600, 0x600, 0x600 },
    [ZoneId_OWZ] = { 0x600, 0x600, 0x600, 0x600 },
    [ZoneId_SFZ]     = { 0x600, 0x600, 0x600, 0x600 },
    [ZoneId_HTZ]     = { 0x600, 0x600, 0x600, 0x600 },
    [ZoneId_HPZ]     = { 0x800, 0x600, 0x600, 0x600 },
    [ZoneId_GCZ]     = { 0x600, 0x600, 0x600, 0x600 },
    [ZoneId_OOZ]     = { 0x600, 0x600, 0x600, 0x600 },
    [ZoneId_MCZ]     = { 0x600, 0x600, 0x600, 0x600 },
    [ZoneId_CNZ]     = { 0x600, 0x600, 0x600, 0x600 },
    [ZoneId_CPZ]     = { 0x600, 0x710, 0x600, 0x600 }, // (the second act: Chemical Plant's water)
    [ZoneId_DEZ]     = { 0x600, 0x600, 0x600, 0x600 },
    [ZoneId_ARZ]     = { 0x410, 0x510, 0x600, 0x600 }, // (Neo Green Hill's)
    [ZoneId_SCZ]     = { 0x600, 0x600, 0x600, 0x600 },
    [ZoneId_Empty11] = { 0x600, 0x600, 0x600, 0x600 },
    [ZoneId_Empty12] = { 0x600, 0x600, 0x600, 0x600 },
};

int16_t Level_WaterStartHeight(void) {
    const unsigned zone = LEVEL_ZONE(level_id);
    return water_height[zone < ZoneId_Num ? zone : 0][LEVEL_ACT(level_id) & 3];
}

void Level_LoadWaterPalettes(bool sonic) {
    // The prototype's CPZ and NGHZ underwater palettes cover all four lines, Sonic's first row too: that row is the one that is loaded live (PalLoad3_Water, as Sonic 1's Sonic palette is) and
    // the whole of it is the reference the fades go to (PalLoad4_Water); the live other three are reached by the fade-in. (Loading only the whole one left Sonic's row black underwater.)
    if (LEVEL_ZONE(level_id) == ZoneId_CPZ) {
        if (sonic)
            PalLoad3_Water(PalId_CPZWaterSonic);
        else
            PalLoad4_Water(PalId_CPZWater);
        return;
    }
    if (LEVEL_ZONE(level_id) == ZoneId_ARZ) {
        if (sonic)
            PalLoad3_Water(PalId_NGHZWaterSonic);
        else
            PalLoad4_Water(PalId_NGHZWater);
        return;
    }
    if (sonic)
        PalLoad3_Water((LEVEL_ACT(level_id) == 3) ? PalId_SonicSBZ : PalId_SonicLZ);
    else
        PalLoad4_Water(PalId_LZWater);
}

// Two surfaces (Nick Arcade's), each as wide as the screen was ($80 each side of its place), and a third for pictures wider than the original; their places follow the camera
void Level_MakeWaterSurfaces(void) {
    // (the extra one has a slot of its own here: Sonic 1's, 28, is Tails' in Sonic 2, and 27 is the splash's and the spin dash dust's (it was there, which kept the splash from ever showing))
    for (uint8_t subtype = 0; subtype < 3; subtype++) {
        Sst *surface = Sst_Spawn(0x04, 0, 0);
        if (surface != NULL)
            surface->subtype = subtype;
    }
    if (SplitScreen_TwoCameras()) { // the second view has its own three, along its own camera
        for (uint8_t i = 0; i < 3; i++) {
            Sst *surface = Sst_Spawn(0x04, 0, 0);
            if (surface != NULL)
                surface->subtype = (uint8_t)(3 + i);
        }
    }
}

// The level's music, one song for each zone slot as the alpha's MusicList has it (the final game's tracks; its zone ids are these slots), except Hidden Palace (zone 8): the alpha plays the Mystic Cave 2P theme
// for it, and Hidden Palace stays in this port (a deviation from the alpha), with the final game's own track, mus_HPZ. Oil Ocean (zone $0A) plays its final track, mus_OOZ (the alpha's list has Casino Night's 2P theme there); Wood Zone (slot 2) and Sand Shower (slot 3) have their own songs, mus_WZ and mus_SSZ ($21 and $22, the user's)
uint8_t Level_Music(uint16_t level) {
    static const uint8_t zone_music[ZoneId_Num] = {
        [0x00] = mus_EHZ, [0x01] = mus_EHZ, [0x02] = mus_WZ, [0x03] = mus_SSZ, [0x04] = mus_MTZ, [0x05] = mus_EHZ2P /* Ocean Wind: the Emerald Hill 2P theme, the best fit for now */, [0x07] = mus_HTZ,
        [0x06] = mus_WFZ, [0x08] = mus_HPZ, [0x09] = mus_MzSwap, [0x0A] = mus_OOZ, [0x0B] = mus_MCZ, [0x0C] = mus_CNZ, [0x0D] = mus_CPZ, [0x0E] = mus_DEZ, [0x0F] = mus_ARZ, [0x10] = mus_SCZ,
        // (the alpha's list has Sky Chase's song at $09 and Cyber City's, the Marble swap, at $0E: each follows its zone to its new slot)
    };
    unsigned zone = LEVEL_ZONE(level);
    if (zone >= ZoneId_Num)
        return 0;
    if (true_two_player) { // Beta 4's PlayList_2P (the final game's too): three zones have their own versus themes. Only the true 2 player mode matters, not whether the screen is split
        if (zone == ZoneId_EHZ)
            return mus_EHZ2P;
        if (zone == ZoneId_MCZ)
            return mus_MCZ2P;
        if (zone == ZoneId_CNZ)
            return mus_CNZ2P;
    }
    return zone_music[zone];
}

// ---- The level editor loads another zone's terrain (Game_EditorImportTerrain): its tiles, blocks, chunks, palette and collision indices, as the zone's level load block has them, in place of the level's own.
// Nothing of what animates comes with them (the animated art is the level's own code, and the palette cycles are not in the palette). The editor's lists and the video memory follow.
bool Game_EditorZoneHasTerrain(int zone, int act) {
    if (zone < 0 || zone >= ZoneId_Num || act < 0 || act >= 4)
        return false;
    const LevelLoadBlock *header = &level_load_block[zone][act];
    return header->art[0] != NULL && header->map16[0] != NULL && header->map128[0] != NULL;
}

const char *Game_EditorImportTerrain(int zone, int act, unsigned parts) {
    if (!Game_EditorZoneHasTerrain(zone, act))
        return "that zone has no terrain";
    const LevelLoadBlock *header = &level_load_block[zone][act];
    if (parts & EDITOR_IMPORT_CHUNKS)
        Editor_NoteChunks((size_t)(LevelLoadBlock_Unpack(header->map128, level_map128) - level_map128));
    if (parts & EDITOR_IMPORT_BLOCKS)
        Editor_NoteBlocks((size_t)(LevelLoadBlock_Unpack(header->map16, level_map16) - level_map16));
    if (parts & EDITOR_IMPORT_TILES) {
        Editor_SetAnimationOff(true);
        uint8_t *art_end = LevelLoadBlock_Unpack(header->art, level_art_scratch);
        Editor_NoteArt(level_art_scratch, (size_t)(art_end - level_art_scratch));
        Editor_NoteArtCapacity(sizeof(level_art_scratch));
        VDP_SeekVRAM(0x0000);
        VDP_WriteVRAM(level_art_scratch, (size_t)(art_end - level_art_scratch));
    }
    if (parts & EDITOR_IMPORT_SOLIDS) {
        const size_t blocks = LevelSolids_LoadKosinski(level_solids[zone]);
        Editor_NoteSolids(0, blocks);
        Editor_NoteSolids(1, blocks);
    }
    if (parts & EDITOR_IMPORT_PALETTE) { // (lines 1 to 3: line 0 is the players'; the colours become the editor's own, saved as set)
        PalLoad1(header->pal);
        for (int line = 1; line < 4; line++)
            for (int i = 0; i < 16; i++)
                Editor_SetColour(line, i, dry_palette_dup[line][i]);
    }
    return NULL;
}

bool Game_EditorLoadBlockInfo(int zone, int act, int *plc1, int *plc2, int *pal) {
    if (!Game_EditorZoneHasTerrain(zone, act))
        return false;
    const LevelLoadBlock *header = &level_load_block[zone][act];
    *plc1 = header->plc1;
    *plc2 = header->plc2;
    *pal = header->pal;
    return true;
}
