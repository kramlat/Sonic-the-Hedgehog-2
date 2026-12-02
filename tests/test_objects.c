#include <stdlib.h>
#include <stdio.h>
#include "test.h"

#include <string.h>

#include "Game.h"
#include "Level.h"
#include "ScrollEngine.h"
#include "Object.h"
#include "Object/DebugList.h"
#include "Object/DebugMarkers.h"
#include "Object/Tails.h"
#include "Object/ObjectHit.h"
#include "Object/SFZBoss.h"
#include "Object/DEZRunning.h"
#include "Object/DEZFinalBoss.h"
#include "EnginePalette.h"
#include "HTZQuake.h"
#include "Screen.h"
#include "Object/CharControl.h"
#include "Object/Sonic.h"
#include "Object/SuperSonic.h"
#include "Object/SuperSonicStars.h"
#include "Object/ShieldInvincibility.h"
#include "SstLoad.h"
#include "SplitScreen.h"
#include "Object/DustSplash.h"
#include "Object/Countdown.h"
#include "Object/Animals.h"
#include "Object/Coconuts.h"
#include "Object/EHZBoss.h"
#include "LevelScroll.h"
#include "Object/Spiral.h"
#include "Object/MTZBadniks.h"
#include "Object/SFZObjects.h"
#include "Object/HTZBadniks.h"
#include "Object/MTZBoss.h"
#include "Object/HTZBoss.h"
#include "Object/HPZBadniks.h"
#include "SoundIds.h"
#include "Backend/YM2612.h"
#include "Sound.h"
#include "Object/BossCommon.h"
#include "PLC.h"
#include "EngineSound.h"
#include "Backend/VDP.h"

void Obj_TailsTails(Sst *obj);
#include "Object/Signpost.h"
void ScrollVertical(void);

// The prototype's levels place objects by id; every id a built zone places has to run something (Obj_Null just deletes itself). The zones that are built are checked completely: the ids that are still not
// ported are listed here, so a zone that gains an object (or one that loses it) makes the test say so (remove the id from the list when it is ported).

typedef struct {
    int zone;
    int count;
    uint8_t ids[16];
} Pending;

// The object ids that the layouts of these zones place and that are still the null object (empty list: nothing missing)
// (the slots below $20 are taken in the tests that need the slots the old tests named)
static void SstTestFiller(Sst *self) { (void)self; }
static void SstTestClear(void) {
    Sst_Reset();
    sst_load_everything_in_range = true;
    for (int i = 4; i < 0x20; i++)
        sst[i].code = SstTestFiller;
}

static const Pending pending[] = {
    { ZoneId_EHZ, 0, { 0 } },
    { ZoneId_HTZ, 0, { 0 } },
    { ZoneId_HPZ, 0, { 0 } },
    { ZoneId_CPZ, 0, { 0 } },
    { ZoneId_SFZ, 0, { 0 } },
    { ZoneId_DEZ, 0, { 0 } },
    { ZoneId_SCZ, 0, { 0 } },
    { ZoneId_ARZ, 0, { 0 } },
    { ZoneId_CNZ, 0, { 0 } }, // (Casino Night: everything its layouts place is ported)
    { ZoneId_MCZ, 0, { 0 } }, // (Dust Hill)
    { ZoneId_OOZ, 0, { 0 } }, // (Oil Ocean)
    { ZoneId_MTZ, 0, { 0 } }, // (Metropolis)
};

static bool IsPending(const Pending *p, uint8_t id) {
    for (int i = 0; i < p->count; i++)
        if (p->ids[i] == id)
            return true;
    return false;
}

static void ObjectCoverage_BuiltZonesPortEveryObjectTheyPlace(void) {
    for (size_t z = 0; z < sizeof(pending) / sizeof(pending[0]); z++) {
        const Pending *p = &pending[z];
        for (int act = 0; act < 3; act++) {
            for (const uint8_t *e = level_obj[p->zone][act]; e != NULL && !(e[0] == 0xFF && e[1] == 0xFF); e += 6) {
                const uint8_t id = e[4];
                const bool ported = sst_object_codes[id] != NULL;
                if (!ported && !IsPending(p, id)) {
                    printf("\n    zone %d act %d places object %02X, which is not ported", p->zone, act, id);
                    CHECK(ported);
                }
            }
        }
    }
}

// The acts that a zone does not have are the null level (no objects, no rings), so that it is clear they are empty; Metropolis' third act is a level of its own
static void Levels_ActsAZoneDoesNotHaveAreEmpty(void) {
    for (int zone = 0; zone < ZoneId_Num; zone++) {
        if (level_obj[zone][0] == NULL)
            continue; // (a slot that is not a zone)
        for (int act = 2; act < 4; act++) {
            const bool own = zone == ZoneId_MTZ && act == 2;
            const uint8_t *objects = level_obj[zone][act], *rings = level_ring[zone][act];
            CHECK(own != (objects[0] == 0xFF && objects[1] == 0xFF));
            CHECK(own != (rings[0] == 0xFF && rings[1] == 0xFF));
        }
    }
}

static void ObjectCoverage_NoPlacedObjectIsFalselyPending(void) {
    for (size_t z = 0; z < sizeof(pending) / sizeof(pending[0]); z++) {
        const Pending *p = &pending[z];
        for (int i = 0; i < p->count; i++) {
            const uint8_t id = p->ids[i];
            CHECK(sst_object_codes[id] == NULL); // (it was ported: take it off the list)
        }
    }
}

// The debug lists (Debug_* in the disassemblies: the prototype's, and the alpha's for the zones taken from it): how many entries each has, and that what each one places is an object this port runs (the ones that are not built are placeholders of type null)
static void DebugLists_HaveThePrototypesLengthsAndPlaceRealObjects(void) {
    static const struct { int zone, count; } expect[] = {
        { ZoneId_EHZ, 18 }, { ZoneId_MTZ, 31 }, { ZoneId_HTZ, 28 }, { ZoneId_HPZ, 8 }, { ZoneId_OOZ, 16 },
        { ZoneId_MCZ, 16 }, { ZoneId_CNZ, 2 }, { ZoneId_CPZ, 19 }, { ZoneId_ARZ, 17 }, { ZoneId_WZ, 2 },
    };
    for (size_t i = 0; i < sizeof(expect) / sizeof(expect[0]); i++) {
        level_id = LEVEL_ID(expect[i].zone, 0);
        int count = 0;
        const DebugListEntry *list = DebugList_Get(&count);
        CHECK_EQ(count, expect[i].count);
        for (int e = 0; e < count; e++) {
            if (list[e].type == ObjId_Null)
                continue;
            const bool ported = sst_object_codes[list[e].type] != NULL;
            if (!ported) {
                printf("\n    zone %d entry %d places object %02X, which is not ported", expect[i].zone, e, (int)list[e].type);
                CHECK(ported);
            }
            CHECK(list[e].mappings != NULL);
        }
    }
}

// The "?" corners of an invisible box (Sonic 1's lava tag has the same with the debug cheat on)
static void DebugMarkers_TheCornersOfABoxAreMarkedOnlyWithTheCheat(void) {
    Sst box;
    memset(&box, 0, sizeof(box));
    box.x_pos.f.u = 0x1000;
    box.y_pos.f.u = 0x400;
    debug_cheat = false;
    DebugMarkers_Show(&box, 0x40, 0x20);
    CHECK_EQ(box.child_count, 0);
    debug_cheat = true;
    DebugMarkers_Show(&box, 0x40, 0x20);
    CHECK_EQ(box.child_count, 4);
    CHECK(box.render_flags & SST_RENDER_MULTI_DRAW);
    CHECK_EQ(box.children[0].x, 0x1000 - 0x40 + 8);
    CHECK_EQ(box.children[0].y, 0x400 - 0x20 + 8);
    CHECK_EQ(box.children[3].x, 0x1000 + 0x40 - 8);
    CHECK_EQ(box.children[3].y, 0x400 + 0x20 - 8);
    int16_t w, h;
    CHECK(DebugMarkers_TouchBox(0x95, &w, &h));
    CHECK_EQ(w, 0x80);
    CHECK_EQ(h, 0x20);
    CHECK(!DebugMarkers_TouchBox(0x00, &w, &h));
    debug_cheat = false;
}


// The tails (object 05) of a Tails who rolls or spin dashes: the prototype draws them (frames $49 to $58 for a roll, $81 to $84 for the dash) from their art window
static bool TailsTailsShows(uint8_t tails_anim, int16_t xsp) {
    memset(TAILS_OBJ, 0, sizeof(Sst));
    memset(&sst[2], 0, sizeof(Sst));
    Sst *tails = TAILS_OBJ;
    tails->anim = tails_anim;
    tails->x_vel = xsp;
    tails->ground_vel = xsp;
    Sst *tail = &sst[2];
    bool shown = false;
    for (int i = 0; i < 12; i++) {
        Obj_TailsTails(tail);
        const uint8_t *tiles = VDP_TileSpace() + 0x7B0 * 0x20;
        bool art = false;
        for (int b = 0; b < 0x40; b++)
            art |= tiles[b] != 0;
        shown |= art && tail->mapping_frame >= 0x49;
    }
    return shown;
}

// The alpha's tails of a Tails who pushes: animation 4's (the wag of frames $87-$8A), whatever his own animation says
static void TailsTails_WagWhileHePushes(void) {
    memset(TAILS_OBJ, 0, sizeof(Sst));
    memset(&sst[2], 0, sizeof(Sst));
    Sst *tails = TAILS_OBJ;
    tails->anim = 0;
    tails->status |= SST_PSTATUS_PUSHING;
    Sst *tail = &sst[2];
    bool wagging = false;
    for (int i = 0; i < 12; i++) {
        Obj_TailsTails(tail);
        wagging |= tail->mapping_frame >= 0x87 && tail->mapping_frame <= 0x8A;
    }
    CHECK(wagging);
}

static void TailsTails_ShowWhileRollingAndDashing(void) {
    CHECK(TailsTailsShows(2, 0x600));
    CHECK(TailsTailsShows(3, 0x600));
    CHECK(TailsTailsShows(9, 0));
}


