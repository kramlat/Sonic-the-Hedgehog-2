#include <string.h>

#include "test.h"
#include "Game.h"
#include "Level.h"
#include "Object.h"
#include "Object/PaletteChanger.h"
#include "Object/EndingCutScene.h"
#include "Object/EndingScenery.h"
#include "GM_S2Credits.h"
#include "Sonic2CreditsData.h"
#include "Object/EndingPlane.h"
#include "Object/EndingRescue.h"
#include "Object/CharControl.h"
#include "Object/Tails.h"
#include "Object/SuperSonic.h"
#include "Object/Sonic.h"
#include "MathUtil.h"
#include "EnginePalette.h"
#include "SstLoad.h"
#include "EngineMacros.h"

extern const uint8_t S2Ending_PalPhotos[], S2TitleF_PalEmblem[]; // (the resources define their tables: a test names them from here)

// The final game's ending sequence (docs/Sonic2Ending.md): the palette changing handler first (object $C9), which the cut scene uses to take the screen from white to the pictures' colours and back.

static void SstTestFiller(Sst *self) { (void)self; }

static Sst *Changer;

static void Reset(uint8_t subtype, uint16_t fill) {
    Sst_Reset();
    sst_load_everything_in_range = true;
    for (int i = 4; i < 0x20; i++)
        sst[i].code = SstTestFiller;
    static const SstObjectIndex index_ = {sst_object_codes, 0x100};
    SstLoadCamera camera = {0, 0, false, 0xFFF};
    SstLoad_Init(&index_, NULL, false, &camera);
    for (int l = 0; l < 4; l++)
        for (int i = 0; i < 16; i++)
            dry_palette[l][i] = fill;
    memset(dry_palette_dup, 0, sizeof(dry_palette_dup));
    Changer = &sst[0x30];
    memset(Changer, 0, sizeof(*Changer));
    Changer->code = sst_object_codes[ObjId_PaletteChanger];
    Changer->subtype = subtype;
}

static void Run(int frames) {
    for (int i = 0; i < frames && Changer->code != NULL; i++)
        Changer->code(Changer);
}

static uint16_t Target(const uint8_t *palette, int i) {
    return LESWAP_16(((const uint16_t *)palette)[i]);
}

static void PaletteChanger_PhotosFadeDownFromWhiteToTheirColoursAndGoWhenDone(void) {
    Reset(PalChange_PhotosIn, 0x0EEE);
    Run(1);
    for (int i = 0; i < 16; i++)
        CHECK_EQ(dry_palette_dup[0][i], Target(S2Ending_PalPhotos, i));   // (the target is in)
    CHECK_EQ(dry_palette[0][0], 0x0EEE);                                   // (nothing has moved yet)
    Run(9);                                                                // (a step every 8+1 frames, as the original counts: the first)
    int moved = 0;
    for (int i = 0; i < 16; i++)
        moved += dry_palette[0][i] != 0x0EEE;
    CHECK(moved > 0);
    CHECK(Changer->code != NULL);
    Run(9 * 8);                                                            // (seven steps in all, and the eighth round deletes it)
    for (int i = 0; i < 16; i++)
        CHECK_EQ(dry_palette[0][i], Target(S2Ending_PalPhotos, i));
    CHECK(Changer->code == NULL);
    CHECK_EQ(dry_palette[1][0], 0x0EEE);                                   // (only the first line: the photos' palette is 16 colours)
}

static void PaletteChanger_PhotosOutGoUpToWhite(void) {
    Reset(PalChange_PhotosOut, 0x0000);
    Run(1 + 9 * 8);
    for (int i = 0; i < 16; i++)
        CHECK_EQ(dry_palette[0][i], 0x0EEE);
    CHECK(Changer->code == NULL);
    CHECK_EQ(dry_palette[1][0], 0x0000);
}

