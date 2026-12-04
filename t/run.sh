#!/bin/sh
# t/run.sh -- build and run every oracle, print "N passed, M failed".
# SPDX-License-Identifier: GPL-3.0-or-later
#
# This script, not the Makefile, compiles the test programs: `make test-asan`
# just re-invokes it with a different CFLAGS, and there is nothing else to keep
# in sync.  POSIX sh, because the only thing bash would add here is bashisms.
set -u

cd "$(dirname "$0")/.." || exit 1

# Set by the self-test at the bottom of this file, which runs this script
# again with one defect planted in what it reads, and requires red.  Empty on
# an ordinary run, and the self-test only runs when it is empty.
PLANT=${VTPARSE_SELFTEST:-}

CC=${CC:-gcc}
CFLAGS=${CFLAGS:--std=c11 -Wall -Wextra -Wpedantic -O2 -g}
OUT=$(mktemp)
# Written once, at the start, and never touched again, so that anything this
# run is supposed to have produced can be compared against it.  $OUT cannot
# serve: say() appends to it all the way through.
STAMP=$(mktemp)
trap 'rm -f "$OUT" "$STAMP"' EXIT

say() { printf '%s\n' "$*" | tee -a "$OUT"; }
run() { # run <label> <command...>
	label=$1
	shift
	printf '\n--- %s\n' "$label"
	# The status is checked, and it used to be thrown away deliberately:
	# `if "$@" | tee -a "$OUT"; then :; else :; fi`. A pipeline's status is
	# the last command's, so that was tee's -- but even capturing it would
	# not have been enough, because the score is counted by grepping for
	# "ok - " lines. A test binary that dies partway through leaves its
	# earlier ok lines in the file, emits no "not ok", and the suite prints
	# "N passed, 0 failed" with a smaller N that nothing asserts. The
	# 3584/3584 table check and the 52 corpus cases can both silently
	# become a handful.
	#
	# Under test-asan this is the difference between a sanitizer report and
	# a green run: ASan exits 1, which went straight into the bit bucket.
	# tzf/t/run.sh in the same directory already does it this way.
	out=$("$@" 2>&1)
	rc=$?
	printf '%s\n' "$out" | tee -a "$OUT"
	if [ "$rc" -ne 0 ]; then
		printf 'not ok - %s exited %s (crash, abort or sanitizer)\n' \
			"$label" "$rc" | tee -a "$OUT"
	fi
}

build() { # build <output> <sources...>
	out=$1
	shift
	# shellcheck disable=SC2086
	if ! $CC $CFLAGS -o "$out" "$@"; then
		say "not ok - compile $out"
		return 1
	fi
	return 0
}

printf '=== building (CC=%s CFLAGS=%s)\n' "$CC" "$CFLAGS"
build ./vtparse main.c vtparse.c
# A plant run needs the CLI and nothing else, which is what keeps each of the
# three self-test children to about a second.  The `skip` child is the one
# exception: it is there to make an oracle lose its corpus, so it needs the
# oracle that can lose one.
if [ -z "$PLANT" ]; then
	build ./t/table_test t/table_test.c vtparse.c
	build ./t/corpus_test t/corpus_test.c vtparse.c
	build ./t/width_diff t/width_diff.c vtparse.c
	build ./t/grapheme_test t/grapheme_test.c vtparse.c
	build ./t/utf8_dump t/utf8_dump.c vtparse.c
elif [ "$PLANT" = skip ]; then
	build ./t/grapheme_test t/grapheme_test.c vtparse.c
fi

if [ "$PLANT" = rc ]; then
	# A binary that prints its ok lines and then dies.  run() has to notice
	# the status; the score is counted by grepping for "ok - " lines, so
	# the ok line this prints is counted either way.
	run "planted: a test program that dies after its last ok line" \
		sh -c 'printf "ok - planted\n"; exit 7'
elif [ "$PLANT" = build ]; then
	build ./t/selftest-plant t/selftest-no-such-source.c