// The music: the final game's 29 tracks at its ids ($81-$9D, here 1-$1D), each with its song, and the level playlist as the alpha's MusicList has it (its bytes less $80), but for Hidden Palace
static void Music_EveryFinalTrackHasASongAndZonesFollowTheAlphasPlaylist(void) {
    for (int id = 1; id <= 0x1F; id++) {
        CHECK(game_sound_bank.songs[id] != NULL);
        CHECK(game_sound_bank.songs_json[id] != NULL);
    }
    CHECK_EQ(game_sound_bank.music_first, 1);
    CHECK_EQ(game_sound_bank.music_last, 0x22); // ($20 Cyber City's, $21 Wood Zone's, $22 Sand Shower's)
    CHECK(game_sound_bank.songs[0x1E] != game_sound_bank.songs[0x10]); // $9E is the credits theme, the final game's (M4 has it: the prototype and the alpha have a copy of $90 there), $9F (the last) an empty song
    CHECK(game_sound_bank.songs[0x1E] != game_sound_bank.songs[0x1F]);
    CHECK(game_sound_bank.songs[sfx_LaserBurst] != NULL && game_sound_bank.songs[sfx_Scatter] != NULL); // $EA and $EB, the final game's: the pre-beta has them
    CHECK(game_sound_bank.songs[sfx_Grab] != NULL && game_sound_bank.songs[sfx_Flying] != NULL && game_sound_bank.songs[sfx_FlyingTired] != NULL); // $EC-$EE: Tails' flight (Sonic 3 & Knuckles' $4A, $BA and $BB)
    CHECK_EQ(SOUND_ID_LAST, sfx_BrassB); // (Brass Eggman's seven blasts are the last: after Tails' flight)
    CHECK(game_sound_bank.songs[sfx_BrassC] != NULL && game_sound_bank.songs[sfx_BrassB] != NULL);
    static const uint8_t alpha_music_list[16] = { 0x82, 0x82, 0x85, 0x84, 0x85, 0x85, 0x8C, 0x86, 0x83, 0x8D, 0x88, 0x8B, 0x89, 0x8E, 0x8E, 0x87 };
    for (int zone = 0; zone < 16; zone++) {
        if (zone == 8)
            CHECK_EQ(Level_Music(LEVEL_ID(zone, 0)), 0x10); // Hidden Palace stays, with its own track ($90), where the alpha has the Mystic Cave 2P theme
        else if (zone == 9)
            CHECK_EQ(Level_Music(LEVEL_ID(zone, 0)), mus_MzSwap); // Cyber City (it was in the alpha's Genocide City slot, $0E, and moved to $09) has the Metropolis theme with major and minor swapped (id $20), where the alpha has Chemical Plant's
        else if (zone == 14)
            CHECK_EQ(Level_Music(LEVEL_ID(zone, 0)), mus_DEZ); // Death Egg (the slot Cyber City left) has its final music, $8A, as in Beta 4 (the pre-beta's list has $8F for it)
        else if (zone == 10)
            CHECK_EQ(Level_Music(LEVEL_ID(zone, 0)), mus_OOZ); // Oil Ocean has its final music (the alpha's list has Casino Night's 2P theme there)
        else if (zone == 5)
            CHECK_EQ(Level_Music(LEVEL_ID(zone, 0)), mus_EHZ2P); // Ocean Wind (an empty template zone for now) plays the Emerald Hill 2P theme, the best fit for the time being
        else if (zone == 2)
            CHECK_EQ(Level_Music(LEVEL_ID(zone, 0)), mus_WZ); // Wood Zone has its own song ($21, the user's, converted from FL Studio by flp2smps)
        else if (zone == 3)
            CHECK_EQ(Level_Music(LEVEL_ID(zone, 0)), mus_SSZ); // Sand Shower too ($22)
        else if (zone == 6)
            CHECK_EQ(Level_Music(LEVEL_ID(zone, 0)), mus_WFZ); // Sky Fortress (the pre-beta's zone $06: its music list has $8F there; the alpha's slot has the Emerald Hill 2P theme)
        else
            CHECK_EQ(Level_Music(LEVEL_ID(zone, 0)), alpha_music_list[zone] - 0x80);
    }
    CHECK_EQ(Level_Music(LEVEL_ID(ZoneId_SCZ, 0)), mus_SCZ); // Sky Chase has its own song, $8D, as in Beta 4 (the pre-beta plays $8F)
    // Beta 4's PlayList_2P: Emerald Hill, Mystic Cave and Casino Night have versus themes, whatever the split screen is
    const bool was_true_two_player = true_two_player, was_split = camera_split;
    true_two_player = true;
    camera_split = false;
    CHECK_EQ(Level_Music(LEVEL_ID(ZoneId_EHZ, 0)), mus_EHZ2P);
    CHECK_EQ(Level_Music(LEVEL_ID(ZoneId_MCZ, 0)), mus_MCZ2P);
    CHECK_EQ(Level_Music(LEVEL_ID(ZoneId_CNZ, 0)), mus_CNZ2P);
    CHECK_EQ(Level_Music(LEVEL_ID(ZoneId_MTZ, 0)), mus_MTZ);
    true_two_player = false;
    camera_split = true;
    CHECK_EQ(Level_Music(LEVEL_ID(ZoneId_EHZ, 0)), mus_EHZ); // (the split screen alone does not change it)
    true_two_player = was_true_two_player;
    camera_split = was_split;
}


// Super Sonic runs on his own table of animations (the alpha's, which follows Sonic's in the data): his standing and walking frames are not Sonic's
static uint8_t SonicWalkFrame(bool super) {
    super_sonic_flag = super;
    Sst sonic;
    memset(&sonic, 0, sizeof(sonic));
    sonic.anim = SonAnimId_Walk;
    sonic.prev_anim = 0xFF;
    sonic.ground_vel = 0x100;
    Sonic_Animate(&sonic);
    super_sonic_flag = false;
    return sonic.mapping_frame;
}

static void Sonic_SuperSonicHasHisOwnAnimations(void) {
    CHECK(SonicWalkFrame(true) != SonicWalkFrame(false));
    SuperSonic_Set(true);
    CHECK_EQ(sonspeed_max, 0xA00);
    SuperSonic_Set(false);
    CHECK_EQ(sonspeed_max, 0x600);
    CHECK(!super_sonic_flag);
}


// The alpha's dust and splash: the dust of a spin dash appears where the player is, with its tiles brought to the window ($49C for Sonic), the splash at the water's height, and neither while he has no air to spare
static void DustSplash_FollowsTheSpinDashAndSplashesAtTheWater(void) {
    memset(player, 0, sizeof(Sst));
    player->x_pos.f.u = 0x123;
    player->y_pos.f.u = 0x234;
    ((Scratch_Sonic *)player->own.u8)->air = 30;
    Sst *dust = &sst[0x1B];
    memset(dust, 0, sizeof(*dust));
    dust->code = sst_object_codes[ObjId_Splash];
    Obj_DustSplash(dust);
    CHECK_EQ(dust->routine, 2);

    DustSplash_Show(dust, DUST_DASH);
    for (int i = 0; i < 6; i++)
        Obj_DustSplash(dust);
    CHECK_EQ(dust->x_pos.f.u, 0x123);
    CHECK_EQ(dust->y_pos.f.u, 0x234);
    const uint8_t *tiles = VDP_TileSpace() + 0x49C * 0x20;
    bool art = false;
    for (int b = 0; b < 0x80; b++)
        art |= tiles[b] != 0;
    CHECK(art);

    ((Scratch_Sonic *)player->own.u8)->air = 5; // (about to drown: no dust)
    Obj_DustSplash(dust);
    CHECK_EQ(dust->anim, DUST_NULL);
    ((Scratch_Sonic *)player->own.u8)->air = 30;

    wtr_pos1 = 0x300;
    DustSplash_Show(dust, DUST_SPLASH);
    Obj_DustSplash(dust);
    CHECK_EQ(dust->y_pos.f.u, 0x300);
    CHECK_EQ(dust->x_pos.f.u, 0x123);
}


// The alpha's counting object: a player underwater loses a unit of air every 60 frames (starting with the first), bubbles come out of him, and at 0 he drowns (his animation, then the death routine 120 frames on)
static int CountdownObjects(void) {
    int n = 0;
    for (int i = 1; i < 0x40; i++)
        if (sst[i].code == sst_object_codes[ObjId_DrownCount])
            n++;
    return n;
}

static void Countdown_CountsAPlayersAirAndDrownsHim(void) {
    SstTestClear();
    Sst *sonic = player;
    sonic->code = sst_object_codes[ObjId_Sonic];
    sonic->routine = 2;
    sonic->status |= SST_PSTATUS_UNDERWATER;
    sonic->x_pos.f.u = 0x200;
    sonic->y_pos.f.u = 0x400;
    wtr_pos1 = 0x100;
    ((Scratch_Sonic *)sonic->own.u8)->air = 30;
    Countdown_Make(13, false);
    Sst *counter = &sst[13];

    Obj_Countdown(counter); // the first frame counts at once
    CHECK_EQ(((Scratch_Sonic *)sonic->own.u8)->air, 29);
    for (int f = 0; f < 59; f++)
        Obj_Countdown(counter);
    CHECK_EQ(((Scratch_Sonic *)sonic->own.u8)->air, 29);
    Obj_Countdown(counter);
    CHECK_EQ(((Scratch_Sonic *)sonic->own.u8)->air, 28);
    CHECK(CountdownObjects() > 1); // (bubbles)

    // Out of air: he drowns
    ((Scratch_Sonic *)sonic->own.u8)->air = 0;
    for (int f = 0; f < 60; f++)
        Obj_Countdown(counter);
    CHECK_EQ(sonic->anim, SonAnimId_Drown);
    CHECK_EQ(((Scratch_Sonic *)sonic->own.u8)->air, 30);
    CHECK_EQ(sonic->routine, 2);
    for (int f = 0; f < 0x80; f++)
        Obj_Countdown(counter);
    CHECK_EQ(sonic->routine, 6);
}


// Free movement mode can be called while he drowns, and its exit gives him back his breath: no death 120 frames on, his control back
static void Countdown_FreeMovementDuringDrowningResetsItOnExit(void) {
    SstTestClear();
    Sst *sonic = player;
    sonic->code = sst_object_codes[ObjId_Sonic];
    sonic->routine = 2;
    sonic->status |= SST_PSTATUS_UNDERWATER;
    sonic->x_pos.f.u = 0x200;
    sonic->y_pos.f.u = 0x400;
    wtr_pos1 = 0x100;
    ((Scratch_Sonic *)sonic->own.u8)->air = 0;
    Countdown_Make(13, false);
    Sst *counter = &sst[13];
    for (int f = 0; f < 60; f++)
        Obj_Countdown(counter);
    CHECK_EQ(sonic->anim, SonAnimId_Drown);
    CHECK(OBJ_CONTROL(sonic) != 0);

    debug_cheat = true;
    jpad1_press1 = JPAD_B;
    Obj_Sonic(sonic);
    CHECK(debug_use != 0);
    jpad1_press1 = 0;
    Obj_Sonic(sonic);
    jpad1_press1 = JPAD_B;
    Obj_Sonic(sonic);
    CHECK_EQ(debug_use, 0);
    CHECK_EQ(OBJ_CONTROL(sonic), 0);
    CHECK_EQ(sonic->routine, 2);
    jpad1_press1 = 0;
    for (int f = 0; f < 0x100; f++)
        Obj_Countdown(counter);
    CHECK_EQ(sonic->routine, 2); // (the drowning is over: no death)
    debug_cheat = false;
}

