# vtparse

A byte-at-a-time VT500-series escape sequence parser in C11, implemented as the
exact DEC/ECMA-48 state machine, with built-in UTF-8 decoding, `wcwidth`-style
display widths, UAX #29 grapheme cluster boundaries, and no dependencies beyond
libc.

## Build and test

```
$ make test
CC='cc' CFLAGS='-std=c11 -Wall -Wextra -Wpedantic -O2 -g -ffile-prefix-map=$(CURDIR)=.' ./t/run.sh
=== building (CC=cc CFLAGS=-std=c11 -Wall -Wextra -Wpedantic -O2 -g)

--- oracle 1: published state table (14 states x 256 bytes)
ok - prefix 0 reaches GROUND (got GROUND)
ok - prefix 1 reaches ESCAPE (got ESCAPE)
ok - prefix 2 reaches ESCAPE_INTERMEDIATE (got ESCAPE_INTERMEDIATE)
ok - prefix 3 reaches CSI_ENTRY (got CSI_ENTRY)
ok - prefix 4 reaches CSI_PARAM (got CSI_PARAM)
ok - prefix 5 reaches CSI_INTERMEDIATE (got CSI_INTERMEDIATE)
ok - prefix 6 reaches CSI_IGNORE (got CSI_IGNORE)
ok - prefix 7 reaches DCS_ENTRY (got DCS_ENTRY)
ok - prefix 8 reaches DCS_PARAM (got DCS_PARAM)
ok - prefix 9 reaches DCS_INTERMEDIATE (got DCS_INTERMEDIATE)
ok - prefix 10 reaches DCS_PASSTHROUGH (got DCS_PASSTHROUGH)
ok - prefix 11 reaches DCS_IGNORE (got DCS_IGNORE)
ok - prefix 12 reaches OSC_STRING (got OSC_STRING)
ok - prefix 13 reaches SOS_PM_APC_STRING (got SOS_PM_APC_STRING)
ok - 3584 (state,byte) pairs enumerated (14 states x 256)
ok - p.csi_subparams changes 2 of the 3584 cells, 0 of them outside the two CSI colon cells
ok - p.utf8 changes 128 of the 3584 cells, all 128 of them GROUND plus a byte >= 80, 0 elsewhere
ok - published table is total: 3584/3584 cells defined
ok - vtparse_lookup matches the published table: 3584/3584 pairs
ok - live parser state transitions match: 3584/3584 pairs
ok - live parser callbacks match: 3584/3584 pairs
ok - live parser effect on the sequence state matches the specified actions: 3584/3584 pairs
# ... 10 cell-action counts, then the 4 the state boxes owe ...
ok - OSC_END is owed by 35 cells as a state entry or exit action (counted 35)

--- oracle 4: real escape sequence corpus
ok - SGR bold red
ok - SGR reset, no params
ok - SGR explicit 0 differs from absent
ok - SGR 256-colour
ok - SGR truecolour (semicolon form)
ok - SGR colon form is dropped (CSI_IGNORE)
ok - SGR truecolour, the five-part colon form
ok - SGR truecolour, the four-part colon form
ok - SGR indexed colour, colon form
ok - curly underline (SGR 4:3)
ok - underline colour (SGR 58)
ok - colons and semicolons in one sequence
ok - a leading colon
ok - a colon in a DCS still ignores, even with the flag set
ok - CUP absolute
ok - CUU default param
ok - CUP with omitted first param
ok - ED clear screen then home
ok - save/restore cursor (ESC 7 / ESC 8)
ok - OSC 0 set title, ST terminated
ok - OSC with BEL terminator is NOT closed
ok - OSC 8 hyperlink, 8-bit ST
ok - DECSET bracketed paste
ok - DECRST bracketed paste
ok - DECSET alt screen
ok - DECRST cursor visibility
ok - bracketed paste markers around text
ok - DECSCUSR with intermediate
ok - DECSTBM then DECSTR
ok - DECRQSS (DCS with intermediate)
ok - Sixel header, payload passed through
ok - Kitty graphics APC is discarded
ok - 8-bit CSI (0x9B)
ok - 8-bit OSC (0x9D) and ST (0x9C)
ok - C1 IND executes
ok - CR LF in ground
ok - C0 executes mid-sequence without breaking params
ok - BEL mid-sequence
ok - CAN aborts a sequence
ok - SUB aborts a sequence
ok - ESC aborts and restarts
ok - truncated CSI stays pending
ok - truncated CSI resumes correctly
ok - truncated DCS stays in passthrough
ok - 20 parameters: 16 kept, 4 dropped
ok - parameter value clamped to 9999
ok - third intermediate overflows the two-slot buffer
ok - DEL prints in ground (table says 20-7F print)
ok - DEL is ignored inside CSI
ok - GR byte routes like its GL twin but keeps its value
ok - designate G0 ASCII
ok - designate G0 DEC graphics
ok - UTF-8 2-byte
ok - UTF-8 CJK (wide)
ok - UTF-8 emoji outside the BMP
ok - UTF-8 combining mark
ok - UTF-8 invalid byte becomes U+FFFD
ok - UTF-8 escape sequence still parses
ok - UTF-8 truncated char followed by ESC
ok - 8-bit mode treats UTF-8 bytes as two GR graphics
ok - the CLI golden input, expected by hand
ok - the corpus holds its 61 cases (found 61)
ok - vtparse_push_byte matches vtparse_push on all 61 cases
ok - the parser reached PRINT in 16 of the corpus's cases or more (16)
# ... one line per required construct ...
ok - the parser reached an OSC left open at end of input in 1 of the corpus's cases or more (1)
ok - the 17 required constructs are 17 distinct tokens and names (0 repeated)
ok - a 1110-byte OSC payload stops at the 512-byte buffer and says it was truncated (512 bytes, truncated=1)
ok - and what it kept is the first 512 bytes, NUL-terminated
ok - every one of the 1110 payload bytes still reached the callback (1110)
ok - a 1109-byte DCS payload stops at the 512-byte buffer and says it was truncated (512 bytes, truncated=1)
ok - and what it kept is the first 512 bytes, NUL-terminated
ok - every one of the 1109 payload bytes still reached the callback (1109)
ok - a payload of exactly 512 bytes fills the buffer and is not truncated (512 bytes, truncated=0)
ok - width 'a' == 1
ok - width U+0301 combining acute == 0
ok - width U+65E5 CJK == 2
ok - width U+FF01 fullwidth == 2
ok - width U+1F44D emoji == 2
ok - width U+001B ESC == -1
ok - width U+200B zero width space == 0
ok - width U+1160 hangul jamo medial == 0
ok - width above U+10FFFF == -1
ok - vtparse struct is 680 bytes, no heap needed
ok - and it is the 680 bytes README.md quotes (680 on this ABI)

--- oracle 2: width vs libc wcwidth(3), every code point
# locale=en_US.UTF-8, vtparse table Unicode 18.0.0
# U+0558..U+0558  vtparse=1 glibc=-1
# U+058B..U+058C  vtparse=1 glibc=-1
# U+05C8..U+05C9  vtparse=0 glibc=-1
# U+088F..U+088F  vtparse=1 glibc=-1
# U+0B53..U+0B54  vtparse=0 glibc=-1
# U+0C5C..U+0C5C  vtparse=1 glibc=-1
# U+0CDC..U+0CDC  vtparse=1 glibc=-1
# ... 16 more ranges ...
# U+FDC8..U+FDCE  vtparse=1 glibc=-1
# 65437 agree, 99 differ in 24 ranges, 99.8489% agreement
# 91 skew (one side has never heard of it), 8 named glibc departures, 0 unexplained
ok - every one of the 1114112 code points was compared, not just the 65536 in the BMP (1114112)
ok - vtwidth agrees with wcwidth(3) on 65437/65536 BMP codepoints (99.8489%)
ok - and on 1096278/1114112 over the whole of Unicode (98.3993%)
ok - 99 disagreements reported as 24 ranges
ok - no code point is non-printable to us while glibc claims a width for it (0)
ok - every disagreement is version skew or one of the 2 named departure ranges (0 unexplained)
ok - the departure U+3248..U+324F (vtparse=1 glibc=2) absorbs exactly its 8 code points (8)
ok - the departure U+13430..U+1343F (vtparse=0 glibc=1) absorbs exactly its 16 code points (16)
ok - vtwidth does not read the locale: BMP width total is 99463 in en_US.UTF-8 and 99463 in C

--- oracle 3: UTF-8 decode and encode vs CPython
ok - every single byte: 256/256 match CPython
ok - two-byte: exhaustive, every pair of bytes: 65536/65536 match CPython
ok - three-byte: every lead x sampled continuations: 2704/2704 match CPython
ok - three-byte: exhaustive E0-EF x 80-BF x 80-BF: 65536/65536 match CPython
ok - three-byte: boundary continuations: 128/128 match CPython
ok - four-byte: every lead x boundary continuations: 720/720 match CPython
ok - known hard cases: 26/26 match CPython
ok - fuzz: random bytes: 8000/8000 match CPython
ok - fuzz: random bytes biased to lead/continuation bytes: 8000/8000 match CPython
ok - every group the generator produced is one this test names (nothing left over)
ok - the per-group counts account for every sequence: 150906 of 150906
# 150906 cases, 150906 agree, 0 differ
ok - the structured cases are the bytes this test pins (134906 of 134906, sha256 a505ede107dffc36)
ok - ./t/utf8_dump (decode) wrote nothing to stderr
ok - 150906/150906 sequences decode identically to CPython
ok - encode 1 byte: 128/128 match CPython
ok - encode 2 bytes: 1920/1920 match CPython
ok - encode 3 bytes: 61440/61440 match CPython
ok - encode 4 bytes: 1048576/1048576 match CPython
ok - ./t/utf8_dump -e wrote nothing to stderr
ok - encode refused: 2053/2053 match CPython

--- oracle 5: UAX #29 vs GraphemeBreakTest.txt
# corpus /run/host/usr/share/unicode/ucd/auxiliary/GraphemeBreakTest.txt, vtparse grapheme table Unicode 18.0.0
# rule 1.0       853 boundaries, 0 wrong
# rule 4.0       121 boundaries, 0 wrong
# ... one line per rule ...
# rule 11.0        3 boundaries, 0 wrong
ok - every line of the corpus parsed (0 rejected)
ok - every case ends in a break, as GB2 says (0 did not)
ok - no case exceeded the 64 code point buffer (0 did)
ok - vtwidth_cluster's cluster starts are the file's boundaries in both directions (0 cases disagree)
ok - GraphemeBreakTest.txt: 853/853 cases, 2208/2208 boundaries
ok - the corpus holds its 853 cases or more (853)
ok - the corpus decided its 2208 boundaries or more (2208)
ok - rule 1.0 decided its 853 boundaries or more (853), 0 wrong
# ... one line per rule, each with its own floor ...
ok - rule 999.0 decided its 461 boundaries or more (461), 0 wrong
ok - the per-rule floors account for every boundary: 2208 of 2208
ok - vtwidth_cluster of one code point == vtwidth, all 1114112 of them (0 differ, first U+0000)
ok - a one code point cluster has length 1, all 1114112 of them (0 did not)
# cluster widths (convention, no oracle): flag=2(2 cp) family=2(5 cp) keycap=2(3 cp) ksi=1(4 cp) e-acute=1(2 cp)

--- CLI event stream
ok - CLI event stream matches t/cli.expected
ok - vtparse exited 0 on the golden input
ok - the golden stream is 21 lines of events, not an empty file matching an empty file

--- OSC terminator, with the bytes from terminfo
ok - terminfo's tsl + fsl closes an OSC with p.osc_bel set
ok - the same bytes leave the default parser in OSC_STRING, as the table says

--- oracle 7: colon sub-parameters vs tmux
# A truecolour, the semicolon form               tmux=applied  vtparse -s=dispatch
# ... one line per probe ...
# I truecolour with two components too many      tmux=refused  vtparse -s=dispatch
ok - every one of the 6 sequences tmux applied an attribute for is dispatched by vtparse -s
ok - tmux discriminates: it applied 6 of the probes and refused 3, so the comparison is not a rubber stamp
ok - without -s the same bytes dispatch nothing, as the published table says, and tmux disagrees with the table

--- random input smoke test
ok - 400kB of /dev/urandom through vtparse (8-bit)
ok - 400kB of /dev/urandom through vtparse -u
ok - a planted golden-output mismatch turns the suite red
ok - a planted test program exiting non-zero turns the suite red
ok - a planted compile failure turns the suite red
ok - oracle 1 kills the mutant [ESC leads to GROUND instead of ESCAPE]
ok - oracle 1 kills the mutant [unhook emits nothing]
ok - oracle 1 kills the mutant [the 9999 parameter clamp is ten times too high]
ok - oracle 5 kills the mutant [vtwidth_cluster swallows every boundary]
ok - a child with the UCD hidden adds up: 7 passed + 1 skipped = 8 ok lines

212 passed, 0 failed
```

