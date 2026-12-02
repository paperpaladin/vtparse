#!/bin/sh
# t/tmux_sgr.sh -- ORACLE 7: a real terminal's opinion on colon sub-parameters.
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The published DEC table predates ECMA-48 parameter sub-strings and sends any
# CSI containing a colon to CSI_IGNORE, so it cannot say whether reading one as
# a sub-parameter is the right departure.  A terminal emulator can.  tmux has a
# screen model, runs with no display and will hand its grid back with the
# attributes it believes are set, which makes it the one terminal on this
# machine that can be asked.
#
# The question put to it: write a sequence into a pane and read the pane back
# with `capture-pane -p -e`, which re-emits the attributes of each cell.  A
# sequence tmux understood comes back wrapped in an SGR; one it threw away
# comes back as bare text.  tmux normalises what it emits, so the colon form
# comes back as the semicolon form, and that is the answer rather than a
# formatting detail: the colon form reached the SGR handler.
#
# WHAT THIS CAN AND CANNOT SAY.  The direction with teeth is one way only:
# a sequence tmux applied an attribute for must be one vtparse dispatches,
# because a terminal cannot act on a sequence it did not parse.  The other
# direction proves nothing, since vtparse dispatches a CSI without interpreting
# it, so the three sequences tmux refuses are refused one level above the
# parser, where this library deliberately has no opinion.  A refusal and a
# wrong answer are different results and this script reports both.
#
# tmux is not installed on the machine this was written on.  It was unpacked
# with `apt-get download tmux libevent-core-2.1-7t64 libtinfo6 libutempter0`
# and `dpkg-deb -x` into a scratch directory, which needs no root; point
# VTPARSE_TMUX at the binary and LD_LIBRARY_PATH at the unpacked libraries.
set -u

cd "$(dirname "$0")/.." || exit 1

TMUX=${VTPARSE_TMUX:-tmux}
ESC=$(printf '\033')

