#!/usr/bin/perl
# Brings the final Sonic 2's ending sequence data into res/ (stage 1 of docs/Sonic2Ending.md: nothing is wired): the Nemesis art of the ending (the "movie" pictures, the final Tornado, the small Tornados, Sonic, Super Sonic, Tails, the end
# image of the credits, and the eagle and chicken it brings with the flicky), the Enigma plane maps (the four frames of the end of the game, the two close-ups of the plane, the end logo), the palettes, the sprite
# mappings of the plane's helixes (Obj CF) and the animation scripts of the birds (Obj CD) and the helixes. S2FINAL gives the disassembly's folder, default ~/Projects/reference/s2disasm. The credit text art is the title's
# (res/Art/TitleFCredit, the same file) and the flicky is the animals'. Run it in the Sonic 2 folder: import_s2final_ending.pl
use strict;
use warnings;
my $src = $ENV{S2FINAL} // "$ENV{HOME}/Projects/reference/s2disasm";
sub slurp { my $p = shift; open my $f, '<:raw', $p or die "$p: $!\n"; local $/; my $d = <$f>; close $f; $d }
sub spit { my ($p, $d) = @_; open my $f, '>:raw', $p or die "$p: $!\n"; print $f $d; close $f }
mkdir "res/S2Ending";
my %copy = (
    'res/Art/EndingPics'         => 'art/nemesis/Movie sequence at end of game.nem',
    'res/Art/EndingFinalTornado' => 'art/nemesis/Final image of Tornado with it and Sonic facing screen.nem',
    'res/Art/EndingMiniTornado'  => 'art/nemesis/Small pictures of Tornado in final ending sequence.nem',
    'res/Art/EndingSonic'        => 'art/nemesis/Small pictures of Sonic and final image of Sonic.nem',
    'res/Art/EndingSuperSonic'   => 'art/nemesis/Small pictures of Sonic and final image of Sonic in Super Sonic mode.nem',
    'res/Art/EndingTails'        => 'art/nemesis/Final image of Tails.nem',
    'res/Art/EndingTitle'        => 'art/nemesis/Sonic the Hedgehog 2 image at end of credits.nem',
    'res/Art/EndingEagle'        => 'art/nemesis/Eagle.nem',
    'res/Art/EndingChicken'      => 'art/nemesis/Chicken.nem',
    'res/Art/EndingFlicky'       => 'art/nemesis/Flicky.nem',
    'res/S2Ending/Map1'          => 'mappings/misc/End of game sequence frame 1.eni',
    'res/S2Ending/Map2'          => 'mappings/misc/End of game sequence frame 2.eni',
    'res/S2Ending/Map3'          => 'mappings/misc/End of game sequence frame 3.eni',
    'res/S2Ending/Map4'          => 'mappings/misc/End of game sequence frame 4.eni',
    'res/S2Ending/MapTailsPlane' => 'mappings/misc/Closeup of Tails flying plane in ending sequence.eni',
    'res/S2Ending/MapSonicPlane' => 'mappings/misc/Closeup of Sonic flying plane in ending sequence.eni',
    'res/S2Ending/MapLogo'       => 'mappings/misc/Sonic 2 end of game logo.eni',
    'res/S2Ending/PalSonic'      => 'art/palettes/Ending Sonic.bin',
    'res/S2Ending/PalTails'      => 'art/palettes/Ending Tails.bin',
    'res/S2Ending/PalBackground' => 'art/palettes/Ending Background.bin',
    'res/S2Ending/PalPhotos'     => 'art/palettes/Ending Photos.bin',
    'res/S2Ending/PalSuperSonic' => 'art/palettes/Ending Super Sonic.bin',
    'res/S2Ending/PalCycle'      => 'art/palettes/Ending Cycle.bin',
);
spit($_, slurp("$src/$copy{$_}")) for sort keys %copy;
# the mappings of the plane's helixes (Obj CF; tools/asm2map.pl as a library)
require './tools/asm2map.pl';
spit('res/Mappings/EndingHelix', asm_to_mappings(slurp("$src/mappings/sprite/objCF.asm")));
# Ani_objCD (the birds) and Ani_objCF (the helixes): Sonic 2's script bytes, the delay and the frames, $FF back to the start, $FA the second routine counter on (as tools/import_s2final_title.pl's)
sub anim { my ($file, @a) = @_; my ($table, $data) = ('', ''); my $pos = 2 * @a; for my $s (@a) { $table .= pack('n', $pos + length $data); $data .= pack('C*', @$s); $data .= "\0" if length($data) & 1 } spit($file, $table . $data) }
anim('res/Animation/EndingBird', [5, 0, 1, 0xFF]);
anim('res/Animation/EndingHelix', [3, 0, 0, 1, 0xFA], [3, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 3, 3, 4, 0xFA], [1, 5, 6, 0xFF]);
spit('res/Mappings/EndingTornado', asm_to_mappings(slurp("$src/mappings/sprite/objB2_a.asm"))); # (the rescue plane's: frames 0-3 with Tails as the pilot, 4-7 with Sonic, for Tails alone)
printf "%d files copied, the helixes' mappings and two animations made\n", scalar keys %copy;
