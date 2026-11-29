#ifndef _GM_S2CREDITS_H
#define _GM_S2CREDITS_H

#include <stdint.h>

/// The final game's credits (EndgameCredits, s2.asm line 13147): the 21 screens of text with their fades, then the "Sonic the Hedgehog 2" end image with its flashing palette. It ends with the SEGA screen as the mode.
/// The ending calls it when its cut scene has set the trigger.
void S2Credits_Run(void);

/// The credit font's tiles for a text, as the final's creditText macro encodes it: each capital is two tiles (its left half and its right half), a few characters are special. Returns how many tiles it wrote.
int S2Credits_Encode(const char *text, uint8_t *tiles, int max);

#endif //_GM_S2CREDITS_H
