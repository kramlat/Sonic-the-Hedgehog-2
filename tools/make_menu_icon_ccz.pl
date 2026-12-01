#!/usr/bin/perl
# Writes res/S2Menu/Icon16 (Cyber City's menu icon, in the form split_menu_icons.pl makes, Kosinski-compressed) and res/S2Palette/IconPalette16 (its palette line, 16 words): 32 by 24 pixels drawn here from the zone's own
# scenery (the user's screenshot): the dark blue machine wall with its panels, the green circuit board and its stripes, the orange lights, the riveted square panel, the purple floor with its rising ramp and the
# olive pipework and purple plates under it. Needs kosenc in TOOLS (default ./tools-bin).   usage: make_menu_icon_ccz.pl   (run in the Sonic 2 folder)
use strict;
use warnings;
my ($W, $H) = (32, 24);
my @pal = ([0,0,0], [36,0,109], [73,36,146], [0,0,73], [0,73,0], [0,146,0], [255,109,0], [219,36,0], [182,109,219], [109,73,146], [73,36,109], [146,146,73], [73,73,36], [146,146,182], [0,0,0], [255,255,255]);
my @px; for my $y (0 .. $H - 1) { for my $x (0 .. $W - 1) { $px[$y][$x] = 1; } }
sub put { my ($x, $y, $c) = @_; $px[$y][$x] = $c if $x >= 0 && $x < $W && $y >= 0 && $y < $H; }
sub rect { my ($x0, $y0, $x1, $y1, $c) = @_; for my $y ($y0 .. $y1) { for my $x ($x0 .. $x1) { put($x, $y, $c); } } }
# the machine wall: plates with their seams
for my $y (0 .. 13) { for my $x (0 .. $W - 1) { $px[$y][$x] = (($x % 11) == 0 || ($y % 9) == 0) ? 3 : ((($x + $y) % 13 == 0) ? 2 : 1); } }
# the green circuit board and its stripes
rect(10, 2, 21, 13, 4);
for my $x (10 .. 21) { for my $y (2 .. 13) { put($x, $y, 5) if $x % 3 == 1; } }
rect(10, 6, 21, 6, 12); rect(10, 10, 21, 10, 12);
# the square panel with its four rivets
rect(13, 4, 20, 11, 9); rect(14, 5, 19, 10, 10); rect(13, 4, 20, 4, 8); rect(13, 4, 13, 11, 8);
for my $p ([15, 6], [18, 6], [15, 9], [18, 9]) { put($p->[0], $p->[1], 13); }
# the lights: a big orange one and a small one
for my $y (2 .. 9) { for my $x (1 .. 9) { my ($dx, $dy) = ($x - 5, $y - 5.5); next if $dx * $dx + $dy * $dy > 7.5; $px[$y][$x] = ($dx < 0 && $dy < 0) ? 6 : 7; } }
for my $y (3 .. 7) { for my $x (24 .. 29) { my ($dx, $dy) = ($x - 26.5, $y - 5); next if $dx * $dx + $dy * $dy > 4.5; $px[$y][$x] = ($dx < 0 && $dy < 0) ? 6 : 7; } }
# the floor: a lit top edge, with the ramp rising to the right
for my $x (0 .. $W - 1) { my $top = $x < 22 ? 14 : 14 - int(($x - 22) * 0.55); $top = 10 if $top < 10; for my $y ($top .. 23) { $px[$y][$x] = $y == $top ? 15 : ($y == $top + 1 ? 8 : 9); } }
# under it: the pipework band, olive with dark stripes, and the plates with their slots
for my $y (17 .. 19) { for my $x (0 .. $W - 1) { $px[$y][$x] = ($y == 18) ? (($x % 4 < 2) ? 11 : 12) : 11; } }
for my $x (0 .. $W - 1) { put($x, 17, 12) if $x % 5 == 0; put($x, 19, 12); }
for my $y (21 .. 23) { for my $x (0 .. $W - 1) { $px[$y][$x] = ($x % 10 < 6) ? 10 : 9; } }
for my $s ([2, 21], [3, 22], [4, 21], [5, 22], [14, 22], [15, 21], [16, 22], [24, 21], [25, 22], [26, 21]) { put($s->[0], $s->[1], 14); }
rect(12, 16, 13, 23, 10); put(12, 20, 7); put(13, 20, 7);   # a pillar with its red slot
my $tools = $ENV{TOOLS} // './tools-bin';
my @tiles;
for my $t (0 .. 11) {
    my ($tr, $tc) = (int($t / 4), $t % 4); my $bytes = '';
    for my $r (0 .. 7) { for my $c (0 .. 3) { $bytes .= chr(($px[$tr * 8 + $r][$tc * 8 + $c * 2] << 4) | $px[$tr * 8 + $r][$tc * 8 + $c * 2 + 1]); } }
    push @tiles, $bytes;
}
my $blob = pack('C', 12) . pack('n*', map { 0x4000 | $_ } 0 .. 11) . join('', @tiles);   # (palette line 2, as the other icons' cells have it)
open my $o, '>:raw', '/tmp/icon16.raw' or die; print $o $blob; close $o;
system("$tools/kosenc /tmp/icon16.raw res/S2Menu/Icon16 >/dev/null") == 0 or die "kosenc\n";
open my $pf, '>:raw', 'res/S2Palette/IconPalette16' or die;
print $pf pack('n*', map { (int($_->[2] * 7 / 255 + 0.5) << 9) | (int($_->[1] * 7 / 255 + 0.5) << 5) | (int($_->[0] * 7 / 255 + 0.5) << 1) } @pal);
close $pf;
open my $pp, '>', '/tmp/menu_icon_ccz.ppm' or die; print $pp "P6 $W $H 255\n";
for my $y (0 .. $H - 1) { for my $x (0 .. $W - 1) { print $pp pack('CCC', @{ $pal[$px[$y][$x]] }); } } close $pp;