static void PaletteChanger_TheEmblemComesUpFromBlackOneChannelAtATime(void) {
    Reset(PalChange_Emblem, 0x0000);
    Run(1);
    CHECK_EQ(dry_palette_dup[3][1], Target(S2TitleF_PalEmblem, 1));
    // one channel a step: after the first none has gained more than one channel by one step (blue when it can, else green, else red)
    Run(3);
    for (int i = 0; i < 16; i++) {
        const uint16_t v = dry_palette[3][i];
        CHECK(v == 0 || v == 0x200 || v == 0x20 || v == 2);
    }
    Run(3 * 22);
    for (int i = 0; i < 16; i++)
        CHECK_EQ(dry_palette[3][i], Target(S2TitleF_PalEmblem, i));
    CHECK(Changer->code == NULL);
}

static Sst *Conductor;

static void ResetScene(uint16_t run) {
    Reset(0, 0);
    for (int i = 0; i < SST_COUNT; i++)
        if (sst[i].code == sst_object_codes[ObjId_PaletteChanger])
            memset(&sst[i], 0, sizeof(sst[i]));
    ending_routine = run;
    ending_controls_locked = ending_palcycle_flag = ending_credits_trigger = false;
    memset(Changer, 0, sizeof(*Changer)); // (the test's own changer is not wanted)
    Conductor = EndingCutScene_Start();
}

static int Changers(int subtype) {
    int n = 0;
    for (int i = 0; i < SST_COUNT; i++)
        if (sst[i].code == sst_object_codes[ObjId_PaletteChanger] && (subtype < 0 || sst[i].subtype == subtype))
            n++;
    return n;
}

static void RunConductor(int frames) {
    for (int i = 0; i < frames; i++)
        for (int s = 0; s < SST_COUNT; s++)
            if (sst[s].code != NULL && sst[s].code != SstTestFiller)
                sst[s].code(&sst[s]);
}

static void EndingCutScene_TheFirstPictureComesAfterSixtyOneFramesWait(void) {
    ResetScene(EndingRun_Sonic);
    CHECK(Conductor != NULL);
    RunConductor(0x61);
    CHECK_EQ(EndingCutScene_PicturesShown(Conductor), 0);
    RunConductor(1);
    CHECK_EQ(EndingCutScene_PicturesShown(Conductor), 1);
    CHECK_EQ(Changers(-1), 0);                                  // (the changer is made by the routine after)
    RunConductor(1);
    CHECK_EQ(Changers(PalChange_PhotosIn), 1);
}

static void EndingCutScene_EachPictureFadesInAndOutAndTheFourthEndsThePictures(void) {
    ResetScene(EndingRun_Sonic);
    for (int f = 0; f < 4000 && EndingCutScene_PicturesShown(Conductor) < 4; f++)
        RunConductor(1);
    CHECK_EQ(EndingCutScene_PicturesShown(Conductor), 4);
    CHECK(!ending_controls_locked);
    for (int f = 0; f < 1000 && !ending_controls_locked; f++)
        RunConductor(1);
    CHECK(ending_controls_locked);                              // (the pictures are over: the controls are locked and the palette cycle runs)
    CHECK(player->code == Obj_Sonic);                            // (and Sonic is made, with no control of his own)
    CHECK_EQ(OBJ_CONTROL(player), 0x81);
    CHECK(ending_palcycle_flag);
    CHECK(Changers(PalChange_Sonic) >= 1);
}

static void EndingCutScene_TailsAloneHasNoPicturesAndWaitsLonger(void) {
    ResetScene(EndingRun_Tails);
    CHECK_EQ(EndingCutScene_PicturesShown(Conductor), 4);
    RunConductor(0x100);
    CHECK(!ending_controls_locked);
    RunConductor(4);
    CHECK(ending_controls_locked);
    CHECK(player->code == sst_object_codes[ObjId_02]);          // (Tails alone is the player: his own code, and his tails)
    CHECK(sst[2].code == sst_object_codes[ObjId_05]);
    Tails_UnbindPlayer();
    player->code = NULL;
    sst[2].code = NULL;
    CHECK_EQ(Changers(PalChange_PhotosIn), 0);
}

