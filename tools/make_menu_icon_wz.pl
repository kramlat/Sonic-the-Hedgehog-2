#!/usr/bin/perl
# Writes res/S2Menu/Icon17 (Wood Zone's menu icon, in the form split_menu_icons.pl makes, Kosinski-compressed) and res/S2Palette/IconPalette17 (its palette line, 16 words): 32 by 24 pixels drawn here from the zone's own
# scenery (the user's screenshot): the dark jungle behind with its hanging vines and far trunks, the great tree with its bark and the arched hollow in it, the wooden ledge and the bright leaves in front.
# Needs kosenc in TOOLS (default ./tools-bin).   usage: make_menu_icon_wz.pl   (run in the Sonic 2 folder)
use strict;
use warnings;
my ($W, $H) = (32, 24);
my @pal = ([0,0,0], [0,73,73], [0,109,73], [0,36,36], [73,36,109], [36,219,36], [0,146,0], [0,73,0], [146,73,36], [182,109,73], [73,36,0], [36,0,0], [219,146,109], [109,182,36], [255,255,255], [0,0,0]);
my @px; for my $y (0 .. $H - 1) { for my $x (0 .. $W - 1) { $px[$y][$x] = 1; } }
sub put { my ($x, $y, $c) = @_; $px[$y][$x] = $c if $x >= 0 && $x < $W && $y >= 0 && $y < $H; }
sub rect { my ($x0, $y0, $x1, $y1, $c) = @_; for my $y ($y0 .. $y1) { for my $x ($x0 .. $x1) { put($x, $y, $c); } } }
# the jungle behind: dark with lighter hanging leaves and far trunks
for my $y (0 .. 23) { for my $x (0 .. 31) { $px[$y][$x] = (($x * 5 + $y * 3) % 11 < 2) ? 2 : (($x + $y) % 9 == 0 ? 3 : 1); } }
for my $y (0 .. 15) { put(3, $y, 4); put(4, $y, 4); put(10, $y, 4) if $y < 12; }
for my $x (0 .. 15) { my $d = 2 + int(2 * sin($x / 2.5)); put($x, $d, 2); put($x, $d + 1, 6) if $x % 2; }
# the great tree on the right: bark with vertical grain, a lit edge on the left
for my $y (0 .. 23) { for my $x (17 .. 31) {
    my $g = ($x * 7 + int($y / 3)) % 5;
    $px[$y][$x] = $g == 0 ? 10 : ($g < 3 ? 8 : 9);
    $px[$y][$x] = 9 if $x == 17; $px[$y][$x] = 10 if $x == 31;
} }
# the hollow: an arch with a lit rim, dark inside
for my $y (6 .. 14) { for my $x (19 .. 26) {
    my ($dx, $dy) = ($x - 22.5, $y - 11);
    my $in = $y >= 10 ? (abs($dx) <= 3.5) : (($dx * $dx) / 12.25 + (($y - 10) ** 2) / 16 <= 1);
    my $rim = $y >= 10 ? (abs($dx) <= 4.5) : (($dx * $dx) / 20.25 + (($y - 10) ** 2) / 25 <= 1);
    $px[$y][$x] = 12 if $rim && !$in; $px[$y][$x] = $x % 2 ? 11 : 10 if $in;
} }
# the ledge: the bark goes on to the left under the bush, the top a lit edge
for my $y (14 .. 23) { for my $x (6 .. 17) {
    my $g = ($x * 7 + int($y / 3)) % 5;
    $px[$y][$x] = $y == 14 ? 12 : ($g == 0 ? 10 : ($g < 3 ? 8 : 9));
} }
# the bright leaves in front, lower left
for my $y (13 .. 23) { for my $x (0 .. 10) {
    my ($dx, $dy) = ($x - 4, $y - 19); next if $dx * $dx / 30 + $dy * $dy / 36 > 1.1 && $y < 18;
    my $f = (($x * 2 + $y * 3) % 7);
    $px[$y][$x] = $f < 2 ? 13 : ($f < 4 ? 5 : ($f < 6 ? 6 : 7));
} }
for my $p ([2, 14], [5, 13], [8, 15], [3, 17], [7, 18]) { put($p->[0], $p->[1], 13); put($p->[0] + 1, $p->[1], 5); }
my $tools = $ENV{TOOLS} // './tools-bin';
my @tiles;
for my $t (0 .. 11) {
    my ($tr, $tc) = (int($t / 4), $t % 4); my $bytes = '';
    for my $r (0 .. 7) { for my $c (0 .. 3) { $bytes .= chr(($px[$tr * 8 + $r][$tc * 8 + $c * 2] << 4) | $px[$tr * 8 + $r][$tc * 8 + $c * 2 + 1]); } }
    push @tiles, $bytes;
}
my $blob = pack('C', 12) . pack('n*', map { 0x4000 | $_ } 0 .. 11) . join('', @tiles);   # (palette line 2, as the other icons' cells have it)
open my $o, '>:raw', '/tmp/icon17.raw' or die; print $o $blob; close $o;
system("$tools/kosenc /tmp/icon17.raw res/S2Menu/Icon17 >/dev/null") == 0 or die "kosenc\n";
open my $pf, '>:raw', 'res/S2Palette/IconPalette17' or die;
print $pf pack('n*', map { (int($_->[2] * 7 / 255 + 0.5) << 9) | (int($_->[1] * 7 / 255 + 0.5) << 5) | (int($_->[0] * 7 / 255 + 0.5) << 1) } @pal);
close $pf;
open my $pp, '>', '/tmp/menu_icon_wz.ppm' or die; print $pp "P6 $W $H 255\n";
for my $y (0 .. $H - 1) { for my $x (0 .. $W - 1) { print $pp pack('CCC', @{ $pal[$px[$y][$x]] }); } } close $pp;
