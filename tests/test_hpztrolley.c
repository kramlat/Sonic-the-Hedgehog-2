#include <string.h>

#include "test.h"
#include "Game.h"
#include "Level.h"
#include "Object.h"
#include "Object/CharControl.h"
#include "Object/HPZTrolley.h"
#include "Object/Sonic.h"
#include "Object/Tails.h"
#include "SstLoad.h"

// Hidden Palace's cable trolley (object $FC): a character at the hook sets it going down the cable the way it faces, as far as the subtype's half chunks, with a flame while it is pulled; when everyone lets go it
// comes back up gradually.

static void SstTestFiller(Sst *self) { (void)self; }

static Sst *Trolley;

static void Reset(uint8_t subtype, bool flipped) {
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
    SstLoad_Seek(0x300 - 0x100);
    Trolley = Sst_Spawn(0xFC, 0x300, 0x200);
    Trolley->subtype = subtype;
    if (flipped)
        Trolley->status |= 1;
    player->routine = 2;
    player->status |= SST_PSTATUS_IN_AIR;
    TAILS_OBJ->code = NULL;
    jpad1_press2 = jpad1_hold2 = 0;
    OBJ_CONTROL(player) = 0;
    Trolley->code(Trolley); // (it sets itself up)
}

// Sonic at the hook (the chain hangs 14 + 5 * 8 + 2 below the body)
static void SonicAtTheHook(void) {
    player->x_pos.f.u = Trolley->x_pos.f.u;
    player->y_pos.f.u = (int16_t)(Trolley->y_pos.f.u + 56 + 0x1C); // (his hands are on the hook: his middle is below it)
}

static void Frames(int n) {
    for (int i = 0; i < n; i++)
        Trolley->code(Trolley);
}

static void HPZTrolley_StaysPutUntilSomeoneTakesHold(void) {
    Reset(2, false);
    Frames(30);
    CHECK_EQ(HPZTrolley_Progress(Trolley), 0);
    CHECK_EQ(Trolley->x_pos.f.u, 0x300);
    CHECK_EQ(Trolley->y_pos.f.u, 0x200);
    CHECK_EQ(HPZTrolley_Holders(Trolley), 0);
    CHECK(Trolley->render_flags & SST_RENDER_MULTI_DRAW);
}

static void HPZTrolley_RidesUpTheCableTheWayItFacesAndStopsAtItsHalfChunks(void) {
    Reset(2, false);
    SonicAtTheHook();
    Frames(1);
    CHECK_EQ(HPZTrolley_Holders(Trolley), 1);   // (he took hold)
    CHECK_EQ(OBJ_CONTROL(player), 1);
    Frames(20);
    CHECK(Trolley->x_pos.f.u < 0x300);          // (to the left)
    CHECK(Trolley->y_pos.f.u < 0x200);          // (and up the cable: it climbs to the left)
    CHECK_EQ(player->x_pos.f.u, Trolley->x_pos.f.u); // (he goes with it)
    CHECK(Trolley->child_count > 0);
    CHECK(Trolley->children[Trolley->child_count - 1].frame != 0); // (the flame while it is pulled)
    Frames(200);
    CHECK_EQ(Trolley->x_pos.f.u, 0x300 - 2 * HPZTROLLEY_HALF_CHUNK);   // (two half chunks across, then it stops)
    CHECK_EQ(Trolley->y_pos.f.u, 0x200 - 2 * HPZTROLLEY_HALF_CHUNK * HPZTROLLEY_SLOPE_DOWN / HPZTROLLEY_SLOPE_ACROSS);
    CHECK_EQ(Trolley->children[Trolley->child_count - 1].frame, 0);    // (no flame: it is not pulled any more)
}

#include "Object/Sonic.h"
static void HPZTrolley_TheCharacterHangsFromTheHookInTheHangingAnimation(void) {
    Reset(2, false);
    SonicAtTheHook();
    Frames(1);
    CHECK_EQ(player->anim, 0x14);
    for (int i = 0; i < 5; i++) {
        Obj_Sonic(player); // (his own frame: it must not put the walking animation back)
        Frames(1);
    }
    CHECK_EQ(player->anim, 0x14);
}

static void HPZTrolley_ComesBackGraduallyWhenLetGo(void) {
    Reset(2, false);
    SonicAtTheHook();
    Frames(1);
    Frames(40);
    const int out = Trolley->x_pos.f.u;
    CHECK(out < 0x300);
    jpad1_press2 = JPAD_A; // (a jump lets go)
    Frames(1);
    jpad1_press2 = 0;
    CHECK_EQ(HPZTrolley_Holders(Trolley), 0);
    CHECK_EQ(OBJ_CONTROL(player), 0);
    CHECK(player->y_vel < 0);                   // (he jumps off)
    player->x_pos.f.u = 0x100;                  // (he has gone: in the game he moves away from the hook)
    Frames(10);
    CHECK(Trolley->x_pos.f.u > out);            // (on its way back)
    CHECK(Trolley->x_pos.f.u < 0x300);          // (gradually: not all at once)
    Frames(400);
    CHECK_EQ(Trolley->x_pos.f.u, 0x300);        // (all the way back)
    CHECK_EQ(Trolley->y_pos.f.u, 0x200);
}

static void HPZTrolley_FlippedGoesTheOtherWay(void) {
    Reset(1, true);
    SonicAtTheHook();
    Frames(1);
    Frames(300);
    CHECK_EQ(Trolley->x_pos.f.u, 0x300 + HPZTROLLEY_HALF_CHUNK); // (to the right: one half chunk)
    CHECK(Trolley->y_pos.f.u < 0x200);                           // (up as well: it climbs whichever way it faces)
    // the chain and the hook are drawn the same either way (no flip) while the body is flipped, and hang from it
    CHECK(Trolley->render_flags & SST_RENDER_X_FLIP);
    CHECK(!(HPZTrolley_Chain(Trolley)->render_flags & SST_RENDER_X_FLIP));
    CHECK_EQ(HPZTrolley_Chain(Trolley)->x_pos.f.u, Trolley->x_pos.f.u);
    CHECK_EQ(HPZTrolley_Chain(Trolley)->child_count, 6);
    CHECK(Trolley->priority < HPZTrolley_Chain(Trolley)->priority);   // (the body is drawn in front of the chain and the hook)
}

void RegisterHPZTrolleyTests(void) {
    RUN_TEST(HPZTrolley_StaysPutUntilSomeoneTakesHold);
    RUN_TEST(HPZTrolley_RidesUpTheCableTheWayItFacesAndStopsAtItsHalfChunks);
    RUN_TEST(HPZTrolley_TheCharacterHangsFromTheHookInTheHangingAnimation);
    RUN_TEST(HPZTrolley_ComesBackGraduallyWhenLetGo);
    RUN_TEST(HPZTrolley_FlippedGoesTheOtherWay);
}
