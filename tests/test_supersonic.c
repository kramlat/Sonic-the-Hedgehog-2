#include "test.h"
#include "Game.h"
#include "Level.h"
#include "SpecialStage.h"
#include "Object.h"
#include "Object/SuperSonic.h"

// The levels' Super Sonic (the user's design, docs/Sonic2Ending.md: Sonic 3 & Knuckles' rule): the double jump with 50 rings and all seven emeralds; the end zone (the signpost, the egg prison) detransforms him and nothing
// transforms him until the next stage. The ending has its own, as the final game has it, and is not touched.

extern int16_t sonspeed_max, sonspeed_acc, sonspeed_dec; // (Object/Sonic.c)

static void Start(void) {
    SuperSonic_LevelStart();
    gamemode = GameMode_Level;
    rings = 50;
    emeralds = 7;
    shoes = false;
    invincibility = false;
}

static void SuperSonic_GoesWithFiftyRingsAndSevenEmeraldsInALevel(void) {
    Start();
    CHECK(SuperSonic_CanGo());
    rings = 49;
    CHECK(!SuperSonic_CanGo());
    rings = 50;
    emeralds = 6;
    CHECK(!SuperSonic_CanGo());
    emeralds = 7;
    gamemode = GameMode_Ending;
    CHECK(!SuperSonic_CanGo());                    // (not in the ending: its Super Sonic is its own)
    gamemode = GameMode_Level;
    CHECK(SuperSonic_CanGo());
}

static void SuperSonic_GoGivesHimTheSpeedsAndInvincibilityAndAnotherPressDoesNothing(void) {
    Start();
    SuperSonic_Go();
    CHECK(super_sonic_flag);
    CHECK(invincibility);
    CHECK_EQ(sonspeed_max, 0xA00);
    CHECK(!SuperSonic_CanGo());                    // (he is Super already)
    SuperSonic_Detransform();
    CHECK(!super_sonic_flag);
    CHECK(!invincibility);
    CHECK_EQ(sonspeed_max, 0x600);
}

static void SuperSonic_LosesARingASecondAndIsSonicAgainWithNone(void) {
    Start();
    rings = 3;
    SuperSonic_Go();
    for (int i = 0; i < 59; i++)
        SuperSonic_Tick();
    CHECK_EQ(rings, 3);
    SuperSonic_Tick();
    CHECK_EQ(rings, 2);
    for (int i = 0; i < 120; i++)
        SuperSonic_Tick();
    CHECK_EQ(rings, 0);
    CHECK(!super_sonic_flag);                      // (the last ring went: he is Sonic)
    CHECK_EQ(sonspeed_max, 0x600);
}

static void SuperSonic_TheEndZoneDetransformsHimAndLocksTheTransformUntilTheNextStage(void) {
    Start();
    SuperSonic_Go();
    SuperSonic_EndZone();
    CHECK(!super_sonic_flag);
    CHECK(!invincibility);
    CHECK(super_transform_locked);
    CHECK(!SuperSonic_CanGo());                    // (the bug it prevents: a transform at the end of the act that the end-of-act code undoes at once)
    SuperSonic_EndZone();                          // (a second time: nothing more)
    CHECK(!super_sonic_flag);
    SuperSonic_LevelStart();                       // (the next stage)
    CHECK(SuperSonic_CanGo());
}

static void SuperSonic_TheEndZoneStopsAnyoneWhoWasNeverSuper(void) {
    Start();
    SuperSonic_EndZone();
    CHECK(!SuperSonic_CanGo());
    SuperSonic_LevelStart();
}

static void SuperSonic_DetransformKeepsTheSpeedShoesSpeedsThatAreStillOn(void) {
    Start();
    shoes = true;
    SuperSonic_Go();
    SuperSonic_Detransform();
    CHECK_EQ(sonspeed_max, 0xC00);
    shoes = false;
    SuperSonic_LevelStart();
}

void RegisterSuperSonicTests(void) {
    RUN_TEST(SuperSonic_GoesWithFiftyRingsAndSevenEmeraldsInALevel);
    RUN_TEST(SuperSonic_GoGivesHimTheSpeedsAndInvincibilityAndAnotherPressDoesNothing);
    RUN_TEST(SuperSonic_LosesARingASecondAndIsSonicAgainWithNone);
    RUN_TEST(SuperSonic_TheEndZoneDetransformsHimAndLocksTheTransformUntilTheNextStage);
    RUN_TEST(SuperSonic_TheEndZoneStopsAnyoneWhoWasNeverSuper);
    RUN_TEST(SuperSonic_DetransformKeepsTheSpeedShoesSpeedsThatAreStillOn);
}
