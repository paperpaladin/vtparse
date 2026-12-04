#!/usr/bin/env python3
"""ORACLE 3: differential UTF-8 decode against CPython.

Generates valid and invalid byte sequences, decodes each with t/utf8_dump (our
decoder) and with bytes.decode('utf-8', errors='replace') (CPython's), and
compares the codepoint sequences.

Invalid-sequence handling is where decoders differ, so the policy has to be
stated rather than assumed.  Ours, and CPython's, is the Unicode 15.0 "Best
Practices for Using U+FFFD" rule: exactly one U+FFFD per *maximal subpart* of an
ill-formed subsequence.  So b'\\xe0\\x80\\x80' is three U+FFFD (0xE0 can only be
followed by A0-BF, so the subpart is one byte long and each trailing byte is its
own subpart), while b'\\xf0\\x9f\\x92' is a single U+FFFD (a truncated but
so-far-well-formed prefix is one subpart).  A decoder that emitted one U+FFFD
per sequence, or one per byte, would disagree here -- that is the point of the
test.

Prints "ok"/"not ok" lines for t/run.sh to count.
"""
import hashlib
import os
import random
import subprocess
import sys

DUMP = sys.argv[1] if len(sys.argv) > 1 else './t/utf8_dump'

# The thirteen second bytes the three-byte sampled group is built from.  It
# used to decide the two-byte groups as well; those are exhaustive now, so the
# only sample left in this file is the one below and the two fuzz loops.
CONT_SAMPLE = [0x00, 0x0A, 0x41, 0x7F, 0x80, 0x8F, 0x9F, 0xA0, 0xBF, 0xC0,
               0xE0, 0xF0, 0xFF]


# What cases() produces, pinned so an empty generator cannot pass. See main().
EXPECTED_CASES = 150906

# And what each group of it produces, group by group.  The encode half below
# has had this since it was written (ENCODE_CLASSES); the decode half took its
# group list and every group's denominator from the generator, so each line
# agreed with itself and the only thing pinned was the sum.  Measured, with two
# of the TR#36 hard cases deleted and the first fuzz loop grown by two to keep
# the sum: "known hard cases: 24/24", "fuzz: random bytes: 8002/8002", the
# total still 88954 and 165 passed, 0 failed.  The names are required as well
# as the counts, because a list read off the subject's own output requires
# whatever the subject happened to produce.
# A count says how many and not which.  CONT_SAMPLE spans ASCII, both ends of
# the continuation range and three lead bytes, which is what made the sampled
# groups worth running; replacing its thirteen values with thirteen
# consecutive continuation bytes changed 4368 of the then 88954 sequences,
# moved no count anywhere and left 167 passed, 0 failed.  So the material is hashed, not
# just counted (derx's lesson: compare the generated material, not the report
# about it).  The two fuzz groups are left out of it: they are pinned by their
# size and their seed, and their bytes come from the host's RNG rather than
# from this file, so a digest over them would be a claim about CPython's
# Mersenne Twister.
STRUCTURED_CASES = 134906
STRUCTURED_SHA = 'a505ede107dffc360e9b6e6ff81a8d9337f65dedb7c262511497e2fac2eff4a2'

DECODE_GROUPS = [
    ('every single byte', 256),
    ('two-byte: exhaustive, every pair of bytes', 65536),
    ('three-byte: every lead x sampled continuations', 2704),
    ('three-byte: exhaustive E0-EF x 80-BF x 80-BF', 65536),
    ('three-byte: boundary continuations', 128),
    ('four-byte: every lead x boundary continuations', 720),
    ('known hard cases', 26),
    ('fuzz: random bytes', 8000),
    ('fuzz: random bytes biased to lead/continuation bytes', 8000),
]


