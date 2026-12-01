// dump_enigma IN START OUT: Enigma-decodes a file (EniDec, the engine's) with the start tile added and writes the 16-bit words (big endian) as they are. Used by split_menu_icons.pl.
// Build: cc -O2 -I../ParadoxEngine/src tools/dump_enigma.c ../ParadoxEngine/src/Enigma.c -o tools-bin/dump_enigma   (from the Sonic 2 folder)
#include "Enigma.h"
#include <stdio.h>
#include <stdlib.h>
int main(int argc, char **argv) {
    if (argc != 4) { fprintf(stderr, "usage: dump_enigma IN START OUT\n"); return 1; }
    FILE *f = fopen(argv[1], "rb"); if (!f) return 1;
    static uint8_t in[1 << 16], out[1 << 16];
    size_t n = fread(in, 1, sizeof in, f); fclose(f); (void)n;
    EniDec(in, out, (uint16_t)strtol(argv[2], NULL, 0));
    f = fopen(argv[3], "wb"); if (!f) return 1;
    fwrite(out, 1, 400, f); fclose(f);   // (the menu's icon map is 200 words)
    return 0;
}
