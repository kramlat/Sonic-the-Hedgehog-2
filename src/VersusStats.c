#include "VersusStats.h"
#include "Level.h"
#include "Object/Ring.h"
#include "Sst.h"
#include "ObjectSst.h"
#include "Object.h"
#include "Object/Tails.h"
#include "EngineSound.h"
#include "SoundIds.h"
#include <string.h>

bool vs_stats_active;
bool vs_act_over;
static bool passed[2];
static int countdown;        // frames the other player has left once the first has passed the end panel (the final's Loser_Time_Left: a minute); 0 when none runs
static bool countdown_song;   // its song is playing (the last 12 seconds)
static int forfeit;           // the act's winner by the other's time over (1 the first player, 2 the second), 0 when the act is played out
static uint8_t second_lives;  // the second player's lives between the acts of a match (0: not set, his act starts with the first player's)
static int zone_winner;       // the zone's winner by the other's game over (1 or 2), 0 when none

typedef struct {
    uint32_t score;
    LevelTime time;
    uint16_t rings;
    uint8_t time_count;
    uint8_t lives, life_count;
    uint8_t shield, invincibility, shoes;
} Set;

static Set other;              // the set that is not in the game's variables
static bool second_in;         // whether it is the second player's that is in them
static uint16_t items[2], total_rings[2];

void VsStats_Begin(void) {
    memset(&other, 0, sizeof(other));
    other.time_count = 1;
    other.lives = second_lives != 0 ? second_lives : lives;
    second_in = false;
    memset(items, 0, sizeof(items));
    memset(total_rings, 0, sizeof(total_rings));
    vs_stats_active = true;
    vs_act_over = false;
    memset(passed, 0, sizeof(passed));
    countdown = 0;
    countdown_song = false;
    forfeit = 0;
    zone_winner = 0;
    ring_collected_hook = VsStats_RingCollected;
}

void VsStats_Swap(void) {
    Set now = { score, level_time, rings, time_count, lives, life_count, shield, invincibility, shoes };
    score = other.score;
    level_time = other.time;
    rings = other.rings;
    time_count = other.time_count;
    lives = other.lives;
    life_count = other.life_count;
    shield = other.shield;
    invincibility = other.invincibility;
    shoes = other.shoes;
    other = now;
    second_in = !second_in;
}

static LevelTime *SecondTime(void) {
    return second_in ? &level_time : &other.time;
}

void VsStats_Tick(void) {
    // (the first player's clock runs in the HUD; this one is the second's, whichever set is in)
    uint8_t *running = second_in ? &time_count : &other.time_count;
    if (!*running || pause_state)
        return;
    LevelTime *t = SecondTime();
    if (++t->frame >= 60) {
        t->frame = 0;
        if (++t->sec >= 60) {
            t->sec = 0;
            if (++t->min > 9)
                t->min = 9;
        }
    }
}

void VsStats_RingCollected(void) {
    if (vs_stats_active)
        total_rings[second_in ? 1 : 0]++;
}

void VsStats_AddPointsTo(const Sst *chr, uint16_t points) {
    const bool for_second = vs_stats_active && chr == TAILS_OBJ;
    if (for_second != second_in && vs_stats_active) {
        VsStats_Swap();
        AddPoints(points);
        VsStats_Swap();
    } else {
        AddPoints(points);
    }
}

void VsStats_SecondHud(uint32_t *score_out, uint16_t *rings_out, uint8_t *min, uint8_t *sec) {
    const bool in_game = !vs_stats_active || second_in;
    *score_out = in_game ? score : other.score;
    *rings_out = in_game ? rings : other.rings;
    const LevelTime *t = in_game ? &level_time : &other.time;
    *min = t->min;
    *sec = t->sec;
}

bool VsStats_Has(const Sst *chr, int what) {
    if (!vs_stats_active && chr == TAILS_OBJ && Tails_CoopGame())
        return Tails_CoopHas(what); // (the cooperative game: his own)
    const bool in_game = !vs_stats_active || (chr == TAILS_OBJ) == second_in; // (whose set is in the game's variables)
    const Set *set = in_game ? NULL : &other;
    switch (what) {
    case VS_SHIELD:
        return set ? set->shield : shield;
    case VS_INVINCIBLE:
        return set ? set->invincibility : invincibility;
    default:
        return set ? set->shoes : shoes;
    }
}

