/* width_diff.c -- ORACLE 2: differential width check against libc wcwidth(3).
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Walks the whole BMP (U+0000..U+FFFF) in a UTF-8 locale and compares
 * vtwidth() with the system wcwidth().  glibc builds its width table the same
 * way we do -- from UnicodeData.txt and EastAsianWidth.txt -- so where the two
 * disagree the cause is almost always that they were generated from different
 * Unicode versions.  The disagreements are printed as ranges, with the pass
 * threshold set loose enough that the test does not break on a glibc upgrade
 * but tight enough that a broken table fails loudly.
 *
 * Writes the range list to t/width_diff.out so README.md can quote it without
 * anyone having to retype it.
 */
#define _XOPEN_SOURCE 700
#include "../vtparse.h"
#include "tap.h"
#include <locale.h>
#include <stdio.h>
#include <wchar.h>

#define BMP 0x10000
/* Every code point there is, which is 17 times the BMP.  The sweep stopped at
 * U+FFFF until a run past it found 16 code points where both tables claim a
 * width and claim different ones; see README, "65536 is 5.9% of the table". */
#define UCS 0x110000

/* Where glibc departs from EastAsianWidth.txt rather than from a different
 * Unicode version.  U+3248..U+324F (CIRCLED NUMBER TEN ON BLACK SQUARE and
 * friends) are `3248..324F ; A`, Ambiguous, at 18.0.0 and were at 15.1.0 too;
 * glibc calls them 2 anyway.  The pair is matched exactly, so a defect of ours
 * at the same code points lands in the unexplained column instead of being
 * absorbed by the entry.  See README, "A floor wide enough to hide 59 wrong
 * widths". */
static struct { uint32_t lo, hi; int mine, libc; long hit; } departs[] = {
	{0x3248, 0x324F, 1, 2, 0},
	/* U+13430..U+1343F, the sixteen Egyptian Hieroglyph format controls.
	 * UnicodeData.txt gives all sixteen as Cf and EastAsianWidth.txt as
	 * `13430..1343F ; N  # Cf [16]`, so zero is the UCD's answer and ours;
	 * glibc 2.41 says 1.  Found only when the sweep went past the BMP. */
	{0x13430, 0x1343F, 0, 1, 0},
};
#define NDEPARTS ((int)(sizeof departs / sizeof departs[0]))

static int is_departure(uint32_t cp, int mine, int libc)
{
	int i;

	for (i = 0; i < NDEPARTS; i++)
		if (cp >= departs[i].lo && cp <= departs[i].hi &&
		    mine == departs[i].mine && libc == departs[i].libc) {
			departs[i].hit++;
			return 1;
		}
	return 0;
}

