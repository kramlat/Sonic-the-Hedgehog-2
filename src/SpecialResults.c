// The final's special stage results screen: see SpecialResults.h. Object $6F of s2.asm (Obj6F, line 28174) with its 13 pieces (Obj6F_SubObjectMetaData) and the screen's set-up (SpecialStage, line 6754).
#include "SpecialResults.h"
#include "GM_SpecialTrack.h"
#include "GM_Options.h"
#include "SstLoad.h"
#include "ObjectSst.h"
#include "Object.h"
#include "Constants.h"
#include "Macros.h"
#include "Game.h"
#include "Level.h"
#include "Palette.h"
#include "EnginePalette.h"
#include "PaletteIds.h"
#include "PLC.h"
#include "Nemesis.h"
#include "Sound.h"
#include "SoundIds.h"
#include "Viewport.h"
#include "Backend/VDP.h"
#include "HUD.h"

#include "Resource/Mappings/SSFinalResultsCard.h"

#define SFX(id) (sfx_Jump + ((id) - 0xA0))

extern const uint8_t Art_HUD[];
#include "Resource/Art/SSFinalResults.h"
extern const uint8_t Art_TitleCardZone[], Art_TitleCardLetters[]; // (the title card's: Object/TitleCard.c; the results' letters come from its alphabet and the ZONE art's E, N and O are shared)
void HUD_WriteBonusCard(uint16_t first, uint16_t second, uint16_t third);
void Obj_SpecialResultsPiece(Sst *self);

enum {
    R_InitEmeraldText = 0x02, R_InitResultTitle = 0x04, R_Emerald0 = 0x06, R_Emerald6 = 0x12, R_MoveToTarget = 0x14, R_P1Rings = 0x16, R_P2Rings = 0x18, R_DeleteIfNotEmerald = 0x1A,
    R_TimedDisplay1C = 0x1C, R_TallyScore = 0x1E, R_TimedDisplay20 = 0x20, R_DisplayOnly22 = 0x22, R_TimedDisplay24 = 0x24, R_TimedDisplay26 = 0x26, R_TallyPerfect = 0x28, R_PerfectBonus = 0x2A,
    R_TimedDisplay2C = 0x2C, R_DisplayOnly2E = 0x2E, R_InitSuperMsg = 0x30, R_MoveToSource = 0x32, R_MoveAndDisplay = 0x34,
};

// Obj6F_SubObjectMetaData: where each of the 13 pieces starts and goes (X, in the VDP's sprite coordinates of the 320 by 224 card), its Y, its routine and its frame
static const struct { uint16_t x, target, y; uint8_t routine, frame; } pieces[13] = {
    { 0x240, 0x120, 0xAA, R_InitEmeraldText, 0x00 }, // "Special Stage"
    { 0x000, 0x120, 0x98, R_InitResultTitle, 0x01 }, // "Sonic got a"
    { 0x118, 0, 0xC4, 0x06, 0x05 }, { 0x130, 0, 0xD0, 0x08, 0x06 }, { 0x130, 0, 0xE8, 0x0A, 0x07 }, { 0x118, 0, 0xF4, 0x0C, 0x08 }, { 0x100, 0, 0xE8, 0x0E, 0x09 }, { 0x100, 0, 0xD0, 0x10, 0x0A },
    { 0x118, 0, 0xDC, 0x12, 0x0B },                  // the emeralds
    { 0x330, 0x120, 0x108, R_MoveToTarget, 0x0C },   // Score
    { 0x340, 0x120, 0x118, R_P1Rings, 0x0D },        // Sonic Rings
    { 0x350, 0x120, 0x128, R_P2Rings, 0x0E },        // Miles Rings
    { 0x360, 0x120, 0x138, R_DeleteIfNotEmerald, 0x10 }, // Gems Bonus
};

// The letters of the screen's words (SpecialStage_ResultsLetters: "ACDGHILMPRSTUW."): where each is in the title card's alphabet and how many tiles it is; they go to tile 2 on, one after the other
static const struct { uint8_t first, tiles; } letters[15] = {
    { 0x00, 4 }, { 0x08, 4 }, { 0x0C, 4 }, { 0x14, 4 }, { 0x18, 4 }, { 0x1C, 2 }, { 0x26, 4 }, { 0x2A, 6 }, { 0x30, 4 }, { 0x38, 4 }, { 0x3C, 4 }, { 0x40, 4 }, { 0x44, 4 }, { 0x4C, 6 }, { 0x5A, 2 },
};