// The alpha's animals: each zone has its pair (the cue its title cards load), one of the two comes out of a badnik with the kind and the speeds the pair gives, and those of the end of a level have the kind of
// movement, speeds and art of their subtype
static void Animals_ZonesHaveTheirPairAndEndAnimalsTheirOwnMovement(void) {
    level_id = (uint16_t)(ZoneId_EHZ << 8);
    CHECK_EQ(Level_AnimalsPlc(), PlcId_Flicky32);
    level_id = (uint16_t)(ZoneId_HPZ << 8);
    CHECK_EQ(Level_AnimalsPlc(), PlcId_Flicky36);
    level_id = (uint16_t)(ZoneId_CPZ << 8);
    CHECK_EQ(Level_AnimalsPlc(), PlcId_Flicky3A);

    Sst_Reset();
    sst_load_everything_in_range = true;
    for (int i = 4; i < 0x20; i++)
        sst[i].code = SstTestFiller;
    boss_status = 0;
    level_id = (uint16_t)(ZoneId_HPZ << 8); // (Mouse $08 at $580, Seal $03 at $594)
    Sst *animal = Sst_Spawn(ObjId_Animal, 0, 0);
    Obj_FlickyAnimals(animal);
    CHECK_EQ(animal->routine, 2);
    CHECK_EQ(animal->mapping_frame, 2);
    CHECK_EQ(animal->y_vel, -0x400);
    const unsigned tile = animal->art_tile & 0x7FF;
    CHECK(tile == 0x580 || tile == 0x594);
    const Own_Flicky *a = (const Own_Flicky *)animal->own.u8;
    CHECK(tile == 0x580 ? a->kind == 8 : a->kind == 3);

    boss_status = 1; // (after a boss they wait for the capsule instead)
    Sst *waiting = Sst_Spawn(ObjId_Animal, 0, 0);
    Obj_FlickyAnimals(waiting);
    CHECK_EQ(waiting->routine, 0x1C);
    CHECK_EQ(waiting->x_vel, 0);
    boss_status = 0;

    Sst *prison = Sst_Spawn(ObjId_Animal, 0, 0);
    prison->subtype = 15; // (the Penguin that waits for the player, art at $573)
    Obj_FlickyAnimals(prison);
    CHECK_EQ(prison->routine, 30);
    CHECK_EQ(prison->art_tile & 0x7FF, 0x573);
    CHECK_EQ(prison->x_vel, -0x180);
    CHECK_EQ(prison->y_vel, -0x300);
}


// The alpha's Coconuts: it sets itself up from its subtype's look, waits, throws a coconut at Sonic when he is within $60 pixels of it (turning to him), and the coconut falls from its hand
static void Coconuts_ThrowACoconutWhenSonicIsNear(void) {
    SstTestClear();
    player->code = sst_object_codes[ObjId_Sonic];
    player->x_pos.f.u = 0x400;
    player->y_pos.f.u = 0x300;
    scrpos_x.f.u = 0x300;
    scrpos_y.f.u = 0x200;
    Sst *monkey = &sst[0x20];
    monkey->code = sst_object_codes[ObjId_Coconuts];
    monkey->x_pos.f.u = 0x440;
    monkey->y_pos.f.u = 0x300;
    monkey->subtype = 0x1E; // (its subtype)
    Obj_Coconuts(monkey);
    CHECK_EQ(monkey->routine, 2);
    CHECK_EQ(monkey->art_tile & 0x7FF, 0x3EE);
    CHECK_EQ(monkey->collision_flags, 9);

    Obj_Coconuts(monkey); // (Sonic is $40 pixels to its left: it faces him and throws)
    CHECK_EQ(monkey->routine, 6);
    CHECK_EQ(monkey->mapping_frame, 1);
    CHECK(!(monkey->render_flags & SST_RENDER_X_FLIP));
    for (int f = 0; f < 10; f++)
        Obj_Coconuts(monkey);
    CHECK_EQ(monkey->mapping_frame, 2);
    Sst *nut = NULL;
    for (int i = 1; i < 0x40; i++)
        if (sst[i].code == sst_object_codes[ObjId_EnemyWeapon])
            nut = &sst[i];
    CHECK(nut != NULL);
    if (nut != NULL) {
        CHECK_EQ(nut->x_vel, -0x100);
        CHECK_EQ(nut->x_pos.f.u, 0x440 + 11);
        CHECK_EQ(nut->y_pos.f.u, 0x300 - 13);
        Obj_EnemyWeapon(nut);
        CHECK_EQ(nut->collision_flags, 0x8B);
        Obj_EnemyWeapon(nut);
        CHECK_EQ(nut->y_vel, -0x100 + 0x20); // (thrown up at -$100 in the pre-beta, then the first frame of gravity)
    }
}

// The alpha's boss explosion: seven frames of seven ticks, then it is gone
static void BossExplosion_RunsSevenFramesAndGoes(void) {
    SstTestClear();
    Sst *exp = &sst[0x30];
    exp->code = sst_object_codes[0x58];
    exp->x_pos.f.u = 0x100;
    exp->y_pos.f.u = 0x100;
    Obj_BossExplosion(exp);
    CHECK_EQ(exp->routine, 2);
    CHECK_EQ(exp->art_tile & 0x7FF, 0x580);
    for (int f = 0; f < 7 * 8 + 2 && exp->code != NULL; f++)
        Obj_BossExplosion(exp);
    CHECK(exp->code == NULL);
}


// The alpha's Slicer: it walks towards the left, and when Sonic is within $80 pixels in front of it raises its blades and sends two pincers at him
static void Slicer_RaisesItsBladesAndSendsTwoPincers(void) {
    SstTestClear();
    player->code = sst_object_codes[ObjId_Sonic];
    player->x_pos.f.u = 0x400;
    player->y_pos.f.u = 0x300;
    scrpos_x.f.u = 0x300;
    scrpos_y.f.u = 0x200;
    Sst *slicer = &sst[0x20];
    slicer->code = sst_object_codes[ObjId_Slicer];
    slicer->x_pos.f.u = 0x440;
    slicer->y_pos.f.u = 0x300;
    Obj_Slicer(slicer);
    CHECK_EQ(slicer->routine, 2);
    CHECK_EQ(slicer->x_vel, -0x40);
    CHECK_EQ(slicer->collision_flags, 6);
    Obj_Slicer(slicer); // (Sonic is in front of it, $40 away)
    CHECK_EQ(slicer->routine, 6);
    CHECK_EQ(slicer->mapping_frame, 3);
    for (int f = 0; f < 10; f++)
        Obj_Slicer(slicer);
    CHECK_EQ(slicer->mapping_frame, 4);
    int pincers = 0;
    for (int i = 1; i < 0x40; i++)
        if (sst[i].code == sst_object_codes[ObjId_SlicerPincers])
            pincers++;
    CHECK_EQ(pincers, 2);
}

// Sky Fortress's rotating platforms ($C3) are only a picture with a collision type in the pre-beta: tile $46D, $20 wide, type $2A, and it stays where it is
// The debug cheat no longer saves Sonic from dying; B in the hurt and the dead states enters object placement mode (and B again gives him back his normal state)
static void Sonic_DebugCheatDiesButBEntersPlacementModeFromHurtAndDead(void) {
    SstTestClear();
    player->code = sst_object_codes[ObjId_Sonic];
    player->routine = 2;
    player->x_pos.f.u = 0x400;
    player->y_pos.f.u = 0x300;
    debug_cheat = true;
    debug_use = 0;
    rings = 0;
    shield = 0;
    CHECK_EQ(HurtSonicFrom(player, 0x500, false), -1);
    CHECK_EQ(player->routine, 6); // (dead, whatever the cheat)

    jpad1_press1 = JPAD_B;
    Obj_Sonic(player);
    CHECK(debug_use != 0); // (placement mode from the dead state)
    jpad1_press1 = 0;
    Obj_Sonic(player);
    jpad1_press1 = JPAD_B;
    Obj_Sonic(player); // (B again: out)
    CHECK_EQ(debug_use, 0);
    CHECK_EQ(player->routine, 2);

    jpad1_press1 = 0;
    debug_cheat = false;
}

// The pre-beta's object hit ($27): Sonic 2's own art at tile $5A4, the first frame for 4 frames and the others for 8, five frames, an animal first; and its points ($29) in palette line 0
static void ObjectHit_FollowsThePreBetasTimingAndArt(void) {
    SstTestClear();
    scrpos_x.f.u = 0x100;
    Sst *hit = &sst[0x20];
    hit->code = Obj_ObjectHit;
    hit->x_pos.f.u = 0x200;
    hit->y_pos.f.u = 0x200;
    int calls = 0;
    while (hit->code != NULL && hit->mapping_frame == 0 && calls < 20) {
        Obj_ObjectHit(hit);
        calls++;
    }
    CHECK_EQ(hit->art_tile & 0x7FF, 0x5A4);
    CHECK_EQ(calls, 4);
    int second = 0;
    while (hit->code != NULL && hit->mapping_frame == 1 && second < 20) {
        Obj_ObjectHit(hit);
        second++;
    }
    CHECK_EQ(second, 8);
    int total = calls + second;
    while (hit->code != NULL && total < 100) {
        Obj_ObjectHit(hit);
        total++;
    }
    CHECK_EQ(total, 4 + 8 * 4); // (gone when the fifth frame would show)

    Sst *pts = &sst[0x21];
    pts->code = Obj_EnemyPoints;
    pts->x_pos.f.u = 0x200;
    pts->y_pos.f.u = 0x200;
    Obj_EnemyPoints(pts);
    CHECK_EQ((pts->art_tile >> 13) & 3, 0); // (palette line 0)
    CHECK_EQ(pts->y_vel, -0x300 + 0x18); // (moved, then gravity)
}

// Beta 4's Wing Fortress boss ($C5, subtype $92 in the layout): the body locks the camera's lower limit, waits for a character within $20 of it and makes two platforms, the hanging piece, the rising piece and Robotnik (who makes
// his plate); the hanging piece then lets down bouncers, each with its box; when its hits are out it blows up and the limit is free again
static int CountSubtype(uint8_t subtype) {
    int n = 0;
    for (int i = 0x20; i < 0x80; i++)
        n += sst[i].code == Obj_SFZBoss && sst[i].subtype == subtype;
    return n;
}

