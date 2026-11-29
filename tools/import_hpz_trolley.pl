#!/usr/bin/perl
# Makes Hidden Palace's cable trolley (the gold wheeled trolley that rides a diagonal cable, with a rocket flame while it is pulled, a chain of round links and the grabber hook at its end) from the user's crop of the
# Sonic 2 (2013) Hidden Palace objects sheet (sprites ripped by Kurai, sheet by Dolphman: credit Sega and Sonic Team if used). The bottom row of the sheet is the art as it is; the top row is only its horizontal
# flip, so only the bottom row is made (the object flips itself for its facing). Colours are matched exactly to the palette lines the level has: the golds on line 2; the black, greys and white on line 1 (the same
# indices as Sonic's line 0, but line 1 does not flash with Super Sonic); the rocket flame on line 0 (red 12, Tails' oranges 14 and 15, white 6), where the sheet's yellow core is line 0's red (index 12). A tile
# whose pixels need two lines is drawn as two pieces, one for each (they overlap), and tiles that are alike, flipped or not, are one tile of art.
# Writes res/Art/HPZTrolley (raw tiles: the frames' tiles one after another), res/Mappings/HPZTrolley (the frames) and src/Object/HPZTrolleyFrames.h (where each frame's tiles are in the art, and how many).
# Frames (frame 0 is empty: a multi-draw object's main sprite 0 is none): 1 and 2 the body (two poses of its wheels), 3 and 4 the rocket flame (big, small), 5 a link of the chain, 6 the hook. The tile words carry
# where each frame's tiles are in the object's VRAM window (the body's at 0, the flame's at 43, the link's at 47 and the hook's at 48: 57 tiles); the object brings a frame's tiles to its place.
#   usage: import_hpz_trolley.pl <the sheet's crop (png or ppm)>   (run in the Sonic 2 folder; it needs ImageMagick's `magick` to read a png)
use strict;
use warnings;

my $src = shift or die "usage: $0 <crop image>\n";
my $ppm = $src;
if ($src !~ /\.ppm$/i) {
    $ppm = "/tmp/hpz_trolley_crop_$$.ppm";
    system('magick', $src, '-depth', '8', $ppm) == 0 or die "magick failed\n";
}
open my $in, '<:raw', $ppm or die "$ppm: $!\n";
local $/;
my $data = <$in>;
close $in;
$data =~ s/^P6\s+(\d+)\s+(\d+)\s+(\d+)\s// or die "not a P6 ppm\n";
my ($W, $H) = ($1, $2);
sub px { my ($x, $y) = @_; my $i = ($y * $W + $x) * 3; return unpack('C3', substr($data, $i, 3)) }
sub third { my $v = shift; my $n = int($v / 32 + 0.5); return $n > 7 ? 7 : $n }

