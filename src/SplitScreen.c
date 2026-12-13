#include "SplitScreen.h"
#include "HTZQuake.h"
#include "HTZBackground.h"

#include <string.h>

#include "Backend/VDP.h"
#include "Camera.h"
#include "EngineConstants.h"
#include "EnginePalette.h"
#include "Level.h"
#include "LevelDrawCore.h"
#include "LevelPlane.h"
#include "LevelScroll.h"
#include "Object.h"
extern bool hud_lives_lower_left; // (Object/HUD.c)
#include "Object/Tails.h"
#include "Sprites.h"
#include "Video.h"
#include "EngineSound.h"
#include "SoundIds.h"

uint8_t two_player_mode;
extern uint8_t true_two_player; // (Game.h)
extern bool hud_player_two; // (Object/HUD.c) the picture is the second player's (online)

// The views each player is in front of the other sprites in (Sst.front_in_view): in the split screen Sonic in the first and Miles in the second; online, with its one picture, the player of this machine
uint8_t Player_FrontInView(bool miles) {
    if (two_player_mode || true_two_player) // (online too: each machine shows one of the two views, the guest the second)
        return miles ? 2 : 1;
    return 0;
}

// (LevelScroll.c: the zone's background deformation run for the second camera)
void DeformLayersP2_Init(void);
void DeformLayersP2(int16_t (*lines)[2], int16_t *bg_y);
void DeformLayersP2_Draw(void);

static bool side_by_side;  // the views are next to each other (a wide picture)
static int16_t view_width; // how wide each view is
static int16_t follow_x;   // where its camera keeps the player from the view's left edge
static uint16_t left_limit_p2; // the second camera's left limit: the level's, until something locks it
// Online versus (the true 2 player mode with no split screen): the game is the split screen's, with its two cameras (the objects are loaded, kept and seen against both, so both machines play the very same game),
// but there is no split screen: each view is the whole picture and each machine shows one, the host the first (Sonic's), the guest the second (Tails')
static bool online_views;

bool SplitScreen_TwoCameras(void) {
    return camera_split || online_views;
}

bool Boss_Behind(int x) {
    const int a = scrpos_x.f.u;
    if (!camera_split || true_two_player)
        return a < x;
    static int wait; // (the frames one view has been at the trigger and the other not)
    const int b = scrpos_x_p2.f.u;
    const bool first = a >= x, second = b >= x;
    if (first != second) {
        if (++wait >= 60 * 60) {
            wait = 0;
            Tails_BringTogether(first);
        }
    } else {
        wait = 0;
    }
    return !(first && second);
}

bool SplitScreen_Active(void) {
    return camera_split;
}

bool SplitScreen_SideBySide(void) {
    return camera_split && side_by_side;
}

int16_t SplitScreen_FollowX(void) {
    return (camera_split && side_by_side) ? follow_x : 144;
}

static tilebank_t *htz_p2_bank; // the second view's own mountains in Hill Top
extern const tilebank_t *hud_second_bank; // (Object/HUD.c)
static tilebank_t *hud_p2_bank;          // the second view's HUD digits (HUD.c writes them)

static void SplitOff(void) {
    VDP_SetReal(0); // (the Genesis' reading of tiles again: the second view's own tile bank was the one thing that needed the real one)
    HTZBackground_SetSecondBank(NULL);
    TileBank_Free(htz_p2_bank);
    htz_p2_bank = NULL;
    hud_second_bank = NULL;
    TileBank_Free(hud_p2_bank);
    hud_p2_bank = NULL;
    hud_lives_lower_left = false;
    camera_split = false;
    online_views = false;
    VDP_ShowSecondView(false);
    sprite_split_screen = SPRITE_SPLIT_NONE;
    VDP_SetSplitScreen(VDP_SPLIT_NONE);
    VDP_SetSplitWater(NULL, NULL, 0, 0);
    DrawTileRemap_Clear();
}

