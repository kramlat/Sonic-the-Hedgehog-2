// Monitors for Sonic 2 (Nick Arcade's objects 26 and 2E): Sonic 1's Monitor.c with Nick Arcade's changes: its items are numbered 1 Sonic, 2 Tails, 4 rings, 5 shoes, 6 shield, 7 invincibility, 3 Eggman (hurts), and 8 and 9, which do nothing as in
// the prototype (8 shows a "?": the final game's versus monitor that hides and randomizes its item; 9 a spring, where the final's teleporter goes), the icons are mapping frame subtype + 1, and a broken monitor plays animation 10.
#include "GM_Options.h"
#include "Object/Monitor.h"
#include "VersusStats.h"
#include "SplitScreen.h"
extern uint8_t true_two_player; // (Game.h: the versus play)
void Obj_ObjectHit(Sst *self);
#include "Resource/Mappings/Monitor.h"
#include "Resource/Animation/Monitor.h"
#include "SstLoad.h"
#include "ObjectSst.h"
#include "Object.h"
#include "Constants.h"

#include "Object/InvisibleBarrier.h"
#include "Object/ShieldInvincibility.h"
#include "Object/InvincibilityStars.h"
#include "Object/Tails.h"
#include "Solid.h"
#include "Level.h"
#include "LevelCollision.h"
#include "LevelScroll.h"
#include "Object/Sonic.h"
#include "Sound.h"

// Monitor solid routine
static int32_t Mon_SolidSides(Sst *self, uint16_t x_rad, uint16_t y_rad, int16_t *x_off, int16_t *y_off) {
    // Check if player is in horizontal range
    *x_off = player->x_pos.f.u - self->x_pos.f.u + x_rad;
    uint16_t x_dia = x_rad << 1;
    if (*x_off < 0 || *x_off > x_dia)
        return 0;

    // Check if player is in vertical range
    y_rad += player->y_radius;
    *y_off = player->y_pos.f.u - self->y_pos.f.u + y_rad;
    uint16_t y_dia = y_rad << 1;

    if (*y_off < 0 || *y_off >= y_dia)
        return 0;

    // Check if player can collide with object
    if ((lock_multi & 0x80) || player->routine >= 6 || debug_use)
        return 0;

    // Shift x off when on other side of monitor
    if (x_rad < *x_off)
        *x_off -= x_dia;

    // Check if we're touching the top or not
    if (*y_off >= 0x10)
        return 1;

    x_rad = self->width_pixels + 4;
    x_dia = x_rad << 1;

    int16_t x_off2 = player->x_pos.f.u - self->x_pos.f.u + x_rad;
    if (x_off2 >= 0 && x_off2 < x_dia)
        return -1;

    return 1;
}

// The monitor as a solid for Tails (the computer's, or the second player's in the split screen): unbreakable for him in the one player game, where only Sonic breaks monitors. Where he breaks them (the cooperative
// game and the versus play) it is the same as Sonic's: a monitor he rolls into is not in his way, the touch breaks it
static void Mon_TailsSolid(Sst *self) {
    Sst *chr = TAILS_OBJ;
    if (Tails_IsPlayer() || chr->code == NULL)
        return;
    const bool breaks = true_two_player || Tails_CoopGame();
    if (breaks && !(self->status & 0x10) && chr->y_vel >= 0 && (chr->anim == SonAnimId_Roll || chr->anim == 9))
        return;
    Solid_Character(self, chr, SolidChar_Tails, 0x1A, 0xF, 0x10, self->x_pos.f.u, NULL);
}