# the palette lines: HPZ's 1 to 3 from its file, Sonic's 0 from its own (res/S2Palette/Sonic)
sub lines_of {
    my ($file, $first) = @_;
    open my $pf, '<:raw', $file or die "$file: $!\n";
    my @words = unpack('n*', <$pf>);
    close $pf;
    my @l;
    for my $i (0 .. $#words) { $l[$first + int($i / 16)][$i % 16] = join(',', ($words[$i] >> 1) & 7, ($words[$i] >> 5) & 7, ($words[$i] >> 9) & 7) }
    return @l;
}
my @line = lines_of('res/S2Palette/HPZ', 1);
my @sonic = lines_of('res/S2Palette/Sonic', 0);
$line[0] = $sonic[0];
sub is_gold { my ($r, $g, $b) = split /,/, shift; return $r > $g && $g > $b && !($r == 7 && $g == 5 && $b == 0) && !($r == 7 && $g == 4 && $b == 0) }
# a colour as (line, index): `$flame` is the rocket flame's (all line 0, its yellow is red), else golds on line 2 and the rest on line 1
sub place {
    my ($key, $flame) = @_;
    $key = '7,0,0' if $flame && $key eq '7,7,0';
    my @order = $flame ? (0) : is_gold($key) ? (2, 3) : (1, 0);
    for my $l (@order) { for my $i (1 .. 15) { return ($l, $i) if $line[$l][$i] eq $key } }
    die "a colour of the crop is on no palette line it may use: $key" . ($flame ? ' (flame)' : '') . "\n";
}
my %placed;
sub canvas {
    my ($x0, $y0, $w, $h, $flame) = @_;
    my @c;
    for my $y (0 .. $h - 1) {
        for my $x (0 .. $w - 1) {
            my @p = px($x0 + $x, $y0 + $y);
            next if "@p" eq '255 0 255' || "@p" eq '148 175 198' || "@p" eq '85 108 140';
            my $key = join(',', map { third($_) } @p);
            $c[$y][$x] = $placed{($flame ? 'f' : 'n') . "|$key"} //= [ place($key, $flame) ];
        }
    }
    return \@c;
}
sub piece { my ($y, $size, $tile, $x) = @_; return pack('cCnnn', $y, $size, $tile, $tile, $x & 0xFFFF) }

# a frame: each non-empty 8 by 8 tile of each line is a piece; alike tiles (flipped across or down or both) are one tile of art. The tile numbers are from the frame's own window (the object brings the frame's
# tiles to its start), the origin is the sprite's pixel (ox, oy)
sub frame {
    my ($x0, $y0, $w, $h, $ox, $oy, $flame, $base) = @_;
    my $c = canvas($x0, $y0, $w, $h, $flame);
    my (%seen, @pieces, @art);
    for my $ty (0 .. int(($h + 7) / 8) - 1) { for my $tx (0 .. int(($w + 7) / 8) - 1) {
        my %planes;
        for my $y (0 .. 7) { for my $x (0 .. 7) { my $p = $c->[$ty * 8 + $y][$tx * 8 + $x]; $planes{$p->[0]}[$y][$x] = $p->[1] if $p } }
        for my $line (sort { $a <=> $b } keys %planes) {
            my @t = map { my $y = $_; [ map { $planes{$line}[$y][$_] // 0 } 0 .. 7 ] } 0 .. 7;
            my $row = sub { join '', map { sprintf '%x', $_ } @_ };
            my @form = ( join('/', map { $row->(@$_) } @t), join('/', map { $row->(reverse @$_) } @t),
                         join('/', map { $row->(@$_) } reverse @t), join('/', map { $row->(reverse @$_) } reverse @t) );
            my ($idx, $flip);
            for my $k (0 .. 3) { if (defined $seen{$form[$k]}) { $idx = $seen{$form[$k]}; $flip = (0, 0x0800, 0x1000, 0x1800)[$k]; last } }
            if (!defined $idx) {
                $idx = scalar @art; $flip = 0; $seen{$form[0]} = $idx;
                my $bytes = '';
                for my $y (0 .. 7) { for my $x (0 .. 3) { $bytes .= chr(($t[$y][$x * 2] << 4) | $t[$y][$x * 2 + 1]) } }
                push @art, $bytes;
            }
            push @pieces, piece($ty * 8 - $oy, 0, ($base + $idx) | ($line << 13) | $flip, $tx * 8 - $ox);
        }
    } }
    return (pack('n', scalar @pieces) . join('', @pieces), join('', @art), scalar @art);
}

# the bottom row of the sheet (the user's "main body" crop is its offset 5, 61), the chain's link and the hook
my @frames = (
    undef,                                 # 0 nothing
    [ 7, 63, 40, 54, 20, 27, 0, 0 ],       # 1 the body, first pose: its origin the middle of the body
    [ 49, 63, 40, 54, 20, 27, 0, 0 ],      # 2 the second pose
    [ 91, 63, 11, 15, 5, 0, 1, 43 ],       # 3 the rocket flame, big: its origin the middle of its top (where it leaves the body)
    [ 105, 63, 7, 10, 3, 0, 1, 43 ],       # 4 the small one
    [ 17, 124, 6, 6, 3, 3, 0, 47 ],        # 5 a link of the chain
    [ 23, 118, 22, 21, 11, 0, 0, 48 ],     # 6 the hook: its origin the middle of its top (where the chain ends)
);
my ($art, $map_frames, $steps) = ('', [], '');
my @where;
for my $f (@frames) {
    my ($m, $t, $n) = $f ? frame(@$f) : (pack('n', 0), '', 0);
    push @$map_frames, $m;
    push @where, [ length($art) / 32, $n ];
    $art .= $t;
}
open my $o, '>:raw', 'res/Art/HPZTrolley' or die $!;
print $o $art;
close $o;
my $map = '';
my $offset = 2 * @$map_frames;
for my $fr (@$map_frames) { $map .= pack('n', $offset); $offset += length $fr }
$map .= $_ for @$map_frames;
open $o, '>:raw', 'res/Mappings/HPZTrolley' or die $!;
print $o $map;
close $o;
open $o, '>', 'src/Object/HPZTrolleyFrames.h' or die $!;
print $o "// Made by tools/import_hpz_trolley.pl (do not edit): where each frame's tiles are in the art (the first tile, how many); frame 0 nothing, 1 and 2 the body, 3 and 4 the rocket flame, 5 a chain link, 6 the hook.\n";
print $o "static const uint16_t HPZTrolley_Tiles[" . scalar(@where) . "][2] = {\n";
print $o "\t{ $_->[0], $_->[1] },\n" for @where;
print $o "};\n";
close $o;
printf "frame %d: %d tiles at %d\n", $_, $where[$_][1], $where[$_][0] for 0 .. $#where;
printf "%d tiles in the file\n", length($art) / 32;
