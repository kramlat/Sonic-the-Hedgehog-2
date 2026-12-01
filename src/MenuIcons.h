#ifndef _MENUICONS_H
#define _MENUICONS_H

#include <stdint.h>

// The zone icons of the final game's menus (the versus zone menu, the level select): pictures of 4 by 3 cells, each with a palette line of its own (it goes on line 2). Each icon is a resource by itself
// (res/S2Menu/Icon<N>, Kosinski: tools/split_menu_icons.pl made them from the final game's set), and a menu loads the ones it shows into video memory (a
// slot of 12 tiles for each, from tile $80), not the whole set.
#define MENUICON_WORDS 12
#define MENUICON_COUNT 18
#define MENUICON_SPECIAL 12    // (the special stage's)
#define MENUICON_PLAYED 13     // (the crossed-out "played" one)
#define MENUICON_SOUND_TEST 14 // (the picture of the sound test)
#define MENUICON_SSZ 15        // (Sand Shower's and Cyber City's: drawn, tools/make_menu_icon_ssz.pl and _ccz.pl)
#define MENUICON_CCZ 16
#define MENUICON_WZ 17         // (Wood Zone's: tools/make_menu_icon_wz.pl)
#define MENUICON_HPZ 3         // (Hidden Palace's: the set's "spare" one, which is its picture)
#define MENUICON_SLOTS 2       // (the slots a menu can show at once: the versus zone menu has the one chosen and the crossed-out)
void MenuIcons_Init(void);                  // a menu begins: whatever was loaded is gone (the screen was cleared)
void MenuIcons_Load(int icon, int slot);    // the icon's art into the slot's tiles, if it is not there already
void MenuIcons_SetPalette(int icon);        // the icon's colours into line 2 (now, not faded)
uint16_t MenuIcons_Word(int slot, int cell); // a cell (0 to 11, row by row) of the icon that is in the slot: a name table word

#endif //_MENUICONS_H
