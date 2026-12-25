#!/usr/bin/perl
# SOMA_1109_ESTADO: escribe src/apps/web_regex_props.h: las propiedades de \p{...} con los datos de Unicode que trae perl.
#   perl tools/unicode_props.pl > src/apps/web_regex_props.h
use strict; use warnings; use Unicode::UCD qw(prop_invlist prop_value_aliases prop_values prop_aliases);
my %t; my @tab; my @nom; my $np = 0;
sub tabla { my ($q) = @_; my @i = prop_invlist($q); return undef unless @i || $q; push @i, 0x110000 if @i & 1; my $k = join(",", @i);
  return $t{$k} if defined $t{$k}; my $o = $np; my $u = 0;
  for (my $j = 0; $j < @i; $j += 2) { for my $v ($i[$j] - $u, $i[$j+1] - $i[$j] - 1) { my $w = $v; while ($w > 127) { push @tab, 128 | ($w & 127); $w >>= 7; } push @tab, $w; } $u = $i[$j+1]; }
  $np = @tab; return $t{$k} = "$o,".(@i / 2); }
sub pon { my ($c, $q, @n) = @_; my $x = tabla($q); my %v; for (@n) { s/ /_/g; push @nom, "{\"$c$_\",$x}" unless $v{$_}++; } }
for my $v (prop_values("gc")) { my @a = prop_value_aliases("gc", $v); pon("", "gc=$v", grep { $_ ne "L&" && $_ ne "L_" } @a); }
for my $b (qw(ASCII_Hex_Digit Alphabetic Bidi_Control Bidi_Mirrored Case_Ignorable Cased Changes_When_Casefolded Changes_When_Casemapped Changes_When_Lowercased Changes_When_NFKC_Casefolded
  Changes_When_Titlecased Changes_When_Uppercased Dash Default_Ignorable_Code_Point Deprecated Diacritic Emoji Emoji_Component Emoji_Modifier Emoji_Modifier_Base Emoji_Presentation
  Extended_Pictographic Extender Grapheme_Base Grapheme_Extend Hex_Digit IDS_Binary_Operator IDS_Trinary_Operator ID_Continue ID_Start Ideographic Join_Control Logical_Order_Exception
  Lowercase Math Noncharacter_Code_Point Pattern_Syntax Pattern_White_Space Quotation_Mark Radical Regional_Indicator Sentence_Terminal Soft_Dotted Terminal_Punctuation Unified_Ideograph
  Uppercase Variation_Selector White_Space XID_Continue XID_Start)) { my @a = prop_aliases($b); @a = ($b) unless @a; pon("", $b, $b, grep { /^[A-Z]/ || $_ eq "space" } @a); }
push @nom, "{\"ASCII\",".tabla("ASCII")."}", "{\"Any\",".tabla("Any")."}", "{\"Assigned\",".tabla("Assigned")."}";
for my $v (prop_values("sc")) { my @a = prop_value_aliases("sc", $v); pon("=", "sc=$v", @a); }
print "/* Generado por tools/unicode_props.pl (Unicode ".Unicode::UCD::UnicodeVersion()."). SOMA_1109_ESTADO: que caracteres son de cada propiedad de \\p{...}; las escrituras, con = delante.\n * UPR: por cada tramo, cuanto hay hasta su principio desde el final del anterior y su largo menos uno, de 7 en 7 bits */\n";
print "static const uint8_t UPR[$np] = {\n"; my $l = ""; for (@tab) { if (length($l) > 170) { print "$l\n"; $l = ""; } $l .= "$_,"; } print "$l\n};\n";
print "static const struct { const char *nombre; uint16_t i, n; } UPN[] = {\n"; $l = ""; for (@nom) { if (length($l) + length($_) > 170) { print "$l\n"; $l = ""; } $l .= "$_,"; } print "$l\n};\n";