static Sst *Make(SstCode code, uint32_t seed) {
    Reset(0, 0);
    memset(Changer, 0, sizeof(*Changer));
    random_seed.v = seed;
    Sst *o = Sst_SpawnCode(code, 0, 0);
    o->routine = 0;
    return o;
}

static void EndingScenery_TheCloudsRiseFromTheBottomEdgeAndGoWhenAboveTheScreen(void) {
    const uint32_t kept = random_seed.v;
    ending_plane_arrived = false;
    Sst *c = Make(Obj_EndingClouds, 0x12345678);
    c->code(c);
    CHECK_EQ(c->y_pos.f.u, 0x100);
    CHECK(c->x_pos.f.u >= 0 && c->x_pos.f.u <= 0x1FF);
    CHECK(c->mapping_frame <= 2);
    CHECK(c->y_vel < 0);
    const int16_t y0 = c->y_pos.f.u;
    c->code(c);
    CHECK(c->y_pos.f.u < y0);
    for (int i = 0; i < 400 && c->code != NULL; i++)
        c->code(c);
    CHECK(c->code == NULL);                                         // (gone off the top)
    random_seed.v = kept;
}

static void EndingScenery_TheCloudsTurnLeftAtTheSpeedTheyRoseWhenThePlaneHasArrived(void) {
    const uint32_t kept = random_seed.v;
    ending_plane_arrived = false;
    Sst *c = Make(Obj_EndingClouds, 0x2468ACE0);
    c->code(c);
    c->code(c);
    const int16_t rising = c->y_vel;
    CHECK(rising < 0);
    ending_plane_arrived = true;
    c->code(c);
    CHECK_EQ(c->x_vel, rising);
    CHECK_EQ(c->y_vel, 0);
    for (int i = 0; i < 2000 && c->code != NULL; i++)
        c->code(c);
    CHECK(c->code == NULL);                                         // (gone past the left edge)
    // one made after the plane has come starts at the right, at a height of 0 to 
    Sst *d = Make(Obj_EndingClouds, 0x2468ACE0);
    d->code(d);
    CHECK_EQ(d->x_pos.f.u, 0x150);
    CHECK(d->y_pos.f.u >= 0 && d->y_pos.f.u <= 0xFF);
    ending_plane_arrived = false;
    random_seed.v = kept;
}

static void EndingScenery_ABirdFliesInHoversAndLeavesToTheLeft(void) {
    const uint32_t kept = random_seed.v;
    Sst *b = Make(Obj_EndingBird, 0x0F0F1234);
    b->code(b);
    CHECK(b->x_pos.f.u >= -0xA0 && b->x_pos.f.u < -0xA0 + 0x80);
    CHECK(b->y_pos.f.u >= 8 && b->y_pos.f.u <= 8 + 0xFF);
    CHECK_EQ(b->x_vel, 0x100);
    CHECK(b->y_vel == 0x20 || b->y_vel == -0x20);
    for (int i = 0; i < 0xC0; i++)
        b->code(b);
    CHECK_EQ(b->x_vel, 0x100);                                      // (still flying in)
    b->code(b);
    CHECK_EQ(b->x_vel, 0);                                          // (hovering)
    for (int i = 0; i < 0x181; i++) // (the counter goes from $180 to below 0)
        b->code(b);
    CHECK_EQ(b->x_vel, -0x100);                                     // (leaving)
    for (int i = 0; i < 0xC1 && b->code != NULL; i++)
        b->code(b);
    CHECK(b->code == NULL);
    random_seed.v = kept;
}

static void EndingScenery_TheBirdsFlapEverySixFrames(void) {
    const uint32_t kept = random_seed.v;
    Sst *b = Make(Obj_EndingBird, 0x0F0F1234);
    b->code(b);
    const uint8_t f0 = b->mapping_frame;
    for (int i = 0; i < 6; i++)
        b->code(b);
    CHECK(b->mapping_frame != f0);
    CHECK(b->mapping_frame <= 1);
    random_seed.v = kept;
}