int main(void)
{
	long agree = 0, differ = 0, compared = 0;
	long bmp_agree = 0, bmp_differ = 0;
	int groups = 0, skew = 0, named = 0, unexplained = 0, said = 0, i;
	int ours_blank = 0;
	int cp;
	FILE *f;
	const char *loc = setlocale(LC_ALL, "en_US.UTF-8");

	if (!loc)
		loc = setlocale(LC_ALL, "C.UTF-8");
	if (!loc) {
		/* No UTF-8 locale means wcwidth() only knows about ASCII, so
		 * the comparison would be meaningless rather than failing.
		 *
		 * Overwrite the range list on the way out rather than leaving
		 * the last run's numbers in the tree: README.md quotes that
		 * file, and a reader cannot tell a current range list from one
		 * a skipped run left behind. */
		f = fopen("t/width_diff.out", "w");
		if (f) {
			fprintf(f, "SKIPPED: no UTF-8 locale, nothing was"
				" compared\n");
			fclose(f);
		}
		printf("ok - SKIP no UTF-8 locale available for wcwidth(3)\n");
		return 0;
	}
	printf("# locale=%s, vtparse table Unicode %s\n", loc,
	       vtwidth_unicode_version());

	f = fopen("t/width_diff.out", "w");
	if (f)
		fprintf(f, "locale=%s vtparse-unicode=%s\n", loc,
			vtwidth_unicode_version());

	for (cp = 0; cp < UCS; cp++) {
		compared++;
		if (vtwidth((uint32_t)cp) == wcwidth((wchar_t)cp)) {
			agree++;
			if (cp < BMP)
				bmp_agree++;
			continue;
		}
		differ++;
		if (cp < BMP)
			bmp_differ++;
		/* A disagreement is one of three things, and only the third
		 * says anything about either table being wrong.  Either one
		 * side has never heard of the code point (that side says -1,
		 * which is version skew and has no oracle here, since glibc
		 * cannot be asked about a character it does not know), or it
		 * is one of the departures named above, or it is both tables
		 * claiming a width and claiming different ones. */
		{
			int mine = vtwidth((uint32_t)cp);
			int libc = wcwidth((wchar_t)cp);

			/* One-directional on purpose.  Over all 1,114,112
			 * code points this machine has 17,810 in the first
			 * class and ZERO in the second, which is what makes
			 * the split worth having: glibc not knowing a code
			 * point is version skew and has no oracle here, but
			 * OUR table is generated from a pinned UCD, so our
			 * own -1 against a width glibc claims is not skew,
			 * it is a range we dropped.  Taken together as
			 * `mine < 0 || libc < 0` the class absorbed it: 33
			 * code points made to return -1 were all counted as
			 * skew and the agreement floor has 22,166 of room,
			 * so nothing fired. */
			if (libc < 0 && mine >= 0)
				skew++;
			else if (mine < 0 && libc >= 0)
				ours_blank++;
			else if (mine < 0 && libc < 0)
				skew++;
			else if (is_departure((uint32_t)cp, mine, libc))
				named++;
			else {
				unexplained++;
				if (said < 20) {
					printf("# unexplained U+%04X vtparse=%d"
					       " glibc=%d\n", cp, mine, libc);
					said++;
				}
			}
		}
		/* Collapse consecutive codepoints with the same (mine, libc)
		 * verdict into one reported range. */
		if (cp == 0 ||
		    vtwidth((uint32_t)(cp - 1)) == wcwidth((wchar_t)(cp - 1)) ||
		    vtwidth((uint32_t)cp) != vtwidth((uint32_t)(cp - 1)) ||
		    wcwidth((wchar_t)cp) != wcwidth((wchar_t)(cp - 1))) {
			int end = cp;
			while (end + 1 < UCS &&
			       vtwidth((uint32_t)(end + 1)) !=
				       wcwidth((wchar_t)(end + 1)) &&
			       vtwidth((uint32_t)(end + 1)) ==
				       vtwidth((uint32_t)cp) &&
			       wcwidth((wchar_t)(end + 1)) ==
				       wcwidth((wchar_t)cp))
				end++;
			groups++;
			printf("# U+%04X..U+%04X  vtparse=%d glibc=%d\n",
			       cp, end, vtwidth((uint32_t)cp),
			       wcwidth((wchar_t)cp));
			if (f)
				fprintf(f, "U+%04X..U+%04X vtparse=%d glibc=%d\n",
					cp, end, vtwidth((uint32_t)cp),
					wcwidth((wchar_t)cp));
		}
	}
	if (f) {
		fprintf(f, "agree=%ld differ=%ld groups=%d rate=%.4f%%\n",
			agree, differ, groups, 100.0 * (double)agree / UCS);
		fprintf(f, "bmp-agree=%ld bmp-differ=%ld bmp-rate=%.4f%%\n",
			bmp_agree, bmp_differ,
			100.0 * (double)bmp_agree / BMP);
		fclose(f);
	}

	printf("# %ld agree, %ld differ in %d ranges over %ld code points,"
	       " %.4f%% agreement\n", agree, differ, groups, compared,
	       100.0 * (double)agree / UCS);
	printf("# of those, %ld agree and %ld differ inside the BMP,"
	       " %.4f%%\n", bmp_agree, bmp_differ,
	       100.0 * (double)bmp_agree / BMP);
	/* The sweep stopped at U+FFFF for as long as it existed, and 65536 is
	 * a number that reads as the whole table.  It is 5.9% of it.  An
	 * equality rather than a floor, because the range it has to cover is a
	 * fact about Unicode and not about either implementation. */
	OK(compared == UCS, "every one of the %d code points was compared,"
	   " not just the %d in the BMP (%ld)", UCS, BMP, compared);
	/* The observed drift between two adjacent Unicode versions is a couple
	 * of hundred codepoints inside the BMP, and most of a plane outside it,
	 * because almost everything above U+FFFF is unassigned at one version
	 * and assigned at the next.  So the two halves carry separate floors:
	 * one loose, one very loose, and neither is the check with teeth. */
	OK(bmp_agree >= BMP - 328, "vtwidth agrees with wcwidth(3) on %ld/%d"
	   " BMP codepoints (%.4f%%)", bmp_agree, BMP,
	   100.0 * (double)bmp_agree / BMP);
	OK(agree >= UCS - 40000, "and on %ld/%d over the whole of Unicode"
	   " (%.4f%%)", agree, UCS, 100.0 * (double)agree / UCS);
	OK(differ == 0 || groups > 0, "%ld disagreements reported as %d ranges",
	   differ, groups);

	/* The floor above has 229 codepoints of slack in it, deliberately, so
	 * that a glibc at a different Unicode version does not fail the suite.
	 * A wrong width fits in that slack: 63 planted at U+3000..U+303E, of
	 * which 59 were new disagreements, gave "65378 agree, 158 differ" and
	 * 168 passed, 0 failed.  So the disagreements are classified rather
	 * than counted, and the only class that needs no explanation is the
	 * one where both tables claim a width and the widths differ.  That
	 * class is version-independent in the direction that moves: a newer
	 * glibc knows more code points, which turns skew into agreement and
	 * never into an unexplained disagreement. */
	printf("# %d skew (glibc has never heard of it), %d where we say"
	       " non-printable and glibc claims a width, %d named glibc"
	       " departures, %d unexplained\n", skew, ours_blank, named,
	       unexplained);
	OK(ours_blank == 0, "no code point is non-printable to us while glibc"
	   " claims a width for it (%d)", ours_blank);
	OK(unexplained == 0, "every disagreement is version skew or one of the"
	   " %d named departure ranges (%d unexplained)", NDEPARTS,
	   unexplained);
	/* And each named range has to absorb exactly as many code points as it
	 * spans.  A departure written one range too wide would swallow a
	 * defect of ours beside it and the line above would still pass, which
	 * is the same shape as a required-construct list satisfied twice. */
	for (i = 0; i < NDEPARTS; i++) {
		long span = (long)(departs[i].hi - departs[i].lo) + 1;

		OK(departs[i].hit == span, "the departure U+%04X..U+%04X"
		   " (vtparse=%d glibc=%d) absorbs exactly its %ld code"
		   " points (%ld)", departs[i].lo, departs[i].hi,
		   departs[i].mine, departs[i].libc, span, departs[i].hit);
	}

	/* A differential oracle cannot see its subject being replaced by its
	 * own oracle.  Measured: with vtwidth() delegating to wcwidth(), the
	 * comparison above reports 65536 agree, 0 differ, 100.0000%, and both
	 * assertions pass.  What caught it was six point checks in
	 * t/corpus_test.c, and only because that program sets no locale, so
	 * wcwidth() there answers for ASCII alone.  In a locale-aware build
	 * those six agree with glibc too.
	 *
	 * vtwidth() reads a table compiled into the library, so its answers
	 * cannot depend on the locale.  wcwidth()'s must.  That is the
	 * difference this check is on, and it needs no UCD and no pinned
	 * Unicode version to make it. */
	{
		char first[64];
		long sum = 0, csum = 0;

		snprintf(first, sizeof first, "%s", loc);
		for (cp = 0; cp < BMP; cp++)
			sum += vtwidth((uint32_t)cp);
		if (!setlocale(LC_ALL, "C"))
			printf("# setlocale(LC_ALL, \"C\") failed\n");
		for (cp = 0; cp < BMP; cp++)
			csum += vtwidth((uint32_t)cp);
		OK(sum == csum, "vtwidth does not read the locale: BMP width"
		   " total is %ld in %s and %ld in C", sum, first, csum);
	}
	return tap_fail;
}