def cases():
    """Yield (group name, bytes) pairs.  Structured first, then fuzz."""
    name = 'every single byte'
    for b in range(256):
        yield name, bytes([b])

    # Exhaustive rather than sampled.  The two groups this replaces covered
    # 5,098 distinct pairs, 7.8% of the space, and between them the sample of
    # thirteen second bytes decided what was tested.  The whole space is the
    # same size as the exhaustive three-byte group below and costs the same
    # two seconds, so the sample has no reason to be here.  No disagreement
    # was found by widening it, and six plants in vtutf8_push() were each
    # caught by the sample too; see README, "A sample the same size as the
    # thing it samples".
    name = 'two-byte: exhaustive, every pair of bytes'
    for lead in range(256):
        for second in range(256):
            yield name, bytes([lead, second])

    name = 'three-byte: every lead x sampled continuations'
    for lead in range(0xE0, 0xF0):
        for b2 in CONT_SAMPLE:
            for b3 in CONT_SAMPLE:
                yield name, bytes([lead, b2, b3])

    name = 'three-byte: exhaustive E0-EF x 80-BF x 80-BF'
    for lead in range(0xE0, 0xF0):
        for b2 in range(0x80, 0xC0):
            for b3 in range(0x80, 0xC0):
                yield name, bytes([lead, b2, b3])

    name = 'three-byte: boundary continuations'
    for lead in range(0xE0, 0xF0):
        for b2 in (0x80, 0x9F, 0xA0, 0xBF):
            for b3 in (0x80, 0xBF):
                yield name, bytes([lead, b2, b3])

    name = 'four-byte: every lead x boundary continuations'
    for lead in range(0xF0, 0x100):
        for b2 in (0x80, 0x8F, 0x90, 0xBF, 0xC0):
            for b3 in (0x80, 0xBF, 0x41):
                for b4 in (0x80, 0xBF, 0x41):
                    yield name, bytes([lead, b2, b3, b4])

    name = 'known hard cases'
    for raw in [
        b'\xc0\x80', b'\xc1\xbf',                  # overlong 2-byte
        b'\xe0\x80\x80', b'\xe0\x9f\xbf',          # overlong 3-byte
        b'\xf0\x80\x80\x80', b'\xf0\x8f\xbf\xbf',  # overlong 4-byte
        b'\xed\xa0\x80', b'\xed\xbf\xbf',          # UTF-16 surrogates
        b'\xed\xa0\x80\xed\xb0\x80',               # CESU-8 pair
        b'\xf4\x90\x80\x80', b'\xf5\x80\x80\x80',  # above U+10FFFF
        b'\xfe', b'\xff', b'\xfe\xff',             # never-legal bytes
        b'\xe1\x80', b'\xf0\x9f\x92',              # truncated, well-formed so far
        b'\xf1\x80\x80\xe1\x80\xc0',               # Unicode TR#36 example
        b'\x61\xf1\x80\x80\xe1\x80\xc0\x62',       # ditto, with surrounding text
        b'\xef\xbb\xbfhello',                      # BOM
        b'\xc3\xa9\xcc\x81',                       # e-acute + combining
        b'\xe6\x97\xa5\xe6\x9c\xac',               # CJK
        b'\xf0\x9f\x91\x8d\xf0\x9f\x8f\xbd',       # emoji + skin tone modifier
        b'\xf0\x9f\x91\xa8\xe2\x80\x8d\xf0\x9f\x92\xbb',  # ZWJ sequence
        b'\x1b[31m\xc3\xa9',                       # escape sequence bytes
        b'\x80\x80\x80',                           # bare continuations
        b'\xc2',                                   # lone lead at EOF
    ]:
        yield name, raw

    name = 'fuzz: random bytes'
    rnd = random.Random(20261005)
    for _ in range(8000):
        n = rnd.randrange(1, 9)
        yield name, bytes(rnd.randrange(256) for _ in range(n))

    name = 'fuzz: random bytes biased to lead/continuation bytes'
    pool = list(range(0xC0, 0xF8)) + list(range(0x80, 0xC0)) + [0x41, 0x1B]
    for _ in range(8000):
        n = rnd.randrange(1, 9)
        yield name, bytes(rnd.choice(pool) for _ in range(n))


# Code points per encoded length, a fact about UTF-8 rather than about this
# code: 128 below U+0080, 1920 below U+0800, 63488 below U+10000 less the 2048
# surrogates, 1048576 above it.  The refusals are those 2048 plus the five
# out-of-range values tried below, which CPython's chr() refuses outright.
ENCODE_CLASSES = [('1 byte', 128), ('2 bytes', 1920), ('3 bytes', 61440),
                  ('4 bytes', 1048576), ('refused', 2053)]
OUT_OF_RANGE = [0x110000, 0x110001, 0x1FFFFF, 0x7FFFFFFF, 0xFFFFFFFF]


def run_dump(label, args, stdin):
    """Run the helper over stdin and return its stdout lines, or None.

    The exit status was already read here.  stderr was thrown away whenever
    the status was zero, which is the shape that lets a loud check go
    unheard: UBSan reports and continues by default, so a diagnostic can
    reach stderr from a process that exits 0 and compares clean.  The
    Makefile sets halt_on_error=1 for `make test-asan`, so this is a second
    lock on the same door rather than the only one, and `utf8_dump` has one
    diagnostic of its own, which exits 2.
    """
    res = subprocess.run([DUMP] + args, input=stdin, capture_output=True,
                         text=True)
    if res.returncode != 0:
        print('not ok - %s %s exited %d: %s'
              % (DUMP, label, res.returncode, res.stderr.strip()))
        return None
    for line in res.stderr.splitlines():
        print('#   stderr: %s' % line)
    print('%sok - %s %s wrote nothing to stderr'
          % ('' if not res.stderr else 'not ', DUMP, label))
    if res.stderr:
        return None
    return res.stdout.split('\n')