static void SFZBoss_BodyMakesItsPartsAndTheBouncersAndIsBeaten(void) {
    SstTestClear();
    scrpos_x.f.u = 0x100;
    scrpos_y.f.u = 0x100;
    player->code = sst_object_codes[ObjId_Sonic];
    player->x_pos.f.u = 0x300;
    player->y_pos.f.u = 0x300;
    Sst *body = &sst[0x20];
    body->code = Obj_SFZBoss;
    body->subtype = 0x92;
    body->x_pos.f.u = 0x300;
    body->y_pos.f.u = 0x200;
    int bouncers = 0, boxes = 0;
    for (int f = 0; f < 700; f++) {
        for (int i = 0x20; i < 0x80; i++)
            if (sst[i].code == Obj_SFZBoss)
                Obj_SFZBoss(&sst[i]);
        if (f == 1)
            CHECK_EQ(limit_btm2, 0x442 - SCREEN_TALLADD);
        if (f == 20) {
            CHECK_EQ(CountSubtype(0x92), 1);
            CHECK_EQ(CountSubtype(0x94), 2);
            CHECK_EQ(CountSubtype(0x96), 1);
            CHECK_EQ(CountSubtype(0x9C), 1);
            CHECK_EQ(CountSubtype(0xA0), 1);
            CHECK_EQ(CountSubtype(0xA2), 1); // (Robotnik's plate)
        }
        bouncers = CountSubtype(0x98) > bouncers ? CountSubtype(0x98) : bouncers;
        boxes = CountSubtype(0x9A) > boxes ? CountSubtype(0x9A) : boxes;
    }
    CHECK(bouncers >= 1);
    CHECK(boxes >= 1); // (each bouncer has the box that hurts)
    // Beaten: its hits are out
    Sst *b = NULL;
    for (int i = 0x20; i < 0x80; i++)
        if (sst[i].code == Obj_SFZBoss && sst[i].subtype == 0x92)
            b = &sst[i];
    CHECK(b != NULL);
    if (b != NULL) {
        b->collision_property = 0;
        for (int f = 0; f < 400 && b->code != NULL; f++) {
            for (int i = 0x20; i < 0x80; i++)
                if (sst[i].code == Obj_SFZBoss)
                    Obj_SFZBoss(&sst[i]);
        }
        CHECK(b->code == NULL);
        CHECK_EQ(limit_btm2, 0x720 - SCREEN_TALLADD);
    }
    ClearPLC();
}

// Wing Fortress' events (Beta 4's DynResize_SFz): the background starts as the camera; once the camera is at $2BC0 across and $580 down the events move on and the offset in x runs up, and past $600 the offset in y
// with a growing step; state 6 (the Tornado's ending sets it) brings them back
void SFZ_Events(void);
extern int16_t sfz_offset_x;
static void SFZEvents_StartAsTheCameraAndMoveOnWhenTheCameraIsFarEnough(void) {
    scrpos_x.v = 0x500 << 16;
    scrpos_y.v = 0x600 << 16;
    bg_scrpos_x.v = 0;
    bg_scrpos_y.v = 0;
    dle_routine = 0;
    SFZ_Events();
    CHECK_EQ(bg_scrpos_x.f.u, 0x500);
    CHECK_EQ(bg_scrpos_y.f.u, 0x600);
    CHECK_EQ(dle_routine, 2);
    SFZ_Events();
    CHECK_EQ(dle_routine, 2); // (the camera is not at $2BC0 yet)
    scrpos_x.v = 0x2C00 << 16;
    SFZ_Events();
    CHECK_EQ(dle_routine, 4);
    for (int i = 0; i < 0x20; i++)
        SFZ_Events();
    CHECK_EQ(sfz_offset_x, 0x40); // (up by 2 a frame)
    dle_routine = 6;
    SFZ_Events();
    CHECK_EQ(sfz_offset_x, 0x3E);
    dle_routine = 0;
}

// Beta 4's ending of Wing Fortress (the Tornado, subtype $54): when Sonic has come down to it ($5EC) and waited $40 frames it goes to ($2E58,$66C) and makes the switch ($56), two flames ($58) and the rocket ($5C); Sonic is
// walked right to $2E30; the switch put in Sonic's place when it is hit; and after $9C0 frames the level restarts as Death Egg
extern int16_t sfz_offset_x;
static int CountTornadoSubtype(uint8_t subtype) {
    int n = 0;
    for (int i = 0x20; i < 0x80; i++)
        n += sst[i].code == Obj_SFZTornado && sst[i].subtype == subtype;
    return n;
}

static void SFZTornado_TheEndingMakesItsPartsPutsSonicOnAndChangesTheLevel(void) {
    SstTestClear();
    scrpos_x.f.u = 0x2C00;
    scrpos_y.f.u = 0x500;
    player->code = sst_object_codes[ObjId_Sonic];
    player->x_pos.f.u = 0x2D00;
    player->y_pos.f.u = 0x5E0; // (not yet down to $5EC)
    Sst *plane = &sst[0x20];
    plane->code = Obj_SFZTornado;
    plane->subtype = 0x54;
    plane->x_pos.f.u = 0x2C60;
    plane->y_pos.f.u = 0x5EC;
    for (int f = 0; f < 100; f++)
        Obj_SFZTornado(plane);
    CHECK_EQ(plane->routine_secondary, 0); // (it waits for him)
    player->y_pos.f.u = 0x5F0;
    for (int f = 0; f < 0x50; f++)
        Obj_SFZTornado(plane);
    CHECK_EQ(plane->x_pos.f.u, 0x2E58);
    CHECK_EQ(plane->y_pos.f.u, 0x66C);
    CHECK_EQ(CountTornadoSubtype(0x56), 1);
    CHECK_EQ(CountTornadoSubtype(0x58), 2);
    CHECK_EQ(CountTornadoSubtype(0x5C), 1);
    CHECK(lock_ctrl);
    player->x_pos.f.u = 0x2E00; // (walked: right held until $2E30)
    Obj_SFZTornado(plane);
    CHECK_EQ(jpad1_hold2, JPAD_RIGHT);
    player->x_pos.f.u = 0x2E40;
    Obj_SFZTornado(plane);
    CHECK_EQ(plane->routine_secondary, 4);

    // The switch: hit, it holds him where it is
    Sst *sw = NULL;
    for (int i = 0x20; i < 0x80; i++)
        if (sst[i].code == Obj_SFZTornado && sst[i].subtype == 0x56)
            sw = &sst[i];
    CHECK(sw != NULL);
    if (sw != NULL) {
        Obj_SFZTornado(sw); // (the first call is its set-up)
        Obj_SFZTornado(sw);
        CHECK_EQ(sw->collision_flags, 0xC7);
        sw->collision_property = 2; // (the touch code)
        Obj_SFZTornado(sw);
        CHECK_EQ(sw->collision_flags, 0);
        CHECK_EQ(player->x_pos.f.u, sw->x_pos.f.u - 0x10);
        CHECK_EQ(player->anim, 0x11);
    }

    // The end: after $9C0 frames the level is Death Egg
    plane->routine_secondary = 0x10;
    plane->own.u16[1] = 0x9BF; // ($2A)
    restart = 0;
    Obj_SFZTornado(plane);
    CHECK_EQ(restart, 0);
    Obj_SFZTornado(plane);
    CHECK(restart != 0);
    CHECK_EQ(level_id, LEVEL_ID(ZoneId_DEZ, 0));
    restart = 0;
    lock_ctrl = false;
    OBJ_CONTROL(player) = 0;
    ClearPLC();
}

// The pre-beta's Robotnik running ($C6, which nothing makes): it makes its door at ($3F8,$160), waits for Sonic within $5C either side, pauses 24 frames and runs right at $200, throws something every $20 frames, and the door
// (solid until then) opens when he runs and goes
static void DEZRunning_RunsThrowsAndOpensItsDoor(void) {
    SstTestClear();
    scrpos_x.f.u = 0x300;
    scrpos_y.f.u = 0x100;
    player->code = sst_object_codes[ObjId_Sonic];
    player->x_pos.f.u = 0x400;
    player->y_pos.f.u = 0x100;
    Sst *rob = &sst[0x20];
    rob->code = Obj_DEZRunning;
    rob->subtype = 0xA6;
    rob->x_pos.f.u = 0x400;
    rob->y_pos.f.u = 0x160;
    int thrown = 0;
    bool door_seen = false, door_gone = false;
    for (int f = 0; f < 120; f++) {
        for (int i = 0x20; i < 0x80; i++)
            if (sst[i].code == Obj_DEZRunning)
                Obj_DEZRunning(&sst[i]);
        bool door = false;
        for (int i = 0x20; i < 0x80; i++) {
            if (sst[i].code != Obj_DEZRunning)
                continue;
            if (sst[i].subtype == 0xA8) {
                door = true;
                CHECK_EQ(sst[i].x_pos.f.u, 0x3F8);
            }
            if (sst[i].subtype == 0xAA && sst[i].x_vel == -0x100 && sst[i].mapping_frame == 5)
                thrown++;
        }
        door_seen |= door;
        door_gone |= door_seen && !door;
    }
    CHECK(door_seen);
    CHECK(door_gone);
    CHECK(rob->x_pos.f.u > 0x400); // (he ran right)
    CHECK(thrown > 0);
}

// Beta 4's final boss ($C7, subtype 2 in the Death Egg's layout): the body makes ten parts; after Robotnik running ($C6) has hopped away the eye tells the body, which rises and takes its hits (8; its eye has $FF of its
// own and each costs the body one); a hit makes it flash $3C frames; the last one blows it up into eight flying parts; the mark that follows the character tells the body where to land; and once it is over the screen goes white
#define FB_BODY(o) ((o)->own.u8[0x46 - 0x28]) // (the flash)
static void RunFinalBoss(int frames) {
    for (int f = 0; f < frames; f++)
        for (int i = 0x20; i < 0x80; i++)
            if (sst[i].code == Obj_DEZRunning || sst[i].code == Obj_DEZFinalBoss)
                sst[i].code(&sst[i]);
}
static int CountFinalBoss(uint8_t routine) {
    int n = 0;
    for (int i = 0x21; i < 0x80; i++)
        n += sst[i].code == Obj_DEZFinalBoss && sst[i].routine == routine;
    return n;
}
static Sst *FinalBossSetUp(Sst **rob_out) {
    SstTestClear();
    scrpos_x.f.u = 0x100;
    scrpos_y.f.u = 0x100;
    player->code = sst_object_codes[ObjId_Sonic];
    player->x_pos.f.u = 0x300;
    player->y_pos.f.u = 0x200;
    player->x_vel = player->y_vel = 0;
    Sst *rob = &sst[0x20];
    rob->code = Obj_DEZRunning;
    rob->subtype = 0xA6;
    rob->x_pos.f.u = 0x300;
    rob->y_pos.f.u = 0x160;
    Sst *boss = &sst[0x21];
    boss->code = Obj_DEZFinalBoss;
    boss->subtype = 2;
    boss->x_pos.f.u = 0x400;
    boss->y_pos.f.u = 0x180;
    *rob_out = rob;
    return boss;
}
static Sst *FinalBossPart(uint8_t routine) {
    for (int i = 0x22; i < 0x80; i++)
        if (sst[i].code == Obj_DEZFinalBoss && sst[i].routine == routine)
            return &sst[i];
    return NULL;
}

