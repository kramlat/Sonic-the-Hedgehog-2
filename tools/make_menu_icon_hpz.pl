#!/usr/bin/perl
# Writes res/S2Menu/Icon15 (the icon in the form split_menu_icons.pl makes, Kosinski-compressed) and res/S2Palette/LevelIconsExtra (its palette line, 16 words: the extra icons') : the menu icon of Hidden Palace (4 by 3 cells of 8 by 8 pixels = 32 by 24), drawn here: a violet cavern behind, the level's gold facets at the sides, the green emerald on its gold pedestal.
# The tiles are in the order the icon's cells are (row by row); the 16 colours are its own palette line (the menus give each icon one). Needs kosenc in TOOLS (default ./tools-bin).   usage: make_menu_icon_hpz.pl   (run in the Sonic 2 folder)
use strict;
use warnings;
my ($W, $H) = (32, 24);
my @pal = ([0,0,0], [73,0,146], [109,36,182], [146,73,219], [146,109,0], [219,182,36], [255,255,109], [0,146,36], [36,219,73], [182,255,146], [255,255,255], [36,0,36], [36,0,73], [73,0,146], [73,0,146], [73,0,146]);
my @px; for my $y (0 .. $H - 1) { for my $x (0 .. $W - 1) { $px[$y][$x] = 1; } }
# the cavern: a lattice of diamonds in three violets
for my $y (0 .. $H - 1) { for my $x (0 .. $W - 1) {
    my $u = ($x + $y) % 8; my $v = ($x - $y + 64) % 8;
    $px[$y][$x] = ($u == 0 || $v == 0) ? 12 : (($u < 4) == ($v < 4) ? 2 : 1);
    $px[$y][$x] = 3 if ($u == 1 && $v == 1);
} }
# the gold facets at the sides: a wall each, jagged, with lit and shaded faces
for my $y (0 .. $H - 1) {
    my $lw = 5 + int(2.5 * sin($y / 3.0)) + ($y > 14 ? 2 : 0);
    for my $x (0 .. $lw) { my $f = (($x * 3 + $y) % 9); $px[$y][$x] = $x == $lw ? 11 : ($f < 3 ? 6 : ($f < 6 ? 5 : 4)); }
    for my $k (0 .. $lw) { my $x = $W - 1 - $k; my $f = (($k * 3 + $y * 2) % 9); $px[$y][$x] = $k == $lw ? 11 : ($f < 3 ? 6 : ($f < 6 ? 5 : 4)); }
}
# the pedestal: a gold slab with a lit top and a shaded front
for my $y (18 .. 22) { for my $x (8 .. 23) { $px[$y][$x] = $y == 18 ? 6 : ($y == 22 ? 11 : ($y < 20 ? 5 : 4)); } }
for my $x (8 .. 23) { $px[18][$x] = 6; $px[17][$x] = 11 if $x > 9 && $x < 22; }
# the emerald: an octagon with facets, a bright corner and a dark one, outlined
my ($cx, $cy, $r) = (15.5, 9.5, 8);
for my $y (0 .. $H - 1) { for my $x (0 .. $W - 1) {
    my ($dx, $dy) = ($x - $cx, $y - $cy);
    my $d = abs($dx) + abs($dy) * 0.75; my $m = (abs($dx) > abs($dy) ? abs($dx) : abs($dy));
    next if $d > $r + 1 || $m > $r - 1 + 0.5;
    my $edge = ($d > $r - 0.6 || $m > $r - 1.2);
    my $c = 8;
    $c = 9 if $dx + $dy < -5;                                  # the lit upper left
    $c = 7 if $dx + $dy > 4;                                   # the shaded lower right
    $c = 7 if abs($dx) < 1 && $dy > 1;                         # a facet's edge
    $c = 9 if abs($dx - 1) < 0.6 && $dy < -1;
    $c = 10 if $x == 12 && $y >= 4 && $y <= 6;                 # a glint
    $px[$y][$x] = $edge ? 11 : $c;
} }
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
open my $pf, '>:raw', 'res/S2Palette/LevelIconsExtra' or die;
print $pf pack('n*', map { (int($_->[2] * 7 / 255 + 0.5) << 9) | (int($_->[1] * 7 / 255 + 0.5) << 5) | (int($_->[0] * 7 / 255 + 0.5) << 1) } @pal);
close $pf;
# a preview
open my $pp, '>', '/tmp/menu_icon_hpz.ppm' or die; print $pp "P6 $W $H 255\n";
for my $y (0 .. $H - 1) { for my $x (0 .. $W - 1) { print $pp pack('CCC', @{ $pal[$px[$y][$x]] }); } } close $pp;