elif [ -z "$PLANT" ]; then
	run "oracle 1: published state table (14 states x 256 bytes)" ./t/table_test
	run "oracle 4: real escape sequence corpus" ./t/corpus_test
	run "oracle 2: width vs libc wcwidth(3), every code point" ./t/width_diff
	run "oracle 3: UTF-8 decode vs CPython" python3 t/utf8_diff.py ./t/utf8_dump
	# t/width_diff.out is the range list README.md quotes, and the one file
	# in the tree a reader takes figures out of.  No check reads it back,
	# so a run that did not write it leaves the last run's numbers sitting
	# there looking current -- which is the stale fixture zstdf found, where
	# two files a builder had stopped writing were still being read off
	# disk and the gate for it compared two runs of the same stale file.
	# Require the one in the tree to have been written by THIS run.
	if [ -f ./t/width_diff.out ] && [ ./t/width_diff.out -nt "$STAMP" ]; then
		say "ok - the range list README.md quotes was written by this"\
			"run of oracle 2"
	else
		say "not ok - t/width_diff.out is missing or older than this"\
			"run, so README.md is quoting a file nothing wrote"
	fi
fi

# The UCD is not in this repository; on this machine it is a flatpak host
# mount.  Say so before the test runs, so that a run without it does not look
# like a run with it: the eleven per-rule assertions and the 853-case score
# simply are not in the total, and a shrinking denominator that nothing
# announces is how a conformance number stops meaning anything.
GBT=${VTPARSE_UCD:-/run/host/usr/share/unicode/ucd}/auxiliary/GraphemeBreakTest.txt
if [ -z "$PLANT" ] || [ "$PLANT" = skip ]; then
	if [ ! -f "$GBT" ]; then
		printf '\n!!! SKIP: %s is missing.\n' "$GBT"
		printf '!!! UAX #29 conformance is NOT CHECKED on this run; 24 of the\n'
		printf '!!! suite'"'"'s assertions are absent, not passing.\n'
	fi
	run "oracle 5: UAX #29 vs GraphemeBreakTest.txt" ./t/grapheme_test
fi

# --- oracle 7: a real terminal on colon sub-parameters ----------------------
# The one question the published table cannot answer, because it predates
# parameter sub-strings.  tmux is not installed here; t/tmux_sgr.sh says how to
# unpack one without root and skips loudly without it.  It drives the CLI, so
# it needs ./vtparse and nothing else built.
if [ -z "$PLANT" ]; then
	run "oracle 7: colon sub-parameters vs tmux" sh ./t/tmux_sgr.sh
fi

# --- CLI golden output ------------------------------------------------------
printf '\n--- CLI event stream\n'
# The status of this one invocation was thrown away, and its stderr is
# redirected into the very file the diff reads, so a vtparse that printed the
# whole golden stream and then died on the way out counted as agreement.  That
# is the hole run() above closed for the test binaries, and this call sits
# outside run().
printf '\033[1;31mhi\033]0;win\033\\\343\201\202\033P+q544e\033\\\n' \
	| ./vtparse -u > ./t/cli.got 2>&1
cli_rc=$?
# The 'golden' plant compares the real output against an empty file instead,
# so the comparison must disagree.  Nothing is corrupted to do it.
EXP=./t/cli.expected
[ "$PLANT" = golden ] && EXP=/dev/null
if diff -u "$EXP" ./t/cli.got; then
	say "ok - CLI event stream matches t/cli.expected"
else
	say "not ok - CLI event stream matches t/cli.expected"
fi
if [ "$cli_rc" -eq 0 ]; then
	say "ok - vtparse exited 0 on the golden input"
else
	say "not ok - vtparse exited $cli_rc on the golden input"
fi
# diff agrees when both of its files are empty, and both can be: one is
# whatever the CLI wrote and the other is a file in the tree.  Measured, with
# the golden file emptied and ./vtparse replaced by a program that prints
# nothing: "ok - CLI event stream matches t/cli.expected" and "ok - vtparse
# exited 0 on the golden input", a clean pass over nothing.  That tree did
# not pass: the self-test below exited 2, because its golden plant agrees
# with /dev/null once the stream is empty as well, so the only thing said was
# that the harness could not be trusted.  Which is true and is not the
# defect.  The length is a literal for the same reason the suite's total
# is: printed from the file it is checking, it would agree with any file.
GOLDEN_LINES=21
got_lines=$(wc -l < ./t/cli.got)
if [ "$got_lines" -eq "$GOLDEN_LINES" ]; then
	say "ok - the golden stream is $GOLDEN_LINES lines of events, not an"\
		"empty file matching an empty file"