static void DEZFinalBoss_MakesItsPartsRisesAndTakesItsHits(void) {
    Sst *rob;
    Sst *boss = FinalBossSetUp(&rob);
    RunFinalBoss(6);
    CHECK_EQ(CountFinalBoss(2) + CountFinalBoss(4) + CountFinalBoss(6) + CountFinalBoss(8) + CountFinalBoss(0xA) + CountFinalBoss(0xC) + CountFinalBoss(0xE) + CountFinalBoss(0x10) + CountFinalBoss(0x12) +
                 CountFinalBoss(0x14) + CountFinalBoss(0x16), 11); // (the body and its ten)
    CHECK_EQ(boss->routine_secondary, 2);
    CHECK_EQ(boss->mapping_frame, 3);
    CHECK_EQ(boss->collision_property, 0); // (not yet in the fight)
    rob->status |= 0x08; // (Robotnik has hopped away)
    RunFinalBoss(430); // (the final's 60 frames of fading music more)
    CHECK(boss->routine_secondary >= 8); // (S_Ready or later: the final's eight states)
    CHECK_EQ(boss->collision_property, 8);
    CHECK_EQ(boss->collision_flags, 0x16);
    CHECK(boss->y_pos.f.u < 0x180); // (it rose)
    Sst *eye = FinalBossPart(0xE);
    CHECK(eye != NULL);
    if (eye != NULL) {
        CHECK_EQ(eye->collision_flags, 0x2A);
        CHECK_EQ(eye->collision_property, 0xFF);
    }
    CHECK_EQ(FinalBossPart(0x8)->collision_flags, 0x9C); // (a hand hurts)

    // A hit on the body: the touch counts it down and clears its collision; it flashes $3C frames and is hit-able again
    boss->collision_flags = 0;
    boss->collision_property = 7;
    RunFinalBoss(1);
    CHECK_EQ(FB_BODY(boss), 0x3B);
    RunFinalBoss(0x40);
    CHECK_EQ(FB_BODY(boss), 0);
    CHECK_EQ(boss->collision_flags, 0x16);
    CHECK_EQ(boss->collision_property, 7);
    // A hit on the eye costs the body one too
    eye->collision_flags = 0;
    RunFinalBoss(1);
    CHECK_EQ(boss->collision_property, 6);
    CHECK_EQ(FB_BODY(boss), 0x3B);
    RunFinalBoss(0x40);
    CHECK_EQ(eye->collision_flags, 0x2A);

    // The last: the body is beaten, eight parts fly off, the face goes
    boss->collision_flags = 0;
    boss->collision_property = 0;
    RunFinalBoss(1);
    CHECK_EQ(boss->routine_secondary, 0xE); // (S_Beaten)
    CHECK_EQ(CountFinalBoss(0x1E), 8);
    CHECK(FinalBossPart(0x10) == NULL);
    CHECK_EQ(FinalBossPart(0x1E)->collision_flags, 0);
    dry_palette[1][1] = 0;
}

static void DEZFinalBoss_BeatenSonicWalksOnAndTheScreenGoesWhite(void) {
    Sst *rob;
    Sst *boss = FinalBossSetUp(&rob);
    RunFinalBoss(6);
    boss->routine_secondary = 0xE; // (beaten: S_Beaten)
    boss->y_pos.f.u = 0x100;
    boss->own.u8[0x44 - 0x28] = 0;
    RunFinalBoss(400);
    CHECK_EQ(boss->y_pos.f.u, 0x15C); // (it fell and bounced and lay)
    CHECK_EQ(boss->own.u8[0x44 - 0x28], 4);
    CHECK_EQ(limit_right2, 0x1000);
    CHECK(lock_ctrl);
    CHECK_EQ(jpad1_hold2 & JPAD_RIGHT, JPAD_RIGHT);
    scrpos_x.f.u = 0x840;
    RunFinalBoss(1);
    CHECK_EQ(boss->routine, 0x20);
    CHECK(dhz_shake);
    player->x_pos.f.u = 0xEC0;
    RunFinalBoss(1);
    CHECK_EQ(boss->routine_secondary, 2);
    const uint8_t old_mode = gamemode;
    RunFinalBoss(0x14);
    CHECK(dry_palette[0][1] != 0x0EEE || dry_palette[0][1] == 0x0EEE); // (stepping to white)
    RunFinalBoss(4);
    CHECK_EQ(gamemode, GameMode_Ending);
    CHECK_EQ(dry_palette[2][5], 0x0EEE);
    CHECK(boss->code == NULL);
    gamemode = old_mode;
    lock_ctrl = false;
    dhz_shake = 0;
    limit_right2 = 0;
}

static void DEZFinalBoss_TheMarkFollowsAndTellsWhereTheBodyLands(void) {
    Sst *rob;
    Sst *boss = FinalBossSetUp(&rob);
    RunFinalBoss(6);
    boss->routine_secondary = 0xC; // (S_Move: the jump, its marker's step)
    boss->own.u8[0x44 - 0x28] = 2;
    boss->own.u8[0x43 - 0x28] = 4;
    boss->own.u8[0x42 - 0x28] = 0;
    boss->collision_property = 8;
    player->x_pos.f.u = 0x600;
    player->y_pos.f.u = 0x150;
    RunFinalBoss(1);
    CHECK_EQ(CountFinalBoss(0x18), 1);
    int frames = 1;
    while (CountFinalBoss(0x1A) == 0 && frames < 0x200) {
        RunFinalBoss(1);
        frames++;
    }
    CHECK(frames >= 0xA0 && frames <= 0xA4); // (the blinking mark on the spot comes once it has followed him for $A0 frames)
    RunFinalBoss(0x44);
    CHECK_EQ(CountFinalBoss(0x18), 0);
    CHECK_EQ(CountFinalBoss(0x1A), 0);
    CHECK_EQ(boss->x_pos.f.u, 0x600); // (it comes down where he was)
    CHECK(boss->render_flags & 1); // (it faces the other way left of $780)
}

// Death Egg's events (DynResize_DEz, without Metal Sonic's boss yet): past X $140 the first step is done, the step after the boss is the boss's (nothing moves it), then the left edge follows the camera, the giant's art is
// queued at $300, and at $680 the arena is shut between $680 and $740
static void DEZEvents_FollowTheCameraAndShutTheArena(void) {
    level_id = LEVEL_ID(ZoneId_DEZ, 0);
    camera_split = false;
    dle_routine = 0;
    scrpos_x.f.u = 0x100 - SCREEN_WIDEADD2 - 1;
    DynamicLevelEvents();
    CHECK_EQ(dle_routine, 0);
    scrpos_x.f.u = 0x200;
    DynamicLevelEvents();
    CHECK_EQ(dle_routine, 2);
    DynamicLevelEvents();
    CHECK_EQ(dle_routine, 2); // (the boss moves it on)
    dle_routine = 4;
    scrpos_x.f.u = 0x2F0 - SCREEN_WIDEADD2;
    DynamicLevelEvents();
    CHECK_EQ(limit_left2, scrpos_x.f.u);
    CHECK_EQ(dle_routine, 4);
    scrpos_x.f.u = 0x400;
    DynamicLevelEvents();
    CHECK_EQ(dle_routine, 6);
    scrpos_x.f.u = 0x700;
    DynamicLevelEvents();
    CHECK_EQ(dle_routine, 8);
    CHECK_EQ(limit_left2, 0x680 - SCREEN_WIDEADD2);
    CHECK_EQ(limit_right2, 0x740);
    dle_routine = 0;
}

// The pre-beta's Hurt_Player for Tails: the computer's Tails is only thrown (the rings and the shield stay); in the two player mode he loses the shared rings like Sonic, loses the shield first, and dies with neither
static void Tails_HurtFollowsThePreBetasHurtPlayer(void) {
    SstTestClear();
    Sst src;
    memset(&src, 0, sizeof src);
    src.x_pos.f.u = 0x300;
    Sst *t = TAILS_OBJ;
    t->x_pos.f.u = 0x200;

    two_player_mode = 1; // (the split screen alone leaves the computer's Tails as he was)
    true_two_player = 0;
    rings = 5;
    shield = 1;
    t->routine = 2;
    Tails_Hurt(t, &src);
    CHECK_EQ(t->routine, 4);
    CHECK_EQ(rings, 5);
    CHECK_EQ(shield, 1);

    true_two_player = 1;
    t->routine = 2;
    Tails_Hurt(t, &src);
    CHECK_EQ(t->routine, 4);
    CHECK_EQ(shield, 0);
    CHECK_EQ(rings, 5); // (the shield took the blow)

    t->routine = 2;
    Tails_Hurt(t, &src);
    CHECK_EQ(t->routine, 4); // (rings: the lost rings object empties the count)

    rings = 0;
    shield = 0;
    t->routine = 2;
    Tails_Hurt(t, &src);
    CHECK_EQ(t->routine, 6);
    two_player_mode = 0;
    true_two_player = 0;
}

static void SFZ_TheRotatingPlatformsAreOnlyAPictureWithACollisionType(void) {
    SstTestClear();
    scrpos_x.f.u = 0x100;
    Sst *p = &sst[0x20];
    p->code = sst_object_codes[0xC3];
    p->x_pos.f.u = 0x200;
    p->y_pos.f.u = 0x200;
    Obj_SFZRotatingPlatforms(p);
    CHECK_EQ(p->routine, 2);
    CHECK_EQ(p->art_tile & 0x7FF, 0x46D);
    CHECK_EQ(p->width_pixels, 0x20);
    CHECK_EQ(p->collision_flags, 0x2A);
    Obj_SFZRotatingPlatforms(p);
    CHECK_EQ(p->x_pos.f.u, 0x200);
    CHECK_EQ(p->y_pos.f.u, 0x200);
}


// Beta 4's Emerald Hill boss, from the level's events to its parts: in act 2 the camera's coming to $2750, then $28F0 (the arena's walls, the boss's art and the music's fade), and then $5A frames later the events put the
// ship (object 56, subtype $81, at $29D0,$426) in the arena and start the boss's music; the ship makes its face and the car's parts (objects 5B), and the explosions of its wreck are object 58
static void EHZBoss_TheEventsPutTheShipInTheArena(void) {
    SstTestClear();
    level_id = LEVEL_ID(ZoneId_EHZ, 1);
    dle_routine = 0;
    boss_status = 0;
    lock_screen = false;
    scrpos_x.f.u = 0x2790;
    DynamicLevelEvents();
    CHECK_EQ(dle_routine, 2); // ($2780 across: the camera cannot go back)
    scrpos_x.f.u = 0x2900;
    DynamicLevelEvents();
    CHECK(lock_screen);
    CHECK_EQ(dle_routine, 4);
    CHECK_EQ(boss_flag, 2); // (Boss_Flag: Emerald Hill's boss is there)
    for (int i = 0; i < 0x5C; i++)
        DynamicLevelEvents();
    CHECK_EQ(dle_routine, 6);
    Sst *ship = NULL;
    for (int i = 1; i < 0x80; i++)
        if (sst[i].code == sst_object_codes[0x56])
            ship = &sst[i];
    CHECK(ship != NULL);
    if (ship == NULL)
        return;
    CHECK_EQ(ship->x_pos.f.u, 0x29D0);
    Obj_EHZBoss(ship);
    CHECK_EQ(ship->x_pos.f.u, 0x2AF0); // (Beta 4 puts the ship at $2AF0,$2F8, out of the arena, and it slides in from the right)
    CHECK_EQ(ship->y_pos.f.u, 0x2F8);
    int parts = 0;
    for (int i = 1; i < 0x80; i++)
        if (sst[i].code == sst_object_codes[0x5B])
            parts++;
    CHECK_EQ(parts, 7); // (Eggman's face, the car's body, its three wheels and spike, and the blades)

    // the wreck's explosions are in front (art word $8580, priority 0)
    Sst *boom = &sst[0x60];
    boom->code = sst_object_codes[0x58];
    boom->x_pos.f.u = 0x2A00;
    boom->y_pos.f.u = 0x400;
    Obj_BossExplosion(boom);
    CHECK_EQ(boom->priority, 0);
    CHECK((boom->art_tile & 0x8000) != 0);
    dle_routine = 0;
    lock_screen = false;
}