That run had tmux on the path. tmux is not a dependency and is not
installed here by default, so an ordinary run on this machine is

209 passed, 0 failed, 1 skipped (an oracle corpus is missing)

and so is a fresh clone's. The three assertions in between are oracle 7,
which needs a real terminal; `t/tmux_sgr.sh` says how to fetch one without
root. Both figures are correct, and which one a run prints is a fact about
the machine rather than about this repository.

Also `make test-asan` (the same 212 assertions under
`-fsanitize=address,undefined`) and `make test-valgrind`.

24 of those 212 need `GraphemeBreakTest.txt`, which is not in this repository:
on this machine the UCD is a flatpak host mount.  Without it `t/run.sh` prints
a SKIP banner and the run reports `188 passed, 0 failed, 1 skipped`.  The
fall is exactly the 24, because the line that replaces them is counted as a
skip and not as a pass.  It is a banner and not a silent subtraction on
purpose: a conformance score whose denominator can shrink without saying so
is not a score.  The two exhaustive single-code-point checks need no corpus
and still run.

## Usage

```c
#include "vtparse.h"

static void on_event(vtparse *p, vtparse_action a, uint32_t ch)
{
        if (a == VTPARSE_ACTION_CSI_DISPATCH && ch == 'm')
                apply_sgr(p->params, p->nparams);
        else if (a == VTPARSE_ACTION_PRINT)
                put_glyph(p->codepoint, vtwidth(p->codepoint));
}

vtparse p;
vtparse_init(&p, on_event, NULL, /* utf8 */ 1);
vtparse_push(&p, buf, n);          /* as many times as you like */
vtparse_flush(&p);                 /* end of input */
```

Grapheme clusters are a separate, equally non-allocating layer.  Two bytes of
state, one code point in, one bit out:

```c
vtgb g;
vtgb_init(&g);
for (size_t i = 0; i < n; i++) {
        if (vtgb_break(&g, cps[i]))
                start_new_cell();      /* true for i == 0; that is GB1 */
        add_to_cell(cps[i]);
}

/* Or, when the code points are already in an array: */
size_t len;
int cols = vtwidth_cluster(cps, n, &len);   /* the first cluster only */
```

And from a shell:

```
$ printf '\033[1;31mhi\033]0;win\033\\\343\201\202' | ./vtparse -u
CSI_DISPATCH 'm' inter="" params=[1,31]
PRINT U+0068 'h' w=1
PRINT U+0069 'i' w=1
OSC_START
OSC_PUT 0x30
OSC_PUT 0x3B
OSC_PUT 0x77
OSC_PUT 0x69
OSC_PUT 0x6E
OSC_END payload="0;win"
ESC_DISPATCH '\' inter=""
PRINT U+3042 w=2
EOF state=GROUND
```

## Why this exists

Everything that reads terminal output has to do this: a multiplexer, a terminal
emulator, a CI log viewer, a `script` replayer, a test harness that asserts what
a TUI drew.  They almost all do it with a hand-rolled regex or an ad-hoc switch
that gets `CSI ? 2 0 0 4 h` right and then falls apart on a DCS, an 8-bit CSI, a
BEL in the middle of a parameter list, or a sequence split across two `read()`
calls.  The DEC state machine handles all of those by construction and has been
published, with a diagram, for twenty-odd years. It is less work to encode it
than to debug the regex.

Second reason. It is a parser for untrusted input on a hot path.  Every byte any
program writes to a terminal goes through it, including bytes written
deliberately to break it.  That makes "never allocates, never reads ahead" worth
more than any feature, and it makes a state machine with 14 states and a fixed
struct the right shape.

Third. Codepoints are not columns.  A parser that hands back bytes and leaves
width to the caller has pushed the hardest part of the problem downstream, so the
width table is in here, and it is checked against libc, not asserted.

## The oracle

Seven external references, in order of strength.

1. The published state table.  <https://vt100.net/emu/dec_ansi_parser> is a
complete specification: 14 states, the actions on each cell, the entry/exit
actions on each state, and the "anywhere" transitions.  `t/table_test.c` contains
a second, independent transcription of it, written as declarative range lists in
the spec's own notation (`{"00-17,19,1C-1F", A(EXECUTE), STAY}`), not as
the if/switch chain `vtparse.c` uses, and asserts:

- the spec table is total: 3584/3584 cells defined, no byte falls through;
- `vtparse_lookup()` matches it on 3584/3584 (state, byte) pairs, down to the
  action and to whether the cell is a transition or a stay;
- the live parser, driven into each of the 14 states with a real byte prefix
  and then fed the byte, lands in the predicted state on 3584/3584 pairs, and
  emits exactly the callbacks the cell owes and in the spec's order, which is
  the exit action of the state it leaves, then the cell's own action, then the
  entry action of the state it enters: 3584/3584.

The brief for this project asked for 4096 pairs, assuming 16 states.  That published table has 14: the DCS and string states are often described loosely
as "DCS_*" and "SOS/PM/APC", which can be miscounted as more.  3584 is the real
number and it is 100%.

2. CPython's UTF-8 codec.  `t/utf8_diff.py` generates 150,906 byte
sequences, every single byte, all 65,536 two-byte sequences, the exhaustive
3-byte space `E0-EF x 80-BF x 80-BF`,
four-byte boundary cases, the Unicode TR#36 examples, overlongs, surrogates,
CESU-8, values above U+10FFFF, truncations, and 16,000 fuzz cases, and compares
our codepoints against `bytes.decode('utf-8', errors='replace')`.  Agreement is
150906/150906.  Each of the nine groups is named and sized in the test, the
way the encode classes are, and the nine sizes sum to 150906 under an
assertion of their own; see "The same file, one direction pinned and the other not".

Our invalid-sequence policy, stated plainly: **one U+FFFD per maximal subpart**,
the Unicode "Best Practices for Using U+FFFD" rule.  `E0 80 80` is three U+FFFD
(0xE0 admits only A0-BF next, so the ill-formed subpart is one byte and each
trailing byte is its own), while `F0 9F 92` is one U+FFFD (a truncated but
so-far-well-formed prefix is a single subpart).  A truncated sequence at end of
input becomes U+FFFD on `vtparse_flush()`, not before. The next `read()` may
complete it.  This is the same rule CPython uses, and that is what makes the
comparison meaningful, not circular.

The encode direction goes the same way.  `vtutf8_encode()` is compared with
`chr(cp).encode('utf-8')` for every code point and for five values above
U+10FFFF, 1,114,117 comparisons, reported in five classes by encoded length
with the size of each class pinned as a literal (128, 1920, 61440, 1048576,
and 2053 refusals).  The refusals are the part worth having an outside
authority for: CPython raises for a surrogate and for anything out of range,
and `vtutf8_encode()` returns 0 for exactly that set, so "it refuses" is a
comparison and not a decision made here.  Three planted defects, each caught
in its own class: dropping the surrogate guard left 5 of 2053 refusals,
dropping one continuation mask left 30720 of 61440 three-byte forms, and
moving the three-byte bound by one code point left 1048575 of 1048576.