static int bonus1, bonus2, bonus_total;  // Bonus_Countdown_1 (Sonic's rings), _2 (Miles') and Total_Bonus_Countdown (the emerald's 1000, then the perfect bonus's 5000 is Bonus_Countdown_1)
static bool emerald_won, perfect, finished, show_numbers, tails_name;
static int emerald_count, player_mode;
static uint16_t frames;
static int16_t card_offset; // (a wider screen than the card's 320: the card is in the middle)
static Sst *piece_sst[13];
static Sst *super_text;

// Obj34_MoveTowardsTargetPosition: 16 pixels a frame toward the place it is for (once it is within sight it is drawn)
static void Slide(Sst *self) {
    int16_t x = self->x_pos.f.u;
    const int16_t target = (int16_t)self->own.u16[0];
    if (x != target) {
        x = (int16_t)(x + (x > target ? -16 : 16));
        self->x_pos.f.u = x;
    }
    if ((uint16_t)x <= 0x200 + card_offset)
        Sst_Draw(self);
}

// Obj6F_MoveTowardsSourcePosition: the same toward where it came from, 32 pixels a frame
static void SlideToSource(Sst *self) {
    int16_t x = self->x_pos.f.u;
    const int16_t source = (int16_t)self->own.u16[2];
    if (x != source) {
        x = (int16_t)(x + (x > source ? -0x20 : 0x20));
        self->x_pos.f.u = x;
        if ((uint16_t)x > 0x200 + card_offset)
            return;
    }
    Sst_Draw(self);
}

// Obj6F_TimedDisplay: shown for the duration, then the routine goes on two
static void TimedDisplay(Sst *self) {
    if (--self->own.u16[1] == 0)
        self->routine += 2;
    Sst_Draw(self);
}

static void Blip(void) {
    if ((frames & 3) == 0)
        QueueSound2(SFX(0xCD));
}

// The line of rings of a character: its frame ($D Sonic, $E Miles, $F Tails) or, with nothing left to count, the one with zero points ($12 on)
static void RingsFrame(Sst *self, int base, int left) {
    self->mapping_frame = (uint8_t)(left != 0 ? base : base + 5);
    Slide(self);
}