else
	say "not ok - the golden stream is $got_lines lines, not the"\
		"$GOLDEN_LINES this suite expects"
fi

# --- where the OSC terminator comes from ------------------------------------
# The opt-in BEL mode is a departure from the published table, so the table
# cannot say whether it is the right departure.  ncurses' terminal database
# can: the `tmux` entry carries tsl=\E]0; and fsl=^G, which is to say that the
# string that starts a title is an OSC and the string that ends it is BEL.
# `tput` emits those bytes, so the input below is written by ncurses and the
# only thing this repository contributes is the parser reading it.
if [ -z "$PLANT" ]; then
	printf '\n--- OSC terminator, with the bytes from terminfo\n'
	osc_in=$({ TERM=tmux tput tsl; printf 'win'; TERM=tmux tput fsl; } \
		2>/dev/null)
	if [ -z "$osc_in" ]; then
		say "ok - SKIP no terminfo tsl/fsl pair: tput could not emit"\
			"the tmux entry's title strings, so 2 assertions"\
			"about the BEL terminator are absent"
	else
		# The status is read here for the reason it is read in the
		# golden block above: a `cmd | grep -q` takes grep's status, so
		# a CLI that printed the whole answer and then died counted as
		# agreement.  That was fixed where it was found and not two
		# blocks further down, and the two invocations here are the
		# only ones in the suite that run the opt-in BEL mode, which
		# the golden check does not exercise at all.  Measured with
		# `return osc_bel ? 3 : 0` at the end of main(): both lines
		# below passed, 184 passed, 0 failed.
		bel_out=$(printf '%s' "$osc_in" | ./vtparse -b)
		bel_rc=$?
		if [ "$bel_rc" -eq 0 ] && printf '%s\n' "$bel_out" \
				| grep -q 'OSC_END payload="0;win"'; then
			say "ok - terminfo's tsl + fsl closes an OSC with"\
				"p.osc_bel set"
		else
			say "not ok - terminfo's tsl + fsl did not close an OSC"\
				"with p.osc_bel set (vtparse -b exited $bel_rc)"
		fi
		# And the default is still the published machine: the same
		# bytes leave the parser inside the string.
		def_out=$(printf '%s' "$osc_in" | ./vtparse)
		def_rc=$?
		if [ "$def_rc" -eq 0 ] && printf '%s\n' "$def_out" \
				| grep -q 'EOF state=OSC_STRING'; then
			say "ok - the same bytes leave the default parser in"\
				"OSC_STRING, as the table says"
		else
			say "not ok - the same bytes did not leave the default"\
				"parser in OSC_STRING (vtparse exited $def_rc)"
		fi
	fi
fi

# --- it must survive hostile input -----------------------------------------
# The whole point of a non-allocating parser is that untrusted bytes cannot
# make it misbehave; under `make test-asan` this is where that gets proved.
printf '\n--- random input smoke test\n'
for mode in '' '-u'; do
	# shellcheck disable=SC2086
	if head -c 400000 /dev/urandom | ./vtparse $mode > /dev/null 2>&1; then
		say "ok - 400kB of /dev/urandom through vtparse ${mode:-(8-bit)}"
	else
		say "not ok - 400kB of /dev/urandom through vtparse ${mode:-(8-bit)}"
	fi
done

