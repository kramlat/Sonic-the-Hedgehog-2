#!/usr/bin/perl
# Makes Hidden Palace's spinner parts (the mobile version's: an arch with a hub, a pole and a green ball; its spiked ball is HPZSpikeBall) from a crop of the Sonic 2 (2013) Hidden Palace objects sheet (sprites ripped
# by Kurai, sheet by Dolphman: credit Sega and Sonic Team if used). Every colour is matched exactly to a colour of the palette lines the level has (line 0 Sonic's: only the ones the spiked ball needs; lines 1 to 3 the
# level's, res/S2Palette/HPZ), golds on line 2 and everything else on line 3 where it is there. A block of 4 by 4 tiles whose pixels need more than one line is drawn as one piece for each line (the pieces overlap,
# each with only its line's pixels), so the colours are exact and the palette is left alone.
# Writes res/Art/HPZSpinner (raw tiles), src/Object/HPZSpinnerSteps.h (the 32 steps) and res/Mappings/HPZSpinner (frames: 0 the arch, 1 to 4 the green ball from 12 to 24 pixels, 5 to 8 pole pieces).
#   usage: import_hpz_spinner.pl <crop image (png or ppm)>   (run in the Sonic 2 folder; it needs ImageMagick's `magick` to read a png)
use strict;
use warnings;

my $src = shift or die "usage: $0 <crop image>\n";
my $ppm = $src;
if ($src !~ /\.ppm$/i) {
    $ppm = "/tmp/hpz_spinner_crop_$$.ppm";
    system('magick', $src, '-depth', '8', $ppm) == 0 or die "magick failed\n";
}
open my $in, '<:raw', $ppm or die "$ppm: $!\n";
local $/;
my $data = <$in>;
close $in;
$data =~ s/^P6\s+(\d+)\s+(\d+)\s+(\d+)\s// or die "not a P6 ppm\n";
my ($W, $H) = ($1, $2);
sub px { my ($x, $y) = @_; my $i = ($y * $W + $x) * 3; return unpack('C3', substr($data, $i, 3)) }
sub third { my $v = shift; my $n = int($v / 32 + 0.5); return $n > 7 ? 7 : $n }   # (the crop draws 3 bits of each colour as 32 times its value, less one at the top)

# the level's palette lines 1 to 3 (what the game loads: 16 colours each), and Sonic's line 0 as far as the spiked ball goes
open my $pf, '<:raw', 'res/S2Palette/HPZ' or die "res/S2Palette/HPZ: $!\n";
my @words = unpack('n*', <$pf>);
close $pf;
my @line;
for my $l (1 .. 3) { for my $i (0 .. 15) { my $w = $words[($l - 1) * 16 + $i]; $line[$l][$i] = join(',', ($w >> 1) & 7, ($w >> 5) & 7, ($w >> 9) & 7) } }
my %line0 = ('0,0,0' => 1, '7,7,7' => 6, '5,5,5' => 7, '4,4,4' => 8, '2,2,2' => 9, '7,5,4' => 10, '7,0,0' => 12, '4,0,0' => 13);
sub is_gold { my ($r, $g, $b) = split /,/, shift; return $r >= $g && $g > $b && $r > 0 }
# a colour as (line, index): golds on line 2, then line 3, then 1, then 0
sub place {
    my ($key, $prefer) = @_;
    my @order = $prefer ? @$prefer : is_gold($key) ? (2, 3, 1) : (3, 1, 2);
    for my $l (@order) { return (0, $line0{$key}) if $l == 0 && $line0{$key} }
    for my $l (@order) { for my $i (1 .. 15) { return ($l, $i) if $line[$l][$i] eq $key } }
    return (0, $line0{$key}) if $line0{$key};
    die "a colour of the crop is on no palette line: $key\n";
}
my %placed;

