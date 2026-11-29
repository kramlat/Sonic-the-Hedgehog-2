#!/usr/bin/perl
# Brings the final Sonic 2's special stage data over Beta 4's (the special stage update of the roadmap; docs/Sonic2SpecialStageFinal.md): the stage layouts (the sequence of the segments' kinds of each stage), the objects' lists
# (the rings and the bombs), the perspective data, the stage palettes (seven, and the three of the versus play) and the emerald's palette; and, as new resources not wired yet, the final's emerald art and results art.
# The port's tables have ten stages (the seven, and the three of the versus play and the bonus stars' entry, which are the same as stages 4 to 6: the final's versus play runs stages 4 to 6 with the other palettes), so the
# final's seven are written out as ten. The files keep Beta 4's names (SSData/B4Map1 the layouts, B4Map2 the objects, B4Map0 the perspective data; S2Palette/SSB4Stage1-7 and SSB4Vs1-3) and are Kosinski compressed as before.
# Needs the engine's tools built (cc -O2 -I../../src -I../../src/Backend nem2kos.c ../../src/Nemesis.c ../../src/Kosinski.c -o nem2kos; kosdec and kosenc as their headers say) and found in TOOLS (default ./tools-bin).
# S2FINAL gives the disassembly's folder, default ~/Projects/reference/s2disasm. Run it in the Sonic 2 folder: import_s2final_ss.pl
use strict;
use warnings;
use File::Copy qw(copy);
use File::Temp qw(tempdir);
my $src = $ENV{S2FINAL} // "$ENV{HOME}/Projects/reference/s2disasm";
my $tools = $ENV{TOOLS} // './tools-bin';
my $tmp = tempdir(CLEANUP => 1);
sub run { system(@_) == 0 or die "failed: @_\n" }
sub slurp { my $p = shift; open my $f, '<:raw', $p or die "$p: $!\n"; local $/; my $d = <$f>; close $f; $d }
sub spit { my ($p, $d) = @_; open my $f, '>:raw', $p or die "$p: $!\n"; print $f $d; close $f }

# The three tables, decompressed: the layouts are Nemesis (as its tile rows), the others Kosinski
run("$tools/nem2kos", "$tmp/layouts.kos", "$src/misc/Special stage level layouts.nem");
run("$tools/kosdec", "$tmp/layouts.kos", "$tmp/layouts.bin");
run("$tools/kosdec", "$src/misc/Special stage object location lists.kos", "$tmp/objects.bin");
run("$tools/kosdec", "$src/misc/Special stage object perspective data.kos", "$tmp/perspective.bin");

# A table of seven offsets (words, from the table's start) and the lists, as ten: the last three again for the versus play's
sub as_ten {
    my ($data, $length, $versus_copy) = @_;
    my @off = map { unpack('n', substr($data, $_ * 2, 2)) } 0 .. 6;
    my @list = map { substr($data, $off[$_], (($_ < 6 ? $off[$_ + 1] : $length) - $off[$_])) } 0 .. 6;
    push @list, map { $versus_copy ? $versus_copy->($_) : $_ } @list[4 .. 6];
    my ($table, $body, $at) = ('', '', 20);
    for my $l (@list) { $table .= pack('n', $at); $body .= $l; $at += length $l }
    return $table . $body;
}
# The versus play's copies of the objects' lists check the rings where the emerald's check was (Beta 4's versus play: a round at each of the three checkpoints): the list's $FD end of a step (walked by its pairs: a lane byte can be anything) becomes $FE
sub versus_objects {
    my $l = shift;
    my $at = 0;
    while ($at < length $l) {
        my $b = ord substr($l, $at, 1);
        if ($b >= 0x80) { substr($l, $at, 1) = "\xFE" if $b == 0xFD; $at++ } else { $at += 2 }
    }
    return $l;
}
my $layouts = slurp("$tmp/layouts.bin");
my $objects = slurp("$tmp/objects.bin");
$objects =~ s/\0+$//;   # (the file is padded with zeros after the last list's end: it ends on $FF)
spit("$tmp/map1.raw", as_ten($layouts, length $layouts));
spit("$tmp/map2.raw", as_ten($objects, length $objects, \&versus_objects));
run("$tools/kosenc", "$tmp/map1.raw", 'res/SSData/B4Map1');
run("$tools/kosenc", "$tmp/map2.raw", 'res/SSData/B4Map2');
run("$tools/kosenc", "$tmp/perspective.bin", 'res/SSData/B4Map0');

# The palettes (32 bytes each): the stages' and the versus play's
for my $i (1 .. 7) { copy("$src/art/palettes/Special Stage $i.bin", "res/S2Palette/SSB4Stage$i") or die }
for my $i (1 .. 3) { copy("$src/art/palettes/Special Stage $i 2p.bin", "res/S2Palette/SSB4Vs$i") or die }
require './tools/asm2map.pl';
spit('res/Mappings/SSFinalResultsCard', asm_to_mappings(slurp("$src/mappings/sprite/obj6F.asm"))); # (the results object's 29 frames: its tiles are the letters at tile 2, the ZONE art at $580, the results art at $590 and the HUD's)
copy("$src/art/palettes/SS Emerald.bin", 'res/S2Palette/SSFinalEmerald') or die;
copy("$src/art/nemesis/Emerald from special stage.nem", 'res/Art/SSFinalEmeralds') or die;
copy("$src/art/nemesis/Special stage results screen art and some emeralds.nem", 'res/Art/SSFinalResults') or die;
print "special stage data of the final written (layouts, objects, perspective, 10 palettes, the emerald's palette and art, the results art)\n";
