#!/usr/bin/perl
# Makes the Brass Eggman's art (Hidden Palace's boss: Eggman's pod with a brass horn, valves and a slide trombone, six faces; its spiked balls are HPZSpikeBall, already in the port) and the pod's jet FLAME, which is a resource of its own so that the other
# bosses use the same fire, from the user's sheet (images of the 2013 mobile version's sprites, ripped by Kurai, sheet by Dolphman: credit Sega and Sonic Team if used). As close to the sheet as the palette lines allow:
# every colour is matched exactly except the sheet's brass yellow (6,6,0), which takes the yellow of line 1 (7,7,0), and the pale green (5,7,4) of the lit eye (8 pixels), which takes the grey (5,5,5). The yellow and
# olive parts are on line 1, the browns of the brass on line 2, most of the rest (reds, oranges, skin and the pod's greys, black and white) on line 0; black, white and the greys are the same indices on lines 0 and 1,
# so a tile that has to be on line 1 for its yellow carries them there too, and one that does not has them on line 0. A tile on two lines is two pieces (they overlap, each with its line's pixels); alike tiles,
# flipped or not, are one tile of art (a frame's own, brought to the object's window).
# Writes res/Art/BrassEggman, res/Mappings/BrassEggman, src/Object/BrassEggmanFrames.h and res/Art/BossFlame, res/Mappings/BossFlame, src/Object/BossFlameFrames.h.
#   usage: import_brass_eggman.pl <the sheet (png or ppm)>   (run in the Sonic 2 folder; it needs ImageMagick's `magick` to read a png)
use strict;
use warnings;

