#!/usr/bin/perl
# Writes res/S2Menu/Icon15 (Sand Shower's menu icon, in the form split_menu_icons.pl makes, Kosinski-compressed) and res/S2Palette/IconPalette15 (its palette line, 16 words): 32 by 24 pixels drawn here from the zone's
# own scenery (the user's screenshot): the deep blue sky and its clouds, the mesas on the horizon, the pale sand with its dune, the brown rock with the checkered edge, the tall saguaro and a round barrel cactus,
# and the red desert flower. Needs kosenc in TOOLS (default ./tools-bin).   usage: make_menu_icon_ssz.pl   (run in the Sonic 2 folder)
use strict;
use warnings;
my ($W, $H) = (32, 24);
my @pal = ([0,0,0], [36,0,219], [255,255,255], [182,182,255], [109,36,0], [182,109,36], [255,219,146], [219,146,73], [146,73,36], [73,36,0], [73,219,36], [0,146,0], [0,73,0], [219,36,0], [219,182,109], [0,0,0]);
my @px; for my $y (0 .. $H - 1) { for my $x (0 .. $W - 1) { $px[$y][$x] = 1; } }
sub put { my ($x, $y, $c) = @_; $px[$y][$x] = $c if $x >= 0 && $x < $W && $y >= 0 && $y < $H; }
sub rect { my ($x0, $y0, $x1, $y1, $c) = @_; for my $y ($y0 .. $y1) { for my $x ($x0 .. $x1) { put($x, $y, $c); } } }
# sky: a little lighter toward the horizon, two clouds
for my $y (0 .. 12) { for my $x (0 .. $W - 1) { $px[$y][$x] = (($x + $y) % 7 == 0 && $y > 8) ? 3 : 1; } }
for my $cl ([22, 2, 6], [4, 5, 5]) { my ($cx, $cy, $w) = @$cl; for my $dx (0 .. $w) { put($cx + $dx, $cy, 2); put($cx + $dx, $cy + 1, $dx % 3 == 0 ? 3 : 2) if $dx > 0 && $dx < $w; put($cx + $dx, $cy - 1, 2) if $dx > 1 && $dx < $w - 1; } }
# the horizon band and the mesas
rect(0, 13, 31, 14, 6);
for my $m ([18, 6], [25, 7]) { my ($mx, $mw) = @$m; for my $y (9 .. 13) { for my $x ($mx .. $mx + $mw - 1) { put($x, $y, $y == 9 ? 5 : ($x == $mx + $mw - 1 ? 4 : 5)); } } rect($mx - 1, 13, $mx + $mw, 13, 4); }
# the sand to the right: dune ripples
for my $y (15 .. 23) { for my $x (16 .. 31) { $px[$y][$x] = (($x + $y * 2) % 6 < 2) ? 7 : 6; } }
for my $x (16 .. 31) { put($x, 15, 7); }
# the rock to the left with its checkered edge
for my $y (15 .. 23) { for my $x (0 .. 16) { my $f = ($x + $y) % 7; $px[$y][$x] = $y == 15 ? (($x % 2) ? 9 : 8) : ($f < 2 ? 9 : ($f < 4 ? 8 : 14)); } }
for my $y (15 .. 23) { put(16, $y, 9); put(17, $y, 4) if $y > 15; }
# the saguaro: a trunk with two arms, lit on the left
for my $y (3 .. 14) { put(7, $y, 10); put(8, $y, 11); put(9, $y, 12); }
for my $y (6 .. 9) { put(4, $y, 10); put(5, $y, 11); } put(5, 10, 11); put(6, 10, 11);   # the left arm
for my $y (4 .. 7) { put(11, $y, 10); put(12, $y, 11); } put(10, 8, 11); put(11, 8, 11);   # the right arm
put(7, 2, 10); put(8, 2, 11); 
# the barrel cactus: a round one in front, with its ribs
for my $y (10 .. 14) { for my $x (13 .. 18) { my ($dx, $dy) = ($x - 15.5, $y - 12); next if $dx * $dx / 7 + $dy * $dy / 4.5 > 1; $px[$y][$x] = ($x == 15 || $x == 16) ? 12 : ($x < 15 ? 10 : 11); } }
put(15, 9, 13); put(16, 9, 13); put(14, 9, 13);      # (its red flower)
# the red desert flower on the rock
for my $p ([3, 12], [4, 11], [5, 12], [4, 12], [2, 11], [6, 11]) { put($p->[0], $p->[1], 13); }
my $tools = $ENV{TOOLS} // './tools-bin';
my @tiles;
for my $t (0 .. 11) {
    my ($tr, $tc) = (int($t / 4), $t % 4); my $bytes = '';
    for my $r (0 .. 7) { for my $c (0 .. 3) { $bytes .= chr(($px[$tr * 8 + $r][$tc * 8 + $c * 2] << 4) | $px[$tr * 8 + $r][$tc * 8 + $c * 2 + 1]); } }
    push @tiles, $bytes;
}
my $blob = pack('C', 12) . pack('n*', map { 0x4000 | $_ } 0 .. 11) . join('', @tiles);   # (palette line 2, as the other icons' cells have it)
open my $o, '>:raw', '/tmp/icon15.raw' or die; print $o $blob; close $o;
system("$tools/kosenc /tmp/icon15.raw res/S2Menu/Icon15 >/dev/null") == 0 or die "kosenc\n";
open my $pf, '>:raw', 'res/S2Palette/IconPalette15' or die;
print $pf pack('n*', map { (int($_->[2] * 7 / 255 + 0.5) << 9) | (int($_->[1] * 7 / 255 + 0.5) << 5) | (int($_->[0] * 7 / 255 + 0.5) << 1) } @pal);
close $pf;
open my $pp, '>', '/tmp/menu_icon_ssz.ppm' or die; print $pp "P6 $W $H 255\n";
for my $y (0 .. $H - 1) { for my $x (0 .. $W - 1) { print $pp pack('CCC', @{ $pal[$px[$y][$x]] }); } } close $pp;