// Monitor object
void Obj_Monitor(Sst *self) {
    switch (self->routine) {
    case 0: // Initialization
        // Increment routine
        self->routine += 2;

        // Initialize collision
        self->y_radius = 14;
        self->x_radius = 14;

        // Set object drawing information
        self->mappings = Mappings_Monitor;
        self->art_tile = TILE_MAP(0, 0, 0, 0, ArtTile_Monitor);
        self->render_flags = SST_RENDER_LEVEL;
        self->priority = 3 * 0x80;
        self->width_pixels = 15;

        // Check if monitor was destroyed (bit 0 of its state). It must not clear bit 7, the loader's "this one is out there": the S2 original's `bclr #7` there made the loader place the monitor again every time the camera
        // entered another row, and Oil Ocean's shafts stacked up to a dozen of them on one entry, each worth a break (and the item)
        if ((*SstLoad_State(self)) & 1) {
            // Destroyed
            self->routine = 8;
            self->mapping_frame = 11;
            break; // Not drawn
        }

        // Set collision type and animation
        self->collision_flags = 0x46;
        self->anim = self->subtype; // subtype
        if (true_two_player)
            self->anim = options_vs_items ? 8 : 9; // (the versus play, split screen or not: every monitor hides its item behind the "?" (animation 9; 8 is the teleport icon, shown when only that one is played) and gives a random one)
        // Fallthrough
    case 2: // Solid
        Mon_TailsSolid(self);
        switch (self->routine_secondary) {
        case 0: // Solid
        {
            // Check if we're touching the monitor
            int16_t x_off, y_off;
            int32_t solid = Mon_SolidSides(self, 26, 15, &x_off, &y_off);

            // Bug fix: spin dashing right next to a monitor wouldn't break
            // it, since Mon_SolidSides' own push/stand handling only backed
            // off for the Roll animation, not the (still curled-up, about
            // to release) Spin Dash animation.
            if (solid && (player->y_vel < 0 || (player->anim != SonAnimId_Roll && player->anim != 9 /* the spin dash */))) {
                if (solid < 0) {
                    // Stand on monitor
                    player->y_pos.f.u -= y_off;
                    SstPlatform_SetStand(self);
                    self->routine_secondary = 2;
                } else {
                    // Check if player shall be clipped by monitor sides
                    if ((x_off > 0 && player->x_vel >= 0) || (x_off < 0 && player->x_vel < 0)) {
                        player->x_pos.f.u -= x_off;
                        player->ground_vel = 0;
                        player->x_vel = 0;
                    }

                    // Start or stop pushing
                    if (!((player->status & SST_PSTATUS_IN_AIR) != 0)) {
                        player->status |= SST_PSTATUS_PUSHING;
                        self->status |= SST_STATUS_PLAYER_PUSH;
                    } else {
                        player->status &= (uint8_t)~SST_PSTATUS_PUSHING;
                        self->status &= (uint8_t)~SST_STATUS_PLAYER_PUSH;
                    }
                }
            } else {
                // Stop pushing
                if (((self->status & SST_STATUS_PLAYER_PUSH) != 0)) {
                    // (no forced running animation here: the original's "walk-jump bug", see SolidObject)
                    player->status &= (uint8_t)~SST_PSTATUS_PUSHING;
                    self->status &= (uint8_t)~SST_STATUS_PLAYER_PUSH;
                }
            }
            break;
        }
        case 2: // Player standing
        {
            // Handle player standing on the monitor
            uint16_t x_rad = self->width_pixels + 11;
            SstExitPlatform(self, x_rad, x_rad, NULL);
            if (!((player->status & SST_PSTATUS_OBJECT_STAND) != 0)) // Checks player?
                self->routine_secondary = 0;
            else
                SstMvSonicOnPtfm(self, self->y_pos.f.u - 16, self->x_pos.f.u);
            break;
        }
        default: // Falling
        {
            // Fall to the ground
            Sst_MoveSprite(self);

            int16_t floor_dist = SstFloorDist(self, self->x_pos.f.u);
            if (floor_dist < 0) {
                // Clip out of floor and stop falling
                self->y_pos.f.u += floor_dist;
                self->y_vel = 0;
                self->routine_secondary = 0;
            }
            break;
        }
        }
        // Fallthrough
    case 6: // Animate
        Sst_Animate(self, Animation_Monitor);
        // Fallthrough
    case 8: // Broken
        Sst_Draw(self);

        // Delete once off-screen
        SstDeleteIfNotInRange2(self, self->x_pos.f.u);
        break;
    case 4: // Breaking open
        // Increment routine
        self->routine += 2;
        self->collision_flags = 0x00;

        // Whoever stands on it falls (the pre-beta leaves him flagged as standing on a monitor that is gone, and he walks on air)
        if (self->status & 0x08) {
            self->status &= (uint8_t)~0x08;
            player->status &= (uint8_t)~SST_PSTATUS_OBJECT_STAND;
            player->status |= SST_PSTATUS_IN_AIR;
        }
        self->routine_secondary = 0;
        if ((self->status & 0x10) && TAILS_OBJ->code != NULL) { // (and Tails the same)
            self->status &= (uint8_t)~0x10;
            TAILS_OBJ->status &= (uint8_t)~SST_PSTATUS_OBJECT_STAND;
            TAILS_OBJ->status |= SST_PSTATUS_IN_AIR;
        }
        self->status &= (uint8_t)~0x40;

        // Create item object
        Sst *item = Sst_Allocate();
        if (item != NULL) {
            item->code = Obj_MonitorItem;
            item->x_pos.f.u = self->x_pos.f.u;
            item->y_pos.f.u = self->y_pos.f.u;
            item->anim = self->anim;
            item->status_tertiary = self->status_tertiary; // (who broke it)
            if (true_two_player) {
                item->anim = (uint8_t)((frame_count & 7) + 1); // (Monitor_Contents: the item is one of the eight, by the frame's count)
                if (options_vs_items)
                    item->anim = 8; // (TELEPORT ONLY)
                if (item->anim == 8 && VsEndPanel_AnyPassed())
                    item->anim = 7; // (the final: once either has finished the act, invincibility in its place)
            }
        }

        // Create explosion object
        Sst *explosion = Sst_Allocate();
        if (explosion != NULL) {
            explosion->code = Obj_ObjectHit;
            explosion->routine += 2;
            explosion->x_pos.f.u = self->x_pos.f.u;
            explosion->y_pos.f.u = self->y_pos.f.u;
        }

        // Mark as broken and draw
        (*SstLoad_State(self)) |= 1;

        self->anim = 10;
        Sst_Draw(self);
        break;
    }
}