my $src = shift or die "usage: $0 <sheet image>\n";
my $ppm = $src;
if ($src !~ /\.ppm$/i) {
    $ppm = "/tmp/brass_eggman_sheet_$$.ppm";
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
my %stand_in = ('6,6,0' => '7,7,0', '5,7,4' => '5,5,5');   # the two colours that are on no line
# where a colour can be: line => index (the lines it is on)
sub options {
    my $key = $stand_in{$_[0]} // $_[0];
    my %o;
    for my $l (0 .. 3) { for my $i (1 .. 15) { $o{$l} //= $i if $line[$l][$i] eq $key } }
    die "a colour of the sheet is on no line: $_[0]\n" unless %o;
    return \%o;
}

# the sheet's pixels of a sprite as colour keys (undef: nothing)
sub canvas {
    my ($x0, $y0, $w, $h) = @_;
    my @c;
    for my $y (0 .. $h - 1) { for my $x (0 .. $w - 1) {
        my @p = px($x0 + $x, $y0 + $y);
        next if "@p" eq '255 0 255' || "@p" eq '148 175 198' || "@p" eq '85 108 140';
        $c[$y][$x] = join(',', map { third($_) } @p);
    } }
    return \@c;
}
sub piece { my ($y, $size, $tile, $x) = @_; return pack('cCnnn', $y, $size, $tile, $tile, $x & 0xFFFF) }

# a frame: for each 8 by 8 tile the lines it needs (the colours that are on one line only force it; the colours that are on several take a forced line if they can, else line 0), one piece for each line
sub frame {
    my ($x0, $y0, $w, $h, $ox, $oy, $base) = @_;
    $base //= 0;
    my $c = canvas($x0, $y0, $w, $h);
    my (%seen, @pieces, @art);
    for my $ty (0 .. int(($h + 7) / 8) - 1) { for my $tx (0 .. int(($w + 7) / 8) - 1) {
        my (%forced, @cells);
        for my $y (0 .. 7) { for my $x (0 .. 7) {
            my $k = $c->[$ty * 8 + $y][$tx * 8 + $x] or next;
            my $o = options($k);
            $forced{(keys %$o)[0]} = 1 if keys %$o == 1;
            push @cells, [ $y, $x, $o ];
        } }
        my %planes;
        for my $cell (@cells) {
            my ($y, $x, $o) = @$cell;
            my ($line) = grep { $forced{$_} && $o->{$_} } sort { $a <=> $b } keys %forced;
            ($line) = sort { $a <=> $b } keys %$o unless defined $line;
            $planes{$line}[$y][$x] = $o->{$line};
        }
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
    return (pack('n', scalar @pieces) . join('', @pieces), join('', @art), scalar @art, scalar @pieces);
}

# the origin of each: the middle of the sprite (the object's own code places the parts by what it needs: this is only where the picture is), (x, y, w, h) on the sheet, and where the frame's tiles are in the object's VRAM:
# the body at 0 (48 tiles), the elbow at 48 (15), the valves at 63 (15), the cap at 78 (4), the slide at 82 (12), the face's window at 94 (12: the face it shows, brought there) and the horn's at 106 (39: the bell it shows); 145 tiles
my @brass = (
    [ 'nothing' ],
    [ 'pod', 74, 45, 64, 49, 0 ], [ 'pod with the vent', 230, 126, 64, 52, 0 ],
    [ 'face 1', 144, 44, 44, 16, 94 ], [ 'face 2', 194, 44, 44, 16, 94 ], [ 'face 3', 144, 62, 44, 16, 94 ], [ 'face 4', 194, 62, 44, 16, 94 ], [ 'face 5', 144, 80, 44, 16, 94 ], [ 'face 6', 194, 80, 44, 16, 94 ],
    [ 'horn, big bell', 142, 114, 34, 46, 106 ], [ 'horn, small bell', 108, 117, 32, 40, 106 ], [ 'elbow', 204, 129, 24, 24, 48 ], [ 'valves', 178, 133, 18, 20, 63 ], [ 'valve cap', 211, 119, 10, 8, 78 ], [ 'slide', 131, 165, 80, 12, 82 ],
);   # (the spiked balls are the ones the level already has: HPZSpikeBall)
my @flame = ( [ 'nothing' ], [ 'flame small', 222, 180, 16, 8 ], [ 'flame medium', 248, 180, 16, 12 ], [ 'flame large', 274, 180, 16, 24 ] );

sub make {
    my ($name, $define, $list) = @_;
    my ($art, @frames, @where, $total_pieces);
    $total_pieces = 0;
    for my $f (@$list) {
        my ($label, @r) = @$f;
        if (!@r) { push @frames, pack('n', 0); push @where, [ length($art // '') / 32, 0, 0 ]; next }
        my ($x, $y, $w, $h, $base) = @r;
        my ($m, $t, $n, $p) = frame($x, $y, $w, $h, int($w / 2), int($h / 2), $base);
        push @frames, $m;
        push @where, [ length($art // '') / 32, $n, $p ];
        $art .= $t;
        $total_pieces += $p;
        printf "  %-28s %3d tiles, %3d pieces\n", $label, $n, $p;
    }
    open my $o, '>:raw', "res/Art/$name" or die $!;
    print $o $art;
    close $o;
    my $map = '';
    my $offset = 2 * @frames;
    for my $fr (@frames) { $map .= pack('n', $offset); $offset += length $fr }
    $map .= $_ for @frames;
    open $o, '>:raw', "res/Mappings/$name" or die $!;
    print $o $map;
    close $o;
    open $o, '>', "src/Object/${name}Frames.h" or die $!;
    print $o "// Made by tools/import_brass_eggman.pl (do not edit): where each frame's tiles are in the art (the first tile, how many tiles, how many pieces); the labels are in the tool.\n";
    print $o "static const uint16_t ${define}[" . scalar(@where) . "][3] = {\n";
    print $o "\t{ $_->[0], $_->[1], $_->[2] }, // $_\n" for map { $_ } @where[0 .. $#where] and ();
    close $o;
    open $o, '>>', "src/Object/${name}Frames.h" or die $!;
    for my $i (0 .. $#where) { print $o "\t{ $where[$i][0], $where[$i][1], $where[$i][2] }, // $i: $list->[$i][0]\n" }
    print $o "};\n";
    close $o;
    printf "%s: %d tiles in the file, %d pieces in all\n", $name, length($art // '') / 32, $total_pieces;
}
make('BrassEggman', 'BrassEggman_Tiles', \@brass);
make('BossFlame', 'BossFlame_Tiles', \@flame);
