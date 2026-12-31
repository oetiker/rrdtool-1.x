#!/usr/bin/perl
# Tests for finalize-changes.pl. Run: prove conftools/finalize-changes.t
use strict;
use warnings;
use Test::More;
use File::Basename qw(dirname);
use File::Path qw(make_path);
use File::Spec;
use File::Temp qw(tempdir);

my $script = File::Spec->rel2abs(dirname(__FILE__) . '/finalize-changes.pl');
my $OLD = "\nHeader\n\nRRDtool 1.0.0 - 2026-01-01\n==========================\nBugfixes\n--------\n* old\n";
my $A = '20261224-0930-3fa9-topic-a.md';
my $B = '20261224-0931-0001-topic-b.md';

sub spew {
    my ($path, $text) = @_;
    make_path(dirname($path));
    open my $fh, '>', $path or die "$path: $!";
    binmode $fh;
    print $fh $text;
    close $fh;
}

sub slurp {
    open my $fh, '<', shift or die $!;
    local $/;
    return scalar <$fh>;
}

# Create a tree from path => text pairs.
sub tree {
    my %files = ('CHANGES' => $OLD, 'CHANGES.d/README.md' => "# readme\n", @_);
    my $root = tempdir(CLEANUP => 1);
    spew("$root/$_", $files{$_}) for keys %files;
    return $root;
}

sub run {
    my ($root, @args) = @_;
    my $out = qx{cd "$root" && "$^X" "$script" @args 2>&1};
    return ($? >> 8, $out);
}

my @release = ('1.1.0', '2026-12-24');

{
    my $root = tree(
        "CHANGES.d/fixed/$B" => "- second\n",
        "CHANGES.d/fixed/$A" => "- first\n  more\n\n- first, again\n",
        "CHANGES.d/new/$A"   => "- feature\r\n  crlf\r\n",
    );
    is_deeply([run($root, '--check')], [0, ''], '--check accepts good fragments');
    is(slurp("$root/CHANGES"), $OLD, '--check changes nothing');
    is_deeply([run($root, @release)], [0, ''], 'release works');
    my $block = "RRDtool 1.1.0 - 2026-12-24\n==========================\n"
        . "Bugfixes\n--------\n* first\n  more\n* first, again\n* second\n\n"
        . "Features\n--------\n* feature\n  crlf\n\n";
    (my $want = $OLD) =~ s/(?=RRDtool 1\.0\.0)/$block/;
    is(slurp("$root/CHANGES"), $want, 'sections and entries in order');
    ok(!-e "$root/CHANGES.d/$_", "$_ deleted") for "fixed/$A", "fixed/$B", "new/$A";
    ok(-e "$root/CHANGES.d/README.md", 'README.md stays');
    is_deeply([run($root, @release)], [0, ''], 'second run is a no-op');
    is(slurp("$root/CHANGES"), $want, 'second run changes nothing');
    spew("$root/CHANGES.d/new/$A", "- late\n");
    my ($rc, $out) = run($root, @release);
    isnt($rc, 0, 'released version with fragments left fails');
    like($out, qr/already has a block for 1\.1\.0/, '... and says why');
}

for (
    ['no fragments', {}, qr/nothing to release/, 1],
    ['bad name', {'CHANGES.d/fixed/foo.md' => "- x\n"}, qr/foo\.md: the name must/],
    ['bad section', {"CHANGES.d/bugs/$A" => "- x\n"}, qr/bugs: not one of/],
    ['star bullet', {"CHANGES.d/fixed/$A" => "* x\n"}, qr/$A:1: expected/],
    ['unindented line', {"CHANGES.d/fixed/$A" => "- x\ny\n"}, qr/$A:2: expected/],
    ['empty fragment', {"CHANGES.d/fixed/$A" => "\n"}, qr/$A: no entry/],
    ['old master block', {'CHANGES' => "RRDtool - master ...\n$OLD",
        "CHANGES.d/fixed/$A" => "- x\n"}, qr/belong into CHANGES\.d/],
) {
    my ($name, $files, $re, $check_passes) = @$_;
    my $root = tree(%$files);
    my $before = slurp("$root/CHANGES");
    my ($rc, $out) = run($root, @release);
    isnt($rc, 0, "$name: release fails");
    like($out, $re, "$name: message");
    is(slurp("$root/CHANGES"), $before, "$name: CHANGES untouched");
    ($rc) = run($root, '--check');
    $check_passes ? is($rc, 0, "$name: --check passes")
                  : isnt($rc, 0, "$name: --check fails");
}

done_testing;