// Monitor item object
static void ExtraLife(void) {
    lives++;
    life_count++;
    PlayMusic(bgm_ExtraLife);
}

void Obj_MonitorItem(Sst *self) {
    switch (self->routine) {
    case 0: // Initialization
        // Increment routine
        self->routine += 2;

        // Set object drawing information
        self->mappings = Mappings_Monitor;
        self->art_tile = TILE_MAP(0, 0, 0, 0, ArtTile_Monitor);
        self->render_flags = SST_RENDER_LEVEL;
        self->render_flags |= SST_RENDER_STATIC;
        self->priority = 3 * 0x80;
        self->width_pixels = 8;

        // Initialize object state
        self->y_vel = -0x300;
        self->mapping_frame = self->anim + 1;

        const uint8_t* monitor_piece;
        Mappings_FramePieces(Mappings_Monitor, self->mapping_frame, &monitor_piece); // the frame's first piece, as a raw single-piece mapping
        self->mappings = monitor_piece;
        // Fallthrough
    case 2: // Move
        if (self->y_vel < 0) {
            // Move
            Sst_MoveSprite2(self);
            self->y_vel += 0x18;
        } else {
            // Increment routine
            self->routine += 2;
            self->anim_frame_timer = 29;

            // Give item (in the versus play the counters are the breaker's: the second player's set is swapped in for it)
            bool second = vs_stats_active && self->status_tertiary == 1;
            if (vs_stats_active && (self->anim == 1 || self->anim == 2))
                second = self->anim == 2; // (versus: the Sonic life is the first player's and the Miles life the second's, whoever broke the monitor)
            // The cooperative game: Tails takes a shield, speed shoes and invincibility when he breaks the monitor, and everything else is Sonic's (his rings, his life), but Tails' own monitor, which does nothing,
            // and Eggman's, which hurts the one who broke it
            const bool coop_tails = !vs_stats_active && Tails_CoopGame() && self->status_tertiary == 1;
            const bool own_item = coop_tails && (self->anim == 5 || self->anim == 6 || self->anim == 7);
            Sst *breaker = (second || own_item) ? TAILS_OBJ : player; // (Beta 4: the shield, shoes and stars are on his own object)
            Scratch_Sonic* scratch = (Scratch_Sonic *)breaker->own.u8;
            if (second)
                VsStats_Swap();
            VsStats_ItemBroken();

            switch (self->anim) {
            case 1: // Sonic
            case 2: // Tails (the same extra life; in the cooperative game, where Tails' lives are not counted, nothing)
                if (!Tails_CoopGame())
                    ExtraLife();
                break;
            case 4: // Rings
                // Give 10 rings
                rings += 10;
                ring_count |= 1;

                // Give extra life
                if (rings >= 100 && !(life_num & 1)) {
                    life_num |= 1;
                    ExtraLife();
                } else if (rings >= 200 && !(life_num & 2)) {
                    life_num |= 2;
                    ExtraLife();
                } else {
                    PlaySound(sfx_Ring);
                }
                break;
            case 5: // Shoes
                if (own_item)
                    Tails_CoopGive(VS_SHOES);
                else
                    shoes = true;
                scratch->shoes_time = 1200;
                if (second || own_item) {
                    Tails_ShoesSpeed();
                } else {
                    sonspeed_max = 0xC00;
                    sonspeed_acc = 0x18;
                    sonspeed_dec = 0x80;
                }
                SpeedUpMusic();
                break;
            case 6: // Shield
                if (own_item)
                    Tails_CoopGive(VS_SHIELD);
                else
                    shield = true;
                ShieldInvincibility_MakeFor(0, breaker);
                PlaySound(sfx_Shield);
                break;
            case 7: // Invincibility
                if (own_item)
                    Tails_CoopGive(VS_INVINCIBLE);
                else
                    invincibility = true;
                scratch->invincibility_time = 1200;
                ShieldInvincibility_MakeFor(1, breaker);
                if (!lock_screen) {
                    PlayMusic(bgm_Invincible);
                }
                break;
            case 3: // Eggman: hurts whoever broke it (a monitor with a face on it, as Sonic 1's and the final game's)
                if (second || coop_tails)
                    Tails_HurtFrom(TAILS_OBJ, self->x_pos.f.u, false);
                else
                    HurtSonicFrom(player, self->x_pos.f.u, false);
                break;
            case 8: // The random monitor ("?"): the two players change places
                if (true_two_player)
                    SplitScreen_SwapPlayers();
                break;
            default: // 0, 9 (the spring): nothing, as in the prototype
                break;
            }
            if (second)
                VsStats_Swap();
        }
        break;
    case 4: // Delete
        if (--self->anim_frame_timer < 0)
            Sst_Delete(self);
        break;
    }

    // Draw object
    Sst_Draw(self);
}