# label | the bytes, for printf | what it is
PROBES='A|\033[38;2;10;20;30m|truecolour, the semicolon form
B|\033[38:2::10:20:30m|truecolour, the five-part colon form
C|\033[38:2:10:20:30m|truecolour, the four-part colon form
D|\033[38:5:9m|indexed colour, colon form
E|\033[4:3m|curly underline, SGR 4:3
F|\033[58:2::1:2:3m|underline colour, SGR 58
G|\033[38:9:1:2:3m|colour space 9, which does not exist
H|\033[38:2::10:20m|truecolour with a component missing
I|\033[38:2::10:20:30:40:50m|truecolour with two components too many'

if ! command -v "$TMUX" >/dev/null 2>&1; then
	echo "ok - SKIP no tmux: set VTPARSE_TMUX to a tmux binary for the"\
		"sub-parameter oracle, so 3 assertions about what a real"\
		"terminal accepts are absent, not passing"
	exit 0
fi

d=$(mktemp -d) || exit 1
trap 'rm -rf "$d"' EXIT

# One printf per probe, written by the pane's own command so that tmux parses
# the bytes as program output.  Driving them in with send-keys would rely on
# the tty line discipline echoing them, which is a different path.
{
	echo '#!/bin/sh'
	printf '%s\n' "$PROBES" | while IFS='|' read -r lab seq desc; do
		printf "printf '%s%sON\\\\033[m\\\\n'\n" "$lab" "$seq"
	done
	echo 'sleep 600'
} > "$d/w.sh"
chmod +x "$d/w.sh"

TMUX_TMPDIR=$d
export TMUX_TMPDIR
if ! "$TMUX" -f /dev/null new-session -d -x 80 -y 24 "$d/w.sh" \
		>"$d/err" 2>&1; then
	echo "ok - SKIP no tmux: $TMUX would not start a session"\
		"($(tr '\n' ' ' < "$d/err")), so 3 assertions about what a"\
		"real terminal accepts are absent, not passing"
	exit 0
fi

# The pane writes nine lines and sleeps.  Wait for the last one rather than
# guessing a delay; a capture taken too early reads as a terminal that
# refused everything, which is the one wrong answer this must not invent.
n=0
while [ "$n" -lt 100 ]; do
	"$TMUX" capture-pane -p -e > "$d/cap" 2>/dev/null
	if grep -q '^I' "$d/cap"; then
		break
	fi
	n=$((n + 1))
	sleep 0.1
done
"$TMUX" kill-server >/dev/null 2>&1

if ! grep -q '^I' "$d/cap"; then
	echo "not ok - tmux never wrote the last probe into the pane, so"\
		"nothing was measured"
	exit 1
fi

accepted=0
refused=0
missing=0
disagree=0
row=0
printf '%s\n' "$PROBES" | while IFS='|' read -r lab seq desc; do
	row=$((row + 1))
	line=$(sed -n "${row}p" "$d/cap")
	case $line in
	"$lab"*) ;;
	*)	printf '# probe %s landed on the wrong row: [%s]\n' "$lab" "$line"
		printf 'MISSING\n' >> "$d/tally"
		continue ;;
	esac
	case $line in
	*"$ESC"*) verdict=applied ;;
	*)	  verdict=refused ;;
	esac
	# vtparse's side: does -s dispatch the sequence at all?
	if printf "$seq" | ./vtparse -s 2>/dev/null | grep -q CSI_DISPATCH; then
		mine=dispatch
	else
		mine=dropped
	fi
	printf '# %s %-44s tmux=%-8s vtparse -s=%s\n' \
		"$lab" "$desc" "$verdict" "$mine"
	if [ "$verdict" = applied ]; then
		printf 'ACCEPTED\n' >> "$d/tally"
		[ "$mine" = dispatch ] || printf 'DISAGREE %s\n' "$lab" \
			>> "$d/tally"
	else
		printf 'REFUSED\n' >> "$d/tally"
	fi
done
# The loop above is a subshell on the far side of a pipe, so its counters do
# not survive it.  Counting the file it wrote is cheaper than restructuring,
# and an empty file is a count of zero, which fails the floors below.
[ -f "$d/tally" ] || : > "$d/tally"
accepted=$(grep -c '^ACCEPTED$' "$d/tally")
refused=$(grep -c '^REFUSED$' "$d/tally")
missing=$(grep -c '^MISSING$' "$d/tally")
disagree=$(grep -c '^DISAGREE' "$d/tally")

bad=0
if [ "$disagree" -eq 0 ] && [ "$accepted" -gt 0 ] && [ "$missing" -eq 0 ]; then
	echo "ok - every one of the $accepted sequences tmux applied an"\
		"attribute for is dispatched by vtparse -s"
else
	echo "not ok - $disagree of the $accepted sequences tmux applied an"\
		"attribute for are not dispatched by vtparse -s"\
		"($missing probes did not land)"
	bad=1
fi

# An oracle that says yes to everything agrees about everything.  tmux has to
# be seen refusing something, or the line above is a rubber stamp: it would
# pass equally against a terminal that renders every byte it is given.
if [ "$accepted" -gt 0 ] && [ "$refused" -gt 0 ]; then
	echo "ok - tmux discriminates: it applied $accepted of the probes and"\
		"refused $refused, so the comparison is not a rubber stamp"
else
	echo "not ok - tmux applied $accepted and refused $refused, so it is"\
		"not telling these sequences apart"
	bad=1
fi

# And the default parser is still the published table, which is the thing the
# divergence is measured against.
if printf '\033[38:2::10:20:30m' | ./vtparse 2>/dev/null \
		| grep -q CSI_DISPATCH; then
	echo "not ok - the default parser dispatched a CSI containing 3A,"\
		"which the published table sends to CSI_IGNORE"
	bad=1
else
	echo "ok - without -s the same bytes dispatch nothing, as the"\
		"published table says, and tmux disagrees with the table"
fi

exit $bad
