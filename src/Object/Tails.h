#ifndef _TAILS_H
#define _TAILS_H

#include <stdbool.h>

#include "Sst.h"

#define TAILS_SLOT 0x1C // Tails' fixed object slot (the sidekick)

// Tails, for the code that has to treat him like Sonic (the solid objects touch both)
void Tails_LoadPilotFrame(uint8_t frame);
#define TAILS_OBJ SST_PLAYER_2 // Tails: the second character (Player_2)
// What Sonic.c records for each frame beside his position (track_sonic): his pad, held and pressed, and his status; Tails' CPU follows them
extern uint8_t sonic_rec_hold[0x40], sonic_rec_press[0x40], sonic_rec_status[0x40];
// Tails' flight and carrying (the Sonic Retro guide's, Sonic 3 style): Sonic hangs from him (the secondary status's carry bit)
extern bool sonic_carried;
bool Tails_IsFlying(void);                    // his flight flag is set
// The cooperative game's boss wait: the first view's player (Sonic) is at the boss and Tails is not (Tails flies in again), or the other way (Sonic is put where Tails is)
void Tails_BringTogether(bool sonic_leads);
bool Tails_IsRespawning(void);                // he is flying in to Sonic after being left behind
void Tails_ReleaseSonic(void);                // he lets go of a Sonic he carries (Tails runs out of air: Sonic is not drowned with him)
void Tails_DrownRespawn(Sst *tails);          // a drowned sidekick Tails comes back by himself: out of sight, then flying in above Sonic (his own respawn, apart from Sonic's)
void Tails_CallToCarry(void);                 // Sonic's jump and Up (the single player assist): the AI Tails is to fly and carry him
void Sonic_CarryCollision(Sst *sonic);        // Sonic's collision while he is carried (Sonic.c)
bool Sonic_Spindashing(void);                 // Sonic is charging a spin dash (Sonic.c): Tails does not take him then
#define SONIC_ANIM_HANG2_ID 0x20              // the animation of Sonic hanging from Tails
void Tails_CancelSpindash(void);            // drops a charging spin dash of Tails'
void Tails_ShoesSpeed(void);                  // his speed shoes: the faster top speed and acceleration (the versus play: his own monitor)
void Tails_ResetOnFloor(Sst *self);
void KillTails(Sst *self);
int32_t Tails_Hurt(Sst *self, Sst *src); // (hurts Tails as an object hurts Sonic: HurtSonic in Sonic.c)

// Tails alone (the options screen): his code runs in the player's slot (Tails.c), and Sonic.c's entry points that objects call on the player pass to him
bool Tails_IsPlayer(void);
void Tails_BecomePlayer(void); // (his code in the player slot, and his tails: Tails alone, and the ending's run of him)
void Tails_UnbindPlayer(void); // (the level start does it; the tests that made Tails the player do it after)
// The cooperative game (the split screen with no versus): Tails has his own shield, shoes and invincibility (what is a VS_ item of VersusStats.h)
bool Tails_CoopGame(void);
bool Tails_CoopHas(int what);
void Tails_CoopGive(int what);
void Sonic_LoadPilotFrame(uint8_t frame); // (Sonic.c: his head for the Tornado's cockpit, when Tails is the player)
int32_t Tails_HurtFrom(Sst *self, int16_t src_x, bool spikes);
int32_t Tails_KillFrom(Sst *self, bool spikes);
void Player_GameOver(Sst *self); // (Sonic.c: the fall out of the level's end: a life less, GAME OVER or the level again)

#endif //_TAILS_H
