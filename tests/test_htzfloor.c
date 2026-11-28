#include "test.h"

#include <string.h>

#include "Level.h"
#include "Object.h"
#include "SstLoad.h"
#include "Object/HTZObjects.h"
#include "Object/HPZObjects.h"
#include "Object/CNZObjects.h"
#include "Object/NGHZObjects.h"
#include "Object/Sonic.h"

// Hill Top's breakable floor (Obj_0x2F): it breaks for a roller standing on it who walks the secondary collision path (the solid bits $E/$F that the path swappers give each character), or with subtype
// bit 7 for any roller; whoever stands on it and does not break it is put back on the first path ($C/$D).

static Sst *Floor(uint8_t subtype) {
    scrpos_x.v = scrpos_y.v = 0; // (the camera at the level's start: the floor is near it, so it is not forgotten for being out of range)
    Sst *obj = &sst[0x20];
    obj->code = sst_object_codes[0x2F];
    obj->subtype = subtype;
    obj->x_pos.f.u = 100;
    obj->y_pos.f.u = 200;
    obj->render_flags |= SST_RENDER_ON_SCREEN;
    obj->status = 1 << 3; // Sonic is standing on it
    Obj_HTZBreakFloor(obj); // (its first call sets it up)
    obj->status = 1 << 3;
    obj->render_flags |= SST_RENDER_ON_SCREEN;
    return obj;
}

static void Roller(uint8_t top_solid_bit) {
    Scratch_Sonic *scratch = (Scratch_Sonic *)player->own.u8;
    player->x_pos.f.u = 100;
    player->y_pos.f.u = 200 - 0x25 - 19;
    player->y_radius = 14;
    player->routine = 2;
    player->anim = SonAnimId_Roll;
    player->status = 0;
    player->status |= SST_PSTATUS_OBJECT_STAND;
    player->status |= SST_PSTATUS_IN_BALL;
    scratch->top_solid_bit = top_solid_bit;
    scratch->lrb_solid_bit = (uint8_t)(top_solid_bit + 1);
}

static void HTZFloor_ABallOnTheSecondPathBreaksIt(void) {
    Sst *obj = Floor(0);
    Roller(0xE);
    Obj_HTZBreakFloor(obj);
    CHECK_EQ(obj->routine, 4); // it has become its first piece
    CHECK(((player->status & SST_PSTATUS_IN_AIR) != 0));
    CHECK(!((player->status & SST_PSTATUS_OBJECT_STAND) != 0));
}

static void HTZFloor_ABallOnTheFirstPathDoesNotBreakIt(void) {
    Sst *obj = Floor(0);
    Roller(0xC);
    Obj_HTZBreakFloor(obj);
    CHECK_EQ(obj->routine, 2);
    CHECK(!((player->status & SST_PSTATUS_IN_AIR) != 0));
    CHECK_EQ(((Scratch_Sonic *)player->own.u8)->top_solid_bit, 0xC);
}

static void HTZFloor_SubtypeBitSevenBreaksItForAnyRoller(void) {
    Sst *obj = Floor(0x80);
    Roller(0xC);
    Obj_HTZBreakFloor(obj);
    CHECK_EQ(obj->routine, 4);
}

static void HTZFloor_AWalkerOnTheSecondPathIsPutBackOnTheFirst(void) {
    Sst *obj = Floor(0);
    Roller(0xE);
    player->anim = SonAnimId_Walk;
    player->status &= (uint8_t)~SST_PSTATUS_IN_BALL;
    Obj_HTZBreakFloor(obj);
    CHECK_EQ(obj->routine, 2);
    CHECK_EQ(((Scratch_Sonic *)player->own.u8)->top_solid_bit, 0xC);
    CHECK_EQ(((Scratch_Sonic *)player->own.u8)->lrb_solid_bit, 0xD);
}

// The see-saw's ball is the Sol badnik (the prototype's Obj14_Ball_Init: tile $3DE, over the art the zone's art list loads at $7BC0), not drawn from the see-saw's own tiles ($3C6)
static void HTZSeesaw_TheBallIsTheBadniksArt(void) {
    scrpos_x.v = scrpos_y.v = 0;
    Sst *seesaw = &sst[0x20];
    seesaw->code = sst_object_codes[0x14];
    seesaw->subtype = 0;
    seesaw->x_pos.f.u = 100;
    seesaw->y_pos.f.u = 200;
    Obj_HTZSeesaw(seesaw);
    CHECK_EQ(seesaw->art_tile & 0x7FF, 0x3C6);
    Sst *ball = NULL;
    for (int i = 0x21; i < 0x40; i++)
        if (sst[i].code == sst_object_codes[0x14])
            ball = &sst[i];
    CHECK(ball != NULL);
    if (ball != NULL) {
        Obj_HTZSeesaw(ball); // (its first call sets it up)
        CHECK_EQ(ball->art_tile & 0x7FF, 0x3DE);
    }
}