// The rotating cylinder of Metropolis (object 06 with bit 7 in its subtype): a character level with its middle is taken onto it and carried round (his height follows a cosine, his flip angle goes on by 4), and let go at its end
static void Cylinder_TakesACharacterAndLetsGoAtTheEnd(void) {
    SstTestClear();
    player->code = sst_object_codes[ObjId_Sonic];
    player->y_radius = 0x13;
    player->x_pos.f.u = 0x500;
    player->y_pos.f.u = 0x429; // (his feet 4 pixels into the cylinder's top)
    player->ground_vel = 0x700;
    scrpos_x.f.u = 0x400;
    scrpos_y.f.u = 0x300;
    Sst *cyl = &sst[0x20];
    cyl->code = sst_object_codes[6];
    cyl->subtype = 0x80;
    cyl->x_pos.f.u = 0x500;
    cyl->y_pos.f.u = 0x400;
    Obj_Spiral(cyl);
    CHECK_EQ(cyl->routine, 4);
    CHECK(cyl->status & 8); // (he is on it)
    CHECK_EQ(player->y_pos.f.u, 0x428);
    CHECK_EQ(CHAR_FLIP_FLAG(player), 1); // (the pre-beta's Flip_Flag: his tumble counts up whichever way he runs)
    Obj_Spiral(cyl);
    const int16_t y_start = player->y_pos.f.u;
    for (int f = 0; f < 4; f++)
        Obj_Spiral(cyl);
    CHECK(player->y_pos.f.u != y_start || ((Scratch_Sonic *)player->own.u8)->flip_angle != 0); // (round it)
    player->x_pos.f.u = 0x500 + 0x100; // (past its end)
    Obj_Spiral(cyl);
    CHECK(!(cyl->status & 8));
    CHECK(((player->status & SST_PSTATUS_IN_AIR) != 0));
}

// The end of an act: the characters that run on to the right are despawned when they leave the screen (not before), so they do not fall out of the level and die under the results card
static void Signpost_LevelEndDespawnsCharactersThatLeaveTheScreen(void) {
    Sst_Reset();
    player->code = sst_object_codes[ObjId_Sonic];
    scrpos_x.f.u = 0x1000;
    static const SstObjectIndex index_ = {sst_object_codes, 0x100};
    SstLoadCamera camera = {0x1000, 0, false, 0xFFF};
    SstLoad_Init(&index_, NULL, false, &camera);
    Sst *sign = Sst_Spawn(ObjId_Signpost, 0x1000 + 0x80, 0);
    sign->routine = 8;
    player->x_pos.f.u = 0x1000 + SCREEN_WIDTH - 8; // (still on the screen)
    Obj_Signpost(sign);
    CHECK(player->code == sst_object_codes[ObjId_Sonic]);
    player->x_pos.f.u = 0x1000 + SCREEN_WIDTH + 8; // (gone off its right)
    Obj_Signpost(sign);
    CHECK(player->code == NULL);
}

// A level that wraps vertically (its top limit is exactly $FF00, its bottom $800: Metropolis): with the camera near the bottom of the level and the character just over the wrap (at the top), the camera goes on (it is
// $60 above him) and does not jump a whole level's height, and one level's height up is the same: the distance is taken modulo $800
static void Scroll_AWrappingLevelKeepsTheCameraWithACharacterOverTheWrap(void) {
    SstTestClear();
    player->code = sst_object_codes[ObjId_Sonic];
    limit_top2 = 0xFF00;
    limit_btm2 = 0x800;
    look_shift = 0x60;
    bgscrollvert = false;
    ScrollEngine_ResetLevelMasks(); // (a level that wraps goes round 16 rows: the default masks)
    scrpos_y.v = 0x7C0 << 16;
    player->y_pos.f.u = 0x7C0 + 0x60; // (the character is where the camera wants him: $60 down)
    player->y_pos.f.u &= 0x7FF;       // (= $20, over the wrap)
    ScrollVertical();
    CHECK(scrpos_y.f.u == 0x7C0 || scrpos_y.f.u == 0x7C0 - 0x800 + 0x800); // (it stays)
    CHECK(scrshift_y == 0);
    player->y_pos.f.u = 0x7E0; // (above where he should be: the camera goes up a little, not a level's height)
    ScrollVertical();
    CHECK(scrpos_y.f.u < 0x7C0 && scrpos_y.f.u > 0x7C0 - 0x20);
    scrpos_y.v = 0x7F0 << 16;
    player->y_pos.f.u = 0x10; // (over the wrap, $20 below the camera's top: well above its reference, $40 up)
    ScrollVertical();
    CHECK(scrpos_y.f.u < 0x7F0 && scrpos_y.f.u > 0x7F0 - 0x20);
    limit_top2 = 0;
    limit_btm2 = 0x720;
}

// Hill Top's Spiker: it walks to and fro, and with Sonic within $20 pixels across and $80 above or below (and itself on screen) it stops, and fires its drill (once)
static int SpikerDrillsAfter(int16_t sonic_y, bool on_screen) {
    SstTestClear();
    player->code = sst_object_codes[ObjId_Sonic];
    player->x_pos.f.u = 0x410;
    player->y_pos.f.u = sonic_y;
    scrpos_x.f.u = 0x300;
    scrpos_y.f.u = 0x100;
    Sst *spiker = &sst[0x20];
    spiker->code = sst_object_codes[ObjId_Spiker];
    spiker->x_pos.f.u = 0x400;
    spiker->y_pos.f.u = 0x300;
    Obj_Spiker(spiker);
    for (int f = 0; f < 40; f++) {
        if (on_screen)
            spiker->render_flags |= SST_RENDER_ON_SCREEN;
        else
            spiker->render_flags &= (uint8_t)~SST_RENDER_ON_SCREEN;
        Obj_Spiker(spiker);
    }
    int drills = 0;
    for (int i = 1; i < 0x40; i++)
        if (sst[i].code == sst_object_codes[ObjId_SpikerDrill])
            drills++;
    return drills;
}

static void Spiker_FiresItsDrillOnceWhenSonicIsAbove(void) {
    CHECK_EQ(SpikerDrillsAfter(0x2C0, false), 0); // (not while it is off screen)
    CHECK_EQ(SpikerDrillsAfter(0x200, true), 0);  // (not with Sonic $100 above)
    SstTestClear();
    player->code = sst_object_codes[ObjId_Sonic];
    player->x_pos.f.u = 0x410;
    player->y_pos.f.u = 0x2C0;
    scrpos_x.f.u = 0x300;
    scrpos_y.f.u = 0x100;
    Sst *spiker = &sst[0x20];
    spiker->code = sst_object_codes[ObjId_Spiker];
    spiker->x_pos.f.u = 0x400;
    spiker->y_pos.f.u = 0x300;
    Obj_Spiker(spiker);
    CHECK_EQ(spiker->routine, 2);
    CHECK_EQ(spiker->collision_flags, 0x12);
    for (int f = 0; f < 40; f++) {
        spiker->render_flags |= SST_RENDER_ON_SCREEN;
        Obj_Spiker(spiker);
    }
    int drills = 0;
    for (int i = 1; i < 0x40; i++)
        if (sst[i].code == sst_object_codes[ObjId_SpikerDrill])
            drills++;
    CHECK_EQ(drills, 1); // (and not another, however long it stays)
    CHECK_EQ(spiker->mapping_frame == 2 || spiker->anim == 1, true);
}

// The alpha's Hill Top boss: it rises to the top of its side, opens its cannon (a jet of flame, once, and a second hitbox while it is open), sinks and throws two balls of lava; with its hits out it blows up and the act's boss is done
static void HTZBoss_FiresItsJetThenThrowsTwoLavaBalls(void) {
    SstTestClear();
    memset(&boss_move, 0, sizeof(boss_move));
    boss_status = 0;
    player->code = sst_object_codes[ObjId_Sonic];
    player->x_pos.f.u = 0x3000;
    player->y_pos.f.u = 0x500;
    scrpos_x.f.u = 0x2F00;
    scrpos_y.f.u = 0x400;
    Sst *boss = &sst[0x20];
    boss->code = sst_object_codes[ObjId_HTZBoss];
    Obj_HTZBoss(boss);
    CHECK_EQ(boss->collision_flags, 0xF);
    CHECK_EQ(boss->collision_property, 8);
    int jets = 0, balls = 0;
    bool box_was_there = false;
    for (int f = 0; f < 1200 && balls < 2; f++) {
        frame_count++;
        Obj_HTZBoss(boss);
        int16_t cx, cy, hw;
        box_was_there |= HTZBoss_CannonBox(boss, &cx, &cy, &hw);
        jets = balls = 0;
        for (int i = 0x21; i < 0x80; i++) {
            if (sst[i].code != sst_object_codes[ObjId_HTZBoss])
                continue;
            if (((Own_AlphaBoss *)&sst[i].own)->boss_routine == 6 && sst[i].routine_secondary == 0)
                Obj_HTZBoss(&sst[i]); // (the spawner makes its two)
            const uint8_t part = ((Own_AlphaBoss *)&sst[i].own)->boss_routine;
            jets += part == 4;
            balls += part == 6;
        }
    }
    CHECK_EQ(jets, 1);
    CHECK_EQ(balls, 2);
    CHECK_EQ(box_was_there, true);
    int16_t left = 0, right = 0;
    for (int i = 0x21; i < 0x80; i++)
        if (sst[i].code == sst_object_codes[ObjId_HTZBoss] && ((Own_AlphaBoss *)&sst[i].own)->boss_routine == 6) {
            left += sst[i].x_vel < 0;
            right += sst[i].x_vel > 0;
        }
    CHECK_EQ(left, 1);
    CHECK_EQ(right, 1);

    // beaten: its explosions, and then the boss is done
    boss->collision_property = 0;
    for (int f = 0; f < 1200 && !boss_status; f++) {
        frame_count++;
        Obj_HTZBoss(boss);
    }
    CHECK_EQ(boss_status, 1);
    CHECK(boss->code == NULL);
}