void Obj_SpecialResultsPiece(Sst *self) {
    const int i = self->subtype;
    Sst *controller = piece_sst[0];
    if (self->routine == 0) { // Obj6F_Init: what the table gives
        self->routine = pieces[i].routine;
        self->mappings = Mappings_SSFinalResultsCard;
        self->art_tile = 0;
        self->x_pos.f.u = (int16_t)(pieces[i].x + (pieces[i].x == 0 ? 0 : card_offset));
        self->y_pos.f.u = (int16_t)pieces[i].y;
        self->own.u16[0] = (uint16_t)(pieces[i].target + card_offset); // (titlecard_x_target)
        self->own.u16[2] = (uint16_t)self->x_pos.f.u;                  // (titlecard_x_source)
        self->mapping_frame = pieces[i].frame;
        self->render_flags = 0; // (the card's pieces are in the VDP's own sprite coordinates, 128 more than the screen's, not the level's)
        self->priority = 0;
    }
    switch (self->routine) {
    case R_InitEmeraldText: // loc_14450: the title, which is a controller as well: "Chaos Emerald(s)" if one was won, slides in, waits $B4 frames, and then the counting begins
        if (emerald_won)
            self->mapping_frame = 4;
        if (emerald_count == 7)
            self->mapping_frame = 0x19;
        if ((int16_t)self->x_pos.f.u == (int16_t)self->own.u16[0]) {
            self->routine = R_TimedDisplay1C;
            self->own.u16[1] = 0xB4;
        }
        Slide(self);
        return;
    case R_InitResultTitle: { // loc_14484: "Sonic has all the" with seven emeralds, "Sonic got a" with this one; Miles' and Tails' words after
        int frame;
        if (emerald_count == 7)
            frame = 0x16;
        else if (emerald_won)
            frame = 1;
        else {
            Sst_Delete(self);
            return;
        }
        if (player_mode == 2) {
            frame++;
            if (tails_name)
                frame++;
        }
        self->mapping_frame = (uint8_t)frame;
        Slide(self);
        return;
    }
    case 0x06: case 0x08: case 0x0A: case 0x0C: case 0x0E: case 0x10: case 0x12: { // loc_144C2 on: an emerald: shown, blinking, if it is won
        const int n = (self->routine - R_Emerald0) / 2;
        if (!ss4_emerald[n]) {
            Sst_Delete(self);
            return;
        }
        if (frames & 1)
            Sst_Draw(self);
        return;
    }
    case R_MoveToTarget: Slide(self); return; // the score
    case R_P1Rings: // loc_14500
        if (controller->routine == R_TimedDisplay26) { // the perfect bonus needs the space: 5000, in this row
            bonus1 = 5000;
            self->routine = R_PerfectBonus;
            self->y_pos.f.u = 0x120;
            show_numbers = true;
            QueueSound2(SFX(0xCF));
            controller->own.u16[1] = 0x5A;
            goto perfect_bonus;
        }
        if (player_mode == 0) {
            RingsFrame(self, 0x0D, bonus1);
        } else {
            self->y_pos.f.u = 0x120; // (one row, a little lower)
            if (player_mode == 1)
                RingsFrame(self, 0x0D, bonus1);
            else
                RingsFrame(self, tails_name ? 0x0F : 0x0E, bonus2);
        }
        return;
    case R_P2Rings: // loc_144DC: Miles' (Tails') row, with both
        if (player_mode != 0 || controller->routine == R_TimedDisplay26) {
            Sst_Delete(self);
            return;
        }
        RingsFrame(self, tails_name ? 0x0F : 0x0E, bonus2);
        return;
    case R_DeleteIfNotEmerald: // loc_14568: the emerald's bonus
        if (!emerald_won) {
            Sst_Delete(self);
            return;
        }
        Slide(self);
        return;
    case R_TimedDisplay1C: case R_TimedDisplay20: case R_TimedDisplay24: case R_TimedDisplay26: case R_TimedDisplay2C:
        TimedDisplay(self);
        return;
    case R_TallyScore: { // loc_14580: every frame one ring of each character and ten of the bonus go to the score (ten points a ring)
        Sst_Draw(self);
        show_numbers = true;
        int points = 0;
        if (bonus1) {
            points += 10;
            bonus1--;
        }
        if (bonus2) {
            points += 10;
            bonus2--;
        }
        if (bonus_total) {
            points += 10;
            bonus_total -= 10;
        }
        if (points != 0) {
            AddPoints((uint16_t)points);
            Blip();
            return;
        }
        QueueSound2(SFX(0xC5)); // (counted: the cash sound)
        self->routine += 2;
        self->own.u16[1] = 0x78;
        if (perfect) { // all the rings: a pause, and then the perfect bonus
            self->routine = R_TimedDisplay24;
            self->own.u16[1] = 0x5A;
        } else if (player_mode != 2 && emerald_won && emerald_count == 7) {
            self->routine = R_InitSuperMsg;
        }
        return;
    }
    case R_DisplayOnly22: case R_DisplayOnly2E: // loc_1461C: done
        finished = true;
        Sst_Draw(self);
        return;
    case R_TallyPerfect: // loc_14626: the 5000 into the score, 20 a frame
        Sst_Draw(self);
        show_numbers = true;
        if (bonus1) {
            bonus1 -= 20;
            AddPoints(20);
            Blip();
            return;
        }
        QueueSound2(SFX(0xC5));
        self->routine += 4;
        self->own.u16[1] = 0x78;
        if (player_mode != 2 && emerald_won && emerald_count == 7)
            self->routine = R_InitSuperMsg;
        return;
    case R_PerfectBonus: // loc_14692: "Perfect bonus", blinking
    perfect_bonus:
        self->mapping_frame = (frames & 8) ? 0x15 : 0x11;
        Sst_Draw(self);
        return;
    case R_InitSuperMsg: { // loc_146A6: with every emerald the words go away and "Now Sonic can change into Super Sonic" comes: the words out to where they came from, then the new ones in
        Sst *next = piece_sst[1];
        next->routine = R_MoveToSource;
        if ((int16_t)self->x_pos.f.u != (int16_t)self->own.u16[2]) {
            SlideToSource(self);
            return;
        }
        next->routine = R_MoveToTarget;
        next->y_pos.f.u = (int16_t)(next->y_pos.f.u - 8);
        next->mapping_frame = 0x1A; // "Now Sonic can"
        self->routine = R_MoveAndDisplay;
        self->y_pos.f.u = (int16_t)(self->y_pos.f.u - 8);
        self->mapping_frame = 0x1B; // "Change into"
        super_text = Sst_Allocate();
        if (super_text != NULL) { // (the third: "Super Sonic", from the left to the middle, 60 above the centre)
            super_text->code = Obj_SpecialResultsPiece;
            super_text->subtype = 13;
            super_text->routine = R_MoveToTarget;
            super_text->mappings = Mappings_SSFinalResultsCard;
            super_text->art_tile = 0;
            super_text->x_pos.f.u = 0;
            super_text->own.u16[0] = (uint16_t)(0x120 + card_offset);
            super_text->y_pos.f.u = 0xB4;
            super_text->mapping_frame = 0x1C;
            super_text->render_flags = 0;
            super_text->priority = 0;
        }
        Sst_Draw(self);
        return;
    }
    case R_MoveToSource:
        SlideToSource(self);
        return;
    case R_MoveAndDisplay: // loc_14736
        if ((int16_t)self->x_pos.f.u != (int16_t)self->own.u16[0]) {
            Slide(self);
            return;
        }
        self->own.u16[1] = 0xB4;
        self->routine = R_TimedDisplay20;
        Sst_Draw(self);
        return;
    }
}