// Hidden Palace's breakable wall (Obj_HPZBreakWall, Sonic 1's smashable wall): a character who rolls into its side at $480 or faster breaks it into a fragment for each block (the subtype is the width less one
// and the height less one times 16) and goes on through with his speed; a walker, or a slow roller, is stopped by it.
static Sst *Wall(uint8_t subtype) {
    scrpos_x.v = scrpos_y.v = 0;
    for (int i = 0x20; i < 0x50; i++)
        memset(&sst[i], 0, sizeof(sst[i]));
    Sst *obj = &sst[0x20];
    obj->code = sst_object_codes[0x2C];
    obj->subtype = subtype;
    obj->x_pos.f.u = 100;
    obj->y_pos.f.u = 200;
    Obj_HPZBreakWall(obj); // (its first call sets it up and runs it)
    obj->render_flags |= SST_RENDER_ON_SCREEN;
    return obj;
}

static void WallRunner(uint8_t anim, int16_t speed) {
    player->x_pos.f.u = 100 - 16 - 9 + 3; // (three pixels into its left side)
    player->y_pos.f.u = 200;
    player->x_radius = 9;
    player->y_radius = 19;
    player->routine = 2;
    player->anim = anim;
    player->status = 0;
    player->x_vel = speed;
    player->ground_vel = speed;
}

static int WallFragments(void) {
    int n = 0;
    for (int i = 0x21; i < 0x50; i++)
        if (sst[i].code == sst_object_codes[0x2C] && sst[i].routine == 4)
            n++;
    return n;
}

static void HPZWall_ARollerAtSpeedBreaksIt(void) {
    Sst *obj = Wall(0x31); // two blocks across, four down
    WallRunner(SonAnimId_Roll, 0x600);
    Obj_HPZBreakWall(obj);
    CHECK_EQ(obj->code, NULL); // the wall is gone
    CHECK_EQ(WallFragments(), 8);
    CHECK_EQ(player->x_vel, 0x600); // he goes on through
    CHECK_EQ(player->ground_vel, 0x600);
    for (int i = 0x21; i < 0x50; i++)
        if (sst[i].code != NULL)
            CHECK(sst[i].x_vel > 0); // (the fragments go his way)
}

static void HPZWall_AWalkerOrASlowRollerDoesNot(void) {
    Sst *obj = Wall(0x31);
    WallRunner(SonAnimId_Walk, 0x600);
    Obj_HPZBreakWall(obj);
    CHECK_EQ(obj->routine, 2);
    CHECK_EQ(WallFragments(), 0);
    WallRunner(SonAnimId_Roll, 0x300);
    Obj_HPZBreakWall(obj);
    CHECK_EQ(obj->routine, 2);
    CHECK_EQ(WallFragments(), 0);
}

static void HPZWall_TheSubtypeSetsTheNumberOfFragments(void) {
    Sst *obj = Wall(0x00); // one block
    WallRunner(SonAnimId_Roll, -0x600);
    player->x_pos.f.u = 100 + 8 + 9 - 3;
    Obj_HPZBreakWall(obj);
    CHECK_EQ(WallFragments(), 1);
    CHECK(sst[0x21].x_vel < 0);
}

// Casino Night's blue box (D4) is Hidden Palace's wooden block there: its own mappings, 64 pieces of one tile in the third palette line, and it moves as it does in Casino Night.
static void HPZWood_TheBlueBoxIsTheWoodenBlockInHiddenPalace(void) {
    level_id = LEVEL_ID(ZoneId_HPZ, 0);
    scrpos_x.v = scrpos_y.v = 0;
    Sst *obj = &sst[0x20];
    memset(obj, 0, sizeof(*obj));
    obj->code = sst_object_codes[0xD4];
    obj->subtype = 2; // up and down
    obj->x_pos.f.u = 100;
    obj->y_pos.f.u = 200;
    Obj_CNZBlueBox(obj);
    CHECK(obj->mappings == HPZWoodBlockMappings());
    const uint8_t *piece;
    CHECK_EQ(Mappings_FramePieces((const uint8_t *)obj->mappings, 0, &piece), 64);
    CHECK_EQ(piece[2] & 0x60, 0x40); // (the third palette line)
    CHECK_EQ(obj->y_pos.f.u, 200 - 0x60); // (it starts $60 above where it is placed, as the blue box does)
    level_id = LEVEL_ID(ZoneId_CNZ, 0);
}

