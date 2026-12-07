# PLAN

## Contract

`vtparse` is a C11 library that turns a stream of bytes into VT500-series
terminal events, plus the two Unicode pieces any consumer of those events needs
immediately: UTF-8 decoding and display width.

- `vtparse_init(&p, cb, user, utf8)` then `vtparse_push(&p, bytes, len)` (or
  `vtparse_push_byte`).  The callback receives `PRINT`, `EXECUTE`,
  `ESC_DISPATCH`, `CSI_DISPATCH`, `HOOK`/`PUT`/`UNHOOK` and
  `OSC_START`/`OSC_PUT`/`OSC_END`, with parameters, intermediates and the
  accumulated string payload readable from the struct.
- `vtutf8_push()` decodes bytes to codepoints with one U+FFFD per maximal
  ill-formed subpart and `vtutf8_encode()` goes back the other way, refusing
  a surrogate or a value above U+10FFFF rather than substituting anything;
  `vtwidth(cp)` returns -1/0/1/2 like `wcwidth(3)`.
- `vtgb_break()` says where UAX #29 extended grapheme cluster boundaries fall,
  one code point at a time and in two bytes of state; `vtwidth_cluster()`
  segments one cluster out of an array and returns its display width.  The
  boundaries have an oracle (`GraphemeBreakTest.txt`); the width does not, and
  the README says so.
- `vtparse` is a CLI that prints one line per event, and that is what makes all of
  the above testable from a shell.
- Not in the contract: drawing, a screen model, terminfo, a pty, an allocator.

## Hard invariant

The parser never allocates, never reads past the byte it was given, never
rejects input, and its state transitions match the table published at
<https://vt100.net/emu/dec_ansi_parser> for every (state, byte) pair: all
14 x 256 = 3584 of them.

Three mode flags depart from it, and each departure is bounded rather than
described: the table test drives all 3584 cells with the flag clear and set
and requires an exact number of cells to behave differently.  `p.osc_bel` may
move one, `p.csi_subparams` two, and `p.utf8` 128, the last of those being all
of GROUND from 0x80 up.  Two are off by default, so the invariant above is
what a consumer gets unless it asks; `p.utf8` is chosen at `vtparse_init()`
and is the one mode every assertion in the table test used to run without.

Everything else follows from that invariant.  No allocation means every buffer
is fixed and inline, which means `VTPARSE_MAX_PARAMS` (16), `VTPARSE_PARAM_MAX`
(9999), two intermediates and a 512-byte string payload are not arbitrary
ceilings but the spec's own stated limits turned into struct fields.  Never
reading ahead means the parser is correct across any chunking of the input,
including one byte per call, which the corpus test asserts for every case.
Never rejecting means a hostile byte stream changes the event stream and nothing
else, there is no error path to get wrong.

(The brief asked for 4096 pairs on the assumption of 16 states.  The published
table has 14; 3584 is the honest number.  See README "Status".)

## Oracle

Ranked by how much each one would catch, strongest first.