3. libc `wcwidth(3)`.  `t/width_diff.c` compares `vtwidth()` with glibc for
every code point there is, all 1,114,112, in `en_US.UTF-8`.  Agreement is
**1096278/1114112 = 98.3993%** overall and **65437/65536 = 99.8489%** inside
the BMP.  The 99 BMP disagreements are listed below, under Status, with the
reason; 91 are version skew and 8 are a real difference of opinion about
U+3248..U+324F.  Above the BMP there are 17,735 more, of which 17,719 are
skew (almost everything up there is unassigned at one Unicode version and
assigned at the next) and 16 are glibc departing from the UCD at
U+13430..U+1343F.  Each disagreement is classified rather than counted,
because the rate on its own has room in it for a wrong width: see "A floor
wide enough to hide 59 wrong widths".

4. A corpus of sequences real programs emit.  `t/corpus_test.c`: 53 cases,
each asserting an exact event stream including the per-byte `PUT`/`OSC_PUT`
counts, and each replayed a second time one byte at a time to prove the chunking
does not matter.  Fifteen constructs are named in the file and required by
name, because the size of the corpus is not a statement about what is in it:
see "53 copies of one case are still 53 cases".

5. The Unicode Consortium's `GraphemeBreakTest.txt`.  `t/grapheme_test.c`
runs all **853/853** cases of the 18.0.0 conformance file, which is
**2208/2208** individual boundary decisions.  Nothing is skipped and nothing is
filtered, and both of those numbers are floors in the test as well as results,
because a denominator read off the file agrees with the file whatever size it
is: a corpus cut down to 11 cases scored 11/11 and passed.  This is the
strongest oracle in the repository, stronger than the DEC table, because the
people who wrote the rules also wrote the file that says what the rules do.

The file marks each boundary with the rule number that decided it, and the
test tallies by rule, because a grapheme test is the easiest thing in this
repository to make vacuous.  Break everywhere is the right answer for every
pair of Latin letters, so an ASCII-only corpus would score 100% against no
implementation at all.  The counts say which rules were actually reached:

| Rule | What it is | Boundaries decided |
|---|---|---|
| GB1/GB2 | start and end of text | 853 |
| GB3 | CR x LF | 2 |
| GB4/GB5 | around controls | 233 |
| GB6/GB7/GB8 | Hangul syllable sequences | 13 |
| GB9 | Extend and ZWJ | 552 |
| GB9a/GB9b | SpacingMark, Prepend | 52 |
| GB9c | Indic conjuncts (InCB) | 32 |
| GB11 | emoji ZWJ sequences | 3 |
| GB12/GB13 | regional indicator pairs (flags) | 7 |
| GB999 | otherwise, break | 461 |

Every one of those counts is a floor in the test as well as a result, and the
floors sum to 2208, which is asserted.  That is stronger than the "decided at
least one boundary" the list used to ask for, and the difference is measurable:
see "A floor that any fourteen cases can meet" below.

GB9c is the interesting one.  Unicode 18.0 restates it as
`\p{InCB=Linker} \p{InCB=Extend}* x \p{InCB=Consonant}`, dropping the leading
`\p{InCB=Consonant}` that 15.1 through 17.0 required.  An implementation
written against the older text fails the case `11A3A x 11A0B`, a Zanabazar
Square linker with no consonant before it.  This one was written against the
18.0 text; the version matters and the conformance file is what proves which
version you have.

6. ncurses' terminal database, for the one thing the published table cannot
be asked about.  See "A departure with an outside authority" below.

7. tmux's screen model, for the other thing the published table cannot be
asked about: whether a real terminal reads a colon in a CSI as a
sub-parameter separator.  `t/tmux_sgr.sh` writes nine SGR sequences into a
headless pane and reads the pane back with `capture-pane -p -e`, which
re-emits each cell's attributes, so a sequence tmux understood comes back
wrapped in an SGR and one it discarded comes back as bare text.  Measured
against tmux 3.5a:

```
A truecolour, the semicolon form               tmux=applied
B truecolour, the five-part colon form         tmux=applied
C truecolour, the four-part colon form         tmux=applied
D indexed colour, colon form                   tmux=applied
E curly underline, SGR 4:3                     tmux=applied
F underline colour, SGR 58                     tmux=applied
G colour space 9, which does not exist         tmux=refused
H truecolour with a component missing          tmux=refused
I truecolour with two components too many      tmux=refused
```

So the colon form is accepted by a real terminal and the published table
drops it, which is what `p.csi_subparams` is for.  tmux normalises what it
emits, so B and C come back as `38;2;10;20;30`, and that is the answer rather
than a formatting detail: the colon form reached the SGR handler.

The direction with teeth is one way only.  A sequence tmux applied an
attribute for must be one `vtparse -s` dispatches, because a terminal cannot
act on a sequence it did not parse.  The other direction says nothing:
`vtparse` dispatches a CSI without interpreting it, so G, H and I are refused
one level above the parser and it is correct that `vtparse -s` dispatches all
three.  The third assertion is the guard against a rubber stamp: tmux has to
be seen refusing something, or the comparison would pass equally against a
terminal that renders every byte it is given.  Watched red by unwiring
`p.csi_subparams`, which gives "5 of the 6 sequences tmux applied an
attribute for are not dispatched by vtparse -s"; A still agrees, because the
semicolon form never needed the flag.

tmux is not installed on this machine and the suite skips loudly without it,
costing 3 of the total.  Getting one needs no root:

```sh
apt-get download tmux libevent-core-2.1-7t64 libtinfo6 libutempter0
for f in *.deb; do dpkg-deb -x "$f" root/; done
VTPARSE_TMUX=$PWD/root/usr/bin/tmux \
LD_LIBRARY_PATH=$PWD/root/usr/lib/x86_64-linux-gnu make test
```

Supporting, not oracles: `make test-asan` and `make test-valgrind` over 400kB of
`/dev/urandom` in both parser modes.  The no-allocation claim is the kind of
thing a sanitizer can check and a reviewer cannot.  For the grapheme code it is
checkable more directly still: `nm -u vtparse.o` prints nothing at all, so the
translation unit has no undefined symbols and therefore cannot call `malloc`.
`vtgb` is two bytes of state, the tables are `static const`, the binary search
holds two `size_t`, and `vtwidth_cluster()` reads `cps[0..len)` where `len` is
bounded by the `n` it was given.

## Status

Works, tested, and used by the CLI in this repo: the full 14-state machine
including DCS and the string states, 7-bit and 8-bit control introducers,
parameters with the spec's clamping, intermediates, OSC/DCS payload accumulation,
UTF-8 decoding with the maximal-subpart rule, widths, and extended grapheme
cluster boundaries at Unicode 18.0.0.

### The suite can tell a crash from a failure

`t/run.sh`'s `run()` helper used to discard the exit status on purpose:

```sh
if "$@" 2>&1 | tee -a "$OUT"; then :; else :; fi
```

A pipeline's status is the last command's, so that was `tee`'s, and even
capturing it would not have mattered, because the score is counted by
grepping the log for `ok - ` lines. A test binary that dies partway through
leaves its earlier `ok` lines in the file, emits no `not ok`, and the suite
prints "N passed, 0 failed" with a smaller N that nothing asserts. The
3584/3584 table check and the 52 corpus cases could both have become a
handful without the suite noticing.

Under `make test-asan` it was the difference between a sanitizer report and
a green run: ASan exits 1, and that was the number going nowhere.

Measured on the helper, against a command that prints one `ok` line and then
exits 134:

```
OLD run():  ok=1  not-ok=0
NEW run():  ok=1  not-ok=1
```

`tzf/t/run.sh` in the same directory already did it this way.

### A skip was being counted as a pass

`t/run.sh` scores by counting `ok - ` lines, and the two oracles that can
lose their corpus announce the loss with an `ok - SKIP` line precisely so
that the absence is counted somewhere rather than vanishing.  Counted as a
pass, though, it made the headline figure describe less than it said: with
the UCD missing, 15 assertions went away and the total fell by 14.

Skips are now subtracted from the pass count and printed on their own:
212/0/0 with tmux reachable, and `188 passed, 0 failed, 1 skipped` with `VTPARSE_UCD`
pointed at an empty directory, which is a fall of exactly 24.  The number in
front of the word "passed" is now only ever checks that ran.

That subtraction then had nothing behind it.  Both numbers come out of the
same grep over the same log, and on this machine the UCD is present, so the
skip count is 0 and deleting `pass=$((pass - skip))` changes no number anyone
sees.  The only configuration that can tell the two apart is one with a
corpus missing, which is not the configuration the suite runs in.

So the suite now runs one child in that configuration, with `VTPARSE_UCD`
pointed at an empty directory, and requires the child's summary to add up:
passed plus skipped must equal the `ok - ` lines the child printed, and
skipped must not be zero.  Measured with the subtraction deleted: the child
reports `8 passed, 0 failed, 1 skipped` over 8 `ok - ` lines, and this check
is the only thing in the suite that fires.

### The total is compared with a literal, not with itself

Everything above this line is the suite reporting on itself, and the report
is a `grep -c` over its own log.  A number produced that way cannot say that
anything is missing: it counts what arrived.  `say()` dropping four lines
printed "131 passed, 0 failed" and exited 0 for exactly that reason.

So `t/run.sh` carries the count as a literal, `EXPECT=212`, with the cost of
each skip beside it (24 for `GraphemeBreakTest.txt`, 9 for a machine with no
UTF-8 locale, 2 for one with no terminfo entry to read, 3 for one with no
tmux) and subtracts the ones whose SKIP line actually appeared.  A
run whose total does not come out exits 2, like the harness self-test and
unlike a red suite, which exits 1.