// Hidden Palace's rotating platforms (object 83) and swing (15): the level's own tiles and the bridge's balls, and the spiked ball (subtype bit 0 of the rotator: the third arm; subtype $4x of the swing).
static int HPZ_Count(const uint8_t *mappings, int from, int to) {
    int n = 0;
    for (int i = from; i < to; i++)
        if (sst[i].code != NULL && sst[i].mappings == mappings && sst[i].routine == 4)
            n++;
    return n;
}

static void HPZRotator_TheThirdArmIsASpikedBallWithSubtypeBitZero(void) {
    level_id = LEVEL_ID(ZoneId_HPZ, 0);
    scrpos_x.v = scrpos_y.v = 0;
    for (int i = 0x20; i < 0x40; i++)
        memset(&sst[i], 0, sizeof(sst[i]));
    Sst *plain = &sst[0x20];
    plain->code = sst_object_codes[0x83];
    plain->subtype = 0x10;
    plain->x_pos.f.u = 100;
    plain->y_pos.f.u = 100;
    Obj_NGHZRotator(plain);
    int balls = 0, platforms = 0;
    for (int i = 0x21; i < 0x40; i++)
        if (sst[i].code != NULL && sst[i].routine == 4) {
            if (sst[i].collision_flags == 0x8E)
                balls++;
            else
                platforms++;
        }
    CHECK_EQ(balls, 0);
    CHECK_EQ(platforms, 2); // (the leader is the third platform)
    CHECK(plain->mappings != NULL);

    for (int i = 0x20; i < 0x40; i++)
        memset(&sst[i], 0, sizeof(sst[i]));
    Sst *armed = &sst[0x20];
    armed->code = sst_object_codes[0x83];
    armed->subtype = 0x11;
    armed->x_pos.f.u = 100;
    armed->y_pos.f.u = 100;
    Obj_NGHZRotator(armed);
    balls = 0;
    platforms = 0;
    for (int i = 0x21; i < 0x40; i++)
        if (sst[i].code != NULL && sst[i].routine == 4) {
            if (sst[i].collision_flags == 0x8E)
                balls++;
            else
                platforms++;
        }
    CHECK_EQ(balls, 1);
    CHECK_EQ(platforms, 1);
    level_id = LEVEL_ID(ZoneId_CNZ, 0);
}

static void HPZSwing_TheSpikedVariantEndsInASpikedBall(void) {
    level_id = LEVEL_ID(ZoneId_HPZ, 0);
    scrpos_x.v = scrpos_y.v = 0;
    for (int i = 0x20; i < 0x40; i++)
        memset(&sst[i], 0, sizeof(sst[i]));
    Sst *swing = &sst[0x20];
    swing->code = sst_object_codes[0x15];
    swing->subtype = 0x43; // spiked, three links
    swing->x_pos.f.u = 100;
    swing->y_pos.f.u = 100;
    Obj_SwingDispatch(swing);
    CHECK_EQ(swing->collision_flags, 0x8E); // it hurts
    CHECK_EQ(swing->mapping_frame, 2);
    Sst *chain = &sst[0x21];
    CHECK(chain->code != NULL);
    CHECK(chain->mappings != swing->mappings); // (the chain keeps the platform's mappings: its links and hub)

    for (int i = 0x20; i < 0x40; i++)
        memset(&sst[i], 0, sizeof(sst[i]));
    swing->code = sst_object_codes[0x15];
    swing->subtype = 0x03; // a plain swing
    swing->x_pos.f.u = 100;
    swing->y_pos.f.u = 100;
    Obj_SwingDispatch(swing);
    CHECK_EQ(swing->collision_flags, 0);
    CHECK_EQ(swing->mapping_frame, 0);
    level_id = LEVEL_ID(ZoneId_CNZ, 0);
}

void RegisterHTZFloorTests(void) {
    RUN_TEST(HPZRotator_TheThirdArmIsASpikedBallWithSubtypeBitZero);
    RUN_TEST(HPZSwing_TheSpikedVariantEndsInASpikedBall);
    RUN_TEST(HPZWood_TheBlueBoxIsTheWoodenBlockInHiddenPalace);
    RUN_TEST(HPZWall_ARollerAtSpeedBreaksIt);
    RUN_TEST(HPZWall_AWalkerOrASlowRollerDoesNot);
    RUN_TEST(HPZWall_TheSubtypeSetsTheNumberOfFragments);
    RUN_TEST(HTZSeesaw_TheBallIsTheBadniksArt);
    RUN_TEST(HTZFloor_ABallOnTheSecondPathBreaksIt);
    RUN_TEST(HTZFloor_ABallOnTheFirstPathDoesNotBreakIt);
    RUN_TEST(HTZFloor_SubtypeBitSevenBreaksItForAnyRoller);
    RUN_TEST(HTZFloor_AWalkerOnTheSecondPathIsPutBackOnTheFirst);
}
