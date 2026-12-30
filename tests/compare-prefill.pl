# Prefill and update accumulate averages in different orders. Compare
# recomputed doubles within a few rounding steps. All markup, timestamps,
# signs, and non-numeric values must still match exactly.
use strict;
use warnings;

open my $left, '<', $ARGV[0] or die "$ARGV[0]: $!";
my $right = \*STDIN;
open $right, '<', $ARGV[1] or die "$ARGV[1]: $!" unless $ARGV[1] eq '-';

sub matches {
    my ($a, $b) = @_;
    return 1 if $a eq $b;
    my $number = qr/(\d+\.\d+e[+-]\d+)/;
    my @a = split $number, $a, -1;
    my @b = split $number, $b, -1;
    return 0 unless @a == @b;
    for my $i (0 .. $#a) {
        next if $a[$i] eq $b[$i];
        return 0 if $i % 2 == 0;
        return 0 if abs($a[$i] - $b[$i]) > 4 * 2**-52 * abs($a[$i]);
    }
    return 1;
}

my $line = 0;
while (defined(my $a = <$left>)) {
    ++$line;
    my $b = <$right>;
    die "Missing line $line in $ARGV[1]\n" unless defined $b;
    die "Line $line differs\n- $a+ $b" unless matches($a, $b);
}
die "Extra lines in $ARGV[1]\n" if defined <$right>;
