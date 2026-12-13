#ifndef _VERSUSSTATS_H
#define _VERSUSSTATS_H

#include <stdbool.h>
#include <stdint.h>
#include "VersusFlow.h"

struct Sst;
// The two players' own counters in the versus play. The game keeps one set (`score`, `rings`, `level_time`, `time_count`): those are the first player's, and the second player's are in here, swapped into those for
// the time the second player's object runs (Obj_Tails), so everything that adds to them (rings, monitors, points) needs no change. Beta 4 has separate variables for each ($FE20/$FED0 and the rest).
extern bool vs_stats_active;

void VsStats_Begin(void);                       // a match's act starts: both sets are zero
void VsStats_Swap(void);                        // the second player's set in, or out again
void VsStats_Tick(void);                        // the second player's clock (the first's is the HUD's)
void VsStats_RingCollected(void);               // the total of the player whose set is in
void VsStats_AddPointsTo(const struct Sst *chr, uint16_t points); // points to the character's own score (Beta 4's AddPoints_1, which takes the character in a3)
// The second player's score, rings and clock whichever set is in the game's variables (the HUD of the second view)
void VsStats_SecondHud(uint32_t *score_out, uint16_t *rings_out, uint8_t *min, uint8_t *sec);
void VsStats_ItemBroken(void);                  // an item box
// A character's shield, invincibility and speed shoes (the flags are on his own object in Beta 4, `$2B` bits 0 to 2): the game keeps one set (`shield`, `invincibility`, `shoes`) that goes with the counters, so the second
// player's are in `other` while the first player's object runs. Outside the versus play the one set is both characters' (Sonic's, which is what Tails has always seen).
enum { VS_SHIELD, VS_INVINCIBLE, VS_SHOES };
bool VsStats_Has(const struct Sst *chr, int what);
void VsStats_Read(VsPlayerStats out[2]);        // both, for the results
void VsStats_StopClock(int player);             // the player has passed the end: his time stops

// The versus end panel: each player passes it on his own. Update looks at both and says who has passed it this frame: the first of them (VS_PANEL_FIRST: the final's other spinning sound, and the other has a
// minute: VsStats_Countdown), or the second (VS_PANEL_SECOND); BothPassed when the second has too; `vs_act_over` is set by the panel a moment after.
struct Sst;
enum { VS_PANEL_NONE, VS_PANEL_FIRST, VS_PANEL_SECOND };
int VsEndPanel_Update(struct Sst *panel);
// Once a level frame: the minute the second player has once the first has passed the panel (its song for the last 12 seconds). When it runs out he loses the act (a time over: the act only)
void VsStats_Countdown(void);
// The act's winner by the other's time over: 1 the first player, 2 the second; 0 when the act was played out
int VsStats_Forfeit(void);
// A player's game over in the versus play (loser 0 the first, 1 the second): the zone is the other's (the user's rule: the zone, not the match). The act ends once the GAME OVER card has been shown (GameOverShown)
void VsStats_GameOver(int loser);
int VsStats_ZoneWinner(void); // 1 or 2, 0 when no one has had a game over
void VsStats_GameOverShown(void);
// The lives between the acts of a match: NewMatch as a match starts (both start with the first player's), ActOver when an act ends (the second's kept for the next; a player whose game over cost him the zone gets 3)
void VsStats_NewMatch(void);
void VsStats_ActOver(void);
bool VsEndPanel_BothPassed(void);
bool VsEndPanel_AnyPassed(void); // (either player has finished the act: the teleport monitor gives invincibility then)
extern bool vs_act_over;

#endif //_VERSUSSTATS_H
