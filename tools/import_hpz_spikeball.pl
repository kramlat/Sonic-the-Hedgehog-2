#!/usr/bin/perl
# Makes Hidden Palace's spiked ball (the end of a rotator's or a swing's chain; the boss's weapon later) from the Sonic 2 (2013) Hidden Palace objects sheet (sprites ripped by Kurai, sheet by Dolphman: credit Sega and
# Sonic Team if used). The sheet has the ball in three sizes (32, 40 and 48 pixels across); they are drawn in the colours of palette line 0, Sonic's (black 1, white 6, greys 7, 8 and 9, the highlight 10 and the
# reds 12 and 13: all eight of the ball's colours are in that line).
# Writes res/Art/HPZSpikeBall (raw tiles, written to VRAM by the object: the frames' pieces one after the other, a piece's tiles a column at a time as the VDP draws them) and res/Mappings/HPZSpikeBall (3 frames).
#   usage: import_hpz_spikeball.pl <the sheet's image (png or ppm)>   (run in the Sonic 2 folder; it needs ImageMagick's `magick` to read a png)
use strict;
use warnings;

my $src = shift or die "usage: $0 <sheet image>\n";
my $ppm = $src;
if ($src !~ /\.ppm$/i) {
    $ppm = "/tmp/hpz_spikeball_sheet_$$.ppm";
    system('magick', $src, '-depth', '8', $ppm) == 0 or die "magick failed\n";
}
open my $in, '<:raw', $ppm or die "$ppm: $!\n";
local $/;
my $data = <$in>;
close $in;
$data =~ s/^P6\s+(\d+)\s+(\d+)\s+(\d+)\s// or die "not a P6 ppm\n";
my ($W, $H) = ($1, $2);
sub px { my ($x, $y) = @_; my $i = ($y * $W + $x) * 3; return unpack('C3', substr($data, $i, 3)) }

# where the three balls are on the sheet (found by looking: the sheet is 2065 pixels wide), top left and size
my @balls = ([1238, 3744, 32], [1276, 3740, 40], [1323, 3736, 48]);

# a sheet colour as an index of palette line 0 (0 is transparent): the sheet draws 3 bits of each colour as 32 times its value
my %index = ('0,0,0' => 1, '7,7,7' => 6, '5,5,5' => 7, '4,4,4' => 8, '2,2,2' => 9, '7,5,4' => 10, '7,0,0' => 12, '4,0,0' => 13);
sub index_of {
    my ($r, $g, $b) = @_;
    return 0 if $r > 240 && $b > 240 && $g < 20; # the sheet's magenta
    my $key = join(',', int($r / 32), int($g / 32), int($b / 32));
    return $index{$key} // die "a colour of the ball is not in palette line 0: $key\n";
}

# the pieces of a w by h tiles frame: up to 4 by 4 tiles each, from the top left; a piece has its tiles a column at a time
sub pieces {
    my ($wt, $ht) = @_;
    my @p;
    for (my $ty = 0; $ty < $ht; $ty += 4) {
        for (my $tx = 0; $tx < $wt; $tx += 4) {
            my $cw = $wt - $tx < 4 ? $wt - $tx : 4;
            my $ch = $ht - $ty < 4 ? $ht - $ty : 4;
            push @p, [$tx, $ty, $cw, $ch];
        }
    }
    return @p;
}
sub tile {
    my ($c, $tx, $ty) = @_;
    my $out = '';
    for my $y (0 .. 7) {
        for my $x (0 .. 3) {
            $out .= chr(($c->[$ty * 8 + $y]->[$tx * 8 + $x * 2] << 4) | $c->[$ty * 8 + $y]->[$tx * 8 + $x * 2 + 1]);
        }
    }
    return $out;
}
sub piece { my ($y, $size, $tile, $x) = @_; return pack('cCnnn', $y, $size, $tile, $tile, $x & 0xFFFF) }

my $art = "";
my @frames;
my $tiles = 0;
for my $b (@balls) {
    my ($x0, $y0, $s) = @$b;
    my $canvas = [ map { my $y = $_; [ map { index_of(px($x0 + $_, $y0 + $y)) } 0 .. $s - 1 ] } 0 .. $s - 1 ];
    my $wt = $s / 8;
    my $body = '';
    my $n = 0;
    for my $p (pieces($wt, $wt)) {
        my ($tx, $ty, $cw, $ch) = @$p;
        $body .= piece($ty * 8 - $s / 2, (($cw - 1) << 2) | ($ch - 1), $tiles, $tx * 8 - $s / 2);
        for my $cx (0 .. $cw - 1) { for my $cy (0 .. $ch - 1) { $art .= tile($canvas, $tx + $cx, $ty + $cy); $tiles++ } }
        $n++;
    }
    push @frames, pack('n', $n) . $body;
}
open my $o, '>:raw', 'res/Art/HPZSpikeBall' or die $!;
print $o $art;
close $o;
my $map = '';
my $offset = 2 * @frames;
for my $fr (@frames) { $map .= pack('n', $offset); $offset += length $fr }
$map .= $_ for @frames;
open $o, '>:raw', 'res/Mappings/HPZSpikeBall' or die $!;
print $o $map;
close $o;
print "$tiles tiles in ", scalar(@frames), " frames\n";
