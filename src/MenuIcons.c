// The zone icons of the menus: see MenuIcons.h
#include "MenuIcons.h"
#include "Kosinski.h"
#include "Palette.h"
#include "Backend/VDP.h"

#include "Resource/S2Menu/Icon0.h"
#include "Resource/S2Menu/Icon1.h"
#include "Resource/S2Menu/Icon2.h"
#include "Resource/S2Menu/Icon3.h"
#include "Resource/S2Menu/Icon4.h"
#include "Resource/S2Menu/Icon5.h"
#include "Resource/S2Menu/Icon6.h"
#include "Resource/S2Menu/Icon7.h"
#include "Resource/S2Menu/Icon8.h"
#include "Resource/S2Menu/Icon9.h"
#include "Resource/S2Menu/Icon10.h"
#include "Resource/S2Menu/Icon11.h"
#include "Resource/S2Menu/Icon12.h"
#include "Resource/S2Menu/Icon13.h"
#include "Resource/S2Menu/Icon14.h"
#include "Resource/S2Menu/Icon15.h"
#include "Resource/S2Menu/Icon16.h"
#include "Resource/S2Menu/Icon17.h"
#include "Resource/S2Palette/LevelIcons.h"
#include "Resource/S2Palette/IconPalette15.h"
#include "Resource/S2Palette/IconPalette16.h"
#include "Resource/S2Palette/IconPalette17.h"

#define ICON_TILE 0x80 // (the first slot's first tile: the slots follow, 12 tiles each)

static const uint8_t *const icon_data[MENUICON_COUNT] = {
    S2Menu_Icon0, S2Menu_Icon1, S2Menu_Icon2, S2Menu_Icon3, S2Menu_Icon4, S2Menu_Icon5, S2Menu_Icon6, S2Menu_Icon7,
    S2Menu_Icon8, S2Menu_Icon9, S2Menu_Icon10, S2Menu_Icon11, S2Menu_Icon12, S2Menu_Icon13, S2Menu_Icon14, S2Menu_Icon15, S2Menu_Icon16, S2Menu_Icon17,
};

static int slot_icon[MENUICON_SLOTS] = { -1, -1 };
static uint16_t slot_words[MENUICON_SLOTS][MENUICON_WORDS];

void MenuIcons_Init(void) {
    for (int i = 0; i < MENUICON_SLOTS; i++)
        slot_icon[i] = -1;
}

// An icon's data (what KosDec gives): the number of its tiles, its 12 cells' words (the flags and the tile counted from its own first), then the tiles
void MenuIcons_Load(int icon, int slot) {
    if (icon < 0 || icon >= MENUICON_COUNT || slot < 0 || slot >= MENUICON_SLOTS || slot_icon[slot] == icon)
        return;
    static uint8_t data[1 + MENUICON_WORDS * 2 + MENUICON_WORDS * 32 + 64];
    KosDec(icon_data[icon], data);
    const int tiles = data[0];
    const int base = ICON_TILE + slot * MENUICON_WORDS;
    for (int i = 0; i < MENUICON_WORDS; i++) {
        const uint16_t w = (uint16_t)((data[1 + i * 2] << 8) | data[2 + i * 2]);
        slot_words[slot][i] = (uint16_t)((w & 0xF800) | (base + (w & 0x7FF)));
    }
    VDP_SeekVRAM((size_t)base * 32);
    VDP_WriteVRAM(data + 1 + MENUICON_WORDS * 2, (size_t)tiles * 32);
    slot_icon[slot] = icon;
}

void MenuIcons_SetPalette(int icon) {
    if (icon < 0 || icon >= MENUICON_COUNT)
        return;
    for (int i = 0; i < 16; i++) {
        const uint8_t *own = icon == 15 ? S2Palette_IconPalette15 : icon == 16 ? S2Palette_IconPalette16 : S2Palette_IconPalette17; // (the icons drawn here have a palette file each)
        const uint16_t c = icon >= 15 ? (uint16_t)((own[i * 2] << 8) | own[i * 2 + 1])
                                      : (uint16_t)((S2Palette_LevelIcons[(icon * 16 + i) * 2] << 8) | S2Palette_LevelIcons[(icon * 16 + i) * 2 + 1]);
        dry_palette[2][i] = dry_palette_dup[2][i] = c;
    }
}

uint16_t MenuIcons_Word(int slot, int cell) {
    return slot_words[slot][cell];
}