static void OnlineViews(void) {
    side_by_side = false;
    view_width = SCREEN_WIDTH;
    follow_x = 144; // (each view is the whole picture: Sonic's camera rules)
    online_views = true;
    left_limit_p2 = limit_left1;
    sprite_split_screen = SPRITE_SPLIT_STACKED; // (both sprite tables, each the whole picture; an object is on screen when it is in either view)
    screen2p.palette = NULL;
    VDP_SetSplitScreen(VDP_SPLIT_NONE);
    VDP_ShowSecondView(hud_player_two);
    scrpos_x_p2.f.u = (int16_t)(TAILS_OBJ->x_pos.f.u - follow_x);
    if (scrpos_x_p2.f.u < (int16_t)limit_left1)
        scrpos_x_p2.f.u = (int16_t)limit_left1;
    if (scrpos_x_p2.f.u > (int16_t)limit_right2)
        scrpos_x_p2.f.u = (int16_t)limit_right2;
    scrpos_y_p2 = scrpos_y;
    if (LEVEL_ZONE(level_id) == ZoneId_HTZ) {
        VDP_SetReal(VDP_REAL_PLANES);
        htz_p2_bank = TileBank_Create(0x20);
        HTZBackground_SetSecondBank(htz_p2_bank);
        DrawTileRemap_Set(&screen2p.plane_b, 0x500, 0x20, htz_p2_bank);
    }
    LevelPlane_Init(&fg_plane, &screen1p.plane_a, &scrpos_x, &scrpos_y, view_width);
    LevelPlane_Init(&level_plane_p2, &screen2p.plane_a, &scrpos_x_p2, &scrpos_y_p2, view_width);
    level_plane_p2.xblock = fg_plane.xblock;
    level_plane_p2.yblock = fg_plane.yblock;
    LevelPlane_DrawAll(&fg_plane, LEVEL_LAYOUT_PLANE_FG);
    LevelPlane_DrawAll(&level_plane_p2, LEVEL_LAYOUT_PLANE_FG);
    DrawChunks(bg_scrpos_x.f.u, bg_scrpos_y.f.u, LEVEL_LAYOUT_PLANE_BG, &screen2p.plane_b);
    DeformLayersP2_Init();
    screen2p.vsram.a = scrpos_y_p2.f.u;
    screen2p.vsram.b = vid_bg_scrpos_y_dup;
}

void SplitScreen_LoadLevel(void) {
    SplitOff();
    if (!two_player_mode) {
        if (true_two_player)
            OnlineViews();
        return;
    }

    side_by_side = (SCREEN_WIDTH * 5 >= SCREEN_HEIGHT * 8);
    view_width = side_by_side ? SCREEN_WIDTH / 2 : SCREEN_WIDTH;
    follow_x = (int16_t)(view_width / 2 - 16);
    camera_split = true;
    left_limit_p2 = limit_left1;
    hud_lives_lower_left = true;
    sprite_split_screen = side_by_side ? SPRITE_SPLIT_SIDE : SPRITE_SPLIT_STACKED;
    screen2p.palette = NULL; // (the first view's palette)
    VDP_SetSplitScreen(side_by_side ? VDP_SPLIT_SIDE : VDP_SPLIT_STACKED);

    // Both start from where Sonic is (Tails is put beside him), their cameras centred on them; the views are as wide as the narrower of the two
    Sst *tails = TAILS_OBJ;
    tails->x_pos.f.u = player->x_pos.f.u;
    tails->y_pos.f.u = player->y_pos.f.u;
    if (side_by_side) {
        int16_t x = (int16_t)(player->x_pos.f.u - follow_x);
        if (x < 0)
            x = 0;
        if (x >= (int16_t)limit_right2)
            x = (int16_t)limit_right2;
        scrpos_x.f.u = x;
    }
    scrpos_x_p2 = scrpos_x;
    scrpos_y_p2 = scrpos_y;
    if (LEVEL_ZONE(level_id) == ZoneId_HTZ) // (the second view's background has mountains of its own: the tiles of the first's set are drawn as the second's)
    {
        VDP_SetReal(VDP_REAL_PLANES); // (the tiles of a plane name a bank)
        htz_p2_bank = TileBank_Create(0x20);
        HTZBackground_SetSecondBank(htz_p2_bank);
        DrawTileRemap_Set(&screen2p.plane_b, 0x500, 0x20, htz_p2_bank);
    }
    // The second view has HUD numbers of its own (Miles' score, rings and time): a bank with a copy of the HUD's art, from which the HUD's second sprite is drawn (the sprites read banks in the real reading)
    hud_p2_bank = TileBank_Create(ArtTile_HUD + 0x3A);
    if (hud_p2_bank != NULL) {
        VDP_SetReal(VDP_GetReal() | VDP_REAL_SPRITES);
        hud_second_bank = hud_p2_bank;
    }
    LevelPlane_Init(&fg_plane, &screen1p.plane_a, &scrpos_x, &scrpos_y, view_width);
    LevelPlane_Init(&level_plane_p2, &screen2p.plane_a, &scrpos_x_p2, &scrpos_y_p2, view_width);
    level_plane_p2.xblock = fg_plane.xblock;
    level_plane_p2.yblock = fg_plane.yblock;
    LevelPlane_DrawAll(&fg_plane, LEVEL_LAYOUT_PLANE_FG);
    LevelPlane_DrawAll(&level_plane_p2, LEVEL_LAYOUT_PLANE_FG);
    DrawChunks(bg_scrpos_x.f.u, bg_scrpos_y.f.u, LEVEL_LAYOUT_PLANE_BG, &screen2p.plane_b); // (its background starts where the first's is)
    DeformLayersP2_Init();
    screen2p.vsram.a = scrpos_y.f.u;
    screen2p.vsram.b = vid_bg_scrpos_y_dup;
}