void VsStats_ItemBroken(void) {
    if (vs_stats_active)
        items[second_in ? 1 : 0]++;
}

void VsStats_StopClock(int player) {
    if ((player == 1) == second_in)
        time_count = 0;
    else
        other.time_count = 0;
}

void VsStats_Read(VsPlayerStats out[2]) {
    const bool swapped = second_in;
    if (swapped)
        VsStats_Swap(); // (the first player's in the variables again)
    out[0] = (VsPlayerStats){ score, (uint32_t)level_time.min * 3600 + (uint32_t)level_time.sec * 60 + level_time.frame, rings, items[0], total_rings[0] };
    out[1] = (VsPlayerStats){ other.score, (uint32_t)other.time.min * 3600 + (uint32_t)other.time.sec * 60 + other.time.frame, other.rings, items[1], total_rings[1] };
    if (swapped)
        VsStats_Swap();
}

int VsEndPanel_Update(Sst *panel) {
    const bool none_before = !passed[0] && !passed[1];
    bool any = false;
    for (int p = 0; p < 2; p++) {
        const Sst *o = p ? TAILS_OBJ : player;
        if (!passed[p] && o->code != sst_object_codes[ObjId_Null] && (uint16_t)(o->x_pos.f.u - panel->x_pos.f.u) < 0x20) {
            passed[p] = true;
            VsStats_StopClock(p);
            any = true;
        }
    }
    if (!any)
        return VS_PANEL_NONE;
    if (none_before) {
        if (!(passed[0] && passed[1]))
            countdown = 60 * 60; // (the other has a minute)
        return VS_PANEL_FIRST;
    }
    countdown = 0; // (the other has made it)
    if (countdown_song) {
        countdown_song = false;
        PlayMusic(Level_Music(level_id)); // (the final's: the zone's song again)
    }
    return VS_PANEL_SECOND;
}

void VsStats_Countdown(void) {
    if (!vs_stats_active || countdown == 0)
        return;
    if (--countdown == 12 * 60 && !countdown_song) {
        countdown_song = true;
        PlayMusic(mus_Drowning); // (MusID_Countdown, F)
    }
    if (countdown > 0)
        return;
    // Time over: the one who has not passed loses the act by it (the user's rule: the act only, not the match, and no life); the act ends as if he had passed
    const int loser = passed[0] ? 1 : 0;
    passed[loser] = true;
    VsStats_StopClock(loser);
    forfeit = loser == 1 ? 1 : 2;
    if (countdown_song) {
        countdown_song = false;
        PlayMusic(Level_Music(level_id));
    }
}

int VsStats_Forfeit(void) {
    return forfeit;
}

void VsStats_GameOver(int loser) {
    if (zone_winner != 0)
        return; // (the first game over decides it)
    zone_winner = loser == 0 ? 2 : 1;
    passed[loser] = true;
    VsStats_StopClock(loser);
    countdown = 0;
    countdown_song = false;
}

void VsStats_NewMatch(void) {
    second_lives = 0;
}

void VsStats_ActOver(void) {
    second_lives = second_in ? lives : other.lives;
    if (zone_winner == 1)
        second_lives = 3; // (his game over cost him the zone: the next one he starts afresh)
    else if (zone_winner == 2) {
        if (second_in)
            other.lives = 3;
        else
            lives = 3;
        life_count = true;
    }
}

int VsStats_ZoneWinner(void) {
    return zone_winner;
}

void VsStats_GameOverShown(void) {
    if (vs_stats_active && zone_winner != 0)
        vs_act_over = true;
}

bool VsEndPanel_BothPassed(void) {
    return passed[0] && passed[1];
}

bool VsEndPanel_AnyPassed(void) {
    return vs_stats_active && (passed[0] || passed[1]);
}