Two things fall out of it.  The "24 of the suite's assertions are absent" in
the SKIP banner is now arithmetic that has to come out, rather than a
sentence beside a number nobody checks: the run with `VTPARSE_UCD` empty
reports 188, and 212 - 24 is how that is accepted.  And an oracle that stops
running is loud instead of invisible.  Measured, with the line that runs the
corpus oracle deleted: "83 passed, 0 failed" and exit 2, naming both
numbers.

### A diagnostic on stderr from a process that exits 0

Two exit statuses were read and one stream was not.  `t/utf8_diff.py` ran
`t/utf8_dump`, checked its status, and threw away its stderr whenever that
status was zero, so a diagnostic from a process that then exited cleanly had
nowhere to arrive.  UBSan is the case that matters: it reports and carries on
by default.

Measured, with one `fprintf(stderr, ...)` planted in `utf8_dump` and nothing
else changed: the previous version printed 17 `ok` lines, no `not ok`, and
exited 0.  The helper's stderr is now printed as `#` lines and counted as a
failure, one assertion per invocation, and the plant turns both red.

`make test-asan` already sets `UBSAN_OPTIONS=halt_on_error=1`, so this is a
second lock on that door rather than the only one.  The door it is the only
lock on is a helper that writes a diagnostic of its own and exits 0 anyway.

### The callback check used to compare two absences

Driving the parser with every cell was the fix for a table test that only
compared two tables.  The check it arrived with was still loose in one
direction.  A cell whose action column is internal (`collect`, `param`, the
blank cell) emits nothing itself, so the check asked only that nothing
*other* than a state entry or exit action had reached the callback, and when
the parser emitted nothing at all that question compares one absence with
another.

Two mutations, each built and run:

```
emit() deleted from unhook and osc_end     old: 3584/3584   new: 3514/3584
osc_end emitted on every byte of every state  old: 3584/3584   new:    0/3584
```

The first is the one that matters, because 70 cells owe an `unhook` or an
`osc_end` and nothing in the table oracle asked for it.  `t/corpus_test.c`
did catch it, on five of its 52 cases, which is how a defect in the
strongest oracle can sit behind a weaker one.

The check now builds the callback sequence the cell owes from `exit_act[]`,
the cell's action and `entry_act[]`, and compares it with what arrived,
element by element and in order.  Four counts beside it say how many cells
owe each box action (hook 378, unhook 35, osc_start 16, osc_end 35), counted
from the published diagram rather than from the arrays in the test, so a
transcription that moved a cell between two states prints a disagreement
instead of agreeing with itself.

### The harness is run against a known-bad tree

`t/run.sh` reports through `say()`, `run()`, `build()` and two `grep -c`
calls at the bottom, and nothing checked any of them until the self-test
below was added.  Five mutations of the file as it stood then, when the suite
was at 135 checks, each one line and each run against an unmodified parser:

```
drop the final [ "$fail" -eq 0 ]            135 passed, 0 failed   exit 0
grep -c '^not ok - ' misspelt               135 passed, 0 failed   exit 0
run() stops reading a program's status      135 passed, 0 failed   exit 0
build() stops reporting a compile failure   135 passed, 0 failed   exit 0
say() stops appending to the log            131 passed, 0 failed   exit 0
```

All five green.  The first is the one that would have let a red tree through
`cq c`, and the fifth drops four assertions out of the score with nothing to
say they are missing.

So the script now runs itself three more times, once per plant, and requires
each child to come back red: the golden comparison pointed at an empty file,
a test program that prints an `ok` line and then exits 7, and a `build()`
call on a source file that does not exist.  Each child skips the five
oracles, so the three together cost about a second.  All five mutations above
now exit 2 and name the plant that was scored as a pass.

The guard `exit`s rather than printing `not ok`, because the counting at the
bottom of the file is one of the things it is guarding: a deleted counter
cannot report its own absence.  Exit 2 is not a code any other path here
produces, since a red suite exits 1.

Those three plants are in what the harness reads rather than in `vtparse.c`,
which kept a test hook out of the library and left the stronger question
unasked: does a wrong parser turn oracle 1 red?  That had been measured by
hand, in the commits that drove every cell through the live parser, and
nothing in the suite asked it.

It does now, without a hook.  `mutant()` seds a copy of `vtparse.c` into a
temporary directory, builds `t/table_test` against the copy, and requires the
build to succeed and the test to fail.  Three mutants, one per part of oracle
1, because the parts fail differently:

```
ESC leads to GROUND instead of ESCAPE   the 3584-pair transition check
unhook emits nothing                    the callback sequence check
the 9999 clamp is ten times too high    the effect-on-the-sequence check
```

A fourth goes against oracle 5, since the blind spot described under "One
direction of a two-directional comparison" was in that oracle and not in this
one:

```
vtwidth_cluster swallows every boundary  the cluster-start comparison
```

It runs only where `GraphemeBreakTest.txt` is, so the SKIP banner's count
covers its absence along with the conformance assertions themselves, and the
cluster comparison is the only thing in the suite it dies on: with that one
comparison disabled it reports `SURVIVED oracle 5` and nothing else changes.

All four are killed.  A mutant whose sed matched nothing, and one that does
not compile, are reported as themselves and not as kills: a build failure
counted as a dead mutant is how a sweep scores 100% having run nothing.  Both
paths were watched.  A fourth mutant that edits a word in a comment is
reported as a survivor, which is the right answer and is what shows the
instrument can tell the two apart:

```
not ok - mutant [a word in a comment] SURVIVED oracle 1
not ok - mutant [a pattern that is not there]: the sed matched nothing
not ok - mutant [will not compile]: did not compile, which proves nothing
```

### Two empty files compare clean

The CLI golden check is a `diff` between what `./vtparse` wrote and
`t/cli.expected`, and `diff` agrees when both of its files are empty.  Both
can be: one is whatever the CLI wrote into `t/cli.got`, the other is a file
in the tree.

Measured, with the golden file emptied and `./vtparse` replaced by a program
that prints nothing:

```
ok - CLI event stream matches t/cli.expected
ok - vtparse exited 0 on the golden input
```

A clean pass over nothing, on both of the assertions that exist to check the
event stream.  That tree did not get committed, because the harness
self-test exited 2: its `golden` plant points the comparison at `/dev/null`,
which an empty stream also matches, so the child came back green and the
parent said the harness could not be trusted.  True, and not the defect.

The stream's length is now a literal beside the comparison, 21 lines, for
the same reason the suite's total is one: a count printed from the file it is
checking agrees with any file, which is how `cc` scored five passes on a
header that preprocessed to nothing while printing "(preprocesses, 0 lines)"
in the name of each.  On the tree above the new line reads `not ok - the
golden stream is 0 lines, not the 21 this suite expects`, and the self-test
no longer has to be the thing that notices.

### A differential oracle cannot see its subject become its oracle

`t/width_diff.c` compares `vtwidth()` with glibc's `wcwidth(3)`.  With
`vtwidth()` replaced by a call to `wcwidth()`, that comparison reports

```
# 65536 agree, 0 differ in 0 ranges, 100.0000% agreement
```

and both of its assertions pass, with the agreement rate going up.  The
mutation was caught by six point checks in `t/corpus_test.c`, and only
because that program sets no locale, so `wcwidth()` there answers for ASCII
alone; in a locale-aware build those six agree with glibc as well.

The check added for it is on a property neither the UCD nor a pinned Unicode
version is needed for: `vtwidth()` answers from a table compiled into the
library, so it cannot depend on the locale, and `wcwidth()` must.  The BMP
width total is 99,463 in `en_US.UTF-8` and 99,463 in `C`; under the mutation
it is 99,327 and -65,345.

### A departure with an outside authority

`OSC 0 ; title BEL` is how every shell prompt on this machine sets the window
title, and the published table ignores C0 controls inside OSC_STRING, so the
strict parser sits in that state forever.  The mode that fixes it cannot be
checked against the table, because departing from the table is what it does.

ncurses' terminal database can be asked instead.  The `tmux` entry carries
`tsl=\E]0;` and `fsl=^G`: the string that starts a title is an OSC, and the
string that ends it is BEL.  `tput` emits those bytes, so the suite feeds the
parser a byte sequence ncurses wrote and requires `p.osc_bel = 1` to close
the string on it, and the default parser to stay inside the string.  Where
`tput` cannot produce the pair, that is an `ok - SKIP` line costing 2
assertions, counted like the other two.

How big the departure is, `t/table_test.c` answers.  It drives all 3584 cells
twice, with the flag clear and set, and requires exactly one cell to change
state or callbacks: `(OSC_STRING, 07)`.  Three plants, each in `step()`:

```
the branch removed            census 0 of 3584 changed; terminfo check red
the flag ignored              census 0 changed; 3583/3584 transitions; 7 red
the state test removed        census 14 changed, 13 outside the cell
```

The flag lives in `step()` rather than in `vtparse_lookup()`, which stays the
published table and nothing else, so oracle 1 keeps reading the machine the
table describes.

Both of those invocations were `./vtparse -b | grep -q`, which takes grep's
status and not the parser's.  That is the defect the golden block forty lines
above had and had fixed, in the same file, where `cli_rc` is read on its own
line; the fix did not travel to the block below it.  It matters here and not
only in principle, because these two runs are the only place in the suite that
exercises the opt-in mode: with `return osc_bel ? 3 : 0` at the end of
`main()`, so that the `-b` run prints the whole answer and then exits 3, both
lines passed and the suite reported 184 passed, 0 failed.  The output is
captured and the status read before the grep now, and the failing line names
the status.

### A file nothing wrote this run