def encode_check():
    """The same oracle in the other direction: vtutf8_encode vs CPython.

    Every code point, plus five values above U+10FFFF.  CPython raises for a
    surrogate and for anything out of range, and vtutf8_encode returns 0 for
    the same set, so the refusal has an outside authority too and is not
    something this repository decided on its own.
    """
    cps = list(range(0x110000)) + OUT_OF_RANGE
    stdin = ''.join('%X\n' % cp for cp in cps)
    got = run_dump('-e', ['-e'], stdin)
    if got is None:
        return 1

    tally = {name: [0, 0] for name, _ in ENCODE_CLASSES}
    example = {}
    for i, cp in enumerate(cps):
        try:
            enc = chr(cp).encode('utf-8')
            want = enc.hex().upper()
            name = '%d byte%s' % (len(enc), '' if len(enc) == 1 else 's')
        except (UnicodeEncodeError, ValueError):
            want, name = '-', 'refused'
        mine = got[i] if i < len(got) else '<missing>'
        if mine == want:
            tally[name][0] += 1
        else:
            tally[name][1] += 1
            example.setdefault(name, (cp, want, mine))

    fail = 0
    for name, expected in ENCODE_CLASSES:
        good, bad = tally[name]
        # Both halves matter: bad == 0 holds for an empty class as well, and
        # the expected count is what stops a shortened sweep reading as a
        # pass. The counts are pinned literals for the same reason the
        # decode denominator is.
        ok = bad == 0 and good == expected
        print('%sok - encode %s: %d/%d match CPython'
              % ('' if ok else 'not ', name, good, expected))
        if not ok:
            fail = 1
            if name in example:
                cp, want, mine = example[name]
                print('#   e.g. U+%04X: cpython=[%s] vtparse=[%s]'
                      % (cp, want, mine))
    return fail


def main():
    if not os.path.exists(DUMP):
        print('not ok - %s missing' % DUMP)
        return 1
    names, raws = [], []
    for name, raw in cases():
        names.append(name)
        raws.append(raw)

    structured = ''.join(r.hex() + '\n' for name, r in zip(names, raws)
                         if not name.startswith('fuzz'))
    nstruct = structured.count('\n')
    sha = hashlib.sha256(structured.encode()).hexdigest()
    sha_ok = nstruct == STRUCTURED_CASES and sha == STRUCTURED_SHA
    print('%sok - the structured cases are the bytes this test pins (%d of %d,'
          ' sha256 %s)' % ('' if sha_ok else 'not ', nstruct,
                           STRUCTURED_CASES, sha[:16]))

    stdin = ''.join(r.hex() + '\n' for r in raws)
    got = run_dump('(decode)', [], stdin)
    if got is None:
        return 1

    per_group = {}
    examples = {}
    for i, raw in enumerate(raws):
        want = ' '.join('%04X' % ord(c)
                        for c in raw.decode('utf-8', errors='replace'))
        mine = got[i] if i < len(got) else '<missing>'
        g = per_group.setdefault(names[i], [0, 0])
        if mine == want:
            g[0] += 1
        else:
            g[1] += 1
            if names[i] not in examples:
                examples[names[i]] = (raw.hex(), want, mine)

    fail = 0 if sha_ok else 1
    total_ok = sum(g[0] for g in per_group.values())
    total_bad = sum(g[1] for g in per_group.values())
    groupsum = 0
    for name, expected in DECODE_GROUPS:
        good, bad = per_group.pop(name, (0, 0))
        groupsum += expected
        # Both halves, as in encode_check(): bad == 0 holds for a group that
        # produced nothing, and the expected count is what stops a group
        # being shortened while another grows to cover for it.
        ok = bad == 0 and good == expected
        print('%sok - %s: %d/%d match CPython'
              % ('' if ok else 'not ', name, good, expected))
        if not ok:
            fail = 1
            if name in examples:
                h, want, mine = examples[name]
                print('#   e.g. %s: cpython=[%s] vtparse=[%s]' % (h, want, mine))
    extra = sorted(per_group)
    print('%sok - every group the generator produced is one this test names'
          ' (%s)' % ('' if not extra else 'not ',
                     ', '.join(extra) if extra else 'nothing left over'))
    if extra:
        fail = 1
    print('%sok - the per-group counts account for every sequence: %d of %d'
          % ('' if groupsum == EXPECTED_CASES else 'not ', groupsum,
             EXPECTED_CASES))
    if groupsum != EXPECTED_CASES:
        fail = 1
    total = total_ok + total_bad
    print('# %d cases, %d agree, %d differ' % (total, total_ok, total_bad))
    # The denominator is pinned. `total_bad == 0` holds for 88954 sequences and
    # equally for none: making cases() yield nothing gave
    # "ok - 0/0 sequences decode identically to CPython" and 88 passed,
    # 0 failed. The generator is deterministic, so this is an exact number and
    # it moves when cases() does, in the same commit.
    print('%sok - the generator produced its %d sequences (produced %d)'
          % ('' if total == EXPECTED_CASES else 'not ', EXPECTED_CASES, total))
    if total != EXPECTED_CASES:
        fail = 1
    print('%sok - %d/%d sequences decode identically to CPython'
          % ('' if total_bad == 0 else 'not ', total_ok, total))
    return fail | encode_check()


if __name__ == '__main__':
    sys.exit(main())
