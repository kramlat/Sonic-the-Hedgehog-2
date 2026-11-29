#include "Level.h"
#include "Object.h"
#include "Object/HPZSpinner.h"
#include "SstLoad.h"
#include "test.h"

#include <string.h>

// Hidden Palace's spinner (object $FE): the spiked ball hurts only on the steps where it is drawn in front of the arch, the front arm and ball are in front of the arch and the back ones behind it.

static void SstTestFiller(Sst *self) { (void)self; }

static Sst *Spinner;

static void Reset(void) {
    Sst_Reset();
    sst_load_everything_in_range = true;
    for (int i = 4; i < 0x20; i++)
        sst[i].code = SstTestFiller;
    static const SstObjectIndex index_ = {sst_object_codes, 0x100};
    SstLoadCamera camera = {0, 0, false, 0xFFF};
    SstLoad_Init(&index_, NULL, false, &camera);
    level_id = LEVEL_ID(ZoneId_HPZ, 0);
    scrpos_x.v = scrpos_y.v = 0;
    frame_count = 0;
    SstLoad_Seek(0x100 - 0x100);
    Spinner = Sst_Spawn(0xFE, 0x200, 0x180);
}

// The four parts, in the order the spinner makes them
static const Sst *Part(int k) {
    return &sst[Spinner->own.u8[2 + k]];
}

static void Turn(int frames) {
    for (int i = 0; i < frames; i++)
        Spinner->code(Spinner);
}

static void HPZSpinner_MakesTheHubAndFourParts(void) {
    Reset();
    CHECK(Spinner != NULL);
    Spinner->code(Spinner);
    CHECK_EQ(Spinner->routine, 2);
    for (int k = 0; k < 4; k++) {
        CHECK(Part(k)->code == Spinner->code);
        CHECK_EQ(Part(k)->parent, (Spinner - sst) + 1);
    }
    CHECK_EQ(Spinner->priority, 3 * 0x80); // (the arch sits between the front parts and the back ones)
}

static void HPZSpinner_TheSpikedBallHurtsOnlyWhenItIsInFront(void) {
    Reset();
    Spinner->code(Spinner);
    int front = 0, back = 0;
    for (int step = 0; step < HPZSPINNER_STEPS; step++) {
        const Sst *spike = Part(0), *orb = Part(1), *spike_arm = Part(2), *orb_arm = Part(3);
        const int in_front = spike->priority < Spinner->priority; // (0 is in front)
        CHECK_EQ(HPZSpinner_SpikeInFront(Spinner), in_front);
        CHECK_EQ(spike->collision_flags != 0, in_front);
        CHECK_EQ(orb->collision_flags, 0);                       // (the green ball never hurts)
        CHECK_EQ(orb->priority < Spinner->priority, !in_front);     // (one ball is in front and the other behind)
        CHECK_EQ(spike_arm->priority, spike->priority);          // (each arm goes the way of its ball)
        CHECK_EQ(orb_arm->priority, orb->priority);
        in_front ? front++ : back++;
        Turn(HPZSPINNER_SPIN_FRAMES);
    }
    CHECK(front > 0 && back > 0); // (both in a turn)
    CHECK_EQ(front, back);        // (half of it each)
}

static void HPZSpinner_TheBallsAreOnOppositeEndsAndMeetAtTheHub(void) {
    Reset();
    Spinner->code(Spinner);
    int met = 0;
    for (int step = 0; step < HPZSPINNER_STEPS; step++) {
        const Sst *spike = Part(0), *orb = Part(1);
        const int a = spike->y_pos.f.u - Spinner->y_pos.f.u, b = orb->y_pos.f.u - Spinner->y_pos.f.u;
        CHECK_EQ(a, -b);        // (one up, the other as far down)
        CHECK_EQ(spike->x_pos.f.u, Spinner->x_pos.f.u);
        met += a == 0;
        Turn(HPZSPINNER_SPIN_FRAMES);
    }
    CHECK_EQ(met, 2);           // (end on, twice a turn: the one in front eclipses the other)
    CHECK_EQ(Spinner->own.u8[0], 0); // (a full turn is back where it began)
}

void RegisterHPZSpinnerTests(void) {
    RUN_TEST(HPZSpinner_MakesTheHubAndFourParts);
    RUN_TEST(HPZSpinner_TheSpikedBallHurtsOnlyWhenItIsInFront);
    RUN_TEST(HPZSpinner_TheBallsAreOnOppositeEndsAndMeetAtTheHub);
}
