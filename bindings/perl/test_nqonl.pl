use strict; use warnings;
for my $p (split / +/, "name=demo version=1.0 private=true") {
    die "bad" unless $p =~ /=/;
}
print "PERL_NQONL_OK\n";