`t/width_diff.out` is the range list under Status, written by oracle 2 so
that the figures in this README do not have to be retyped from a terminal.
No check reads it back, which is what makes it the one file here that can go
stale without anything noticing: a run where oracle 2 does not write it
leaves the previous run's numbers in the tree, looking current.  That is
`zstdf`'s pair of files a builder had stopped writing but a sweep still read
off disk, where the gate for exactly that compared two runs of the same
stale file.

Two halves to it.  `t/width_diff.c`'s skip path now overwrites the file with
one line saying nothing was compared, instead of returning and leaving the
old one.  And `t/run.sh` requires the file in the tree to be newer than a
stamp it writes at the start of the run.

Measured, with oracle 2 replaced by a stub that prints one `ok` line and the
previous run's range list left in place: `152 passed, 1 failed`, and the new
check is the only thing that fires.

Nothing else in the suite reads a fixture off disk.  The corpora are either
generated in the process that uses them or read from the UCD mount, which
announces its absence; `t/cli.got` is truncated by the redirect that writes
it; and every test program is compiled from the `.c` under test on every
run, so there is no stale binary to score either.

### Where else the subject stands on both sides

That is one instance of a shape worth sweeping for rather than meeting
twice, so every comparison in the suite was read for what is on each side of
it:

```
oracle 1  the published table, transcribed in t/table_test.c, against
          vtparse.c.  Different file, different shape, written from the
          diagram.  Not the subject.
oracle 2  vtwidth() against glibc wcwidth(3).  The instance above, now
          with a check that vtwidth() cannot be reading the locale.
oracle 3  t/utf8_dump against CPython's codec, in another process.  The
          generated sequences are plain bytes and neither side chooses
          them; both denominators are pinned literals.
oracle 4  t/corpus_test.c's expectations, written by hand.
oracle 5  GraphemeBreakTest.txt, written by the Unicode Consortium.
golden    t/cli.expected, which this program wrote.
```

The last row is the real one.  `t/cli.expected` is the only file in the
suite produced by the subject, so what the golden comparison says about
events, it is also saying about itself; a parser that reported the wrong
events would have written a golden file saying so.

What it uniquely checks is the CLI's formatting, which has no oracle and is
not going to get one.  The events in it now do: the same byte string is a
case in `t/corpus_test.c` with the event stream derived from the published
table by hand, written out before reading the golden file.  The two agree,
down to the five `OSC_PUT`s and the four `PUT`s.

Two internal-consistency checks are left, both deliberate and both named as
such where they live: `vtwidth_cluster()` of a single code point against
`vtwidth()` (the cluster width convention has no external oracle, and this
is the one part of it that inherits one), and `vtparse_push_byte()` against
`vtparse_push()` over all 53 corpus cases.

### One direction of a two-directional comparison

`t/grapheme_test.c` drives the conformance file through `vtgb_break()` one code
point at a time and, separately, walks the same text with
`vtwidth_cluster()`, the array entry point.  The walk asked one question about
each cluster: does it end somewhere the file marks a break.  That sees a split
too many and cannot see a split too few, because a cluster that is too long
steps over the offsets where the question would have been asked.

Measured, with the length loop in `vtwidth_cluster()` changed to consume the
whole array, so that every call returns one cluster covering all 853 cases'
code points:

```
158 passed, 0 failed
```

The strongest oracle in the repository, 853 cases and 2208 boundary decisions
written by the Unicode Consortium, had nothing to say about the half of the API
a consumer with an array in hand would call.  The opposite mutation, one code
point per cluster, was caught, and reported as `every line of the corpus parsed
(516 rejected)`: a cluster of the wrong length counted as a line this file
failed to parse, which is the right answer arriving under the wrong name.

The walk now records which offsets `vtwidth_cluster()` starts a cluster at and
compares that with the file's boundaries element by element, in both
directions, under a counter of its own.  Both mutations now fail it and name
themselves: 634 cases disagree for the merging one, 516 for the splitting one.

### A floor that any fourteen cases can meet

The 853 cases and 2208 boundaries are floors rather than equalities, because
the UCD is a host mount and a later version adds cases.  A floor says how
many, and says nothing about which.

Measured, on a corpus built by taking the first case in the file that reaches
each rule the file names, fourteen cases in all, and repeating that block 61
times:

```
854 cases, 2318 boundaries, 160 passed, 0 failed
```

Both floors met, every per-rule assertion green, and 1.6% of the file's
content.  The per-rule list was the part that should have caught it and could
not, because it asked whether each rule had decided *at least one* boundary,
which a corpus holding one case per rule satisfies by construction.  This is
`zstdf`'s `len(wlogs) >= 12` being blind to which twelve: reshaping the input
left the count intact.

Each rule now carries its own floor, taken from one run against the real file
and written down beside the measured value:

```
1.0 853   3.0 2    4.0 121   5.0 112   6.0 5     7.0 5    8.0 3
9.0 552   9.1 39   9.2 13    9.3 32    11.0 3    12.0 2   13.0 5   999.0 461
```

Three of the fifteen go red on the reshaped corpus (`5.0` at 61 of 112, `9.0`
at 183 of 552, `999.0` at 305 of 461), which is what a distribution floor
buys over a total: GB9 alone is a quarter of the file's boundary decisions, and
no small repeated block reaches that share.  The floors sum to 2208 and that
sum is asserted, so a floor mistyped downwards is caught instead of quietly
making its own rule easier, the same discipline as the cell census in oracle 1.

### The same file, one direction pinned and the other not

`t/utf8_diff.py` checks both directions of the UTF-8 codec against CPython.
The encode half has pinned the size of each of its five classes as a literal
since it was written.  The decode half, forty lines above it, took the list of
groups and every group's denominator from the generator, so each line compared
a group with itself and the only thing written down was the sum.

Measured, with two of the TR#36 hard cases deleted and the first fuzz loop
grown from 8000 to 8002 so that the sum does not move:

```
ok - known hard cases: 24/24 match CPython
ok - fuzz: random bytes: 8002/8002 match CPython
ok - the generator produced its 150906 sequences (produced 150906)
165 passed, 0 failed
```

The two sequences that test the maximal-subpart rule on a multi-byte
ill-formed subpart, which is the whole reason the decode comparison is
interesting, had gone and nothing could say so.  That is `zstdf`'s
required-list defect in a neighbouring function: the fix existed in the file
and had not travelled forty lines.

The groups are now a literal table of name and count, iterated in place of
the generator's own keys, and two further lines say that no group arrived which
the table does not name and that the nine counts sum to 150906.  On the plant
above: `known hard cases: 24/26`, `fuzz: random bytes: 8002/8000`.  Renaming a
group as well turns the first into `0/26` and names the leftover.

A count still says how many and not which.  `CONT_SAMPLE` is the thirteen
second bytes the two sampled groups are built from, and it spans ASCII, both
ends of the continuation range and three lead bytes, which is what makes those
groups worth running at all.  Replaced with thirteen consecutive continuation
bytes, so that the counts cannot move: 4368 of the then 88954 sequences
changed and the suite reported 167 passed, 0 failed.  The 134906 structured
cases are
therefore hashed as well as counted, which is `derx`'s answer to a seeded check
that passed with the seed unwired: compare the generated material, not the
report about it.  The plant gives `sha256 343c04f34b137149` against the pinned
`00ace420b15e7470`.

The 16,000 fuzz cases are deliberately outside that digest.  They are pinned by
their size and their seed, and their bytes come from the host's RNG rather than
from this file, so hashing them would make the suite a claim about CPython's
Mersenne Twister on whichever machine runs it.

### A floor wide enough to hide 59 wrong widths

Oracle 2's pass condition was `agree >= 65536 - 328`, loose on purpose so that
a glibc built at a different Unicode version does not fail the suite.  The
disagreement here is 99, so the condition had 229 codepoints of slack in it,
and a wrong width is a disagreement like any other.

Measured, with 63 codepoints of CJK punctuation (U+3000..U+303E, Wide in both
tables) made to return 1, of which 59 were not already disagreeing:

```
# 65378 agree, 158 differ in 26 ranges, 99.7589% agreement
ok - vtwidth agrees with wcwidth(3) on 65378/65536 BMP codepoints (99.7589%)
168 passed, 0 failed
```

A table bug in the most-used block in the table, inside the slack, reported as
a slightly lower agreement rate.

The disagreements are now classified instead of counted.  A disagreement is
one of three things: one side says -1, which means that side has never heard
of the codepoint and is version skew; or it is one of the ranges named in the
test where glibc departs from `EastAsianWidth.txt`; or both tables claim a
width and claim different ones, which is the only class that needs explaining
and must be empty.  Here that is 91 skew, 8 named, 0 unexplained.  The plant
gives 59 unexplained, each printed with both verdicts.

The new check does not tighten the suite against a glibc upgrade, which is
what the slack was for: a newer glibc knows more codepoints, and that turns
skew into agreement, never into an unexplained disagreement.  The named
departure is matched on the exact (vtparse, glibc) pair, so it cannot absorb a
defect of ours at the same codepoints: made to return 0 at U+3248..U+324F, all
eight come out unexplained.

What this oracle still cannot see is a wrong width on any of the 91 skew
codepoints, because glibc cannot be asked about a character it does not know.
Those are the generator's self-check against `unicodedata`, and nothing else.

### 53 copies of one case are still 53 cases

Oracle 4's size is pinned, for the reason the comment beside it gives: without
it, emptying `cases[]` reported "matches on all 0 cases" and 46 passed.  What
the size does not say is what is in the corpus.  Each case is compared with its
own expectation and with nothing else, so the collection has no property under
test beyond how many members it has.

Measured, with the three DCS cases replaced by copies of an SGR case, leaving
53:

```
ok - the corpus holds its 53 cases (found 53)
169 passed, 0 failed
```

A corpus with no `HOOK`, no `UNHOOK` and no DCS left pending, scoring full
marks.  This is the same shape as the per-rule floors in oracle 5, one oracle
along.