// The teleport's flash (the final's Teleport_timer,  frames): the picture's palette is white while it is 16 or more
static uint8_t teleport_timer;

// The random monitor's ("teleport": Beta 4's Monitor_Random): the two players change places, with their speeds and states and their cameras
void SplitScreen_SwapPlayers(void) {
    Sst *a = player, *b = TAILS_OBJ;
    if (b->code == NULL)
        return;
    if (a->routine >= 6 || b->routine >= 6) // (the final's teleport_monitor: not while either is dead or coming back)
        return;
    teleport_timer = 0x40;
    PlaySound(sfx_EffectTeleport); // (SndID_Teleport, $EC)
    int32_t t32;
    int16_t t16;
    uint8_t t8;
#define SWAP(type, tmp, x, y) do { tmp = (x); (x) = (y); (y) = tmp; } while (0)
    SWAP(int32_t, t32, a->x_pos.v, b->x_pos.v);
    SWAP(int32_t, t32, a->y_pos.v, b->y_pos.v);
    SWAP(int16_t, t16, a->x_vel, b->x_vel);
    SWAP(int16_t, t16, a->y_vel, b->y_vel);
    SWAP(int16_t, t16, a->ground_vel, b->ground_vel);
    SWAP(uint8_t, t8, a->angle, b->angle);
    SWAP(uint8_t, t8, a->status, b->status);
    SWAP(uint8_t, t8, a->anim, b->anim);
    SWAP(uint8_t, t8, a->mapping_frame, b->mapping_frame);
    SWAP(uint8_t, t8, a->render_flags, b->render_flags);
    SWAP(uint8_t, t8, a->routine_secondary, b->routine_secondary);
#undef SWAP
    if (SplitScreen_TwoCameras()) {
        const dword_s sx = scrpos_x, sy = scrpos_y;
        scrpos_x = scrpos_x_p2;
        scrpos_y = scrpos_y_p2;
        scrpos_x_p2 = sx;
        scrpos_y_p2 = sy;
        LevelPlane_DrawAll(&fg_plane, LEVEL_LAYOUT_PLANE_FG);
        LevelPlane_DrawAll(&level_plane_p2, LEVEL_LAYOUT_PLANE_FG);
    }
}

// The views, before the level is: the title card is shown in them (SplitScreen_LoadLevel does the rest, from SplitOff, when the level is loaded)
void SplitScreen_ShowViews(void) {
    if (!two_player_mode)
        return;
    side_by_side = (SCREEN_WIDTH * 5 >= SCREEN_HEIGHT * 8);
    view_width = side_by_side ? SCREEN_WIDTH / 2 : SCREEN_WIDTH;
    camera_split = true;
    sprite_split_screen = side_by_side ? SPRITE_SPLIT_SIDE : SPRITE_SPLIT_STACKED;
    screen2p.palette = NULL;
    VDP_SetSplitScreen(side_by_side ? VDP_SPLIT_SIDE : VDP_SPLIT_STACKED);
}

void SplitScreen_LockCameras(int16_t x, int16_t half_width) {
    if (!SplitScreen_TwoCameras()) {
        limit_left2 = limit_right2;
        return;
    }
    // Each view locks (its camera's left limit goes up to the right limit, so the screen runs on to the end of the level and stays) only if the object is in sight there
    if ((uint16_t)(x + half_width - scrpos_x.f.u) < (uint16_t)(view_width + 2 * half_width))
        limit_left2 = limit_right2;
    if ((uint16_t)(x + half_width - scrpos_x_p2.f.u) < (uint16_t)(view_width + 2 * half_width))
        left_limit_p2 = limit_right2;
}

// The level's end, found by the cameras (SignpostArtLoad): a camera that has got to the sign's stretch (end_x) can no longer go back from it. Each view's left limit is its own, so the first camera getting there
// holds the first view only. True when the end is newly reached by a camera and no other has been held there before (the sign's art is loaded then, once).
bool SplitScreen_ReachEnd(int16_t end_x) {
    const bool held = limit_left2 == (uint16_t)end_x || (SplitScreen_TwoCameras() && left_limit_p2 == (uint16_t)end_x);
    bool reached = false;
    if (scrpos_x.f.u >= end_x && limit_left2 != (uint16_t)end_x) {
        limit_left2 = (uint16_t)end_x;
        reached = true;
    }
    if (SplitScreen_TwoCameras() && scrpos_x_p2.f.u >= end_x && left_limit_p2 != (uint16_t)end_x) {
        left_limit_p2 = (uint16_t)end_x;
        reached = true;
    }
    return reached && !held;
}