# a canvas of a w by h sprite at the crop's x, y: each pixel (line, index) or undef
sub canvas {
    my ($x0, $y0, $w, $h, $prefer) = @_;
    my @c;
    for my $y (0 .. $h - 1) {
        for my $x (0 .. $w - 1) {
            my @p = px($x0 + $x, $y0 + $y);
            next if "@p" eq '255 0 255' || "@p" eq '148 175 198' || "@p" eq '85 108 140';
            my $key = join(',', map { third($_) } @p);
            $c[$y][$x] = $placed{($prefer ? "@$prefer" : "") . "|$key"} //= [ place($key, $prefer) ];
        }
    }
    return \@c;
}
sub tile {
    my ($c, $line, $tx, $ty) = @_;
    my $out = '';
    for my $y (0 .. 7) {
        for my $x (0 .. 3) {
            my @n;
            for my $k (0, 1) {
                my $p = $c->[$ty * 8 + $y][$tx * 8 + $x * 2 + $k];
                push @n, ($p && $p->[0] == $line) ? $p->[1] : 0;
            }
            $out .= chr(($n[0] << 4) | $n[1]);
        }
    }
    return $out;
}
sub piece { my ($y, $size, $tile, $x) = @_; return pack('cCnnn', $y, $size, $tile, $tile, $x & 0xFFFF) }

my $PI = 3.14159265358979;
my $STEPS = 32;       # a full turn: the pieces below are 16 for each half
my $LEVELS = 16;      # an arm's length, 0 to 16 sixteenths of the full one
my $ARM = 48;         # the full arm: the hub's middle to the ball's middle, in pixels (the sleeve is its inner half, the rod its outer half)

# a sprite from a canvas as pieces and tiles: a block of up to 4 by 4 tiles is one piece for each palette line it needs (the pieces overlap, each with only its line's pixels); `$base` is where its tiles are in
# the object's VRAM (the mapping's tile words are from the object's art tile)
sub sprite {
    my ($c, $w, $h, $ox, $oy, $base) = @_;
    my ($wt, $ht) = (int(($w + 7) / 8), int(($h + 7) / 8));
    my (@pieces, $tiles, $n);
    $tiles = '';
    $n = 0;
    for (my $ty = 0; $ty < $ht; $ty += 4) {
        for (my $tx = 0; $tx < $wt; $tx += 4) {
            my $cw = $wt - $tx < 4 ? $wt - $tx : 4;
            my $ch = $ht - $ty < 4 ? $ht - $ty : 4;
            my %used;
            for my $y ($ty * 8 .. ($ty + $ch) * 8 - 1) { for my $x ($tx * 8 .. ($tx + $cw) * 8 - 1) { my $p = $c->[$y][$x]; $used{$p->[0]} = 1 if $p } }
            for my $line (sort keys %used) {
                push @pieces, piece($ty * 8 - $oy, (($cw - 1) << 2) | ($ch - 1), ($base + $n) | ($line << 13), $tx * 8 - $ox);
                for my $cx (0 .. $cw - 1) { for my $cy (0 .. $ch - 1) { $tiles .= tile($c, $line, $tx + $cx, $ty + $cy); $n++ } }
            }
        }
    }
    return (pack('n', scalar @pieces) . join('', @pieces), $tiles, $n);
}

# VRAM from the object's art tile (ArtTile_HPZSpinner, $51E): the free run below the bubbles, $51E to $55A (offsets 0 to 60), holds the spiked ball's window, the green ball's and the lit arm's strip; the free run after the B-Bat,
# $5C2 to $5E7 (offsets 164 to 201), the shaded arm's strip and the arch. (The bubbles at $55B, the animals at $580, the B-Bat at $5A8 and the countdown at $5E8 are where Hidden Palace's list has them.)
my ($SPIKE_AT, $ORB_AT, $LIT_AT, $SHADE_AT, $ARCH_AT, $RUN_B_END) = (0, 36, 45, 164, 176, 202);