Seventeen constructs are now listed in `t/corpus_test.c` by name, each with the
token it appears as in that file's notation and the number of cases that reach
it as a floor.  The floors are measured counts, so adding a case never breaks
one and deleting a case that carried a construct does.  The list is written
out rather than derived from `cases[]`, because a required list read off the
thing it is meant to require requires whatever that thing happens to hold,
which is `zstdf`'s 45 tautological requirements.  On the plant above, four go
red and name themselves: `ESC_DISPATCH` at 6 of 8, `HOOK` at 1 of 4, `UNHOOK`
at 1 of 3, and a DCS left pending at 0 of 1.

And the counting was at the wrong level for as long as it existed.  It searched
each case's `want` string for the token, and `want` is text in
`t/corpus_test.c`.  So "the corpus reaches UNHOOK in 3 cases" was a statement
about what had been written down, not about what the parser did: the list of
constructs the corpus is required to reach was being checked against the file
that lists them.  The per-case comparison does catch a parser that stops
emitting UNHOOK, so the suite went red anyway, but the census line that exists
to say which constructs ran went on saying "3 of 3".

Measured, with the suite's own `unhook emits nothing` mutant applied:

```
expectation-level  ok     - the corpus reaches UNHOOK with its PUT count in its 3 cases or more (3)
output-level       not ok - the parser reached UNHOOK with its PUT count in 3 of the corpus's cases or more (0)
```

It counts the rendered output now, filled in by the main loop as each case
runs, so the list describes a run rather than a file.  The one-line summary of
the shape: a multiset has no parents in it, and a list of expectations has no
parser in it.

The list also grew a guard against a name or a token appearing twice, because
a repeated entry is satisfied twice and the list then reads as larger than it
is while nothing disagrees.  That is `jrnl`'s defect, where a construct in the
wrong one of two lists was counted twice and only a count that stopped
matching its own denominator found it.  Watched red by renaming one entry to
match another: "17 distinct tokens and names (1 repeated)".

### The one write bound nothing drove

`str_append()` truncates an OSC or DCS payload at `VTPARSE_STRING_MAX`, 512
bytes, and that is the only write bound in the library untrusted input can
reach.  Nothing in the suite had ever driven a payload near it.  The longest
in the corpus is 20 bytes, oracle 1 pushes one byte per cell, and the 400kB of
`/dev/urandom` cannot get there either: OSC_STRING and DCS_PASSTHROUGH are
left by ESC, CAN, SUB or any C1 byte, 35 of the 256, so a random payload runs
about seven bytes and the odds of reaching 512 are around e^-75.

Deleting the bound, so `str_append()` writes straight past the end of the
array, left `make test` and `make test-asan` both reporting 199 passed, 0
failed.

Which tool sees that write, planted and measured rather than reasoned about,
because the two previous paragraphs of reasoning in the collection's notes on
this were both wrong:

```
ASan                            silent, exit 0
valgrind                        silent, exit 0
UBSan, reporting (the default)  "index 513 out of bounds for type 'char [513]'", exit 0
UBSan, halt_on_error=1          the same line, exit 1
```

ASan is blind for the reason `httpd`'s static request buffer was: `str` is a
member of `struct vtparse`, so a write past the array stays inside the same
object and there is no redzone to cross.  No allocation size can fix that, and
the answer `jsonc` uses, parsing out of an exactly sized heap block behind a
build flag, is not available here, because never allocating is the library's
hard invariant.

UBSan does see it, because `str` is a declared array of known size rather than
a pointer, and that is the part worth keeping: `make test-asan` already sets
`halt_on_error=1`, so the diagnostic is a failure and not a line on stderr
from a process that exits 0.  But only if something drives a long payload.

So `t/corpus_test.c` now does: a 1110-byte OSC payload and a 1109-byte DCS
payload, each asserting that the length stops at 512, that `str_truncated` is
set, that what was kept is the FIRST 512 bytes and NUL-terminated (a ring
buffer would pass a length check and hand back a payload that never arrived in
that order), and that every payload byte still reached the callback, since the
truncation is of the buffer and not of the event stream.  A 512-byte payload
on the other side of the boundary must NOT be marked truncated, so the three
cannot be met by a parser that calls everything truncated.

With the bound deleted: `make test` gives 202 passed, 5 failed, naming "518
bytes, truncated=0" against the 512 it expects, and `make test-asan` halts
inside the corpus oracle on the UBSan report.

### 3584 cells in one of three modes

`p.osc_bel` had a cell census from the day it went in: drive all 3584 cells
with the flag clear and set, and require exactly one to move.  `p.csi_subparams`
got the same thing when it landed, requiring exactly two.  `p.utf8` is the
oldest and by far the largest of the three mode flags and had none, because
every assertion in `t/table_test.c` runs `vtparse_init(..., 0)`.  So 3584 cells
agreeing was a statement about one of the library's three modes, and the flag
could have moved anything in the other two with nothing to say so.

It moves 128: GROUND crossed with every byte from 0x80 up, and nothing else.
That is what the code says it should do, since `vtparse_push_byte()` diverts to
the decoder only in GROUND and only for a byte >= 0x80 or a half-finished
sequence, and inside an escape sequence every byte is a 7-bit control by
definition.  The census now requires 128, requires all 128 to be in GROUND, and
requires none elsewhere.

Writing it needed the comparison strengthened first.  `drive()` recorded the
list of actions a cell emitted and threw the value away, so a PRINT of U+FFFD
and a PRINT of U+0040 compared equal, which is exactly the difference UTF-8
mode makes for `C0` and `C1` and `F5-FF` in GROUND.  With the value dropped
again the census reports 83 of 128, so 45 of the 128 cells are visible only
because the codepoint is compared.

Three plants.  The GROUND test deleted from the divert condition, so the
decoder runs in every state: 1690 cells moved, 1562 of them elsewhere.  The
byte threshold moved from `0x80` to `0x81`: 127 instead of 128.  And one
mutation that SURVIVES and is worth writing down rather than hiding: the
threshold moved down to `0x40` changes nothing at all, because the decoder's
ASCII path returns the byte as its own code point and that is what the table's
PRINT does with it too.  The two paths genuinely agree there, so the mutation
is vacuous rather than uncaught.

### A sample the same size as the thing it samples

The 16,000 fuzz cases in oracle 3 come from the host's RNG and sit outside the
structured digest on purpose, so the question to ask of them is what they are a
sample of.  They are random byte strings of length 1 to 8, and what they mostly
reach is the two- and three-byte spaces.

The three-byte space already had an exhaustive group, `E0-EF x 80-BF x 80-BF`,
65,536 cases.  The two-byte space had two sampled ones: every lead byte crossed
with thirteen second bytes, plus every valid `C2-DF x 80-BF` pair.  Between
them, 5,098 distinct pairs of the 65,536 there are, 7.8%, and the thirteen
values in `CONT_SAMPLE` decided which.  The whole space is the same size as
the exhaustive three-byte group already there and takes the same two seconds,
so the sample had nothing to recommend it.

It is swept whole now, and the two sampled groups are gone.  `CONT_SAMPLE`
still feeds the three-byte sampled group; it no longer decides anything about
two-byte sequences.

The result is negative and is reported as such.  Widening the sweep from 5,098
pairs to 65,536 found no disagreement with CPython.  Six plants in
`vtutf8_push()`, each run against both corpora, were caught by both: the
`C2-DF` lead range narrowed, the surrogate guard dropped, the overlong
three-byte guard dropped, the re-push suppressed for a high byte, and each of
the two continuation bounds dropped on its own.  So the sample was adequate for
every mutation tried, and what the sweep buys is that no sample is deciding at
that level any more, not a defect found.

What remains sampled: the three-byte group's thirteen continuations, the
four-byte group's boundary continuations, and the fuzz. The four-byte space is
4,294,967,296 sequences and is the one place here where exhaustive is not
cheap.

### A class that excused the wrong side

The agreement floor is loose on purpose and the classification is what has
teeth in it: every disagreement must be version skew, a named glibc departure,
or nothing.  The skew class was `mine < 0 || libc < 0`, which reads as
reasonable.  One side has never heard of the code point, so there is no
comparison to make.

Except that the two sides are not alike.  glibc not knowing a code point is
version skew and has no oracle here, because glibc cannot be asked about a
character it does not know.  But `vtwidth()` reads a table generated from a
pinned UCD snapshot, so OUR -1 against a width glibc claims is not skew, it is
a range the generator dropped.  The class excused both.

Measured over all 1,114,112 code points on this machine: 17,810 where glibc
says -1 and we claim a width, and ZERO in the other direction.  The class was
symmetric while the data was entirely one-directional, which is the whole of
the hole.  With 33 code points planted to return -1 for a width glibc claims,
the symmetric class absorbed all 33 as skew and the suite reported 0 failures,
since the overall floor has 22,166 code points of room in it.

Split by direction, the second half is a class required to be empty, which is
the shape the departure check already uses: "no code point is non-printable to
us while glibc claims a width for it (0)".  The same plant now gives 33 and
names itself.

### 65536 is 5.9% of the table

Oracle 2 walked `U+0000..U+FFFF` and reported a rate out of 65,536, and the
README said in as many words that the comparison was not run above the BMP
"because glibc's own tables and ours disagree mostly about recently-added
emoji and the result would be noise rather than signal".  The reasoning was
plausible and it was wrong in the part that mattered.  The noise is real,
17,719 code points of it, and it is all one class: a code point one side has
never heard of, which is the class the classifier already separates and
discards.  Underneath it sat 16 code points where both tables claim a width
and claim different ones, U+13430..U+1343F.

So the sweep now covers all 1,114,112 code points, the rates are reported for
the whole range and for the BMP separately, and `compared == 1114112` is an
equality rather than a floor, because the range it has to cover is a fact
about Unicode and not about either implementation.  That is what stops it
quietly shrinking back to a number that reads as completeness.