// The second camera: Sonic's own rules (a dead zone of 16 pixels at the following place, at most 16 pixels a frame, the level's limits), with a simpler vertical, which is Sonic's without the look
// up and down
static void MoveCameraP2(void) {
    const Sst *tails = TAILS_OBJ;

    LevelPlane_ClearFlags(&level_plane_p2);

    int16_t old_x = scrpos_x_p2.f.u;
    int16_t push = (int16_t)(tails->x_pos.f.u - old_x - follow_x);
    int16_t step = 0;
    if (push < 0)
        step = push < -16 ? -16 : push;
    else if (push >= 16)
        step = (push - 16) > 16 ? 16 : (int16_t)(push - 16);
    int16_t x = (int16_t)(old_x + step);
    if (x < (int16_t)left_limit_p2)
        x = (int16_t)left_limit_p2;
    if (x > (int16_t)limit_right2)
        x = (int16_t)limit_right2;
    scrshift_x_p2 = (int16_t)((x - old_x) << 8);
    scrpos_x_p2.f.u = x;
    LevelPlane_CameraMovedX(&level_plane_p2, old_x);

    int16_t old_y = scrpos_y_p2.f.u;
    int16_t look = (int16_t)(96 + SCREEN_TALLADD2);
    int16_t y = (int16_t)(tails->y_pos.f.u - old_y);
    if (((tails->status & SST_PSTATUS_IN_BALL) != 0))
        y -= 5;
    uint16_t speed;
    if (((tails->status & SST_PSTATUS_IN_AIR) != 0)) {
        y += 32 - look;
        if (y < 0 || (y - 64) >= 0)
            speed = 0x1000;
        else
            speed = 0; // inside the window: stays
    } else {
        y -= look;
        uint16_t inertia_abs = (tails->ground_vel < 0) ? -tails->ground_vel : tails->ground_vel;
        speed = (inertia_abs < 0x800) ? 0x600 : 0x1000;
    }
    int16_t ny = old_y;
    if (speed != 0 && y != 0) {
        int16_t px = (int16_t)(speed >> 8);
        if (y > -px && y < px)
            ny = (int16_t)(old_y + y);
        else
            ny = (int16_t)(old_y + (y < 0 ? -px : px));
    }
    if (ny < (int16_t)limit_top2)
        ny = (int16_t)limit_top2;
    if (ny > (int16_t)limit_btm2)
        ny = (int16_t)limit_btm2;
    scrshift_y_p2 = (int16_t)((ny - old_y) << 8);
    scrpos_y_p2.f.u = ny;
    LevelPlane_CameraMovedY(&level_plane_p2, old_y);
}

void SplitScreen_Scroll(void) {
    if (!SplitScreen_TwoCameras())
        return;
    MoveCameraP2();

    // The second view's scroll: its foreground is the first's (with whatever waves the zone gave it) moved by what the cameras are apart; its background (a plane of its own) is the zone's deformation run
    // for the second camera
    static int16_t lines[SCREEN_MAX_HEIGHT][2];
    int16_t bg_y2;
    DeformLayersP2(lines, &bg_y2);
    for (int i = 0; i < SCREEN_HEIGHT; i++) {
        hscroll_buffer_p2[i][0] = lines[i][0];
        hscroll_buffer_p2[i][1] = lines[i][1];
    }
    screen2p.vsram.a = (int16_t)(scrpos_y_p2.f.u + htz_p2_shake_y);
    screen2p.vsram.b = bg_y2;

    // The sea: each view has its own water line against its own camera
    if (Level_HasWater())
        VDP_SetSplitWater(&dry_palette[0][0], &wet_palette[0][0], (int16_t)(wtr_pos1 - scrpos_y.f.u), (int16_t)(wtr_pos1 - scrpos_y_p2.f.u));
}

void SplitScreen_TeleportFlash(void) {
    if (teleport_timer == 0 || pause_state)
        return;
    teleport_timer--;
    if (teleport_timer < 16)
        return;
    // (Vint_Level: white over the colour RAM the vertical blank has just written, all but the third line's first colour)
    static const uint16_t white[0x40] = { [0 ... 0x3F] = 0x0EEE };
    VDP_SeekCRAM(0);
    VDP_WriteCRAM(white, 0x20);
    VDP_SeekCRAM(0x21); // (in colours)
    VDP_WriteCRAM(white, 0x1F);
}

void SplitScreen_VBlank(void) {
    if (!SplitScreen_TwoCameras())
        return;
    LevelPlane_Snapshot(&level_plane_p2);
    Video_UploadHScrollP2();
    LevelPlane_DrawPending(&level_plane_p2, LEVEL_LAYOUT_PLANE_FG);
    DeformLayersP2_Draw();
}