# ---- the arch (frame 0): its origin is the middle of the hub; each non-empty 8 by 8 tile is its own piece and tiles that are alike, flipped or not, are one tile of art ----
my ($arch_map, $arch_tiles, $arch_n);
{
    my $c = canvas(10, 56, 80, 80);
    my (%seen, @pieces, @art);
    for my $ty (0 .. 9) { for my $tx (0 .. 9) {
        my %planes;
        for my $y (0 .. 7) { for my $x (0 .. 7) { my $p = $c->[$ty * 8 + $y][$tx * 8 + $x]; $planes{$p->[0]}[$y][$x] = $p->[1] if $p } }
        for my $line (sort keys %planes) {
            my @t = map { my $y = $_; [ map { $planes{$line}[$y][$_] // 0 } 0 .. 7 ] } 0 .. 7;
            my @form = ( join('/', map { join '', map { sprintf '%x', $_ } @$_ } @t), join('/', map { join '', map { sprintf '%x', $_ } reverse @$_ } @t),
                         join('/', map { join '', map { sprintf '%x', $_ } @$_ } reverse @t), join('/', map { join '', map { sprintf '%x', $_ } reverse @$_ } reverse @t) );
            my ($idx, $flip);
            for my $k (0 .. 3) { if (defined $seen{$form[$k]}) { $idx = $seen{$form[$k]}; $flip = (0, 0x0800, 0x1000, 0x1800)[$k]; last } }
            if (!defined $idx) {
                $idx = scalar @art; $flip = 0; $seen{$form[0]} = $idx;
                my $bytes = '';
                for my $y (0 .. 7) { for my $x (0 .. 3) { $bytes .= chr(($t[$y][$x * 2] << 4) | $t[$y][$x * 2 + 1]) } }
                push @art, $bytes;
            }
            push @pieces, piece($ty * 8 - 12, 0, ($ARCH_AT + $idx) | ($line << 13) | $flip, $tx * 8 - 40);
        }
    } }
    $arch_map = pack('n', scalar @pieces) . join('', @pieces);
    $arch_tiles = join('', @art);
    $arch_n = scalar @art;
    die "the arch ($arch_n tiles) does not fit the run after the B-Bat\n" if $ARCH_AT + $arch_n > $RUN_B_END;
}

# ---- the balls: the spiked ball in 3 sizes and the green ball in 4, each size's tiles in the file one after the other; a window in VRAM holds the size a step wants ----
my @spike_src = ([26, 14, 32], [64, 10, 40], [111, 6, 48]);
my @orb_src = ([92, 69, 12], [106, 67, 16], [124, 65, 20], [146, 63, 24]);
sub sizes {
    my ($prefer, @s) = @_;
    my (@r, $max);
    $max = 0;
    for my $b (@s) {
        my ($x, $y, $z) = @$b;
        my ($m, $t, $n) = sprite(canvas($x, $y, $z, $z, $prefer), $z, $z, $z / 2, $z / 2, 0);
        push @r, [$t, $n, $z];
        $max = $n if $n > $max;
    }
    return ($max, @r);
}
my ($spike_win, @spike) = sizes([0], @spike_src);
my ($orb_win, @orb) = sizes([3], @orb_src);

# ---- the arm: a strip of 48 rows (6 tiles) for each length, in the gold sleeve (line 2) and the green rod (line 3) planes of 6 tiles each, the end of the arm at the top ----
# the rod is the plain 4 pixel cylinder, the sleeve the plain 6 pixel one with a rim at its end; both come in a lit and a shaded colouring (the arm in front is lit)
my %pole = (   # crop x, y of the 16 row pieces: rod lit, rod shaded, sleeve lit, sleeve shaded
    rodlit => [119, 95, 4], rodshade => [137, 113, 4], sleevelit => [118, 113, 6], sleeveshade => [136, 95, 6],
);
sub body_row {   # the pole's middle row (every row but the rims is alike: checked)
    my ($k, $row) = @_;
    my ($x, $y, $w) = @{$pole{$k}};
    my $c = canvas($x, $y, $w, 16);
    for my $r (2 .. 13) { for my $i (0 .. $w - 1) { die "$k is not plain at row $r\n" if join(',', @{$c->[$r][$i]}) ne join(',', @{$c->[5][$i]}) } }
    return [ map { $c->[$row][$_] } 0 .. $w - 1 ];
}
my %lane = (gold => 2, green => 3);
sub strip {   # the strip for length $level of a shading (lit or shade): returns the file's tiles, 12 (gold plane then green plane)
    my ($shade, $level) = @_;
    my $d = int($ARM * $level / $LEVELS + 0.5);
    my $h = int($d / 2 + 0.5);                      # the sleeve
    my $rod = body_row("rod$shade", 5);
    my $sleeve = body_row("sleeve$shade", 5);
    my $rim = body_row("sleeve$shade", 0);
    my @c;
    for my $y (0 .. $ARM - 1) {
        next if $y >= $d;
        if ($y < $d - $h) { $c[$y][2 + $_] = $rod->[$_] for 0 .. 3 }
        else { my $row = $y == $d - $h ? $rim : $sleeve; $c[$y][1 + $_] = $row->[$_] for 0 .. 5 }
    }
    my $out = '';
    for my $line (2, 3) { for my $ty (0 .. 5) { $out .= tile(\@c, $line, 0, $ty) } }
    return ($out, $d);
}
my (@lit, @shade, @dist);
for my $l (0 .. $LEVELS) {
    my ($t, $d) = strip('lit', $l);
    push @lit, $t;
    push @shade, (strip('shade', $l))[0];
    push @dist, $d;
}
# (the gold and green planes must be on lines 2 and 3 as the strips assume: checked here)
for my $k (keys %placed) { my ($l) = @{$placed{$k}}; }

# (the windows are where the constants above put them: checked to fit their runs)
die "the windows do not fit the run below the bubbles\n" if $LIT_AT + 12 > 61 || $ORB_AT < $SPIKE_AT + $spike_win || $LIT_AT < $ORB_AT + $orb_win;

# the file: the arch, the spiked ball sizes, the green ball sizes, then the lit strips and the shaded strips; where each is, in tiles
my $art = $arch_tiles;
my $at = $arch_n;
my (@spike_at, @orb_at, @lit_at, @shade_at);
for my $b (@spike) { push @spike_at, $at; $art .= $b->[0]; $at += $b->[1] }
for my $b (@orb) { push @orb_at, $at; $art .= $b->[0]; $at += $b->[1] }
for my $t (@lit) { push @lit_at, $at; $art .= $t; $at += 12 }
for my $t (@shade) { push @shade_at, $at; $art .= $t; $at += 12 }

# the mappings: 0 the arch, 1 to 3 the spiked ball, 4 to 7 the green ball, then the arms: 8 + level * 4 + (down ? 2 : 0) + (shaded ? 1 : 0)
my @frames = ($arch_map);
for my $i (0 .. 2) { my ($m) = sprite(canvas(@{$spike_src[$i]}[0, 1, 2, 2], [0]), $spike[$i][2], $spike[$i][2], $spike[$i][2] / 2, $spike[$i][2] / 2, $SPIKE_AT); push @frames, $m }
for my $i (0 .. 3) { my ($m) = sprite(canvas(@{$orb_src[$i]}[0, 1, 2, 2], [3]), $orb[$i][2], $orb[$i][2], $orb[$i][2] / 2, $orb[$i][2] / 2, $ORB_AT); push @frames, $m }
for my $l (0 .. $LEVELS) {
    my $d = $dist[$l];
    for my $down (0, 1) {
        for my $sh (0, 1) {
            my $win = $sh ? $SHADE_AT : $LIT_AT;
            my @p;
            for my $plane (0, 1) {
                my $line = $plane ? 3 : 2;
                my $flip = $down ? 0x1000 : 0;
                # up: the strip from -d (the end) down; down: flipped, the end at +d. A strip is 4 + 2 tiles, as two pieces
                my @a = $down ? ($d - 32, $d - 48) : (-$d, -$d + 32);   # y of the 4 tile piece and of the 2 tile piece
                push @p, piece($a[0], 0x03, ($win + $plane * 6) | ($line << 13) | $flip, -4);
                push @p, piece($a[1], 0x01, ($win + $plane * 6 + 4) | ($line << 13) | $flip, -4);
            }
            push @frames, pack('n', scalar @p) . join('', @p);
        }
    }
}
my $map = '';
my $offset = 2 * @frames;
for my $fr (@frames) { $map .= pack('n', $offset); $offset += length $fr }
$map .= $_ for @frames;

# the steps (a DPLC in form: an offset table, then for each step a count of words, 8, and its record of 16 bytes): the spiked ball's tiles (source tile, count), its frame; the green ball's the same; the lit and the shaded strips' source tiles; the spiked ball's arm frame and
# the green ball's; whether the spiked ball is in front (it hurts); the front arm is the lit one
my @records;
for my $s (0 .. $STEPS - 1) {
    my $a = 2 * $PI * $s / $STEPS;
    my ($cos, $z) = (cos($a), sin($a));                       # the spiked ball is on top at 0 and in front when z is above 0
    my $level = int(abs($cos) * $LEVELS + 0.5);
    my $si = $z < -0.4 ? 0 : $z > 0.4 ? 2 : 1;
    my $oz = -$z;
    my $oi = $oz < -0.5 ? 0 : $oz < 0 ? 1 : $oz < 0.5 ? 2 : 3;
    my $front = $z > 0 ? 1 : 0;
    my $sdown = $cos < 0 ? 1 : 0;
    my $odown = $sdown ? 0 : 1;
    my $sarm = 8 + $level * 4 + $sdown * 2 + ($front ? 0 : 1);
    my $oarm = 8 + $level * 4 + $odown * 2 + ($front ? 1 : 0);
    push @records, pack('n', 8) . pack('nCCnCCnnCCCC', $spike_at[$si], $spike[$si][1], 1 + $si, $orb_at[$oi], $orb[$oi][1], 4 + $oi, $lit_at[$level], $shade_at[$level], $sarm, $oarm, $front, 0);
}
my $steps_h = "";
for my $i (0 .. $#records) { $steps_h .= "\t{ " . join(", ", unpack("C*", substr($records[$i], 2))) . " }, // $i\n" }
open my $o, '>:raw', 'res/Art/HPZSpinner' or die $!;
print $o $art;
close $o;
open $o, '>:raw', 'res/Mappings/HPZSpinner' or die $!;
print $o $map;
close $o;
open $o, '>', 'src/Object/HPZSpinnerSteps.h' or die $!;
print $o "// Made by tools/import_hpz_spinner.pl (do not edit): the spinner's 32 spin steps, 16 bytes each. Spiked ball: its tiles' source in the art file (2 bytes, big endian), their count, its frame; the green ball's the same;\n// the lit and the shaded arm strips' sources (2 bytes each); the spiked ball's arm frame, the green ball's; whether the spiked ball is in front (it hurts); a spare byte.\nstatic const uint8_t HPZSpinner_Steps[32][16] = {\n$steps_h};\n";
close $o;
print "arch $arch_n tiles; windows: spike $spike_win, green ball $orb_win, strips 12 + 12; offsets from the art tile: spike $SPIKE_AT, green ball $ORB_AT, lit $LIT_AT, shaded $SHADE_AT, arch $ARCH_AT ($arch_n tiles)\n";
print scalar(@frames), " frames, ", length($art) / 32, " tiles in the file, $STEPS steps\n";
