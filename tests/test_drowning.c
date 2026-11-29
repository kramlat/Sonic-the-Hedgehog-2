#include <string.h>

#include "test.h"
#include "Game.h"
#include "Level.h"
#include "Object.h"
#include "Object/CharControl.h"
#include "Object/Countdown.h"
#include "Object/Sonic.h"
#include "Object/Tails.h"
#include "SoundIds.h"
#include "Sound.h"
#include "EngineSound.h"

// Drowning for the two players, each on his own: the final game's drowning music at 12 for the player (a sidekick Tails has none, as in Sonic 2 and 3: two songs at once would clash; the warning chime is for both), and Tails drowning and coming back without touching Sonic or his music.

extern bool sonic_carried; // (Tails.c: Sonic hangs from him)

static void SstTestFiller(Sst *self) { (void)self; }

static Sst *sonic, *tails;

static void Reset(void) {
    Sst_Reset();
    sst_load_everything_in_range = true;
    for (int i = 4; i < 0x20; i++)
        sst[i].code = SstTestFiller;
    Sound_Init();
    memset(sound_music.queue, 0, sizeof(sound_music.queue));
    memset(sound_sfx.queue, 0, sizeof(sound_sfx.queue));
    StopAllSound();
    PlayMusic(mus_EHZ);
    for (int f = 0; f < 4; f++)
        Sound_Frame();
    sonic = player;
    sonic->code = sst_object_codes[ObjId_Sonic];
    sonic->routine = 2;
    sonic->status |= SST_PSTATUS_UNDERWATER;
    sonic->x_pos.f.u = 0x200;
    sonic->y_pos.f.u = 0x400;
    tails = TAILS_OBJ;
    tails->code = sst_object_codes[ObjId_02];
    tails->routine = 2;
    tails->status |= SST_PSTATUS_UNDERWATER;
    tails->x_pos.f.u = 0x240;
    tails->y_pos.f.u = 0x400;
    wtr_pos1 = 0x100;
    sonic_carried = false;
    ((Scratch_Sonic *)sonic->own.u8)->air = 30;
    ((Scratch_Sonic *)tails->own.u8)->air = 30;
}

static uint8_t Air(const Sst *chr) { return ((const Scratch_Sonic *)chr->own.u8)->air; }
static void SetAir(Sst *chr, uint8_t air) { ((Scratch_Sonic *)chr->own.u8)->air = air; }

// A second of one player's air: the first frame of the counter counts at once, then one every 60
static void Count(Sst *counter, int frames) {
    for (int f = 0; f < frames; f++)
        Obj_Countdown(counter);
}

static void Music(int frames) {
    for (int f = 0; f < frames; f++)
        Sound_Frame();
}

static void Drowning_TwelveBreathsLeftPlaysTheFinalGamesDrowningMusic(void) {
    Reset();
    Countdown_Make(COUNTDOWN_SONIC_SLOT, false);
    SetAir(sonic, 13);
    Count(&sst[COUNTDOWN_SONIC_SLOT], 1); // (13 to 12: the count of 12 is the next second)
    Music(4);
    CHECK(sound_music.current_music_id != mus_Drowning);
    SetAir(sonic, 12);
    Count(&sst[COUNTDOWN_SONIC_SLOT], 61);
    Music(4);
    CHECK_EQ(sound_music.current_music_id, mus_Drowning);
}