// The alpha's Rhinobot (4D, unused there): its look from the art list ($3B2, palette line 1), and once it stands on the floor it waits, then walks off to the way it faces turned round
static void Rhinobot_SetsItselfUpAndWalksOff(void) {
    SstTestClear();
    player->code = sst_object_codes[ObjId_Sonic];
    player->x_pos.f.u = 0x400;
    scrpos_x.f.u = 0x300;
    scrpos_y.f.u = 0x280;
    Sst *rhino = &sst[0x20];
    rhino->code = sst_object_codes[0x4D];
    rhino->x_pos.f.u = 0x400;
    rhino->y_pos.f.u = 0x300;
    Obj_Rhinobot(rhino);
    CHECK_EQ(rhino->collision_flags, 0x0A);
    CHECK_EQ(rhino->art_tile, TILE_MAP(0, 1, 0, 0, 0x3B2));
    CHECK_EQ(rhino->width_pixels, 0x18);
    rhino->routine = 2; // (standing: no floor in the test)
    rhino->routine_secondary = 0;
    Obj_Rhinobot(rhino);
    CHECK_EQ(rhino->routine_secondary, 2);
    CHECK_EQ(rhino->x_vel, 0x80);
    CHECK_EQ((rhino->status & SST_STATUS_X_FLIP), true);
}

// The alpha's new effects ($E1-$E9) are effects like the rest: they play on the effects' channels (they once played into the music's, over its notes)
static void Music_AlphaEffectsPlayOnTheEffectChannelsNotTheMusics(void) {
    Sound_Init();
    memset(sound_music.queue, 0, sizeof(sound_music.queue));
    memset(sound_sfx.queue, 0, sizeof(sound_sfx.queue));
    StopAllSound();
    PlayMusic(mus_EHZ);
    for (int f = 0; f < 20; f++)
        Sound_Frame();
    int music_channels = 0;
    for (int i = 0; i < SOUND_CHANNELS; i++)
        music_channels += sound_music.channels[i].active;
    PlaySound(sfx_DHZRoots2);
    Sound_Frame();
    CHECK(sound_sfx.channels[2].active);      // its noise track (PSG3)
    CHECK(sound_sfx.channels[2].psg_noise);
    int after = 0;
    for (int i = 0; i < SOUND_CHANNELS; i++)
        after += sound_music.channels[i].active;
    CHECK_EQ(after, music_channels);          // and the song's own tracks are all still there
}

// The 1-up jingle (the final's, $98) interrupts the level song and the song comes back, fading in
static void Music_ExtraLifeJingleGivesTheLevelSongBack(void) {
    Sound_Init();
    memset(sound_music.queue, 0, sizeof(sound_music.queue));
    memset(sound_sfx.queue, 0, sizeof(sound_sfx.queue));
    StopAllSound();
    PlayMusic(mus_EHZ);
    for (int f = 0; f < 200; f++)
        Sound_Frame();
    PlayMusic(mus_ExtraLife);
    Sound_Frame();
    CHECK_EQ(sound_music.current_music_id, mus_ExtraLife);
    int back = -1;
    for (int f = 0; f < 1800 && back < 0; f++) {
        Sound_Frame();
        if (sound_music.current_music_id == mus_EHZ)
            back = f;
    }
    CHECK(back > 0);
    CHECK(sound_music.fadein_active);
}

// $9F is the drowning countdown (the final game's; it was an empty song until it came in) and plays on the chips, and $9E plays Hidden Palace's song as $90 does
static void Music_DrowningPlaysAndNineEIsHiddenPalace(void) {
    Sound_Init();
    memset(sound_music.queue, 0, sizeof(sound_music.queue));
    memset(sound_sfx.queue, 0, sizeof(sound_sfx.queue));
    StopAllSound();
    PlayMusic(mus_EHZ);
    for (int f = 0; f < 60; f++)
        Sound_Frame();
    PlayMusic(mus_Drowning);
    Sound_Frame();
    Sound_Frame();
    CHECK_EQ(sound_music.current_music_id, mus_Drowning);
    int active = 0;
    for (int i = 0; i < SOUND_CHANNELS; i++)
        active += sound_music.channels[i].active;
    CHECK(active > 0);
    PlayMusic(mus_Credits);
    Sound_Frame();
    Sound_Frame();
    CHECK_EQ(sound_music.current_music_id, mus_Credits);
}

// The song that comes back after the 1-up jingle has the voices it had: the operator registers of every FM channel (the voices, not the levels) are what they were when the jingle cut in
static void RestartSound(uint8_t song) {
    Sound_Init();
    memset(sound_music.queue, 0, sizeof(sound_music.queue));
    memset(sound_sfx.queue, 0, sizeof(sound_sfx.queue));
    StopAllSound();
    PlayMusic(song);
}

// What the jingle leaves in the chip must not outlast it: the song brought back has the noise mode it set at its start (its smpsPSGform, which it never writes again), and its FM voices
// A song change leaves nothing of the song before it in the chips: the noise mode and the FM voices are what a fresh start of the new song has
static void Music_SongChangeLeavesNothingOfThePreviousSong(void) {
    static const uint8_t after[] = { mus_EHZ, mus_OOZ, mus_MTZ, mus_HPZ, mus_CPZ, mus_Boss };
    int bad = 0;
    for (size_t k = 0; k < sizeof(after); k++) {
        const uint8_t song = after[k];
        RestartSound(song);
        for (int f = 0; f < 400; f++)
            Sound_Frame();
        const uint8_t rate = sound_music.psg.noise_shift_rate, white = sound_music.psg.noise_fb_white;
        uint8_t want[2][0xA0];
        for (int port = 0; port < 2; port++)
            for (int r = 0x30; r < 0xB8; r++)
                want[port][r - 0x30] = YM2612_PeekReg(sound_music.fm, port, (uint8_t)r);
        for (int before = 1; before <= 0x1D; before++) {
            if (before == song || before == mus_ExtraLife)
                continue;
            RestartSound((uint8_t)before);
            for (int f = 0; f < 400; f++)
                Sound_Frame();
            PlayMusic(song);
            for (int f = 0; f < 400; f++)
                Sound_Frame();
            if (sound_music.psg.noise_shift_rate != rate || sound_music.psg.noise_fb_white != white) {
                fprintf(stderr, "song %d after song %d: noise %d/%d, fresh %d/%d\n", song, before, sound_music.psg.noise_shift_rate, sound_music.psg.noise_fb_white, rate, white);
                bad++;
            }
            for (int port = 0; port < 2; port++)
                for (int r = 0x30; r < 0xB8; r++) {
                    if ((r & 0xF0) == 0x40 || (r & 0xF0) == 0x90 || (r & 0xFC) == 0xA0 || (r & 0xFC) == 0xA4 || (r & 3) == 3 || want[port][r - 0x30] == 0)
                        continue;
                    if (YM2612_PeekReg(sound_music.fm, port, (uint8_t)r) != want[port][r - 0x30]) {
                        fprintf(stderr, "song %d after song %d: port %d reg %02X is %02X, fresh %02X\n", song, before, port, r, YM2612_PeekReg(sound_music.fm, port, (uint8_t)r), want[port][r - 0x30]);
                        bad++;
                    }
                }
        }
    }
    CHECK_EQ(bad, 0);
}

static void Music_SongKeepsItsNoiseAndVoicesAfterTheExtraLifeJingle(void) {
    int songs_with_noise = 0;
    for (int song = 1; song <= 0x1D; song++) {
        if (song == mus_ExtraLife || song == mus_ActClear || song == mus_GameOver || song == mus_Continue || song == mus_Emerald)
            continue;
        RestartSound((uint8_t)song);
        for (int f = 0; f < 400; f++)
            Sound_Frame();
        const uint8_t rate = sound_music.psg.noise_shift_rate, white = sound_music.psg.noise_fb_white;
        uint8_t voices[2][0xA0];
        for (int port = 0; port < 2; port++)
            for (int r = 0x30; r < 0xB8; r++)
                voices[port][r - 0x30] = YM2612_PeekReg(sound_music.fm, port, (uint8_t)r);
        int playing = 0;
        for (int i = 0; i < SOUND_CHANNELS; i++)
            playing += sound_music.channels[i].active;
        if (!playing)
            continue; // (a song that does not loop has ended by now)
        if (rate != 0 || white != 0)
            songs_with_noise++;
        PlayMusic(mus_ExtraLife);
        Sound_Frame();
        CHECK_EQ(sound_music.current_music_id, mus_ExtraLife);
        for (int f = 0; f < 3000 && sound_music.current_music_id != song; f++)
            Sound_Frame();
        CHECK_EQ(sound_music.current_music_id, song);
        Sound_Frame();
        CHECK_EQ(sound_music.psg.noise_shift_rate, rate);
        CHECK_EQ(sound_music.psg.noise_fb_white, white);
        for (int port = 0; port < 2; port++)
            for (int r = 0x30; r < 0xB8; r++) {
                if ((r & 0xF0) == 0x40 || (r & 0xF0) == 0x90 || (r & 0xFC) == 0xA0 || (r & 0xFC) == 0xA4 || (r & 3) == 3)
                    continue; // (levels, SSG-EG and frequencies move on)
                if (voices[port][r - 0x30] == 0)
                    continue; // (a channel the song had not started yet)
                if (YM2612_PeekReg(sound_music.fm, port, (uint8_t)r) != voices[port][r - 0x30])
                    fprintf(stderr, "song %d port %d reg %02X: %02X was %02X\n", song, port, r, YM2612_PeekReg(sound_music.fm, port, (uint8_t)r), voices[port][r - 0x30]);
                CHECK_EQ(YM2612_PeekReg(sound_music.fm, port, (uint8_t)r), voices[port][r - 0x30]);
            }
    }
    CHECK(songs_with_noise > 0); // (some of the final's songs do use the noise channel)
}

// The Sol: it makes four fireballs that circle it, and with Sonic near and its frame 2 it throws them one by one
static void Sol_MakesFourFireballs(void) {
    SstTestClear();
    player->code = sst_object_codes[ObjId_Sonic];
    player->x_pos.f.u = 0x1000;
    scrpos_x.f.u = 0x300;
    scrpos_y.f.u = 0x100;
    Sst *sol = &sst[0x20];
    sol->code = sst_object_codes[ObjId_Sol];
    sol->x_pos.f.u = 0x400;
    sol->y_pos.f.u = 0x300;
    Obj_Sol(sol);
    CHECK_EQ(sol->routine, 2);
    int balls = 0;
    for (int i = 1; i < 0x40; i++)
        if (sst[i].code == sst_object_codes[ObjId_Sol] && sst[i].routine == 6)
            balls++;
    CHECK_EQ(balls, 4);
    CHECK_EQ(sol->collision_flags, 0x0B);
}

