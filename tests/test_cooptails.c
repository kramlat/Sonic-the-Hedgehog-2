#include <string.h>

#include "test.h"
#include "Game.h"
#include "Level.h"
#include "Object.h"
#include "Object/CharControl.h"
#include "Object/Sonic.h"
#include "Object/Tails.h"
#include "SoundIds.h"
#include "Sound.h"
#include "EngineSound.h"
#include "SplitScreen.h"

void Obj_Tails(Sst *obj); // (Sonic2Objects.c declares it too: not in a header)

// The cooperative game's Tails and his own shield: a hit is his death, a short delay and he flies back in above Sonic, and a shield takes that hit (it is gone, and he is thrown as before). (His set is in the game's
// variables while his code runs: coop_in is that, set here by hand.)

extern bool coop_in; // (Tails.c)

static void SstTestFiller(Sst *self) { (void)self; }

static Sst *sonic, *tails;

static void Reset(void) {
    Sst_Reset();
    sst_load_everything_in_range = true;
    for (int i = 4; i < 0x20; i++)
        sst[i].code = SstTestFiller;
    Sound_Init();
    sonic = player;
    sonic->code = sst_object_codes[ObjId_Sonic];
    sonic->routine = 2;
    sonic->x_pos.f.u = 0x200;
    sonic->y_pos.f.u = 0x400;
    tails = TAILS_OBJ;
    tails->code = sst_object_codes[ObjId_02];
    tails->routine = 2;
    tails->x_pos.f.u = 0x240;
    tails->y_pos.f.u = 0x400;
    coop_in = true;
    shield = 0;
}

static void Cleanup(void) {
    coop_in = false;
    shield = 0;
}

static void CoopTails_AHitWithoutAShieldIsHisDeathThenADelayThenHeFliesBackIn(void) {
    Reset();
    const uint8_t sonic_routine = sonic->routine;
    memset(sound_sfx.queue, 0, sizeof(sound_sfx.queue));
    Tails_HurtFrom(tails, 0x100, false);
    CHECK_EQ(tails->routine, 6);              // (his death: the animation, and the bounce up)
    CHECK_EQ(tails->anim, SonAnimId_Death);
    CHECK_EQ(tails->y_vel, -0x700);
    int deaths = 0;
    for (size_t i = 0; i < sizeof(sound_sfx.queue); i++)
        deaths += ((const uint8_t *)sound_sfx.queue)[i] == sfx_Death;
    CHECK(deaths > 0);                        // (the death sound)
    CHECK_EQ(tails->x_pos.f.u, 0x240);        // (he is still there, not gone at once)
    // his code runs (in the cooperative game its set is swapped in while it does)
    coop_in = false;
    two_player_mode = true;
    for (int f = 0; f < 40; f++)
        Obj_Tails(tails);
    CHECK_EQ(tails->routine, 6);              // (still showing it after a moment)
    CHECK(tails->x_pos.f.u != 0 || tails->y_pos.f.u != 0);
    for (int f = 0; f < 60; f++)
        Obj_Tails(tails);
    CHECK_EQ(tails->routine, 2);              // (the delay is over: he is out of sight and flies in above Sonic, as in any respawn)
    CHECK(Tails_IsRespawning());
    CHECK(tails->y_pos.f.u < sonic->y_pos.f.u); // (above him)
    CHECK_EQ(sonic->routine, sonic_routine);  // (Sonic is not touched)
    two_player_mode = false;
    Cleanup();
}

static void CoopTails_AShieldTakesTheHitAndHeIsThrownAsBefore(void) {
    Reset();
    shield = 1;
    Tails_HurtFrom(tails, 0x100, false);
    CHECK_EQ(shield, 0);                   // (gone)
    CHECK_EQ(tails->routine, 4);           // (thrown: the hurt routine)
    CHECK_EQ(tails->anim, SonAnimId_Hurt);
    CHECK_EQ(tails->x_pos.f.u, 0x240);     // (he stays where he is)
    // the next hit has no shield to take it
    tails->routine = 2;
    Tails_HurtFrom(tails, 0x100, false);
    CHECK_EQ(tails->routine, 6);           // (his death, now)
    Cleanup();
}

void RegisterCoopTailsTests(void) {
    RUN_TEST(CoopTails_AHitWithoutAShieldIsHisDeathThenADelayThenHeFliesBackIn);
    RUN_TEST(CoopTails_AShieldTakesTheHitAndHeIsThrownAsBefore);
}
