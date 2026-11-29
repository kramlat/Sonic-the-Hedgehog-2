#!/usr/bin/perl
# Brings the final game's Death Egg Zone into res/ (S2FINAL gives the disassembly's folder, default ~/Projects/reference/s2disasm): the layout (the Sonic 3 & Knuckles form of the engine's LevelLayout.h, as tools/import_s2b4_dez.pl made it
# from Beta 4's), the objects and rings (tools/import_s2final_level.pl's: the final has no rings in it), the 16x16 blocks (the final's CPZ_DEZ.kos, which Chemical Plant shares) and the solid index (the final's primary and secondary
# 16x16 collision indices of CPZ and DEZ, as one file by solids2s3). The art, the 128x128 chunks and the palette were checked 2026-11-28 to be the final's already and are left alone. Run it in the Sonic 2 folder.
# Needs kosenc, kosdec and solids2s3 (KOSENC, KOSDEC and SOLIDS2S3 give their paths).
#   usage: import_s2final_dez.pl
use strict;
use warnings;
use File::Temp qw(tempdir);

my $src = $ENV{S2FINAL} // "$ENV{HOME}/Projects/reference/s2disasm";
my ($kosenc, $kosdec, $solids2s3) = map { $ENV{$_->[0]} // $_->[1] } (['KOSENC', 'kosenc'], ['KOSDEC', 'kosdec'], ['SOLIDS2S3', 'solids2s3']);
my $res = 'res';
my $tmp = tempdir(CLEANUP => 1);
sub slurp { my $p = shift; open my $f, '<:raw', $p or die "$p: $!\n"; local $/; my $d = <$f>; close $f; $d }
sub spit { my ($p, $d) = @_; open my $f, '>:raw', $p or die "$p: $!\n"; print $f $d; close $f }
sub run { system(@_) == 0 or die "failed: @_\n" }
sub kos { my ($p, $d) = @_; spit("$tmp/k.raw", $d); run($kosenc, "$tmp/k.raw", $p) }
sub unkos { my $p = shift; run($kosdec, $p, "$tmp/u.raw"); slurp("$tmp/u.raw") }

# The layout: 16 rows of $100 bytes (the foreground first in each, the background from +$80), each plane only as wide and as tall as what is not empty (the same conversion as tools/import_s2b4_dez.pl's)
sub s3_layout {
    my $blob = shift;
    my %w = (0 => 0, 1 => 0); my %h = (0 => 0, 1 => 0);
    for my $plane (0, 1) { for my $row (0 .. 15) { for my $col (0 .. 0x7F) {
        next if ord(substr($blob, $row * 0x100 + $plane * 0x80 + $col, 1)) == 0;
        $w{$plane} = $col + 1 if $col + 1 > $w{$plane}; $h{$plane} = $row + 1 if $row + 1 > $h{$plane};
    } } }
    my $head = pack('n4', $w{0}, $w{1}, $h{0}, $h{1}); my @ptr = (0) x 0x40; my $rows = '';
    for my $plane (0, 1) { for my $row (0 .. $h{$plane} - 1) {
        $ptr[$row * 2 + $plane] = 0x8000 + 8 + 0x80 + length $rows;
        $rows .= substr($blob, $row * 0x100 + $plane * 0x80, $w{$plane});
    } }
    return $head . pack('n*', @ptr) . $rows;
}

my $blob = unkos("$src/level/layout/DEZ.kos");
die "the layout is not 16 rows\n" unless length $blob == 16 * 0x100;
kos("$res/S2Layout/DEZ1", s3_layout($blob));
run($^X, 'tools/import_s2final_level.pl', 'DEZ') if 0; # (below: only act 1, the final's DEZ_2 lists are empty)
{
    local $ENV{ACTS} = '1';
    run($^X, 'tools/import_s2final_level.pl', 'DEZ');
}
spit("$res/S2Map16/DEZ", slurp("$src/mappings/16x16/CPZ_DEZ.kos"));
run($solids2s3, "$res/S2Collision/DEZ", "$src/collision/CPZ and DEZ primary 16x16 collision index.kos", "$src/collision/CPZ and DEZ secondary 16x16 collision index.kos");
print "Death Egg (the final's): layout, objects, rings, blocks and solids imported\n";