The departure list grew a second entry and then grew a check of its own.  A
range written too wide absorbs a defect of ours sitting next to it, and
`unexplained == 0` passes either way, so each entry has to absorb exactly as
many code points as it spans: 8 for U+3248..U+324F and 16 for
U+13430..U+1343F.  Watched red by widening the first entry to U+3240..U+324F,
which gives "absorbs exactly its 16 code points (8)".

What this still cannot say is anything about `vtwidth_cluster()` above the
BMP, or about a code point where glibc and the UCD are both wrong.  The first
has no oracle; the second has none either, and `pngc` is the repository that
found out what that costs.

### Every threshold in the suite, and what it can still miss

Three of the floors here turned out to have a defect sitting in them (oracle
5's corpus size, and oracle 2's agreement rate twice over: once for the slack
itself and once for the class that was meant to close it).  The rest have been
read rather than met a third time, and the five listed below as defended were
each re-read: the per-rule grapheme floors sum to 2208 under an equality, the
width classification requires two empty classes, the corpus requires its
constructs by name, the decode corpus is hashed, and the struct size is pinned
to the byte.  That last one earned itself the same afternoon: adding the
sub-parameter mask took the struct from 672 to 680 and the equality was the
only thing that said so.  What each one is, and what defends it:

```
853 cases / 2208 boundaries  met by 14 cases repeated.  Now a floor per rule.
agree >= 65536 - 328         229 codepoints of slack, hid 59 wrong widths.
                             Now a classification, and over 17 times the
                             range: 65536 was 5.9% of the table.
agree >= 1114112 - 40000     22,166 codepoints of slack, the widest in this
                             suite.  Defended by the classification, which
                             had to be split by direction first: the skew
                             class excused our own -1 as well as glibc's and
                             absorbed 33 dropped widths.
compared == 1114112          an equality, not a floor.  The range is a fact
                             about Unicode.
each departure's span        an equality per entry, so a range written one
                             too wide cannot swallow a defect beside it.
128 / 2 / 1 cells per mode   equalities, one per mode flag, and p.utf8 had
                             none until the comparison also looked at the
                             codepoint each callback carried.
17 named constructs          counted in the parser's output now, not in the
                             expectations, and checked for a repeated name.
                             Now a classification with an empty class.
61 corpus cases              met by 53 copies of one case.  Now 17 constructs
                             required by name, counted in the parser's
                             output rather than in the expectations.
150906 generated sequences   met by a reshaped sample.  Now a sha256 as well,
                             and the two-byte space is swept whole.
sizeof(vtparse) < 2048       1368 bytes of room.  Now the 680 is written down
                             too, because the README quotes it twice.
21 golden lines              a count, and the content is pinned by the diff
                             beside it against t/cli.expected, so the count
                             only has the two-empty-files case to catch.  Left.
EXPECT=212                   a count of ok lines.  Left, and see below.
```

`EXPECT` is the one that cannot be fixed by writing down a different number,
because what it is counting is checks and not results.  It catches a check
that goes missing, which is what it was added for and what was measured when
it went in.  It cannot catch a check being replaced: one width spot rewritten
as `OK(1, "width U+65E5 CJK == 2")` reports 212 passed, 0 failed.

What defends against that is not in `t/run.sh` at all.  It is that each oracle
now pins what it covers rather than how much: 3584 cells by action with the
census summing to 3584 and a cell count for each of the three mode flags, 17
named constructs counted in the parser's output, nine named groups plus a
digest in the decode sweep, fifteen rules with a floor each in the conformance
test, and three classes of width disagreement with one of them required empty
and each named departure required to absorb exactly its own span.  A check
replaced inside one of those lists stops the list adding up.  A check replaced
outside them, among the 61 hand-written corpus expectations or the nine width
spot checks, is not caught by anything, and those are the oracle itself rather
than a count over it.

### What a fresh clone gets

Measured rather than reasoned about, because two of the five oracles are not
in the repository.  `git clone` into an empty directory, then `make test`:

```
clone, the UCD and tmux both present  212 passed, 0 failed
clone, the UCD present, no tmux       209 passed, 0 failed, 1 skipped
clone, neither present                185 passed, 0 failed, 2 skipped
                                      and a SKIP banner before the run
```

Building needs gcc and nothing else.  Both generated headers are committed
(`width_table.h`, `grapheme_table.h`), the suite reads no sibling directory,
and no part of the corpus is fetched or cached.

What does come from the machine:

- `GraphemeBreakTest.txt`, oracle 5.  On this machine it is a flatpak host
  mount under `/run/host/usr/share/unicode/ucd`.  Without it the total drops
  by 24, which is the number of assertions that are absent, and a banner
  before the run plus a `1 skipped` on the summary line say so.
- glibc's `wcwidth(3)`, oracle 2.  The disagreement table below is a fact
  about this machine's glibc 2.41 at Unicode 16.0 and the locale it resolved,
  not about vtparse, and another glibc moves every row of it.  The rate is
  reported against a loose floor (65,208 of 65,536) for that reason, and the
  check with teeth in it classifies the disagreements instead of counting
  them.  Where it would go quiet is a
  machine with no UTF-8 locale at all: `t/width_diff.c` then returns after
  one `ok - SKIP` line, so its four assertions become `181 passed, 0
  failed, 1 skipped` with no banner anywhere.  That path is unreached here, because `C.UTF-8` is built into glibc and
  `LOCPATH` does not hide it, so it is a reading of the code and not a
  measurement.
- `python3`, for oracle 3.  A program rather than a corpus, and `run()` reads
  its status: the same construct returns 127 for a command that cannot be
  found, so a machine without python3 gets a red suite rather than a smaller
  one.  Measured on the construct, not by uninstalling python3.

`/dev/urandom` feeds the smoke test, which is input and not an oracle.

## What does not work

- `SGR` with colon sub-parameters is dropped unless you ask for it.  The
  published table routes any CSI containing `3A` to CSI_IGNORE, so
  `CSI 38:2::10:20:30 m`, the colon form of 24-bit colour, produces no event
  at all by default.  `p.csi_subparams = 1` after `vtparse_init()`, or `-s` on
  the CLI, makes the colon close a parameter the way `;` does and mark the one
  after it as a sub-parameter of it, so that sequence dispatches with
  `params=[38,2,-1,10,20,30]` and `subparam` naming the last five.  The empty
  field arrives as `-1`, an omitted parameter, rather than disappearing.  Off
  by default, like `p.osc_bel`, because the table is what oracle 1 reads; it
  moves two of the 3584 cells and that count is asserted.  The flag is CSI
  only: a colon in a DCS parameter string still poisons the sequence, because
  no terminal here was measured for DCS sub-parameters.  tmux accepts the
  colon form and that is oracle 7.
  Still missing: nothing interprets the parameters.  `vtparse` reports that
  `38` was followed by three sub-parameters and says nothing about colour, so a
  consumer still writes the SGR interpreter itself.
- BEL does not terminate an OSC unless you ask for it.  `OSC 0 ; title BEL`,
  which is how essentially every shell prompt sets the window title, leaves
  the default parser in OSC_STRING forever, because the table says C0
  controls are ignored there, and only `ESC \` and `0x9C` close an OSC.
  Setting `p.osc_bel = 1` after `vtparse_init()` changes that one cell, and
  the CLI takes `-b` for it.  Off by default, because the published table is
  what the oracle reads; see "A departure with an outside authority".
- `ESC \` is reported twice over.  Closing a string with `ESC \` produces
  `OSC_END` (or `UNHOOK`) and *then* `ESC_DISPATCH '\'`, because the ESC is an
  "anywhere" transition that exits the string state and the `\` then dispatches
  from ESCAPE.  Consumers must ignore a `\` dispatch.  This is what the table
  specifies. It is not pretty.
- APC, PM and SOS payloads are discarded.  The table has no callbacks for
  them, so a Kitty graphics command vanishes entirely apart from its terminator.
- Grapheme clustering exists now (`vtgb_break()`, `vtwidth_cluster()`), but
  `vtwidth()` still does not use it.  A `PRINT` event is one code point and
  carries no cluster information, so a consumer that wants cluster widths has
  to run `vtgb_break()` over the code points itself.  Wiring segmentation into
  the parser would mean buffering a cluster of unbounded length inside the
  struct, which is the one thing this library will not do.
- **The cluster width convention has no external oracle.**  UAX #29 says where
  a cluster begins and ends; it says nothing about how many columns one takes,
  and no file in the UCD does either.  `GraphemeBreakTest.txt` checks the
  segmentation and checks nothing about the width.  What `vtwidth_cluster()`
  returns is therefore a convention, written down here so it can be argued
  with: the widest `vtwidth()` in the cluster, except that a cluster starting
  with a Regional_Indicator and longer than one code point is 2 (a flag; the
  RIs themselves are East_Asian_Width=N, so the widest member is 1 and that is
  not what any terminal draws), and a cluster containing U+FE0F whose base is
  Emoji=Yes is 2 (an emoji presentation sequence per UTS #51, which is what
  makes a keycap like `#` U+FE0F U+20E3 two columns rather than one).
  Consequences worth knowing: a lone unpaired Regional_Indicator is 1, a
  Devanagari conjunct is 1 no matter how many code points it has, and nothing
  here knows what a particular font will actually do.
- Two mutations survive, both in that convention and both for the same
  reason.  Deleting the Regional_Indicator width rule, and deleting the
  Emoji-plus-U+FE0F rule, each leave the suite fully green, because there is
  nothing outside this repository to disagree with them.  Ten other mutations
  in the grapheme code are caught; these two are not, and that is the honest
  shape of the claim rather than a gap to be papered over with an expectation
  written by the same hand that wrote the code.
- No charset state.  `ESC ( 0` is reported and forgotten; DEC line-drawing
  output renders as `lqqqk`.
