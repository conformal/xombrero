#!/bin/perl

# Copyright (c) 2026 Marco Peereboom <marco@peereboom.us>
#
# Permission to use, copy, modify, and distribute this software for any
# purpose with or without fee is hereby granted, provided that the above
# copyright notice and this permission notice appear in all copies.
#
# THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
# WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
# MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
# ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
# WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
# ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
# OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.

# read in 'mandoc -Tascii' or 'nroff -mandoc' formatted man pages, spit out
# the HTML of about:help as a C array with one string for each line

use strict;
use warnings;

my (@toc, @page);

binmode STDIN, ":encoding(UTF-8)";

while (my $line = <STDIN>) {
	chomp($line);
	next if ($line eq "" && (!@page || $page[-1] eq ""));

	# a section heading is bold and has no indent
	my $heading = $line =~ /^(\S)\x08\1/;
	my ($html, $text) = format_line($line);

	if ($heading) {
		(my $id = $text) =~ s/\W+/_/g;
		push @toc, "<li><a href='#$id'>" . escape($text) . "</a></li>";
		$html = "<span id='$id'>$html</span>";
	}
	push @page, $html;
}

die "no manual text on the standard input\n" if (!@toc);

@page = ("<ul>", @toc, "</ul>", "<pre>", @page, "</pre>");
print "static const char	*help_page[] = {\n";
foreach my $line (@page) {
	$line =~ s/([\\"])/\\$1/g;
	$line =~ s/\?/\\?/g;	# no trigraphs
	print "	\"$line\",\n";
}
print "	NULL\n};\n";

exit(0);

# change overstrike to HTML; return the HTML and the plain text
sub format_line {
	my ($line) = @_;
	my ($html, $text, $run, $style) = ("", "", "", "");

	while ($line =~ /(.(?:\x08.)*)/g) {
		my @strikes = split(/\x08/, $1);
		my @glyphs = grep { $_ ne "_" } @strikes;
		my $char = @glyphs ? $glyphs[-1] : "_";
		my $new = "";

		if (@strikes > 1 && !@glyphs) {
			# bold or underlined "_": same as the text before it
			$new = $style || "b";
		} elsif (@strikes > 1) {
			$new .= "b" if (@glyphs > 1 && $glyphs[-2] eq $char);
			$new .= "u" if (@glyphs < @strikes);
		}
		if ($new ne $style) {
			$html .= wrap($run, $style);
			($run, $style) = ("", $new);
		}
		$run .= $char;
		$text .= $char;
	}

	return ($html . wrap($run, $style), $text);
}

sub wrap {
	my ($text, $style) = @_;

	$text = escape($text);
	foreach my $tag (split(//, $style)) {
		$text = "<$tag>$text</$tag>";
	}

	return ($text);
}

sub escape {
	my ($text) = @_;

	$text =~ s/([^ -~]|[&<>"'])/"&#" . ord($1) . ";"/ge;

	return ($text);
}