# --- the harness's own reporting path ---------------------------------------
# Nothing above checks say(), run(), build() or the two greps below, and that
# is where this collection keeps finding its defects: derx broke its own
# t/run.sh twenty ways and ten of them left the suite reporting a full pass.
# So run this script again, once per plant, against something known to be
# wrong, and require red each time.  The plants are in what the harness reads,
# not in vtparse.c, so the library carries no test hook; a plant in the parser
# itself would be stronger and is not what this is.
#
# The guard exits directly instead of printing "not ok", because the thing it
# is guarding against includes the counting below.  A deleted counter cannot
# report its own absence (zipc's lesson).  Exit 2, which no other path here
# produces: a red suite exits 1.
#
# A plant run skips the five oracles, so each child is about a second.
if [ -z "$PLANT" ]; then
	for plant in golden rc build; do
		if VTPARSE_SELFTEST=$plant "$0" >/dev/null 2>&1; then
			printf 'FATAL: the harness scored a planted %s failure as a pass.\n' \
				"$plant" >&2
			printf 'The numbers below mean nothing until t/run.sh is fixed.\n' >&2
			exit 2
		fi
	done
	say "ok - a planted golden-output mismatch turns the suite red"
	say "ok - a planted test program exiting non-zero turns the suite red"
	say "ok - a planted compile failure turns the suite red"
fi

# --- mutants of the parser itself -------------------------------------------
# The three plants above are in what the harness reads, so the library carries
# no test hook, and a mutation of vtparse.c is the stronger instrument: the
# question oracle 1 exists to answer is whether a wrong parser turns it red.
# Each mutant is a sed over a COPY of vtparse.c in a temporary directory, so
# nothing in the tree is touched and there is no ifdef in the library to say
# which build is the real one.
#
# A mutant that does not compile, or whose sed did not match, is reported as
# such and not as a kill.  Those are different results, and counting a build
# failure as a dead mutant is how a sweep comes to score 100% without running
# anything.
mutant() { # mutant <label> <sed expression> [test source] [oracle name]
	m=$(mktemp -d) || return 1
	src=${3:-t/table_test.c}
	oracle=${4:-oracle 1}
	sed "$2" vtparse.c > "$m/vtparse.c"
	if cmp -s vtparse.c "$m/vtparse.c"; then
		say "not ok - mutant [$1]: the sed matched nothing, so the"\
			"mutation was never applied"
	# shellcheck disable=SC2086
	elif ! $CC $CFLAGS -I. -o "$m/mutant_test" "$src" \
			"$m/vtparse.c" > "$m/cc.log" 2>&1; then
		say "not ok - mutant [$1]: did not compile, which proves"\
			"nothing either way"
	elif "$m/mutant_test" > "$m/out" 2>&1; then
		say "not ok - mutant [$1] SURVIVED $oracle"
	else
		say "ok - $oracle kills the mutant [$1]"
	fi
	rm -rf "$m"
}

if [ -z "$PLANT" ]; then
	# One per part of oracle 1, because the three parts fail differently
	# and a single mutant would leave two of them unmeasured.
	mutant "ESC leads to GROUND instead of ESCAPE" \
		's/GOTO(NONE, ESCAPE);/GOTO(NONE, GROUND);/'
	mutant "unhook emits nothing" \
		's/^	case VTPARSE_ACTION_UNHOOK:$/	case VTPARSE_ACTION_UNHOOK: break;/'
	mutant "the 9999 parameter clamp is ten times too high" \
		's/if (v > VTPARSE_PARAM_MAX) {/if (v > VTPARSE_PARAM_MAX * 10) {/'
	# Oracle 5 was blind to this one until its cluster walk compared both
	# directions: vtwidth_cluster() consuming the whole array it was given
	# left the suite at 158 passed, 0 failed.  The mutant needs the corpus,
	# so it runs only where the corpus is, and the SKIP banner's count
	# covers its absence along with the conformance assertions themselves.
	if [ -f "$GBT" ]; then
		mutant "vtwidth_cluster swallows every boundary" \
			's/for (i = 1; i < n \&\& !vtgb_break(\&g, cps\[i\]); i++)/for (i = 1; i < n; i++)/' \
			t/grapheme_test.c "oracle 5"
	fi
fi