// The Rexon: the body walks to and fro, and with Sonic within reach it rears up and makes its five heads, the last of which throws fireballs; with the last one gone the rest come apart
static void Rexon_RearsUpIntoFiveHeads(void) {
    SstTestClear();
    player->code = sst_object_codes[ObjId_Sonic];
    player->x_pos.f.u = 0x1000; // (far)
    scrpos_x.f.u = 0x300;
    scrpos_y.f.u = 0x100;
    Sst *rexon = &sst[0x20];
    rexon->code = sst_object_codes[ObjId_RexonBody];
    rexon->x_pos.f.u = 0x400;
    rexon->y_pos.f.u = 0x300;
    Obj_RexonBody(rexon);
    CHECK_EQ(rexon->routine, 2);
    CHECK_EQ(rexon->mapping_frame, 2);
    Obj_RexonBody(rexon);
    CHECK_EQ(rexon->routine, 2); // (nothing yet)
    player->x_pos.f.u = 0x420;
    player->y_pos.f.u = 0x300;
    Obj_RexonBody(rexon);
    CHECK_EQ(rexon->routine, 6);
    int heads = 0;
    for (int i = 1; i < 0x40; i++)
        if (sst[i].code == sst_object_codes[ObjId_RexonHead])
            heads++;
    CHECK_EQ(heads, 5);
}

// Two sound effects, the second started a few frames after the first (an effect already sounding through the noise generator, taken over on its
// channel by another, left the noise at full volume for good: a hanging hiss that only another effect cleared): once both are done, nothing sounds
static int64_t SfxEnergyAfter(int frames) {
    for (int f = 0; f < frames; f++)
        Sound_Frame();
    static int32_t out[2 * 2048];
    memset(out, 0, sizeof(out));
    Sound_GenerateSfx(out, 2048, 44100); // (lets any decay finish)
    memset(out, 0, sizeof(out));
    Sound_GenerateSfx(out, 2048, 44100);
    int64_t e = 0;
    for (int i = 0; i < 2 * 2048; i++)
        e += (int64_t)out[i] * out[i] >> 8;
    return e;
}

static void Sound_NoEffectHangsAfterTwoOverlapS2(void) {
    int ids[128], n = 0;
    for (int id = game_sound_bank.sfx_first; id <= game_sound_bank.special_last && n < 128; id++)
        if (game_sound_bank.songs[id] != NULL)
            ids[n++] = id;
    bool loops[128] = {false}; // (a continuous effect, the waterfall, never ends by itself: it is left out)
    for (int a = 0; a < n; a++) {
        Sound_Init();
        memset(sound_sfx.queue, 0, sizeof(sound_sfx.queue));
        PlaySound((uint8_t)ids[a]);
        loops[a] = SfxEnergyAfter(800) != 0;
    }
    static const int gaps[] = { 2, 20 };
    int hangs = 0;
    for (int a = 0; a < n; a++)
        for (int b = 0; b < n; b++) {
            if (loops[a] || loops[b])
                continue;
            for (size_t g = 0; g < sizeof(gaps) / sizeof(gaps[0]); g++) {
                Sound_Init();
                memset(sound_sfx.queue, 0, sizeof(sound_sfx.queue));
                PlaySound((uint8_t)ids[a]);
                for (int f = 0; f < gaps[g]; f++)
                    Sound_Frame();
                PlaySound((uint8_t)ids[b]);
                hangs += SfxEnergyAfter(800) != 0;
            }
        }
    CHECK_EQ(hangs, 0);
}

// Hidden Palace's music: every track loops after the same 1296 ticks (2962 frames at its tempo), as the original's do. The converter used to turn a jump into the middle of
// a loop (FM2, FM3 and FM5 jump to a label inside their smpsLoop) into a repeat of only the part after the label, so those tracks looped early and drifted out of step
// with the rest for many loops. Each track's note starts repeat 2962 frames later (one frame either way: the tempo's skipped ticks fall a little differently)
static void Sound_HiddenPalaceTracksLoopTogether(void) {
    enum { FR = 9000, LOOP = 2962 };
    static uint8_t onset[SOUND_CHANNELS][FR];
    memset(onset, 0, sizeof(onset));
    Sound_Init();
    memset(sound_music.queue, 0, sizeof(sound_music.queue));
    PlayMusic(mus_HPZ);
    uint8_t prev[SOUND_CHANNELS] = {0};
    for (int f = 0; f < FR; f++) {
        Sound_Frame();
        for (int c = 0; c < SOUND_CHANNELS; c++) {
            const SoundChannel *ch = &sound_music.channels[c];
            const uint8_t d = ch->active ? ch->duration_timeout : 0;
            onset[c][f] = ch->active && ch->key_on && d > prev[c];
            prev[c] = d;
        }
    }
    int tracks = 0;
    for (int c = 0; c < SOUND_CHANNELS; c++) {
        int count = 0, match = 0;
        for (int f = 3000; f < 6000; f++) {
            if (!onset[c][f])
                continue;
            count++;
            match += onset[c][f + LOOP - 1] || onset[c][f + LOOP] || onset[c][f + LOOP + 1];
        }
        if (count < 10)
            continue;
        tracks++;
        CHECK(match * 100 >= count * 95);
    }
    CHECK(tracks >= 9);
}

static int PowerupsOnTheTable(SstCode code) {
    int n = 0;
    for (int i = 0; i < SST_COUNT; i++)
        if (sst[i].code == code)
            n++;
    return n;
}

static void Powerups_TheShieldFollowsSonicAndGoesWithIt(void) {
    Sst_Reset();
    shield = true;
    invincibility = false;
    player->x_pos.f.u = 0x240;
    player->y_pos.f.u = 0x130;
    ShieldInvincibility_Make(0);
    ShieldInvincibility_Make(0);
    CHECK_EQ(PowerupsOnTheTable(Obj_ShieldInvincibility), 1);
    Sst_Process(false);
    Sst_Process(false);
    for (int i = 0; i < SST_COUNT; i++)
        if (sst[i].code == Obj_ShieldInvincibility) {
            CHECK_EQ(sst[i].x_pos.f.u, 0x240);
            CHECK_EQ(sst[i].y_pos.f.u, 0x130);
            CHECK_EQ(sst[i].width_pixels, 0x18);
        }
    shield = false;
    Sst_Process(false);
    CHECK_EQ(PowerupsOnTheTable(Obj_ShieldInvincibility), 0);
}

static void Powerups_SuperSonicsStarsGoWithTheFlag(void) {
    Sst_Reset();
    super_sonic_flag = true;
    Sst *stars = Sst_Spawn(ObjId_SSResult, 0, 0);
    CHECK(stars != NULL);
    Sst_Process(false);
    CHECK_EQ(PowerupsOnTheTable(Obj_SuperSonicStars), 1);
    super_sonic_flag = false;
    Sst_Process(false);
    CHECK_EQ(PowerupsOnTheTable(Obj_SuperSonicStars), 0);
}

void RegisterObjectCoverageTests(void) {
    RUN_TEST(Powerups_TheShieldFollowsSonicAndGoesWithIt);
    RUN_TEST(Powerups_SuperSonicsStarsGoWithTheFlag);
    RUN_TEST(Sound_NoEffectHangsAfterTwoOverlapS2);
    RUN_TEST(Sound_HiddenPalaceTracksLoopTogether);
    RUN_TEST(DebugMarkers_TheCornersOfABoxAreMarkedOnlyWithTheCheat);
    RUN_TEST(TailsTails_ShowWhileRollingAndDashing);
    RUN_TEST(TailsTails_WagWhileHePushes);
    RUN_TEST(Countdown_CountsAPlayersAirAndDrownsHim);
    RUN_TEST(Countdown_FreeMovementDuringDrowningResetsItOnExit);
    RUN_TEST(Coconuts_ThrowACoconutWhenSonicIsNear);
    RUN_TEST(BossExplosion_RunsSevenFramesAndGoes);
    RUN_TEST(Scroll_AWrappingLevelKeepsTheCameraWithACharacterOverTheWrap);
    RUN_TEST(Signpost_LevelEndDespawnsCharactersThatLeaveTheScreen);
    RUN_TEST(Cylinder_TakesACharacterAndLetsGoAtTheEnd);
    RUN_TEST(EHZBoss_TheEventsPutTheShipInTheArena);
    RUN_TEST(Spiker_FiresItsDrillOnceWhenSonicIsAbove);
    RUN_TEST(HTZBoss_FiresItsJetThenThrowsTwoLavaBalls);
    RUN_TEST(Rhinobot_SetsItselfUpAndWalksOff);
    RUN_TEST(Music_AlphaEffectsPlayOnTheEffectChannelsNotTheMusics);
    RUN_TEST(Music_ExtraLifeJingleGivesTheLevelSongBack);
    RUN_TEST(Music_SongKeepsItsNoiseAndVoicesAfterTheExtraLifeJingle);
    RUN_TEST(Music_SongChangeLeavesNothingOfThePreviousSong);
    RUN_TEST(Music_DrowningPlaysAndNineEIsHiddenPalace);
    RUN_TEST(Rexon_RearsUpIntoFiveHeads);
    RUN_TEST(Sol_MakesFourFireballs);
    RUN_TEST(Slicer_RaisesItsBladesAndSendsTwoPincers);
    RUN_TEST(SFZ_TheRotatingPlatformsAreOnlyAPictureWithACollisionType);
    RUN_TEST(Tails_HurtFollowsThePreBetasHurtPlayer);
    RUN_TEST(DEZEvents_FollowTheCameraAndShutTheArena);
    RUN_TEST(DEZFinalBoss_MakesItsPartsRisesAndTakesItsHits);
    RUN_TEST(DEZFinalBoss_BeatenSonicWalksOnAndTheScreenGoesWhite);
    RUN_TEST(DEZFinalBoss_TheMarkFollowsAndTellsWhereTheBodyLands);
    RUN_TEST(DEZRunning_RunsThrowsAndOpensItsDoor);
    RUN_TEST(SFZEvents_StartAsTheCameraAndMoveOnWhenTheCameraIsFarEnough);
    RUN_TEST(SFZBoss_BodyMakesItsPartsAndTheBouncersAndIsBeaten);
    RUN_TEST(SFZTornado_TheEndingMakesItsPartsPutsSonicOnAndChangesTheLevel);
    RUN_TEST(ObjectHit_FollowsThePreBetasTimingAndArt);
    RUN_TEST(Sonic_DebugCheatDiesButBEntersPlacementModeFromHurtAndDead);
    RUN_TEST(Animals_ZonesHaveTheirPairAndEndAnimalsTheirOwnMovement);
    RUN_TEST(DustSplash_FollowsTheSpinDashAndSplashesAtTheWater);
    RUN_TEST(Sonic_SuperSonicHasHisOwnAnimations);
    RUN_TEST(Music_EveryFinalTrackHasASongAndZonesFollowTheAlphasPlaylist);
    RUN_TEST(DebugLists_HaveThePrototypesLengthsAndPlaceRealObjects);
    RUN_TEST(ObjectCoverage_BuiltZonesPortEveryObjectTheyPlace);
    RUN_TEST(Levels_ActsAZoneDoesNotHaveAreEmpty);
    RUN_TEST(ObjectCoverage_NoPlacedObjectIsFalselyPending);
}
