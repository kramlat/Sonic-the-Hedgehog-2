#!/usr/bin/perl
# Makes res/Mappings/HPZSwing, the mappings of Hidden Palace's swinging platform and rotating platforms (objects 15 and 83, as Sand Shower's, Oil Ocean's and Aquatic Ruin's swing is drawn; the objects' frames are the same
# in all of them: 0 the platform, 1 a link of the chain, 2 the hub, 3 nothing). All of it is the level's own art: the platform is 8 by 8 tiles of the level's art (the third line of the palette for the gold beam, the
# fourth for the green cup under it: tiles found by matching the 2013 sheet's platform with the tileset: 21, 2, 5, 702-706), the links and the hub are the bridge's round green balls (the bridge's art, loaded at $300:
# the dark ball is its frame 0, the bright one its frame 2). The mappings' tile words say everything (the object's own art tile is 0).
#   usage: make_hpz_swing.pl   (run in the Sonic 2 folder)
use strict;
use warnings;

sub piece { my ($y, $size, $tile, $x) = @_; return pack('cCnnn', $y, $size, $tile, $tile, $x & 0xFFFF) }
my ($beam, $cup) = (0x4000, 0x6000);   # (palette line 2, palette line 3, no priority)
my $X = 0x0800;                        # flip across
# the platform, 64 by 16: a row of beam tiles over a row of cup tiles
my @top = ([21, 0], [2, 0], [5, 0], [5, $X], [5, 0], [5, $X], [2, $X], [21, $X]);
my @bot = ([706, 0], [703, 0], [700, 0], [701, 0], [700, 0], [701, 0], [704, 0], [706, $X]);
my $platform = '';
for my $c (0 .. 7) {
    $platform .= piece(-8, 0, $beam | $top[$c][1] | $top[$c][0], -32 + $c * 8);
    $platform .= piece(0, 0, $cup | $bot[$c][1] | $bot[$c][0], -32 + $c * 8);
}
my @frames = (
    pack('n', 16) . $platform,
    pack('n', 1) . piece(-8, 0x05, $cup | 0x300, -8),   # a link: the bridge's dark ball
    pack('n', 1) . piece(-8, 0x05, $cup | 0x308, -8),   # the hub: its bright ball
    pack('n', 0),
);
my $map = '';
my $offset = 2 * @frames;
for my $fr (@frames) { $map .= pack('n', $offset); $offset += length $fr }
$map .= $_ for @frames;
open my $o, '>:raw', 'res/Mappings/HPZSwing' or die $!;
print $o $map;
close $o;
