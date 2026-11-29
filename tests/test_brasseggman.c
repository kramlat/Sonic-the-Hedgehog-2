#include <string.h>

#include "test.h"
#include "Game.h"
#include "Level.h"
#include "LevelScroll.h"
#include "Object.h"
#include "Object/BrassEggman.h"
#include "HTZQuake.h"
#include "SoundIds.h"
#include "Sound.h"
#include "EngineSound.h"
#include "SstLoad.h"

// Hidden Palace's Brass Eggman: his seven trumpet blasts (the do re mi scale, C4 to B4) are sound ids of their own and each plays; each note does its thing to the arena; and his cycle: rise, three notes, over to the
// other side and round, three more, sink if the water has risen and be hit once, rise, one note, and again.

static void SstTestFiller(Sst *self) { (void)self; }

static int ActiveSfxChannels(void) {
    int n = 0;
    for (int i = 0; i < SOUND_CHANNELS; i++)
        n += sound_sfx.channels[i].active;
    return n;
}

static void BrassEggman_EachOfTheSevenBlastsPlays(void) {
    static const uint8_t ids[7] = { sfx_BrassC, sfx_BrassD, sfx_BrassE, sfx_BrassF, sfx_BrassG, sfx_BrassA, sfx_BrassB };
    Sound_Init();
    for (int i = 0; i < 7; i++) {
        CHECK(ids[i] > sfx_FlyingTired && ids[i] <= SOUND_ID_LAST);
        for (int j = 0; j < i; j++)
            CHECK(ids[i] != ids[j]); // (each its own id)
        memset(sound_sfx.queue, 0, sizeof(sound_sfx.queue));
        StopAllSound();
        PlaySound(ids[i]);
        for (int f = 0; f < 4; f++)
            Sound_Frame();
        CHECK(ActiveSfxChannels() > 0);
    }
}

// ---- the boss ----
extern dword_u random_seed; // (MathUtil.c: his notes and the mines take random numbers, and the tests after these must find the sequence where it was)
static dword_u saved_seed;
static Sst *Boss;
static const int FLOOR = 0x700, NORMAL_WATER = 0x6C0;

static void Reset(void) {
    saved_seed = random_seed;
    Sst_Reset();
    sst_load_everything_in_range = true;
    for (int i = 4; i < 0x20; i++)
        sst[i].code = SstTestFiller;
    Sound_Init();
    static const SstObjectIndex index_ = {sst_object_codes, 0x100};
    SstLoadCamera camera = {0, 0, false, 0xFFF};
    SstLoad_Init(&index_, NULL, false, &camera);
    level_id = LEVEL_ID(ZoneId_HPZ, 0);
    scrpos_x.v = scrpos_y.v = 0;
    scrpos_y.f.u = FLOOR - 224;
    limit_btm2 = FLOOR;
    wtr_pos2 = wtr_pos3 = NORMAL_WATER;
    frame_count = 0;
    dhz_shake = 0;
    BrassEggman_PickNotes(NULL);
    SstLoad_Seek(0x300 - 0x100);
    Boss = Sst_Spawn(0xFB, 0x300, FLOOR - 0x70);
    Boss->code(Boss); // (it sets itself up)
}

static void Frames(int n) {
    for (int i = 0; i < n; i++) {
        frame_count++;
        Boss->code(Boss);
        for (int k = 0; k < SST_COUNT; k++)
            if (sst[k].code != NULL && &sst[k] != Boss && sst[k].routine == 6 && sst[k].code == Boss->code)
                sst[k].code(&sst[k]); // (the mines)
    }
}

// the mines only (the boss does not run: his own notes would change the arena under the test)
static void MineFrames(int n) {
    for (int i = 0; i < n; i++)
        for (int k = 0; k < SST_COUNT; k++)
            if (sst[k].code != NULL && &sst[k] != Boss && sst[k].routine == 6 && sst[k].code == Boss->code)
                sst[k].code(&sst[k]);
}

static void Done(void) { random_seed = saved_seed; }

static void UntilState(int state, int max) {
    for (int i = 0; i < max && BrassEggman_State(Boss) != state; i++)
        Frames(1);
}

static int note_b(void) { return 6; } // (B does nothing while the water is down: a harmless note for the tests)

static void BrassEggman_TheWaterNotesSetTheHeight(void) {
    Reset();
    BrassEggman_Note(Boss, 1);
    CHECK_EQ(wtr_pos3, FLOOR - 224 / 4);   // D: a quarter of the screen up
    BrassEggman_Note(Boss, 2);
    CHECK_EQ(wtr_pos3, FLOOR - 224 / 2);   // E: half
    BrassEggman_Note(Boss, 3);
    CHECK_EQ(wtr_pos3, FLOOR - 224);       // F: all the way to the top
    BrassEggman_Note(Boss, 4);
    CHECK_EQ(wtr_pos3, NORMAL_WATER);      // G: back to where it was
    Done();
}

static void BrassEggman_CIsAnEarthquakeWithMinesAndAIsEveryMineBlowingUp(void) {
    Reset();
    BrassEggman_Note(Boss, 0);
    CHECK_EQ(BrassEggman_Mines(), 4);      // C: spiked mines come down (and loose rocks)
    Frames(1);
    CHECK_EQ(dhz_shake, 1);                // (the ground shakes)
    BrassEggman_Note(Boss, 5);
    CHECK_EQ(BrassEggman_Mines(), 0);      // A: they all blow up at once
    Done();
}

