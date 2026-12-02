#include <string.h>

#include "test.h"
#include "Game.h"
#include "Level.h"
#include "Object.h"
#include "Object/CharControl.h"
#include "Object/CCZPropeller.h"
#include "Object/Sonic.h"
#include "Object/Tails.h"
#include "SstLoad.h"

// Cyber City's blower (object $F0): the fan blades on a purple base: it blows whoever is in the column of air it faces (up, or down when flipped; right or left for the sideways one), harder and farther with a higher strength.

static void SstTestFiller(Sst *self) { (void)self; }

static Sst *Fan;

static void Reset(uint8_t subtype, uint8_t render_flags) {
    Sst_Reset();
    sst_load_everything_in_range = true;
    for (int i = 4; i < 0x20; i++)
        sst[i].code = SstTestFiller;
    static const SstObjectIndex index_ = {sst_object_codes, 0x100};
    SstLoadCamera camera = {0, 0, false, 0xFFF};
    SstLoad_Init(&index_, NULL, false, &camera);
    level_id = LEVEL_ID(ZoneId_GCZ, 0);
    scrpos_x.v = scrpos_y.v = 0;
    frame_count = 1;
    SstLoad_Seek(0x300 - 0x100);
    Fan = Sst_Spawn(0xF0, 0x300, 0x200);
    Fan->subtype = subtype;
    Fan->render_flags |= render_flags;
    player->routine = 2;
    player->status |= SST_PSTATUS_IN_AIR;
    player->x_vel = player->y_vel = player->ground_vel = 0;
    TAILS_OBJ->code = NULL;
    OBJ_CONTROL(player) = 0;
    Fan->code(Fan); // (it sets itself up)
}

static void Place(int x, int y) {
    player->x_pos.f.u = (int16_t)x;
    player->y_pos.f.u = (int16_t)y;
    player->x_vel = player->y_vel = player->ground_vel = 0;
}

static void Frames(int n) {
    for (int i = 0; i < n; i++) {
        frame_count++;
        Fan->code(Fan);
    }
}

static void CCZPropeller_BlowsUpAnyoneInTheColumnAboveIt(void) {
    Reset(0, 0);
    Place(0x300, 0x200 - 0x30);
    Frames(8);
    CHECK(player->y_vel < -0x200); // (it speeds him up over a few frames)
    // ...but not someone beside it, or far above
    player->y_vel = 0;
    player->x_pos.f.u = 0x300 + 0x30;
    Frames(1);
    CHECK_EQ(player->y_vel, 0);
    Place(0x300, 0x200 - 0x200);
    Frames(1);
    CHECK_EQ(player->y_vel, 0);
}

static void CCZPropeller_AStrongerOneBlowsHarderAndFarther(void) {
    Reset(0, 0);
    Place(0x300, 0x200 - 0x30);
    Frames(8);
    const int weak = -player->y_vel;
    Reset(7, 0);
    Place(0x300, 0x200 - 0x30);
    Frames(8);
    CHECK(-player->y_vel > weak);
    Reset(0, 0);
    Place(0x300, 0x200 - 0xA0); // (past the gentlest one's reach)
    Frames(1);
    CHECK_EQ(player->y_vel, 0);
    Reset(7, 0);
    Place(0x300, 0x200 - 0xA0);
    Frames(1);
    CHECK(player->y_vel < 0);
}

static void CCZPropeller_FlippedBlowsDown(void) {
    Reset(3, SST_RENDER_Y_FLIP);
    Place(0x300, 0x200 + 0x30);
    Frames(8);
    CHECK(player->y_vel > 0x300);
}

static void CCZPropeller_SidewaysBlowsRightOrLeftWhenFlipped(void) {
    Reset(0x13, 0);
    Place(0x300 + 0x30, 0x200);
    Frames(8);
    CHECK(player->x_vel > 0x300);
    Reset(0x13, SST_RENDER_X_FLIP);
    Place(0x300 - 0x30, 0x200);
    Frames(8);
    CHECK(player->x_vel < -0x300);
}

static void CCZPropeller_LiftsAStandingCharacterAndNamesItsSubtypes(void) {
    Reset(2, 0);
    player->status &= (uint8_t)~SST_PSTATUS_IN_AIR;
    Place(0x300, 0x200 - 0x20);
    Frames(1);
    CHECK((player->status & SST_PSTATUS_IN_AIR) != 0);
    CHECK(player->y_vel < 0);
    CHECK(CCZPropeller_SubtypeName(0x1B) != NULL);
}

void RegisterCCZPropellerTests(void) {
    RUN_TEST(CCZPropeller_BlowsUpAnyoneInTheColumnAboveIt);
    RUN_TEST(CCZPropeller_AStrongerOneBlowsHarderAndFarther);
    RUN_TEST(CCZPropeller_FlippedBlowsDown);
    RUN_TEST(CCZPropeller_SidewaysBlowsRightOrLeftWhenFlipped);
    RUN_TEST(CCZPropeller_LiftsAStandingCharacterAndNamesItsSubtypes);
}