static void EndingPlane_TheHelixFollowsThePlanesScrollAndTurnsThroughTwoFrames(void) {
    Sst *h = Make(Obj_EndingHelix, 0);
    ending_hscroll = -10;
    ending_vscroll = 5;
    h->code(h);                         // (the set-up)
    h->code(h);
    CHECK_EQ(h->x_pos.f.u, 0x10F - 10);
    CHECK_EQ(h->y_pos.f.u, 0x15E - 5);
    bool seen5 = false, seen6 = false;
    for (int i = 0; i < 8; i++) {
        h->code(h);
        seen5 |= h->mapping_frame == 5;
        seen6 |= h->mapping_frame == 6;
    }
    CHECK(seen5 && seen6);
    ending_hscroll = ending_vscroll = 0;
}

static void EndingPlane_SonicJumpsOffInTwoStepsOnceThePlaneStands(void) {
    ending_routine = EndingRun_Sonic;
    ending_plane_stands = false;
    Sst *j = Make(Obj_EndingJump, 0);
    j->code(j);
    CHECK_EQ(j->mapping_frame, 0xC);
    ending_hscroll = 7;
    j->code(j);
    CHECK_EQ(j->x_pos.f.u, 0xE8 + 7);                // (it goes with the plane)
    ending_hscroll = 0;
    ending_plane_stands = true;
    j->code(j);
    j->code(j);                                      // (the first step at once)
    CHECK_EQ(j->mapping_frame, 0xD);
    const int16_t x1 = j->x_pos.f.u, y1 = j->y_pos.f.u;
    for (int i = 0; i < 4; i++)
        j->code(j);
    CHECK_EQ(j->mapping_frame, 0xD);                 // (four frames between)
    j->code(j);
    CHECK_EQ(j->mapping_frame, 0xE);
    CHECK_EQ(j->x_pos.f.u, x1 - 0x44);
    CHECK_EQ(j->y_pos.f.u, y1 - 0x38);
    for (int i = 0; i < 6; i++)
        j->code(j);
    CHECK_EQ(j->routine, 6);
    ending_plane_stands = false;
}

static void EndingPlane_TailsHasHisFrameAndSuperSonicJumpsFarther(void) {
    ending_routine = EndingRun_Tails;
    Sst *t = Make(Obj_EndingJump, 0);
    t->code(t);
    CHECK_EQ(t->mapping_frame, 0xF);
    CHECK_EQ(((t->art_tile >> 13) & 3), 1);          // (palette line 1)
    ending_routine = EndingRun_SuperSonic;
    ending_plane_stands = true;
    Sst *s = Make(Obj_EndingJump, 0);
    s->code(s);
    s->code(s);
    s->code(s);
    const int16_t x1 = s->x_pos.f.u;
    for (int i = 0; i < 5; i++)
        s->code(s);
    CHECK_EQ(s->x_pos.f.u, x1 - 0x50);
    ending_plane_stands = false;
    ending_routine = EndingRun_Sonic;
}

static int Count(SstCode code) {
    int n = 0;
    for (int i = 0; i < SST_COUNT; i++)
        n += sst[i].code == code;
    return n;
}

static void ResetRescue(uint16_t run) {
    ending_routine = run;
    ending_plane_arrived = ending_plane_stands = false;
    ending_hscroll = ending_vscroll = 0;
    super_sonic_flag = false;
    player->code = NULL;
}

