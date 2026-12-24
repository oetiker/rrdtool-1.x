#!/usr/bin/perl
# Collect the changelog fragments in CHANGES.d/ into CHANGES.
#
# Every unreleased change is a file CHANGES.d/<section>/<name>.md, so that two
# pull requests never edit the same lines. CHANGES.d/README.md describes the
# format; it is the one of repo-infra (github.com/oposs/repo-infra).
#
# At release time this script
#   - checks all fragments,
#   - adds a "RRDtool X.Y.Z - DATE" block made from them on top of the
#     released versions in CHANGES,
#   - deletes the fragments it collected.
#
# Idempotent: if CHANGES already contains a "RRDtool X.Y.Z - DATE" line and no
# fragments are left, the script exits 0 without modifications. Safe to run
# from every release job in CI, each of which works on its own checkout.
#
# Usage: perl conftools/finalize-changes.pl <version> <date> [file [dir]]
#        perl conftools/finalize-changes.pl --check [file [dir]]
#   <version>  e.g. 1.9.1
#   <date>     e.g. 2026-05-13
#   [file]     defaults to CHANGES
#   [dir]      defaults to CHANGES.d
#   --check    only check the format, change nothing

use strict;
use warnings;

# Fragment directory => heading in CHANGES, in output order.
my @SECTIONS = (
    [ fixed   => 'Bugfixes' ],
    [ changed => 'Changes' ],
    [ new     => 'Features' ],
);
my $NAME_RE = qr/\A[0-9]{8}-[0-9]{4}-[0-9a-f]{4}-[a-z0-9]+(?:-[a-z0-9]+)*\.md\z/;

my $usage = "usage: $0 <version> <date> [file [dir]]\n"
          . "       $0 --check [file [dir]]\n";

my $check = @ARGV && $ARGV[0] eq '--check' ? shift @ARGV : undef;
my ($version, $date);
unless ($check) {
    $version = shift @ARGV;
    $date    = shift @ARGV;
    die $usage unless defined $version && defined $date;
    unless ($version =~ /\A[0-9]+\.[0-9]+\.[0-9]+\z/) {
        die "version must look like X.Y.Z (got: '$version')\n";
    }
    unless ($date =~ /\A[0-9]{4}-[0-9]{2}-[0-9]{2}\z/) {
        die "date must look like YYYY-MM-DD (got: '$date')\n";
    }
}
my $file = shift @ARGV // 'CHANGES';
my $dir  = shift @ARGV // 'CHANGES.d';
die $usage if @ARGV;

my @errors;

sub slurp {
    my $path = shift;
    open my $fh, '<', $path or die "open $path: $!\n";
    local $/;
    my $text = <$fh> // '';
    close $fh;
    # On Windows CI runners a checkout may have CRLF line endings.
    $text =~ s/\r\n/\n/g;
    return $text;
}

sub list_dir {
    my $path = shift;
    opendir my $dh, $path or die "open $path: $!\n";
    my @names = sort grep { !/\A\.\.?\z/ } readdir $dh;
    closedir $dh;
    return @names;
}

# Return the entries of a fragment in the layout of CHANGES ("* " bullets).
sub entries_of {
    my $path = shift;
    my $entries = 0;
    my $out = '';
    my $n = 0;
    for my $line (split /\n/, slurp($path)) {
        $n++;
        $line =~ s/\s+\z//;
        next if $line eq '';
        if ($line =~ /\A- (\S.*)\z/) {
            $out .= "* $1\n";
            $entries++;
        }
        elsif ($entries && $line =~ /\A  /) {
            $out .= "$line\n";
        }
        else {
            push @errors, "$path:$n: expected '- <entry>' or a continuation "
                        . "line indented by two spaces, got '$line'";
        }
    }
    push @errors, "$path: no entry" unless $entries;
    return $out;
}

my $content = slurp($file);
if ($content =~ /^RRDtool - master/m) {
    push @errors, "$file: has a 'RRDtool - master ...' block; "
                . "unreleased changes belong into $dir/, see $dir/README.md";
}

my (%body, @fragments);
if (-d $dir) {
    my %known = map { $_->[0] => 1 } @SECTIONS;
    for my $name (list_dir($dir)) {
        my $path = "$dir/$name";
        next if -f $path && !-l $path;
        push @errors, "$path: not one of the directories "
                    . join(', ', sort keys %known)
            unless $known{$name} && -d $path && !-l $path;
    }
    for my $section (map { $_->[0] } @SECTIONS) {
        next unless -d "$dir/$section";
        for my $name (list_dir("$dir/$section")) {
            my $path = "$dir/$section/$name";
            if (-l $path || !-f $path || $name !~ $NAME_RE) {
                push @errors, "$path: the name must look like "
                            . "20261224-0930-3fa9-some-topic.md";
                next;
            }
            $body{$section} .= entries_of($path);
            push @fragments, $path;
        }
    }
}
else {
    push @errors, "$dir: no such directory";
}

die map { "$_\n" } @errors if @errors;
exit 0 if $check;

if ($content =~ /^RRDtool \Q$version\E - \d{4}-\d{2}-\d{2}\b/m) {
    exit 0 unless @fragments;
    die "$file already has a block for $version, but $dir/ holds unreleased fragments\n";
}
die "no changelog fragments in $dir/ - nothing to release\n" unless @fragments;

my $header = "RRDtool $version - $date";
my $block  = "$header\n" . '=' x length($header) . "\n";
for (@SECTIONS) {
    my ($section, $heading) = @$_;
    next unless $body{$section};
    $block .= "$heading\n" . '-' x length($heading) . "\n$body{$section}\n";
}

$content =~ s/^(?=RRDtool [0-9])/$block/m
    or die "$file: no released 'RRDtool X.Y.Z' block found\n";

open my $out, '>', $file or die "write $file: $!\n";
binmode $out;
print $out $content or die "write $file: $!\n";
close $out or die "write $file: $!\n";

for my $path (@fragments) {
    unlink $path or die "unlink $path: $!\n";
}
