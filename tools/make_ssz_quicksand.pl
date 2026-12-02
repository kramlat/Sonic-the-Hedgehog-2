# Makes res/S2Art/SSZQuicksand: 8 frames of the 45 tiles ($155-$181) of the quicksand blocks (168-181), whose highlights roll sideways in waves (a shift for each row of pixels, on a phase of its own, in even steps so the dither holds; the block pattern repeats every 64 pixels across and 32 down, so it wraps)
# Run in a folder that holds m16.bin and art.bin (res/S2Map16/SSZ and res/S2Art/SSZ, Kosinski decompressed); writes qs_frames.bin. AMP=n changes the wave size in pixels (default 4)
use strict; use warnings; use POSIX qw(floor);
sub slurp { open my $h,'<:raw',$_[0] or die; local $/; my $d=<$h>; $d }
my ($m16,$art,$pal)=map slurp($_),("m16.bin","art.bin","/home/deck/Projects/Sonic1PC/Sonic the Hedgehog 2/res/S2Palette/SSZ");
my @pal; for my $l (0..2){ for my $i(0..15){ my $w=unpack("n",substr($pal,($l*16+$i)*2,2)); my($b,$g,$r)=(($w>>9)&7,($w>>5)&7,($w>>1)&7); $pal[$l+1][$i]=[$r*36,$g*36,$b*36]; } }
sub tilepx { my($idx,$a)=@_; $a//=$art; my @p; my $o=$idx*32; for my $r(0..7){ for my $c(0..3){ my $b=ord(substr($a,$o+$r*4+$c,1)); push @p,$b>>4,$b&15; } } \@p }
# composite: 4 block columns x 4 block rows (R0: 168-171, R1: 172-175, R2: 176-179, R3: 179,180,177,181), pixels as colour index; plus owner tile id (or -1 static)
my @rows=([168..171],[172..175],[176..179],[179,180,177,181]);
my (@C,@own,@mask); # C[y][x]
my %first;
for my $br(0..3){ for my $bc(0..3){ my $b=$rows[$br][$bc]; my @w=unpack("n4",substr($m16,$b*8,8));
  for my $q(0..3){ my $w=$w[$q]; my $t=$w&0x7FF; my $hf=($w>>11)&1; my $vf=($w>>12)&1; my $p=tilepx($t);
    my($qx,$qy)=(($q&1)*8,($q>>1)*8);
    for my $y(0..7){for my $x(0..7){ my $sx=$hf?7-$x:$x; my $sy=$vf?7-$y:$y; my $X=$bc*16+$qx+$x; my $Y=$br*16+$qy+$y;
      $C[$Y][$X]=$p->[$sy*8+$sx]; $own[$Y][$X]=[$t,$hf,$vf,$x,$y]; }}
    my $key="$t"; $first{$t}//=[$bc*16+$qx,$br*16+$qy,$hf,$vf] }}}
my $N=8; my $A=$ENV{AMP}//4;
sub shift_of { my($y,$f)=@_; my $s=$A*sin(2*3.14159265*(($y%32)/32 - $f/$N)); my $r=int($s>=0?$s+0.5:$s-0.5); $r-=1 if $r%2; $r }
# new art: copy, replace tiles 0x155..0x181 per frame
my @frameart;
for my $f(0..$N-1){
  my @S; for my $y(0..63){ my $s=shift_of($y,$f); for my $x(0..63){ $S[$y][$x]=$C[$y][($x+$s)%64] } }
  my $fa=$art;
  for my $t(0x155..0x181){ my $pos=$first{$t}; next unless $pos; my($px,$py,$hf,$vf)=@$pos; my @px;
    for my $y(0..7){for my $x(0..7){ my $sx=$hf?7-$x:$x; my $sy=$vf?7-$y:$y; $px[$sy*8+$sx]=$S[$py+$y][$px+$x] }}
    # keep transparency of original
    my $orig=tilepx($t); for my $i(0..63){ $px[$i]=0 if $orig->[$i]==0; $px[$i]//=0; }
    my $bytes=""; for my $i(0..31){ $bytes.=chr(($px[$i*2]<<4)|$px[$i*2+1]) }
    substr($fa,$t*32,32)=$bytes }
  push @frameart,$fa }
# render chunk 80 (rows of blocks) for each frame
sub render { my($fa,$cells,$bw,$bh)=@_; my $S=2; my $W=$bw*16; my $H=$bh*16; my @img;
  for my $by(0..$bh-1){for my $bx(0..$bw-1){ my $b=$cells->[$by][$bx]; next unless $b; my @w=unpack("n4",substr($m16,$b*8,8));
    for my $q(0..3){ my $w=$w[$q]; my $t=$w&0x7FF; my $hf=($w>>11)&1; my $vf=($w>>12)&1; my $pl=($w>>13)&3; my $p=tilepx($t,$fa);
      my($qx,$qy)=(($q&1)*8,($q>>1)*8);
      for my $y(0..7){for my $x(0..7){ my $sx=$hf?7-$x:$x; my $sy=$vf?7-$y:$y; my $ci=$p->[$sy*8+$sx]; $img[($by*16+$qy+$y)*$W+$bx*16+$qx+$x]= $ci?$pal[$pl][$ci]:[30,30,60] }}}}}
  return (\@img,$W,$H) }
my @cells=( [168..171,168..171],[172..175,172..175],[176..179,176..179],[179,180,177,181,179,180,177,181],[176..179,176..179],[179,180,177,181,179,180,177,181] );
my ($bw,$bh)=(8,6);
my @sheet; my $W0; my $H0;
for my $f(0..$N-1){ my($img,$W,$H)=render($frameart[$f],\@cells,$bw,$bh); ($W0,$H0)=($W,$H); 
  open O,'>:raw',"f$f.ppm"; print O "P6\n$W $H\n255\n"; for my $i(0..$W*$H-1){ print O pack("C3",@{$img->[$i]||[255,0,255]}) } close O }
# save the frame art as one blob: 8 frames * 45 tiles
my $blob=""; for my $f(0..$N-1){ $blob.=substr($frameart[$f],0x155*32,45*32) } open B,'>:raw','qs_frames.bin'; print B $blob; close B;
print "ok $W0 x $H0, blob ",length($blob),"\n";