void SpecialResults_Run(int sonic_rings, int miles_rings, bool got_emerald, bool perfect_rings) {
    player_mode = Options_PlayerChoice();
    tails_name = !options_miles_swap;
    if (player_mode == 1) // (Sonic alone: no Miles' rings; Tails alone: none of Sonic's)
        miles_rings = 0;
    else if (player_mode == 2)
        sonic_rings = 0;
    bonus1 = sonic_rings;
    bonus2 = miles_rings;
    emerald_won = got_emerald;
    perfect = perfect_rings;
    bonus_total = got_emerald ? 1000 : 0;
    emerald_count = 0;
    for (int i = 0; i < 7; i++)
        emerald_count += ss4_emerald[i] ? 1 : 0;
    finished = false;
    show_numbers = true;
    frames = 0;
    super_text = NULL;
    PaletteFadeOut();
    Viewport_SetSize(SCREEN_WIDTH, SCREEN_HEIGHT, PLANE_WIDTH, PLANE_HEIGHT);
    ClearScreen();
    VDP_SeekVRAM(0);
    VDP_FillVRAM(0, 0x10000);
    // The art (LoadTitleCardSS and the loads after it): the letters of the words at tile 2, the ZONE art's E, N and O at $580, the results' pictures at $590 and the HUD's
    static uint8_t alphabet[0x1000];
    NemDecToRAM(Art_TitleCardLetters, alphabet);
    VDP_SeekVRAM(2 * TILE_SIZE);
    for (int l = 0; l < 15; l++)
        VDP_WriteVRAM(alphabet + letters[l].first * TILE_SIZE, (size_t)letters[l].tiles * TILE_SIZE);
    VDP_SeekVRAM(0x580 * TILE_SIZE);
    NemDec(Art_TitleCardZone);
    VDP_SeekVRAM(0x590 * TILE_SIZE);
    NemDec(Art_SSFinalResults);
    VDP_SeekVRAM(ArtTile_HUD * TILE_SIZE);
    NemDec(Art_HUD);
    PalLoad1(PalId_SSB4Results);
    Sst_ResetAll();
    for (int i = 0; i < 13; i++) {
        Sst *o = Sst_Allocate();
        piece_sst[i] = o;
        if (o != NULL) {
            o->code = Obj_SpecialResultsPiece;
            o->subtype = (uint8_t)i;
        }
    }
    PlayMusic(mus_ActClear);
    HUD_WriteBonusCard((uint16_t)bonus_total, (uint16_t)bonus1, (uint16_t)bonus2);
    card_offset = (int16_t)((SCREEN_WIDTH - 320) / 2);
    scrpos_x.v = 0;
    scrpos_y.v = 0;
    ExecuteObjects();
    BuildSprites(NULL);
    PaletteFadeIn();
    while (!finished && frames < 6000) {
        vbla_routine = 0x16;
        WaitForVBla();
        HUD_Update(); // (the score digits: the level's blank does this, and this card's does not)
        frames++;
        ExecuteObjects();
        if (show_numbers) {
            show_numbers = false;
            HUD_WriteBonusCard((uint16_t)bonus_total, (uint16_t)bonus1, (uint16_t)bonus2);
        }
        BuildSprites(NULL);
    }
    PaletteFadeOut();
}