static void EndingRescue_ThePlaneFliesInToA0AndTheCloudsTurn(void) {
    const uint32_t kept = random_seed.v;
    Make(Obj_EndingRescue, 0x13572468);
    ResetRescue(EndingRun_Sonic);
    Sst *p = Make(Obj_EndingRescue, 0x13572468);
    p->code(p);
    CHECK_EQ(p->x_pos.f.u, -0x10);
    CHECK_EQ(p->y_pos.f.u, 0xC0);
    int frames = 0;
    while (!ending_plane_arrived && frames < 500) {
        RunConductor(1);
        frames++;
    }
    CHECK(ending_plane_arrived);
    CHECK_EQ(p->x_pos.f.u, 0xA0);                    // (it stops where it is told to)
    CHECK_EQ(p->x_vel, 0);
    CHECK_EQ(p->y_vel, 0);
    random_seed.v = kept;
}

static void EndingRescue_TheCharacterSitsInTheCockpitAndTheBirdsComeWhileItWaits(void) {
    const uint32_t kept = random_seed.v;
    ResetRescue(EndingRun_Sonic);
    Sst *p = Make(Obj_EndingRescue, 0x13572468);
    ResetRescue(EndingRun_Sonic);
    p->code(p);
    for (int i = 0; i < 400; i++)
        RunConductor(1);
    CHECK_EQ(player->x_pos.f.u, p->x_pos.f.u);
    CHECK_EQ(player->y_pos.f.u, p->y_pos.f.u - 0x1C);
    CHECK_EQ(player->anim, SonAnimId_Wait);
    const int birds = Count(Obj_EndingBird);
    CHECK(birds >= 1 && birds <= 0x14);
    random_seed.v = kept;
}

static void EndingRescue_AfterTheWaitTheFramesFlyOffThenThePlaneIsShakenIntoView(void) {
    const uint32_t kept = random_seed.v;
    ResetRescue(EndingRun_Sonic);
    Sst *p = Make(Obj_EndingRescue, 0x13572468);
    ResetRescue(EndingRun_Sonic);
    p->code(p);
    int frames = 0;
    while (p->routine_secondary < 4 && frames < 3000) {
        RunConductor(1);
        frames++;
    }
    CHECK_EQ(p->routine_secondary, 4);
    CHECK_EQ(frames, 0xB0 + 1 + 0x481);               // ($B0 steps to x $A0, the one that sees it, then the wait of $480 and the one after it)
    CHECK_EQ(p->mapping_frame, 7);
    CHECK_EQ(p->x_pos.f.u, 0xA0 - 0x14);
    CHECK_EQ(p->y_pos.f.u, 0xC0 - 88 + 0x14);          // (it rose half a pixel a frame for $B0 frames, and goes $14 down with the frame)
    while (!ending_plane_stands && frames < 6000) {
        RunConductor(1);
        frames++;
    }
    CHECK(ending_plane_stands);
    CHECK_EQ(ending_hscroll, -(0x3A + 0xC + 8 + 4 + 2 + 1 + 1));
    CHECK_EQ(ending_vscroll, 0x88 + 0x22 + 0x10 + 8 + 4 + 2 + 2);
    CHECK_EQ(Count(Obj_EndingHelix), 1);              // (the plane's helixes and the jump-off sprites were made)
    CHECK_EQ(Count(Obj_EndingJump), 1);
    CHECK_EQ(player->x_pos.f.u, 0x200);               // (the character is out of the picture: he is in the frames)
    random_seed.v = kept;
}

static void Credits_TheTextIsEncodedInTheFontsTwoTileLetters(void) {
    uint8_t t[32];
    CHECK_EQ(S2Credits_Encode("SONIC", t, 32), 10);
    static const uint8_t sonic[10] = { 0x25, 0x26, 0x1D, 0x1E, 0x1B, 0x1C, 0x12, 0x3D, 6, 7 };
    CHECK(memcmp(t, sonic, 10) == 0);                           // (the I's second tile is the narrow one)
    CHECK_EQ(S2Credits_Encode("2 S.O", t, 32), 8);
    static const uint8_t two[8] = { 0x35, 0x36, 0, 0x25, 0x26, 0x3A, 0x1D, 0x1E };
    CHECK(memcmp(t, two, 8) == 0);                              // (a 2 is two tiles, a space one, the dot one)
    CHECK_EQ(S2Credits_Encode("(YU2)", t, 32), 8);
    CHECK_EQ(t[0], 0x37);
    CHECK_EQ(t[7], 0x38);
}