1. The published state table.  `t/table_test.c` is an independent,
   declarative transcription of the vt100.net table ("00-17,19,1C-1F /
   execute"), deliberately in a different shape from the if/switch chain in
   `vtparse.c`.  It asserts the spec table is total, that `vtparse_lookup()`
   agrees with it on all 3584 pairs down to action and transition-vs-stay, and
   that the *live* parser, driven into each state with a real byte prefix,
   lands where the table says and fires the callback the table says.  This is
   the only oracle that is a genuine external specification, not a
   comparison against another implementation's opinion.
2. CPython's UTF-8 codec.  `t/utf8_diff.py` decodes 88,954 generated
   sequences, valid and invalid, with our decoder and with
   `bytes.decode('utf-8', errors='replace')`, and compares codepoint sequences.
   Invalid input is where decoders disagree, and the exhaustive three-byte sweep
   plus the TR#36 examples pin down the maximal-subpart rule exactly.  The
   encode direction is compared the same way against
   `chr(cp).encode('utf-8')`, every code point and five above U+10FFFF, which
   makes the refusal an agreement with CPython rather than a local decision.
3. libc `wcwidth(3)`.  `t/width_diff.c` compares `vtwidth()` against glibc
   over the whole BMP in a UTF-8 locale.  Not a perfect oracle: the two tables
   come from different Unicode versions and the drift is real, so the test
   reports the disagreement ranges instead of hiding them, and fails only on a
   collapse large enough to mean a table bug.
4. A corpus of sequences real programs emit.  `t/corpus_test.c`: SGR colour
   in three forms, cursor movement, OSC title and hyperlink, bracketed paste,
   DECSET/DECRST, DECRQSS, a Sixel header, a Kitty graphics APC, C0 controls
   interleaved mid-sequence, truncation, 20 parameters and a clamped value.
   Each asserts the exact event stream including per-byte payload counts.

5. The Unicode Consortium's `GraphemeBreakTest.txt`.  `t/grapheme_test.c`
   runs all 853 cases of the 18.0.0 file, 2208 boundary decisions, and tallies
   them by the rule number the file names, because break-everywhere scores
   100% on an ASCII corpus.  It is the only oracle here written by the authors
   of the specification it tests.  It is not in the repository (the UCD is a
   host mount), so the harness announces the skip rather than quietly dropping
   15 assertions.

6. ncurses' terminal database, for the one question the published table
   cannot be asked: whether BEL ends an OSC.  `tput` emits the `tmux` entry's
   `tsl` and `fsl` strings, so the bytes come from ncurses and the only part
   of that check this repository wrote is the parser reading them.  A loud
   skip costing 2 assertions where `tput` cannot produce the pair.

Secondary: `make test-asan` (`-fsanitize=address,undefined`) and
`make test-valgrind` over 400kB of `/dev/urandom` in both parser modes, because
"never allocates, never reads past the byte it was given" is a claim a
sanitizer can check and a reviewer cannot.

## Non-goals

- Rendering.  No screen buffer, no cursor, no scrollback, no ncurses, no pty.
  The library tells you what happened. What to do about it is the consumer's
  problem.
- Interpreting the sequences.  `CSI_DISPATCH 'm'` is reported, not applied;
  vtparse does not know what SGR 38 means.
- ICU, or any library.  The width table is built in; `tools/gen_width.py` is a
  development tool whose output is committed.
- Grapheme clustering inside the parser.  `vtgb_break()` and
  `vtwidth_cluster()` exist, but a `PRINT` event is still one code point:
  segmenting inside the parser would mean buffering a cluster of unbounded
  length in the struct, and the struct does not grow.  The consumer runs the
  break machine itself, over two bytes of state.
- Charset state (SCS, G0-G3, the DEC line-drawing set).  `ESC ( 0` is reported
  faithfully and then forgotten.
- Being bug-compatible with xterm where xterm departs from the published table.
  Where the two differ, vtparse follows the table and documents the difference.

## Commit sequence

- [x] the callback API, the ground state and the escape states
      - why: the table is the only part with an external specification to be
        right or wrong against, so it goes in first and alone.
- [x] the four CSI states, then parameter storage and the spec's two clamps
      - why: split because the routing and the accumulation fail differently,
        and a bisect that lands between them says which.
- [x] OSC_STRING and the payload buffer, then the five DCS states, then SOS/PM/APC
      - why: one commit per construct, each with the divergence it introduces
        written into its own message, not discovered later.
- [x] the 8-bit C1 introducers and GR folding
      - why: last, because every state they can reach has to exist first.
- [x] t/run.sh and a golden CLI event stream
      - why: a test nobody can run is not a test, and every oracle after this
        is two lines in a script that already works.
- [x] the table-driven oracle over all 3584 (state, byte) pairs
      - why: written from the published table, not from the code, so
        disagreement means one of them is wrong, not both agreeing.
- [x] the corpus, UTF-8 decoding, the width table, then the two differential
      oracles
      - why: wcwidth and CPython are the only external references available
        without a network, and a corpus of real sequences catches the
        plausible-but-wrong behaviour that a table test cannot see.
- [x] the sanitizer and valgrind targets
      - why: the no-allocation claim is checkable by a tool and not by a reader.
- [x] README and PLAN
      - why: the wcwidth disagreement list is a result, not a footnote, and it
        has to be written down where a consumer will read it.

### Milestone 1: the things a terminal actually needs next

- [x] grapheme cluster segmentation (UAX #29) with a `vtwidth_cluster()` entry
      point
      - why: per-codepoint width is wrong for every flag, skin-tone emoji and
        Devanagari syllable, and consumers currently have to guess.
      - done: `tools/gen_grapheme.py` builds `grapheme_table.h` (1669 ranges,
        one byte each: Grapheme_Cluster_Break, Indic_Conjunct_Break,
        Extended_Pictographic, Emoji) from the 18.0.0 UCD on this machine.
        `vtgb_break()` is the incremental boundary machine, two bytes of state
        and no lookahead; `vtwidth_cluster()` segments one cluster out of an
        array and gives it a width.  `t/grapheme_test.c` runs
        `GraphemeBreakTest.txt`: **853/853 cases, 2208/2208 boundaries**,
        nothing skipped and nothing filtered, with the decisions tallied by
        the rule number the file itself names so that a corpus which stopped
        covering flags or Hangul fails instead of scoring an easier 100%.
        Eleven rules are asserted individually to have decided at least one
        boundary.
      - done: the blocker this item used to name, a width table generated at
        15.1.0 next to UCD files at 18.0.0, was cleared first and in its own
        commit, by regenerating `width_table.h` from the UCD at 18.0.0.  Both
        generators now read the same snapshot and print the version into their
        header.
      - done: GB9c is the rule the version mattered for.  Unicode 18.0
        restates it as `\p{InCB=Linker} \p{InCB=Extend}* x
        \p{InCB=Consonant}`, dropping the leading `\p{InCB=Consonant}` that
        15.1 through 17.0 required, and the 18.0 conformance file has cases
        (`11A3A x 11A0B`) that the older form gets wrong.
      - done, and written into the README rather than hidden: the cluster
        WIDTH convention has no oracle.  UAX #29 fixes the boundaries and says
        nothing about columns.  Two mutations therefore survive, the
        Regional_Indicator rule and the Emoji-plus-U+FE0F rule; ten others in
        the grapheme code are caught.
      - oracle, located: `GraphemeBreakTest.txt` is the Unicode Consortium's
        own conformance file and it is on this machine, at
        `/run/host/usr/share/unicode/ucd/auxiliary/`. 853 cases, each one a
        sequence of code points with every boundary marked, written by the
        people who wrote the rules. That is a stronger authority than this repo
        has for anything else, including the DEC table.
      - the harness skips loudly when the corpus is absent, the way jail's does
        for Landlock: `t/run.sh` prints a banner saying that 15 of the 118
        assertions are absent rather than passing, and the two exhaustive
        single-code-point checks, which need no corpus, still run.

- [x] sub-parameter support, so `SGR 38:2::10:20:30` dispatches instead of
      going to CSI_IGNORE
      - why: the published table predates ECMA-48 colon sub-parameters, and
        truecolour in the colon form is now common enough that silently
        dropping it is the worst failure mode in the library.
      - landed: `p.csi_subparams = 1`, `-s` on the CLI, off by default.  A
        colon closes the parameter being accumulated the way `;` does and
        sets a bit in the new `subparam` mask for the one that follows, so
        `CSI 38:2::10:20:30 m` dispatches with params [38,2,-1,10,20,30] and
        five of the six marked.  In `step()` and not in `vtparse_lookup()`,
        so oracle 1 still reads the published machine; it moves exactly two
        of the 3584 cells, (CSI_ENTRY, 3A) and (CSI_PARAM, 3A), and
        `t/table_test.c` counts that the same way it counts `osc_bel`'s one.
        Eight corpus cases.  Two plants: the rule extended to DCS_ENTRY and
        DCS_PARAM gives 194 passed, 4 failed with the cell census naming
        "4 of the 3584 cells, 2 of them outside"; the mask bit set on
        `nparams - 1` instead fails all seven dispatching cases.
      - and the oracle, which is the half this was waiting for.  tmux 3.5a,
        unpacked with `apt-get download` plus `dpkg-deb -x` and needing no
        root, applies an attribute for the five-part colon form, the
        four-part form, `38:5:9`, `4:3` and `58:2::1:2:3`, and refuses
        `38:9:1:2:3`, a form with a component missing and one with two too
        many.  `t/tmux_sgr.sh` is oracle 7 and requires every sequence tmux
        applied an attribute for to be one `vtparse -s` dispatches.  Watched
        red by unwiring the flag: 5 of the 6 undispatched.
- [x] an opt-in BEL-terminates-OSC mode
      - why: every shell prompt on earth sets its title with
        `OSC 0 ; title BEL`, and the strict table leaves the parser stuck in
        OSC_STRING forever.
      - done: `p.osc_bel = 1` after `vtparse_init()`, `-b` on the CLI, off by
        default.  It lives in `step()` and not in `vtparse_lookup()`, which
        stays the published table and nothing else, so oracle 1 still reads
        the machine the table describes.
      - oracle, located: ncurses' terminal database.  The `tmux` entry has
        `tsl=\E]0;` and `fsl=^G`, which says that the string starting a title
        is an OSC and the string ending it is BEL, and `tput` emits those
        bytes.  So the suite feeds the parser a byte sequence ncurses wrote
        and requires the mode to close the string on it, and the default
        parser to stay inside it.  The published table cannot be asked this
        question, since departing from it is what the mode does.
      - done: how big the departure is, measured.  `t/table_test.c` drives
        all 3584 cells with the flag clear and set and requires exactly one
        cell to change: (OSC_STRING, 07).  Three plants in `step()`: the
        branch removed gives 0 of 3584 changed and the terminfo check red;
        the flag ignored gives 0 changed, 3583/3584 transitions and 7 red;
        dropping the state test gives 14 changed, 13 of them outside the
        cell.
- [ ] APC/PM/SOS payload callbacks, then a Kitty graphics protocol decoder on
      top (key/value header, base64 payload, chunked `m=1` continuation)
      - why: the spec discards these strings entirely, so image protocols are
        invisible to the current API.
- [ ] Sixel decoding: the DCS `q` payload into a raster of indexed pixels
      - why: the passthrough bytes are already delivered; nothing interprets
        the colour registers, repeat introducer or raster attributes.
- [ ] a vttest conformance comparison table across xterm, foot and alacritty
      - why: a per-sequence agree/differ matrix against three implementations
        is a far stronger claim than "it matches a published table", and it
        turns every divergence in the Status list into a measured number.
      - probed, 30 November, so the next session does not have to: none of
        `xterm`, `foot`, `alacritty`, `kitty`, `st`, `vttest`, `tmux` or
        `screen` is installed, and there is no display.  `apt-cache policy`
        has all of them as candidates (tmux 3.5a-3, xterm 398-1, vttest
        2.7+20241208-1, foot 1.21.0-2, alacritty 0.15.1-3, xvfb
        2:21.1.16-1.3+deb13u4).  `libvte-2.91-0` IS installed, and its
        parser is not reachable without a GtkWidget and a display, so it is
        not a route.
      - the route that needs no root, on `sha2`'s precedent of unpacking
        qemu-user with `apt-get download` plus `dpkg-deb -x`: tmux is a
        terminal emulator with a screen model that runs headless.
        `tmux new-session -d`, write the bytes into the pane, then
        `capture-pane -p -e`, which prints the pane's contents WITH the
        attributes it believes are set.  That answers the one question this
        repository most wants an outside opinion on, whether a real terminal
        accepts `CSI 38:2::10:20:30 m`, and it answers it for the sub-param
        item above as well.
      - taken, 1 December, and it works.  Four packages, 981 kB, no root:
        `apt-get download tmux libevent-core-2.1-7t64 libtinfo6
        libutempter0`, `dpkg-deb -x` each into a scratch directory, then
        `LD_LIBRARY_PATH` at the unpacked libraries.  `tmux -f /dev/null
        new-session -d -x 80 -y 24 <script>` runs with no display and no
        terminfo entry for the outer terminal, and `capture-pane -p -e`
        hands the grid back with each cell's attributes.  That is oracle 7
        and it settled the sub-parameter item.
      - still open, and smaller than it was: the per-sequence matrix across
        xterm, foot and alacritty.  tmux is one implementation, not three,
        and it has no DEC-specific behaviour to compare for most of the
        Status list.  What it can be asked about is anything that shows up
        in the grid or in a cell's attributes, which is SGR and cursor
        movement; DCS, APC and the string states leave no trace there.
        Driving `vttest` itself still needs a pty pair and a second
        terminal, neither of which this route provides.
- [ ] replace the if/switch lookup with a generated `uint8_t[14][256]` table and
      benchmark both
      - why: the branch chain is the one performance shortcut in the hot path
        and the only `shortcut:` marker in the library.
- [ ] a `-DVTPARSE_FUZZ` libFuzzer entry point and a seed corpus
      - why: 400kB of `/dev/urandom` per run is a smoke test, not coverage-
        guided fuzzing, and this code exists to eat hostile input.
- [x] regenerate the width table from UnicodeData.txt directly instead of via
      python3's `unicodedata`
      - why: the Unicode version would then be pinned by the repo,
        not by whichever python3 ran the generator, the cause of the
        entire wcwidth disagreement list.
      - done ahead of schedule, because the grapheme item could not start
        until the two tables came from one UCD snapshot.  `tools/gen_width.py`
        reads UnicodeData.txt and EastAsianWidth.txt; the table is 18.0.0 and
        says so.  The old rule survives inside the generator as a self-check
        and the differences are classified rather than counted, because an
        assigned-to-unassigned difference means the First/Last range parse is
        wrong and nothing else would notice: t/width_diff.c walks the BMP
        only, and that parse covers planes 2 and 3.
- [ ] UTF-8 encode, and a width-aware column-truncation helper
      - why: every consumer of this library writes both of those itself within
        a day.
      - landed: `vtutf8_encode(cp, out[4])` returns 1 to 4 bytes, or 0 for a
        surrogate or a value above U+10FFFF.  `t/utf8_diff.py` compares it
        with `chr(cp).encode('utf-8')` for all 1,114,112 code points plus
        five out of range, in five classes by encoded length, each class size
        a pinned literal.  CPython raises on exactly the set we return 0 for,
        so the refusal has the same oracle as the answer.  Three planted
        defects each died in their own class.
      - remains: the column-truncation helper, which needs a cluster-aware
        width and therefore a convention with no oracle (see the README on
        `vtwidth_cluster()`), so it is not a slice to take quietly.
- [ ] DEC charset mapping (SCS plus the line-drawing set) behind a flag
      - why: `ESC ( 0` is reported and then ignored, so box-drawing output from
        anything older than Unicode renders as ASCII letters.

### Milestone 2: the harness checked against itself

- [x] split oracle 2's skew class by direction
      - why: the README lists five thresholds as defended and this is the one
        of the five whose defence had a hole left in it.  The classification
        is what has teeth, since the agreement floor is loose on purpose, and
        the skew class was `mine < 0 || libc < 0`.  The two sides are not
        alike: glibc not knowing a code point has no oracle here, but
        `vtwidth()` reads a table generated from a pinned UCD, so OUR -1
        against a width glibc claims is a range the generator dropped.  The
        class excused both.
      - measured over all 1,114,112 code points: 17,810 where glibc says -1
        and we claim a width, ZERO the other way.  Symmetric class, entirely
        one-directional data.  33 code points planted to return -1 were all
        absorbed as skew and the suite reported 0 failures, because the
        overall floor has 22,166 code points of room.
      - done: split, with the second half a class required to be empty.  The
        same plant now gives 33 and names itself.
      - and the other four re-read rather than met again: the per-rule
        grapheme floors sum to 2208 under an equality, the corpus requires
        its constructs by name, the decode corpus is hashed, and the struct
        size is pinned to the byte.  That last earned itself this session,
        catching the sub-parameter mask taking the struct from 672 to 680.
- [x] count the required constructs in the parser's output, not in the
      expectations
      - why: `needed_constructs()` searched each case's `want` string for the
        token, and `want` is text in `t/corpus_test.c`.  So "the corpus
        reaches UNHOOK in 3 cases" was a statement about what had been written
        down rather than about what the parser did, which is the list of
        constructs the corpus must reach being checked against the file that
        lists them.  The per-case comparison does catch a parser that stops
        emitting UNHOOK, so the suite went red anyway, but the one line whose
        job is to say which constructs RAN went on saying 3 of 3.
      - measured, with the suite's own `unhook emits nothing` mutant:
        expectation-level gives "reaches UNHOOK ... or more (3)" and passes,
        output-level gives "reached UNHOOK ... or more (0)" and fails.
      - done: counted from the rendered output, filled in by the main loop as
        each case runs.  Plus a guard against a repeated name or token, which
        is jrnl's defect: a repeated entry is satisfied twice and the list
        reads as larger than it is while nothing disagrees.  Watched red by
        renaming one entry to match another.
- [x] a cell census for p.utf8, the third mode flag
      - why: `p.osc_bel` has had one from the day it landed and
        `p.csi_subparams` got one when it landed, and `p.utf8` is the oldest
        and largest of the three and had none, because every assertion in
        `t/table_test.c` runs `vtparse_init(..., 0)`.  So 3584 cells agreeing
        was a statement about one of the library's three modes.
      - done: it moves 128 cells, GROUND crossed with every byte from 0x80
        up, and nothing else.  The census requires 128, requires all 128 in
        GROUND and requires none elsewhere.
      - and the comparison had to be strengthened first.  `drive()` recorded
        the actions a cell emitted and threw the value away, so a PRINT of
        U+FFFD and a PRINT of U+0040 compared equal, which is exactly the
        difference UTF-8 mode makes for C0, C1 and F5-FF in GROUND.  With the
        value dropped again the census reports 83 of 128, so 45 of the cells
        are visible only because the codepoint is compared.
      - three plants, one of them a survivor worth recording.  The GROUND
        test deleted from the divert condition gives 1690 moved, 1562 of them
        elsewhere.  The byte threshold moved to 0x81 gives 127.  The
        threshold moved down to 0x40 changes nothing at all, because the
        decoder's ASCII path returns the byte as its own code point and the
        table's PRINT does the same with it: the two paths genuinely agree
        there, so that mutation is vacuous rather than uncaught.
- [x] sweep the two-byte space whole instead of sampling it
      - why: the 16000 fuzz cases come from the host's RNG and sit outside the
        structured digest, so what they are a sample of is the question.  They
        are random strings of length 1 to 8 and what they mostly reach is the
        two- and three-byte spaces.  The three-byte space already had an
        exhaustive group of 65536; the two-byte space had two sampled ones
        covering 5,098 distinct pairs of 65,536, 7.8%, with CONT_SAMPLE's
        thirteen values deciding which.  The whole space is the same size as
        the exhaustive three-byte group and costs the same two seconds.
      - done: one exhaustive group of 65536 replaces the two sampled ones, so
        CONT_SAMPLE now decides only the three-byte sampled group.  Corpus
        150906 cases, 134906 structured, re-pinned digest.
      - the result is negative and is recorded that way.  No disagreement with
        CPython anywhere in the 63,872 pairs that were not covered before, and
        six plants in vtutf8_push() run against both corpora were caught by
        both: the C2-DF lead range narrowed, the surrogate guard dropped, the
        overlong three-byte guard dropped, the re-push suppressed for a high
        byte, and each continuation bound dropped on its own.  What the sweep
        buys is that no sample decides at that level, not a defect found.
      - remains sampled: the three-byte group's thirteen continuations, the
        four-byte group's boundary continuations and the fuzz.  The four-byte
        space is 4,294,967,296 sequences and is the one place here where
        exhaustive is not cheap.
- [x] run oracle 2 over every code point, not just the BMP
      - why: the sweep walked U+0000..U+FFFF and reported a rate out of
        65,536, and the README said the comparison was not run above the BMP
        because the disagreements up there "would be noise rather than
        signal".  The noise is real, 17,719 code points of it, and it is all
        one class: a code point one side has never heard of, which the
        classifier already separates.  Underneath it sat 16 code points where
        both tables claim a width and claim different ones.
      - done: all 1,114,112 compared, with `compared == 1114112` an equality
        rather than a floor, and the rates reported for the whole range and
        for the BMP separately.  U+13430..U+1343F, the Egyptian Hieroglyph
        format controls, are Cf in UnicodeData.txt and `N  # Cf [16]` in
        EastAsianWidth.txt, so zero is the UCD's answer and ours and glibc
        2.41's 1 is a departure; it is the second entry in the list.
      - and each departure now has to absorb exactly as many code points as
        it spans, because a range written too wide swallows a defect beside
        it while `unexplained == 0` still passes.  Watched red by widening
        the first entry to U+3240: "absorbs exactly its 16 code points (8)".
        33 wrong widths planted at U+1F300..U+1F320 give 33 unexplained with
        the full sweep and 0 unexplained with the old BMP-only one, which is
        the measurement that says the range mattered.
- [x] drive a payload past the 512-byte string buffer
      - why: `str_append()`'s bound is the only write bound in the library
        that untrusted input reaches, and nothing had ever driven a payload
        near it.  Deleting it left `make test` and `make test-asan` both at
        199 passed, 0 failed.  The corpus's longest payload is 20 bytes,
        oracle 1 pushes one byte per cell, and random bytes cannot get there
        either: OSC_STRING and DCS_PASSTHROUGH are left by 35 of the 256
        bytes, so a random payload runs about seven bytes.
      - done: a 1110-byte OSC and a 1109-byte DCS payload, asserting the
        length stops at 512, that `str_truncated` is set, that the FIRST 512
        bytes are what was kept, and that every payload byte still reached
        the callback.  Plus a 512-byte payload that must NOT be truncated, so
        the three cannot be met by a parser that truncates everything.
        With the bound deleted: 202 passed, 5 failed.
      - and the tool table, planted rather than argued.  ASan silent and
        exit 0, valgrind silent and exit 0, UBSan reporting "index 513 out of
        bounds for type 'char [513]'" and exit 0 by default, exit 1 with
        `halt_on_error=1`, which `make test-asan` already sets.  ASan is
        blind because `str` is a member of `struct vtparse`, so the write
        never leaves the object, which is `httpd`'s case; `jsonc`'s answer of
        an exactly sized allocation behind a build flag is not available
        here, because never allocating is the hard invariant.
- [x] read the exit status of the CLI golden test
      - why: `run()` captures the status of every test binary and says why in a
        comment, but the one invocation outside it, the CLI diff, threw it
        away and redirected stderr into the file the diff reads.  A vtparse
        that printed the whole golden stream and then exited non-zero scored
        as agreement.  Measured by planting `return 1` in `main()`: the diff
        still agreed and the new check is the only thing that fired.
- [x] compare the callback sequence a cell owes, not just whether its own
      action turned up somewhere
      - why: a cell whose action column is internal emits nothing, so the
        check asked only that nothing besides a state entry or exit action
        arrived, and with an empty callback list that compares two absences.
        Deleting `emit` from unhook and osc_end scored 3584/3584 on the old
        check and 3514/3584 on the new one, and emitting osc_end on every
        byte of every state scored 3584/3584 and 0/3584.  Both built and
        run.  The sequence now comes from `exit_act[]`, the cell's action
        and `entry_act[]`, in that order, with four hand-counted literals
        for how many cells owe each box action.
- [x] run the harness against a known-bad tree and require red
      - why: `say()`, `run()`, `build()` and the two `grep -c` calls score
        every other check here and nothing scored them.  Five one-line
        mutations of `t/run.sh` all reported a full pass and exited 0,
        including dropping the final `[ "$fail" -eq 0 ]`, which is what
        stands between a red tree and a commit.  The script now re-runs
        itself once per plant (an empty golden file, a program that exits 7,
        a missing source) and requires each child red; all five mutations
        now exit 2.  The guard exits directly rather than counting a
        failure, since the counter is one of the things being guarded.
- [x] establish what a fresh clone of this repository measures
      - why: `zstdf` reported 57541 of 57541 over a third of its corpus
        because 460 of its files came from this machine, and nothing in the
        output could tell.  Cloned into an empty directory: 138 with the UCD
        host mount present, 124 without it, and the drop is announced both
        before and inside the run.  Two oracles come from the machine, the
        UCD file and glibc's `wcwidth`, and the README now says which
        numbers belong to the machine rather than to the repository.  The
        one path that could go quiet is `width_diff`'s no-UTF-8-locale skip,
        which could not be reached here: `C.UTF-8` is built into glibc.
- [x] a check oracle 2 cannot make about itself
      - why: a differential oracle is blind to its subject being replaced by
        its own oracle.  With `vtwidth()` calling `wcwidth()`, the width
        comparison reported 65536 agree, 0 differ, 100.0000%, and both its
        assertions passed; the agreement rate rose.  Six point checks in
        `t/corpus_test.c` caught it by accident, because that program sets no
        locale.  The new check is that `vtwidth()` does not read the locale,
        which a table compiled into the library cannot and `wcwidth()` must,
        so it needs no UCD and no pinned Unicode version.
- [x] stop discarding the decode helper's stderr
      - why: `t/utf8_diff.py` read `t/utf8_dump`'s exit status and dropped
        its stderr whenever that status was zero, which is where a UBSan
        report lands: it prints and continues by default.  One planted
        `fprintf(stderr, ...)` left the previous version printing 17 ok
        lines, no not ok, and exiting 0.  The stream is now printed and
        counted, one assertion per invocation.
- [x] count a skip as a skip rather than as a pass
      - why: the score is the count of `ok - ` lines, and the two oracles
        that can lose their corpus announce it with an `ok - SKIP` line, so
        the announcement was being counted as a passing check.  With the UCD
        absent, 15 assertions went away and the total fell by 14.  Skips are
        subtracted and printed on their own line now: `132 passed, 0 failed,
        1 skipped`, a fall of exactly 15.
- [x] exercise the skip subtraction instead of assuming it
      - why: the subtraction had no check behind it.  Both numbers come out
        of the same grep over the same log, and this machine has the UCD, so
        the skip count is 0 on every ordinary run and deleting the line
        changes no number anyone sees.  The suite now runs one child with
        `VTPARSE_UCD` pointed at an empty directory and requires its summary
        to add up: passed plus skipped against the `ok - ` lines the child
        printed, with skipped greater than zero so that it is not agreeing
        about nothing.  With the subtraction deleted the child reports 8
        passed, 0 failed, 1 skipped over 8 ok lines, and this is the only
        check in the suite that fires.
- [x] compare the total against a literal instead of against itself
      - why: the score is a `grep -c` over the suite's own log, so it counts
        what arrived and cannot report what did not.  `EXPECT=147` is written
        down in `t/run.sh` with the cost of each skip beside it (15 for the
        UCD, 3 for a machine with no UTF-8 locale), the ones whose SKIP line
        appeared are subtracted, and a total that does not come out exits 2.
        That also puts the banner's "15 assertions are absent" under
        arithmetic rather than leaving it as prose.  Measured with the corpus
        oracle's `run` line deleted: 83 passed, 0 failed, exit 2.
- [x] mutate the parser, not only the harness
      - why: the three self-test plants are in what the harness reads, so
        the library carries no test hook and the stronger question went
        unasked inside the suite: does a wrong parser turn oracle 1 red?
        `mutant()` seds a copy of `vtparse.c` into a temporary directory,
        builds `t/table_test` against the copy, and requires the build to
        succeed and the test to fail.  Three mutants, one per part of oracle
        1 (transition, callback sequence, effect on the sequence state), all
        three killed.  A sed that matched nothing and a mutant that does not
        compile are reported as themselves rather than as kills, both
        watched; a mutant that edits a word in a comment is reported as a
        survivor, which is the right answer and is what separates the two.
- [x] pin the size of the grapheme corpus, not only its pass rate
      - why: `t.pass == t.cases` is the file compared with itself and holds
        for 853 cases and for 11 of them, and the eleven per-rule
        assertions only defend the rules someone thought to name.  Measured
        on a corpus filtered to the first case touching each of those
        eleven: `11/11 cases, 30/30 boundaries`, 0 failed, 1.3% of the file
        and a clean run.  853 cases and 2208 decisions are floors in
        `t/grapheme_test.c` now, printed beside the measured value, so a
        later UCD may grow them and a truncated one fails.  A head-truncated
        corpus was already caught by the per-rule list (8 of 11 red at 114
        cases); the filtered one was not caught by anything.
- [x] require the golden event stream to be non-empty, by its length
      - why: the CLI check is a `diff`, and `diff` agrees when both files
        are empty.  Both can be: one is whatever `./vtparse` wrote, the
        other is a file in the tree.  Measured with the golden file emptied
        and the CLI replaced by a program that prints nothing: both
        assertions passed, a clean run over no events.  The length is a
        literal (21 lines) rather than a count taken from the file, which
        would agree with any file.  The tree was caught by the harness
        self-test exiting 2, for the wrong reason: its golden plant also
        agrees with /dev/null once the stream is empty, so what it reported
        was that the harness could not be trusted.
- [x] sweep for the subject standing on both sides of a comparison
      - why: the width oracle had that defect once, so the question is
        whether anything else here does.  Read every comparison in the
        suite: oracles 1, 3, 4 and 5 all have something else on the far
        side (a transcription of the diagram, CPython in another process,
        hand-written expectations, the Consortium's own file), and oracle 2
        is the known instance with its locale check.  The one left is
        `t/cli.expected`, which this program wrote: the golden comparison
        is partly about itself.  Its formatting has no oracle and will not
        get one, but its events now do, as a corpus case over the same byte
        string with the stream derived from the published table by hand
        before the golden file was read.  They agree.  Two internal
        consistency checks remain on purpose and say so where they live.
- [x] a fixture nothing wrote this run
      - why: `t/width_diff.out` is the range list README.md quotes, no check
        reads it back, and a run where oracle 2 does not write it leaves the
        previous run's numbers in the tree looking current.  `t/width_diff.c`
        now overwrites it on the skip path, and `t/run.sh` requires the file
        to be newer than a stamp written at the start of the run.  Measured
        with oracle 2 replaced by a stub printing one ok line and the old
        range list left in place: 152 passed, 1 failed, nothing else firing.
        Nothing else here reads a fixture off disk: the corpora are generated
        in process or read from the UCD mount, `t/cli.got` is truncated by
        the redirect that writes it, and every test program is compiled from
        the `.c` under test on every run.
- [x] compare the array cluster API against the file in both directions
      - why: the walk over `vtwidth_cluster()` asked only whether each cluster
        ENDED where the file allows a break, and a cluster that is too long
        steps over the offsets where that question gets asked.  Measured with
        the length loop changed to swallow the whole array: 158 passed, 0
        failed, with oracle 5's 853 cases saying nothing about the entry point
        a consumer with an array would call.  The splitting mutation in the
        other direction was caught and misreported, as "every line of the
        corpus parsed (516 rejected)", because a wrong cluster length was
        counted on `lines_bad`.  The cluster starts are now collected and
        compared with the file's boundaries element by element under their own
        counter: 634 cases disagree for the merging mutation, 516 for the
        splitting one, each naming itself.
- [x] keep that mutation in the suite instead of in a commit message
      - why: the blind spot above was found by hand, and `mutant()` could
        only build `t/table_test.c`, so the one instrument in the suite that
        mutates the library could not be pointed at oracle 5.  It takes a
        test source and an oracle name now, and the merging mutation is the
        fourth mutant.  With the new cluster comparison disabled it reports
        SURVIVED oracle 5 and nothing else in the suite changes, so the
        mutant is load-bearing on that comparison and not on something
        nearby.  It needs the corpus, so it runs where the corpus is and the
        SKIP banner's count covers its absence: EXPECT 160, UCD cost 19.
- [x] a floor per rule, not one floor over the whole corpus
      - why: 853 cases and 2208 boundaries say how many and not which.
        Measured on a corpus of the first case reaching each of the file's
        fourteen named rules, repeated 61 times: 854 cases, 2318 boundaries,
        160 passed, 0 failed, 1.6% of the file's content.  The per-rule list
        was the part that should have caught that and asked only for
        seen > 0, which one case per rule satisfies by construction: zstdf's
        `len(wlogs) >= 12` blind to which twelve.  All fifteen tallied rules
        now carry their own floor from a run against the real file, printed
        beside the measured value, and the floors sum to CORPUS_BOUNDARIES
        under an assertion of its own.  Three go red on the reshaped corpus:
        5.0 at 61 of 112, 9.0 at 183 of 552, 999.0 at 305 of 461.
- [x] pin the decode sweep's groups the way the encode classes already were
      - why: `encode_check()` has carried a literal size per class since it
        was written; `main()`, forty lines above, took its group list and
        every group's denominator from the generator, so each line agreed
        with itself and only the sum was written down.  Measured with two
        TR#36 hard cases deleted and the first fuzz loop grown from 8000 to
        8002 to keep the sum: "known hard cases: 24/24", "fuzz: random
        bytes: 8002/8002", total still 88954, 165 passed, 0 failed.  The two
        cases that exercise the maximal-subpart rule over a multi-byte
        subpart had gone.  zstdf's required-list defect in a neighbouring
        function, with the fix already present in the same file.  The ten
        groups are a literal table of name and count now, with a line for a
        group the table does not name and a line for the sum: 24/26 and
        8002/8000 on the plant, and 0/26 plus the leftover named when the
        group is renamed too.  EXPECT 167.
- [x] hash the generated decode corpus, not only count it
      - why: the group counts above say how many and not which.
        `CONT_SAMPLE` is the thirteen second bytes the two sampled groups are
        built from and spans ASCII, both ends of the continuation range and
        three lead bytes; replaced with thirteen consecutive continuation
        bytes it changed 4368 of the 88954 sequences, moved no count and left
        167 passed, 0 failed.  The 72954 structured cases are hashed against
        a pinned sha256 now (derx's answer to the seeded check that passed
        with the seed unwired: compare the material, not the report about
        it).  The plant gives 343c04f34b137149 against 00ace420b15e7470.
        The 16000 fuzz cases are outside the digest on purpose: their bytes
        come from the host's RNG, so hashing them would pin CPython's
        Mersenne Twister rather than this file.  EXPECT 168.
- [x] classify oracle 2's disagreements instead of counting them
      - why: the pass condition was `agree >= 65536 - 328`, loose so that a
        glibc at another Unicode version does not fail the suite, and with
        the disagreement at 99 that left 229 codepoints of slack.  A wrong
        width fits in it: 63 codepoints of CJK punctuation (U+3000..U+303E,
        Wide in both tables) made to return 1, 59 of them new disagreements,
        gave "65378 agree, 158 differ" and 168 passed, 0 failed.  Each
        disagreement is now one of three classes, and the one where both
        tables claim a width and the widths differ must be empty: 91 skew, 8
        named glibc departures, 0 unexplained here, 59 unexplained on the
        plant.  Still loose against a glibc upgrade, since a newer glibc
        turns skew into agreement and not into an unexplained disagreement.
        The named departure matches on the exact pair, so a defect of ours at
        U+3248..U+324F is not absorbed by it: returning 0 there gives 8
        unexplained.  EXPECT 169, locale cost 4.
      - remains: a wrong width on any of the 91 skew codepoints has no oracle
        here at all, because glibc cannot be asked about a character it does
        not know.  The generator's own rebuild from `unicodedata` is the only
        thing that looks at those.
- [x] require oracle 4's constructs by name, not just its size
      - why: "the corpus holds its 53 cases" says how many and not which, and
        each case is compared with its own expectation and nothing else, so
        the collection has no property under test beyond its size.  Measured
        with the three DCS cases replaced by copies of an SGR case, leaving
        53: 169 passed, 0 failed, over a corpus with no HOOK, no UNHOOK and
        no DCS left pending.  Fifteen constructs are listed in
        `t/corpus_test.c` now, each with the token it appears as and the
        number of cases reaching it as a floor, written out rather than
        derived from `cases[]`, which is zstdf's 45 tautological
        requirements.  Four go red on the plant: ESC_DISPATCH 6 of 8, HOOK 1
        of 4, UNHOOK 1 of 3, a DCS left pending 0 of 1.  EXPECT 184.
- [x] read the parser's exit status in the terminfo block too
      - why: both invocations there were `./vtparse -b | grep -q`, which takes
        grep's status.  That is the defect the CLI golden block forty lines
        above had and had fixed, with `cli_rc` on its own line; the fix did
        not travel inside the one file.  These two runs are the only place in
        the suite that exercises the opt-in BEL mode, so the gap was not
        covered by the golden check either.  Measured with
        `return osc_bel ? 3 : 0` at the end of `main()`, which prints the
        whole answer and then exits 3: both lines passed, 184 passed, 0
        failed.  The output is captured and the status read before the grep
        now, and a failing line names the status.  No count change.
- [x] sweep the suite's thresholds, having found two with a defect in them
      - why: oracle 5's corpus size and oracle 2's agreement rate both had
        one, so the rest were read rather than met a third time.  Fixed in
        this pass: `sizeof(vtparse) < 2048` had 1376 bytes of room in it and
        a 256-byte field appended to the struct kept it green while README.md
        went on quoting 672 in two places, so the 672 is written down as
        well, with the measured value in the line and a note that it is a
        fact about this ABI.
      - left as they are, with reasons in the README: the 21 golden lines are
        a count whose content is pinned by the diff beside it, so the count
        only has the two-empty-files case to catch; and EXPECT counts checks
        rather than results, so it catches a check going missing and cannot
        catch one being replaced.  Measured: one width spot rewritten as
        `OK(1, "width U+65E5 CJK == 2")` reports 185 passed, 0 failed.  What
        defends against that is each oracle pinning what it covers rather
        than how much, which is what the five commits before this one are.
