#include "Object/Signpost.h"
#include "Object/SuperSonic.h"
#include "SstLoad.h"
extern uint8_t true_two_player; // (Game.h: the versus play)
void Obj_Ring(Sst *self);
#include "ObjectSst.h"
#include "Object.h"

#include "Game.h"
#include "Level.h"
#include "LevelScroll.h"
#include "Sound.h"
#include "SplitScreen.h"
#include "Object/Tails.h"
#include "VersusStats.h"
#include "Resource/Mappings/Signpost.h"
#include "Resource/Animation/Signpost.h"

#include "Macros.h"

// The signpost for Sonic 2 (the Simon Wai prototype's object 0D): Sonic 1's with its own art, mappings and animations, and its own sparkle places (two of them are mirrored). Its art is loaded over the spikes' place (tile $434) when the act ends, and its sparkles are rings of tile $7B2 (Sonic 1's ring place, which is not the ring's here: the sparkles are not what they were)
static const int8_t sparkle_pos[8][2] = {
    { -24, -16 },
    { 8, 8 },
    { -16, 0 },
    { 24, -8 },
    { 0, -8 },
    { 16, 0 },
    { -24, 8 },
    { 24, 16 },
};

// (the type is cleared and the rest of the object is left as it is, so that the camera, which follows his place, stays where it is)
static void DespawnWhenOffScreenRight(Sst *chr) {
    if (chr->code == sst_object_codes[ObjId_Null])
        return;
    const int16_t x = (int16_t)(chr->x_pos.f.u - scrpos_x.f.u);
    if (x >= SCREEN_WIDTH)
        chr->code = sst_object_codes[ObjId_Null];
}

void Obj_Signpost(Sst *self) {
    Own_Signpost *own = (Own_Signpost *)self->own.u8;

    switch (self->routine) {
    case 0: // Initialization
        // Beta 4: in the one player play the end panel is only there in the first act (and Metropolis' second): in the others the act ends at its boss and the egg prison, and a panel that the layout has
        // (Emerald Hill 2 has one beyond the arena) takes itself away
        if (!true_two_player && level_id != LEVEL_ID(ZoneId_MTZ, 1) && LEVEL_ACT(level_id) != 0) {
            Sst_Delete(self);
            break;
        }
        // Increment routine
        self->routine += 2;

        // Set object drawing information
        self->mappings = Mappings_Signpost;
        self->art_tile = TILE_MAP(0, 0, 0, 0, ArtTile_Signpost);
        self->render_flags = SST_RENDER_LEVEL;
        self->width_pixels = 24;
        self->priority = 4 * 0x80;
        // Fallthrough
    case 2: // Wait for contact
        if (true_two_player) { // the versus play: each player passes it on his own, the first one sets it spinning
            if (VsEndPanel_Update(self) == VS_PANEL_FIRST) {
                PlaySound(sfx_Signpost2P); // (the first to pass it: the 2P spinning sound, sound test ; the other gets the usual one)
                SuperSonic_EndZone();
                SplitScreen_LockCameras(self->x_pos.f.u, self->width_pixels);
                self->routine = 4;
            }
            break;
        }
        // Check if player is touching signpost
        if ((uint16_t)(player->x_pos.f.u - self->x_pos.f.u) < 0x20) {
            // Start spinning
            PlaySound(sfx_Signpost);
            time_count = false;
            SuperSonic_EndZone(); // (the end zone: a Super Sonic is a Sonic again and nothing transforms him until the next stage)
            SplitScreen_LockCameras(self->x_pos.f.u, self->width_pixels); // (the views the sign is in)
            self->routine += 2;
        }
        break;
    case 4: // Spinning
        if (true_two_player)
            if (VsEndPanel_Update(self) == VS_PANEL_SECOND) // (the other player may pass it while it spins)
                PlaySound(sfx_Signpost);
        // Handle spinning animation
        if (--own->spin_time < 0) {
            // Do next animation and increment routine when stopped spinning
            own->spin_time = 60;
            if (++self->anim == 3)
                self->routine += 2;
        }

        // Handle sparkling
        if (--own->sparkle_time < 0) {
            // Update sparkle time and ID
            own->sparkle_time = 11;
            uint8_t sparkle_id = own->sparkle_id;
            own->sparkle_id = (own->sparkle_id + 2) & 0xE;

            // Spawn sparkle
            const int8_t* spawn_pos = sparkle_pos[sparkle_id >> 1];
            Sst *sparkle = Sst_Allocate();
            if (sparkle != NULL) {
                // Set sparkle type and routine
                sparkle->code = Obj_Ring;
                sparkle->routine = 6;

                // Set sparkle position
                sparkle->x_pos.f.u = self->x_pos.f.u + *spawn_pos++;
                sparkle->y_pos.f.u = self->y_pos.f.u + *spawn_pos++;

                // Set sparkle drawing information
                sparkle->mappings = Mappings_RingREV01;
                sparkle->art_tile = TILE_MAP(0, 1, 0, 0, 0x7B2);
                sparkle->render_flags = SST_RENDER_LEVEL;
                sparkle->priority = 2 * 0x80;
                sparkle->width_pixels = 8;
            }
        }
        break;
    case 6: // Player run
        if (true_two_player) { // the versus play: the act is over when both have passed it (and a moment after the last)
            if (VsEndPanel_Update(self) == VS_PANEL_SECOND) {
                PlaySound(sfx_Signpost);
                break;
            }
            if (VsEndPanel_BothPassed() && ++own->spin_time > 180)
                vs_act_over = true;
            break;
        }
        // Lock player controls
        if (debug_use)
            break;
        if (!((player->status & SST_PSTATUS_IN_AIR) != 0)) {
            lock_ctrl = true;
            jpad1_hold2 = JPAD_RIGHT;
            jpad1_press2 = 0;
        }

        // Check if level end sequence should play
        if (player->code != sst_object_codes[ObjId_Null] && (uint16_t)player->x_pos.f.u < (limit_right2 + 296 + SCREEN_WIDEADD))
            break;

        // Start level end sequence
        self->routine += 2;
        GotThroughAct();
        break;
    case 8: // Level end: the characters run on to the right, and are gone (despawned) when they leave the screen, so that they do not fall out of the level and die while the results card is up
        DespawnWhenOffScreenRight(player);
        if (TAILS_OBJ->code != sst_object_codes[ObjId_Null])
            DespawnWhenOffScreenRight(TAILS_OBJ);
        break;
    }

    // Animate, draw, and delete signpost(??) when off-screen
    Sst_Animate(self, Animation_Signpost);
    Sst_Draw(self);
    SstDeleteIfNotInRange2(self, self->x_pos.f.u);
}