static void Credits_TheScreensFitOnThePictureAndTheHybridTakesAsLong(void) {
    CHECK_EQ(credits_screens[0].lines[0].text[0], 'S');       // (SONIC 2, CAST OF CHARACTERS)
    CHECK_EQ(credits_screens[0].count, 3);
    CHECK_EQ(CREDITS_SCREEN_COUNT, 23);
    CHECK((0x18E + 1 + 0x2C) * 21 - (CREDITS_HOLD_FRAMES + 0x2C) * CREDITS_SCREEN_COUNT < 40); // (the whole takes about as long as the final's)
    CHECK_EQ(credits_screens[CREDITS_SCREEN_COUNT - 1].count, 3); // (PRESENTED BY SEGA: still the last)
    bool user = false, claude = false;
    for (int s = 0; s < CREDITS_SCREEN_COUNT; s++)
        for (int i = 0; i < credits_screens[s].count; i++) {
            user |= strcmp(credits_screens[s].lines[i].text, "MARK  TOMAN") == 0;
            claude |= strcmp(credits_screens[s].lines[i].text, "CLAUDE") == 0;
        }
    CHECK(user && claude);                                       // (the hybrid: the remake's own two screens)
    for (int s = 0; s < CREDITS_SCREEN_COUNT; s++)
        for (int i = 0; i < credits_screens[s].count; i++) {
            const CreditsLine *l = &credits_screens[s].lines[i];
            uint8_t t[80];
            const int n = S2Credits_Encode(l->text, t, 80);
            CHECK(l->column + n <= 40);                         // (not past the picture's edge)
            CHECK(l->row < 28);
        }
}

void RegisterEndingTests(void) {
    RUN_TEST(Credits_TheTextIsEncodedInTheFontsTwoTileLetters);
    RUN_TEST(Credits_TheScreensFitOnThePictureAndTheHybridTakesAsLong);
    RUN_TEST(EndingRescue_ThePlaneFliesInToA0AndTheCloudsTurn);
    RUN_TEST(EndingRescue_TheCharacterSitsInTheCockpitAndTheBirdsComeWhileItWaits);
    RUN_TEST(EndingRescue_AfterTheWaitTheFramesFlyOffThenThePlaneIsShakenIntoView);
    RUN_TEST(EndingPlane_TheHelixFollowsThePlanesScrollAndTurnsThroughTwoFrames);
    RUN_TEST(EndingPlane_SonicJumpsOffInTwoStepsOnceThePlaneStands);
    RUN_TEST(EndingPlane_TailsHasHisFrameAndSuperSonicJumpsFarther);
    RUN_TEST(EndingScenery_TheCloudsRiseFromTheBottomEdgeAndGoWhenAboveTheScreen);
    RUN_TEST(EndingScenery_TheCloudsTurnLeftAtTheSpeedTheyRoseWhenThePlaneHasArrived);
    RUN_TEST(EndingScenery_ABirdFliesInHoversAndLeavesToTheLeft);
    RUN_TEST(EndingScenery_TheBirdsFlapEverySixFrames);
    RUN_TEST(EndingCutScene_TheFirstPictureComesAfterSixtyOneFramesWait);
    RUN_TEST(EndingCutScene_EachPictureFadesInAndOutAndTheFourthEndsThePictures);
    RUN_TEST(EndingCutScene_TailsAloneHasNoPicturesAndWaitsLonger);
    RUN_TEST(PaletteChanger_PhotosFadeDownFromWhiteToTheirColoursAndGoWhenDone);
    RUN_TEST(PaletteChanger_PhotosOutGoUpToWhite);
    RUN_TEST(PaletteChanger_TheEmblemComesUpFromBlackOneChannelAtATime);
}
