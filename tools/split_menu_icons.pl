#!/usr/bin/perl
# Splits the final game's menu icon set (res/S2Menu/LevelIcons: the 170 tiles of all the icons; res/S2Menu/VsMenu2: the Enigma map of their cells, 12 for each icon) into one resource for each icon, res/S2Menu/Icon<N>,
# each Kosinski-compressed by itself, so that a menu loads the one icon it shows (12 tiles of video memory, not the 170) and more icons can be added without the set growing. An icon's data: a byte with its
# number of tiles, the 12 cells' words (the flags of the final game's map, with the tile number counted from the icon's own first tile), then its tiles (the ones shared with another icon are copied).
# Needs the engine's nem2kos, kosdec and kosenc and this folder's dump_enigma in TOOLS (default ./tools-bin).   usage: split_menu_icons.pl   (run in the Sonic 2 folder)
use strict;
use warnings;
my $tools = $ENV{TOOLS} // './tools-bin';
my $tmp = "/tmp/split_icons_$$";
system("$tools/nem2kos $tmp.kos res/S2Menu/LevelIcons >/dev/null") == 0 or die "nem2kos\n";
system("$tools/kosdec $tmp.kos $tmp.art >/dev/null") == 0 or die "kosdec\n";
system("$tools/dump_enigma res/S2Menu/VsMenu2 0x80 $tmp.map") == 0 or die "dump_enigma\n";
local $/; open my $a, '<:raw', "$tmp.art" or die; my $art = <$a>; close $a;
open my $m, '<:raw', "$tmp.map" or die; my $map = <$m>; close $m;
my @w = unpack('n*', $map);
for my $icon (0 .. 14) {
    my @cells = @w[$icon * 12 .. $icon * 12 + 11];
    my (%local, @tiles, @words);
    for my $c (@cells) {
        my $t = $c & 0x7FF;
        unless (exists $local{$t}) { $local{$t} = scalar @tiles; push @tiles, substr($art, ($t - 0x80) * 32, 32); }
        push @words, ($c & 0xF800) | $local{$t};
    }
    my $blob = pack('C', scalar @tiles) . pack('n*', @words) . join('', @tiles);
    open my $o, '>:raw', "$tmp.raw" or die; print $o $blob; close $o;
    system("$tools/kosenc $tmp.raw res/S2Menu/Icon$icon >/dev/null") == 0 or die "kosenc\n";
    printf "Icon%d: %d tiles, %d bytes\n", $icon, scalar @tiles, length $blob;
}
unlink glob("$tmp.*");