static void BrassEggman_MinesFloatInRisenWaterAndBMakesThemSink(void) {
    Reset();
    BrassEggman_Note(Boss, 0);
    MineFrames(200);                                    // (they have come down to the floor)
    wtr_pos2 = wtr_pos3 = FLOOR - 0x60;                 // (the water has risen)
    BrassEggman_Note(Boss, 3);                          // F (the target is the top; the real water is where it was set)
    wtr_pos3 = FLOOR - 0x60;
    MineFrames(120);
    int floating = 0, floor_mines = 0;
    for (int k = 0; k < SST_COUNT; k++)
        if (sst[k].code == Boss->code && sst[k].routine == 6) { floating += sst[k].y_pos.f.u < FLOOR - 0x30; floor_mines += sst[k].y_pos.f.u >= FLOOR - 0x20; }
    CHECK(floating > 0);                                // (in the risen water they float up)
    BrassEggman_Note(Boss, 6);                          // B: they sink
    MineFrames(200);
    int sunk = 0;
    for (int k = 0; k < SST_COUNT; k++)
        if (sst[k].code == Boss->code && sst[k].routine == 6) sunk += sst[k].y_pos.f.u >= FLOOR - 0x20;
    CHECK(sunk > floor_mines);                          // (more of them are on the floor now)
    Done();
}

static void BrassEggman_RisesPlaysThreeNotesCrossesTurnsAndPlaysThreeMore(void) {
    Reset();
    BrassEggman_PickNotes(note_b);
    CHECK(!BrassEggman_Vulnerable(Boss));
    UntilState(St_Note, 400);
    CHECK_EQ(BrassEggman_Played(Boss), 0);
    CHECK(Boss->y_pos.f.u <= FLOOR - 0x70);                // (he has risen to his place)
    UntilState(St_Hover, 600);
    CHECK_EQ(BrassEggman_Played(Boss), 3);                 // (three notes, then over to the other side)
    const int x_before = Boss->x_pos.f.u;
    UntilState(St_Turn, 600);
    CHECK(Boss->x_pos.f.u < x_before);                     // (he went to the left)
    UntilState(St_Note, 200);                              // (turned round: the second three)
    CHECK(Boss->render_flags & SST_RENDER_X_FLIP);
    UntilState(St_Hover, 600);                             // (the water is down: he goes back across, he does not sink)
    CHECK_EQ(BrassEggman_Played(Boss), 6);
    CHECK(BrassEggman_State(Boss) != St_Sink);
    CHECK(!BrassEggman_Vulnerable(Boss));
    Done();
}

static void BrassEggman_SinksOnlyWhenTheWaterHasRisenAndIsHitOnceThenRisesAndPlaysOneNote(void) {
    Reset();
    BrassEggman_PickNotes(note_b);
    UntilState(St_Hover, 800);
    UntilState(St_Turn, 600);
    UntilState(St_Note, 200);
    wtr_pos3 = FLOOR - 0x80;  // (well above where it began: risen)                               // (the water has risen)
    UntilState(St_Sink, 800);
    CHECK_EQ(BrassEggman_Played(Boss), 6);
    UntilState(St_Vulnerable, 400);                        // (he has sunk: he can be hit)
    CHECK(BrassEggman_Vulnerable(Boss));
    const int hits_left = Boss->collision_property;
    CHECK(hits_left > 0);
    Boss->collision_flags = 0;                             // (the touch code counts a hit)
    Boss->collision_property--;
    Frames(1);
    CHECK(!BrassEggman_Vulnerable(Boss));
    UntilState(St_Rebound, 200);                           // (the hit's flash, then he rises)
    UntilState(St_Note, 400);
    CHECK_EQ(BrassEggman_Played(Boss), 6);
    UntilState(St_Hover, 200);                             // (one note, and then his cycle starts over)
    CHECK(BrassEggman_Played(Boss) >= 7);
    Done();
}

static void BrassEggman_TheLastHitBeatsHim(void) {
    Reset();
    BrassEggman_PickNotes(note_b);
    UntilState(St_Hover, 800);
    UntilState(St_Turn, 600);
    UntilState(St_Note, 200);
    wtr_pos3 = FLOOR - 0x80;  // (well above where it began: risen)
    UntilState(St_Vulnerable, 1200);
    Boss->collision_flags = 0;
    Boss->collision_property = 0;                          // (the last hit)
    Frames(1);
    CHECK_EQ(BrassEggman_State(Boss), St_Defeated);
    Done();
}

void RegisterBrassEggmanTests(void) {
    RUN_TEST(BrassEggman_EachOfTheSevenBlastsPlays);
    RUN_TEST(BrassEggman_TheWaterNotesSetTheHeight);
    RUN_TEST(BrassEggman_CIsAnEarthquakeWithMinesAndAIsEveryMineBlowingUp);
    RUN_TEST(BrassEggman_MinesFloatInRisenWaterAndBMakesThemSink);
    RUN_TEST(BrassEggman_RisesPlaysThreeNotesCrossesTurnsAndPlaysThreeMore);
    RUN_TEST(BrassEggman_SinksOnlyWhenTheWaterHasRisenAndIsHitOnceThenRisesAndPlaysOneNote);
    RUN_TEST(BrassEggman_TheLastHitBeatsHim);
}