- Payloads over 512 bytes are truncated (`str_truncated` is set).  A Sixel
  image or a base64 Kitty payload will not fit.  The per-byte `PUT`/`OSC_PUT`
  callbacks still deliver every byte, so a consumer that needs the whole thing
  can accumulate it itself, with its own allocator, deliberately.
- 16 parameters, values clamped to 9999.  Both are the spec's stated limits.
  xterm keeps 30 and clamps at 65535, so a sequence with more than 16 parameters
  behaves differently here than in xterm.  `nparams_seen` and `param_overflow`
  report when this happened.
- The parser never gives up on a truncated sequence.  `ESC [ 1 2 ;` at end of
  input leaves the state at CSI_PARAM indefinitely.  That is correct for a stream
  and wrong for a file. A consumer that needs a timeout has to implement it.

### The wcwidth disagreements, stated plainly

99 of 65536 BMP codepoints in 24 ranges, 99.8489% agreement, and 17,735 more
in 79 ranges above it, 98.3993% over the whole of Unicode.  The table below is
the BMP half, which is the half where a disagreement is usually about
something other than a code point's age.  Our table is
generated from the UCD on this machine (**Unicode 18.0.0**, via
`tools/gen_width.py`); the glibc here (Debian 2.41) ships width data from
**Unicode 16.0**.  The skew now runs the other way from how it used to: we are
ahead of glibc rather than behind it.

| Range | n | vtparse | glibc | Why |
|---|---|---|---|---|
| U+0558 | 1 | 1 | -1 | assigned in 18.0 |
| U+058B..U+058C | 2 | 1 | -1 | assigned in 18.0 |
| U+05C8..U+05C9 | 2 | 0 | -1 | assigned in 18.0 (combining marks) |
| U+088F | 1 | 1 | -1 | assigned in 17.0 |
| U+0B53..U+0B54 | 2 | 0 | -1 | assigned in 18.0 (combining marks) |
| U+0C5C | 1 | 1 | -1 | assigned in 17.0 |
| U+0CDC | 1 | 1 | -1 | assigned in 17.0 |
| U+1ACF..U+1AF0 | 34 | 0 | -1 | assigned in 17.0 and 18.0 (combining marks) |
| U+208F | 1 | 1 | -1 | assigned in 18.0 |
| U+209D..U+209F | 3 | 1 | -1 | assigned in 18.0 |
| U+20C1..U+20C4 | 4 | 1 | -1 | assigned in 17.0 and 18.0 |
| U+2B96 | 1 | 1 | -1 | assigned in 17.0 |
| U+2E60..U+2E63 | 4 | 1 | -1 | assigned in 18.0 |
| U+3248..U+324F | 8 | 1 | 2 | **not version skew**; see below |
| U+A7CE..U+A7CF | 2 | 1 | -1 | assigned in 17.0 |
| U+A7D2 | 1 | 1 | -1 | assigned in 17.0 |
| U+A7D4 | 1 | 1 | -1 | assigned in 17.0 |
| U+A7DD | 1 | 1 | -1 | assigned in 18.0 |
| U+A7E2 | 1 | 1 | -1 | assigned in 18.0 |
| U+A7F1 | 1 | 1 | -1 | assigned in 17.0 |
| U+AB6C..U+AB6D | 2 | 1 | -1 | assigned in 18.0 |
| U+FBC3..U+FBD2 | 16 | 1 | -1 | assigned in 17.0 |
| U+FD90..U+FD91 | 2 | 1 | -1 | assigned in 17.0 |
| U+FDC8..U+FDCE | 7 | 1 | -1 | assigned in 17.0 |

So 91 of the 99 are characters that did not exist in Unicode 16.0, which is
what glibc knows; glibc returns -1 for a codepoint it has never heard of,
exactly as we do.  The ages come from `DerivedAge.txt`, not from guesswork.

The remaining 8 are a real disagreement and the README used to get them
wrong.  It claimed U+3248..U+324F (CIRCLED NUMBER TEN ON BLACK SQUARE and
friends) had their East_Asian_Width "widened to Wide in Unicode 16.0".  They
did not.  `EastAsianWidth.txt` at 18.0.0 still says `3248..324F ; A`,
Ambiguous, and so did 15.1.0.  glibc calls them width 2 anyway.  That is
glibc departing from the UCD, not Unicode moving, and the old explanation was
invented to make a number go away.

Two deliberate non-drift choices remain, both made to match glibc and both
defensible on their own terms: U+00AD SOFT HYPHEN is width 1, not 0, and the
Arabic prepended-concatenation marks (U+0600..U+0605 and friends) are width 1
despite being category Cf, because Unicode excludes them from
Default_Ignorable_Code_Point.

The sixteen above the BMP are the same shape and were found the same way.
U+13430..U+1343F are the Egyptian Hieroglyph format controls, Cf in
`UnicodeData.txt` and `13430..1343F ; N  # Cf [16]` in
`EastAsianWidth.txt`, so zero is the UCD's answer and ours; glibc 2.41 says
1.  They were invisible for as long as the sweep stopped at U+FFFF.

`tools/gen_width.py` carries its own self-check as well: it rebuilds the table a
second way, from python3's `unicodedata`, and splits the differences into
"newly assigned" (22995 at the moment, 15626 of them CJK Extension J in plane
3), "changed while assigned in both" (189, the Yijing trigrams and hexagrams
becoming Wide in 16.0 among them), and "went from assigned to unassigned",
which must be zero and exits non-zero if it is not.  That last bucket is the
one that catches a mis-parse of the `, First>` / `, Last>` range convention in
`UnicodeData.txt`, which covers all of plane 2 and 3 and which no test in this
repo would otherwise see.

## Design

Three files, one translation unit's worth of logic.

`vtparse_lookup(state, byte)` is the table: a pure function returning an action,
a target state, and whether the cell is a transition or a stay.  It has no state
of its own, so the test can interrogate it directly, 3584 times, without running
a parser.  The engine around it is twenty lines: look up the cell, and if it is a
transition run the old state's exit action, the cell's action, then the new
state's entry action, in that order, because that is the order the spec gives.

Everything lives in the `vtparse` struct: 680 bytes (asserted, not just
printed; see "Every threshold in the suite, and what it can still miss"),
stack-allocatable, no
pointers to anything it does not own except the user's callback and cookie.  The
parameter limit (16), the value clamp (9999), the intermediate count (2) and the
payload buffer (512) exist because the struct has to have a fixed size; three of
the four numbers are the spec's own.

The "anywhere" transitions are checked before the per-state table, in every
state.  This is why C0 controls execute mid-sequence: `ESC [ 1 <CR> ; 2 m`
dispatches `SGR 1;2` *and* executes the carriage return, in that order, because
a program that interleaves a newline into its own escape sequence is a program a
terminal has to survive.  It is also why `ESC` mid-sequence abandons the
sequence instead of corrupting the next one, and why a truncated sequence
followed by a good one still works.

GR bytes (A0-FF) are *routed* like their GL twins, per the spec's note, but the
byte handed to the callback is the original: in a Latin-1 G1 set 0xE1 is
a-acute, and deciding that is the consumer's job, not the parser's.

UTF-8 mode is a single branch in the ground state, not a layer.  Bytes >= 0x80
in GROUND go to the decoder. Everywhere else they are C1 controls, which is
correct, because inside an escape sequence every byte is a control character by
definition.  When a partial character is interrupted by an ESC, the decoder
reports U+FFFD and asks the caller to re-push the byte, which then reaches the
state machine, so a write split in the middle of a character does not eat the
escape sequence that follows it.

The grapheme table is one sorted range array of 1669 entries, each a code
point range and a byte holding four properties at once: the
Grapheme_Cluster_Break class in bits 0-3, Indic_Conjunct_Break in bits 4-5,
Extended_Pictographic in bit 6 and Emoji in bit 7.  Ranges whose four
properties are all at their default are not in the table at all, which is
most of Unicode.  It is generated by `tools/gen_grapheme.py` and committed,
same as the width table, and for the reason the generator's header gives:
2700 ranges typed by hand are 2700 chances to be wrong somewhere nobody
looks.

The break machine is two bytes of state, which is all the rules need: the
previous code point's class, the parity of the Regional_Indicator run ending
at it, whether an `ExtPict Extend* ZWJ` ends at it, and whether an
`InCB=Linker InCB=Extend*` ends at it.  UAX #29 needs no lookahead, so the
"never read past the byte you were given" rule survives unchanged.

The width table is three sorted range arrays (zero-width, wide, non-printable)
with a binary search, generated by `tools/gen_width.py` from the
`UnicodeData.txt` and `EastAsianWidth.txt` of a UCD snapshot, and committed.
Building vtparse needs gcc and nothing else; `make gen-width` is a development
step, not a build step, and it needs the UCD, which is not in this repository.

There is exactly one `shortcut:` marker in the library, on the decision to
evaluate the table as a branch chain instead of precomputing `uint8_t[14][256]`.
The branch chain stays because it can be read line by line against the published
diagram, and that readability *is* the correctness argument.

## License

GPL-3.0-or-later.  This is a conscious choice and it has a cost worth naming. For
a *library*, the GPL is the restrictive option.  It means vtparse cannot be
linked into a proprietary terminal emulator, a real constraint on a real
category of consumer, and the conventional answer for a library this small and
this foundational would be LGPL-2.1, MPL-2.0, or a permissive licence.

It is GPL-3 anyway because the point of writing it was not adoption.  The
artifact that matters here is a faithful, verified encoding of a published
specification, and copyleft keeps any corrected or extended version of that
encoding available to everyone who might need it, including whoever finds the
bug in the colon sub-parameter handling.  If you want this under LGPL, the parser
is 600 lines and the table it encodes is public: ask, or re-encode it.

`LICENSE` is a verbatim copy of `/usr/share/common-licenses/GPL-3`.