static void Drowning_TailsDrowningLeavesSonicAloneAndTailsComesBackOnHisOwn(void) {
    Reset();
    Countdown_Make(COUNTDOWN_SONIC_SLOT, false);
    Countdown_Make(COUNTDOWN_TAILS_SLOT, true);
    sonic_carried = true; // (he hangs from Tails as Tails runs out of air)
    SetAir(tails, 0);
    Count(&sst[COUNTDOWN_TAILS_SLOT], 60);
    CHECK_EQ(tails->anim, SonAnimId_Drown);
    CHECK(!sonic_carried); // (Sonic is let go, not drowned with him)
    const uint8_t sonic_air = Air(sonic);
    const uint8_t sonic_routine = sonic->routine;
    Count(&sst[COUNTDOWN_TAILS_SLOT], 0x80);
    CHECK_EQ(tails->routine, 2);                       // (he is not dead and Sonic is not touched: his own respawn)
    CHECK(Tails_IsRespawning() == false);              // (out of sight first: he flies in once Sonic is on his feet)
    CHECK_EQ(tails->x_pos.f.u, 0);
    CHECK_EQ(tails->y_pos.f.u, 0);
    CHECK_EQ(Air(tails), 30);
    CHECK(!(tails->status & SST_PSTATUS_UNDERWATER));
    CHECK_EQ(sonic->routine, sonic_routine);
    CHECK_EQ(Air(sonic), sonic_air);
    CHECK(sonic->status & SST_PSTATUS_UNDERWATER);
}

static int Queued(uint8_t id) {
    int n = 0;
    for (size_t i = 0; i < sizeof(sound_sfx.queue); i++)
        n += ((const uint8_t *)sound_sfx.queue)[i] == id;
    return n;
}

static void Drowning_BothPlayersGetTheWarningChime(void) {
    Reset();
    Countdown_Make(COUNTDOWN_SONIC_SLOT, false);
    Countdown_Make(COUNTDOWN_TAILS_SLOT, true);
    memset(sound_sfx.queue, 0, sizeof(sound_sfx.queue));
    SetAir(tails, 25);
    Count(&sst[COUNTDOWN_TAILS_SLOT], 1); // (25: the chime for a player)
    CHECK(Queued(sfx_Warning) > 0);     // (Tails has the ding-dings: an effect clashes with nothing)
    memset(sound_sfx.queue, 0, sizeof(sound_sfx.queue));
    SetAir(sonic, 25);
    Count(&sst[COUNTDOWN_SONIC_SLOT], 1);
    CHECK(Queued(sfx_Warning) > 0);     // (and Sonic)
}

static void Drowning_TailsHasNoDrowningMusic(void) {
    Reset();
    Countdown_Make(COUNTDOWN_TAILS_SLOT, true);
    SetAir(tails, 12);
    Count(&sst[COUNTDOWN_TAILS_SLOT], 61); // (as in Sonic 2 and 3: a sidekick drowns in silence)
    Music(4);
    CHECK(sound_music.current_music_id != mus_Drowning);
}

static void Drowning_SonicsDrowningMusicIsNotCutOffWhenTailsGetsAir(void) {
    Reset();
    Countdown_Make(COUNTDOWN_SONIC_SLOT, false);
    SetAir(sonic, 12);
    Count(&sst[COUNTDOWN_SONIC_SLOT], 61); // (the drowning music starts for him)
    Music(4);
    CHECK_EQ(sound_music.current_music_id, mus_Drowning);
    SetAir(tails, 9); // (Tails was in his last 12 too and now gets to the surface)
    tails->status &= (uint8_t)~SST_PSTATUS_UNDERWATER;
    Countdown_ResumeMusic(tails);
    Music(4);
    CHECK_EQ(sound_music.current_music_id, mus_Drowning); // (still Sonic's)
    CHECK_EQ(Air(tails), 30);
    // when Sonic gets air the level's music comes back
    SetAir(sonic, 9);
    sonic->status &= (uint8_t)~SST_PSTATUS_UNDERWATER;
    Countdown_ResumeMusic(sonic);
    Music(4);
    CHECK(sound_music.current_music_id != mus_Drowning);
}

void RegisterDrowningTests(void) {
    RUN_TEST(Drowning_TwelveBreathsLeftPlaysTheFinalGamesDrowningMusic);
    RUN_TEST(Drowning_TailsDrowningLeavesSonicAloneAndTailsComesBackOnHisOwn);
    RUN_TEST(Drowning_TailsHasNoDrowningMusic);
    RUN_TEST(Drowning_BothPlayersGetTheWarningChime);
    RUN_TEST(Drowning_SonicsDrowningMusicIsNotCutOffWhenTailsGetsAir);
}