# --- the skip subtraction, exercised instead of assumed ---------------------
# "N passed" and "M skipped" below come out of the same grep, and the
# subtraction between them had nothing behind it: this machine has the UCD, so
# M is 0 on an ordinary run and deleting the subtraction changes no number
# anybody sees.  The only configuration where the two differ is one with a
# corpus missing, so run a child in exactly that configuration and require its
# summary to add up: passed plus skipped must equal the "ok - " lines it
# printed, and skipped must not be zero, or the child is agreeing about
# nothing.  Measured: with `pass=$((pass - skip))` deleted, the child reports 7
# passed, 0 failed, 1 skipped over 7 ok lines and this check is the only thing
# that fires.
if [ -z "$PLANT" ]; then
	empty=$(mktemp -d) || exit 1
	kid=$(VTPARSE_SELFTEST=skip VTPARSE_UCD="$empty" "$0" 2>&1)
	rmdir "$empty"
	kid_oks=$(printf '%s\n' "$kid" | grep -c '^ok - ')
	kid_sum=$(printf '%s\n' "$kid" | grep '^[0-9][0-9]* passed,')
	kid_pass=${kid_sum%% *}
	kid_skip=$(printf '%s\n' "$kid_sum" | awk '{print $5}')
	case $kid_skip in
	''|*[!0-9]*) kid_skip=-1 ;;
	esac
	if [ "$kid_skip" -gt 0 ] && [ "$((kid_pass + kid_skip))" -eq "$kid_oks" ]; then
		say "ok - a child with the UCD hidden adds up: $kid_pass passed +"\
			"$kid_skip skipped = $kid_oks ok lines"
	else
		say "not ok - a child with the UCD hidden adds up:"\
			"$kid_pass passed + $kid_skip skipped against"\
			"$kid_oks ok lines"
	fi
fi

pass=$(grep -c '^ok - ' "$OUT")
fail=$(grep -c '^not ok - ' "$OUT")
# A skip is not a pass.  Both oracles that can lose their corpus say so with
# an "ok - SKIP" line, so that the absence is counted somewhere instead of
# vanishing, and counting it as a pass makes the headline number describe less
# than it says: with the UCD absent, 15 assertions go away and the total fell
# by 14.  Subtracted here and printed on its own, so the number before the
# word "passed" is only ever checks that ran.
skip=$(grep -c '^ok - SKIP' "$OUT")
pass=$((pass - skip))
if [ "$skip" -gt 0 ]; then
	printf '\n%s passed, %s failed, %s skipped (an oracle corpus is missing)\n' \
		"$pass" "$fail" "$skip"
else
	printf '\n%s passed, %s failed\n' "$pass" "$fail"
fi
if [ "$fail" -ne 0 ]; then
	exit 1
fi

# How many assertions this suite has, written down rather than taken from its
# own output: a total the run computes about itself can only agree with
# itself, which is how say() dropping four checks reported "131 passed, 0
# failed" and exit 0.  The cost of each skip is a literal too, so the "15 of
# the suite's assertions are absent" in the banner above is arithmetic that
# has to come out rather than a sentence nothing checks.  All three move in
# the commit that moves them, and so does README.md.
EXPECT=210
UCD_COSTS=24
LOCALE_COSTS=8
TERMINFO_COSTS=2
TMUX_COSTS=3

want=$EXPECT
if grep -q '^ok - SKIP grapheme conformance' "$OUT"; then
	want=$((want - UCD_COSTS))
fi
if grep -q '^ok - SKIP no UTF-8 locale' "$OUT"; then
	want=$((want - LOCALE_COSTS))
fi
if grep -q '^ok - SKIP no terminfo tsl/fsl' "$OUT"; then
	want=$((want - TERMINFO_COSTS))
fi
if grep -q '^ok - SKIP no tmux' "$OUT"; then
	want=$((want - TMUX_COSTS))
fi
# Exit 2 for the same reason the harness self-test does: a red suite exits 1,
# so a count that does not add up is distinguishable from a failure.  Skipped
# in a plant child, which runs a handful of the checks on purpose.
if [ -z "$PLANT" ] && [ "$pass" -ne "$want" ]; then
	printf 'FATAL: %s assertions ran and this suite has %s.  A check went\n' \
		"$pass" "$want" >&2
	printf 'missing, or was added without moving EXPECT in t/run.sh.\n' >&2
	exit 2
fi
