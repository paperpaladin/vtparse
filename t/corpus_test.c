/* corpus_test.c -- ORACLE 4: real escape sequences, exact event streams.
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Every case is a byte string a real program actually emits, paired with the
 * exact event stream it must produce.  The rendering is deliberately terse so
 * the expectation fits on one line and can be eyeballed:
 *
 *   p:XXXX        PRINT, codepoint in hex
 *   x:XX          EXECUTE, byte in hex
 *   E:<i><f>      ESC_DISPATCH, intermediates then final
 *   C:<i><f>[p;p] CSI_DISPATCH, intermediates, final, parameters
 *                 (-1 is an omitted parameter; "+n" means n were dropped;
 *                  a sub-parameter follows a colon rather than a semicolon)
 *   H:<i><f>[p;p] HOOK (start of a DCS)
 *   U/n=<s>       UNHOOK after n PUT events, with the payload
 *   O{            OSC_START
 *   }O/n=<s>      OSC_END after n OSC_PUT events, with the payload
 *   @<STATE>      the parser's state at end of input
 *
 * The PUT/OSC_PUT counts are in the expectation on purpose: they prove the
 * per-byte string callbacks fire, which a payload-only check would not.
 */
#include "../vtparse.h"
#include "tap.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static char out[4096];
static size_t outlen;
static int nput;

static void add(const char *fmt, ...)
{
	va_list ap;
	int n;
	va_start(ap, fmt);
	n = vsnprintf(out + outlen, sizeof(out) - outlen, fmt, ap);
	va_end(ap);
	if (n > 0)
		outlen += (size_t)n;
}

static void add_seq(vtparse *p, char kind, uint32_t ch)
{
	int i;
	add(" %c:", kind);
	for (i = 0; i < p->nintermediates; i++)
		add("%c", p->intermediates[i]);
	add("%c[", (char)ch);
	for (i = 0; i < p->nparams; i++)
		add("%s%d", !i ? "" :
		    (p->subparam & (1u << i)) ? ":" : ";", p->params[i]);
	if (p->nparams_seen > p->nparams)
		add("+%d", p->nparams_seen - p->nparams);
	add("]");
}

static void on_event(vtparse *p, vtparse_action a, uint32_t ch)
{
	switch (a) {
	case VTPARSE_ACTION_PRINT:
		add(" p:%04X", ch);
		break;
	case VTPARSE_ACTION_EXECUTE:
		add(" x:%02X", ch);
		break;
	case VTPARSE_ACTION_ESC_DISPATCH: {
		int i;
		add(" E:");
		for (i = 0; i < p->nintermediates; i++)
			add("%c", p->intermediates[i]);
		add("%c", (char)ch);
		break;
	}
	case VTPARSE_ACTION_CSI_DISPATCH:
		add_seq(p, 'C', ch);
		break;
	case VTPARSE_ACTION_HOOK:
		nput = 0;
		add_seq(p, 'H', ch);
		break;
	case VTPARSE_ACTION_PUT:
	case VTPARSE_ACTION_OSC_PUT:
		nput++;
		break;
	case VTPARSE_ACTION_UNHOOK:
		add(" U/%d=%s", nput, p->str);
		break;
	case VTPARSE_ACTION_OSC_START:
		nput = 0;
		add(" O{");
		break;
	case VTPARSE_ACTION_OSC_END:
		add(" }O/%d=%s", nput, p->str);
		break;
	default:
		break;
	}
}

struct tcase {
	const char *name;
	const char *in;		/* NUL-free, so a C string is enough */
	int utf8;
	const char *want;
	int sub;		/* p.csi_subparams; appended so the 53 cases
				 * written before it need no edit */
};

static const struct tcase cases[] = {
/* --- SGR colour ---------------------------------------------------------- */
{"SGR bold red", "\033[1;31m", 0, "C:m[1;31] @GROUND", 0},
{"SGR reset, no params", "\033[m", 0, "C:m[] @GROUND", 0},
{"SGR explicit 0 differs from absent", "\033[0m", 0, "C:m[0] @GROUND", 0},
{"SGR 256-colour", "\033[38;5;208m", 0, "C:m[38;5;208] @GROUND", 0},
{"SGR truecolour (semicolon form)", "\033[38;2;10;20;30m", 0,
	"C:m[38;2;10;20;30] @GROUND", 0},
/* The DEC table sends any CSI containing 3A to CSI_IGNORE, so the ECMA-48
 * colon form of SGR -- which modern terminals do accept -- is swallowed whole.
 * That is still what the default parser does, and p.csi_subparams is the
 * opt-out; see README. */
{"SGR colon form is dropped (CSI_IGNORE)", "\033[38:2::10:20:30m", 0,
	"@GROUND", 0},
/* --- sub-parameters, p.csi_subparams set --------------------------------- */
/* The colon closes a parameter the way ';' does and marks the next one as a
 * sub-parameter of it, so the empty field in the five-part form arrives as an
 * omitted parameter rather than vanishing.  tmux accepts the first five of
 * these and refuses the three after them; see README "Oracle 7". */
{"SGR truecolour, the five-part colon form", "\033[38:2::10:20:30m", 0,
	"C:m[38:2:-1:10:20:30] @GROUND", 1},
{"SGR truecolour, the four-part colon form", "\033[38:2:10:20:30m", 0,
	"C:m[38:2:10:20:30] @GROUND", 1},
{"SGR indexed colour, colon form", "\033[38:5:9m", 0,
	"C:m[38:5:9] @GROUND", 1},
{"curly underline (SGR 4:3)", "\033[4:3m", 0, "C:m[4:3] @GROUND", 1},
{"underline colour (SGR 58)", "\033[58:2::1:2:3m", 0,
	"C:m[58:2:-1:1:2:3] @GROUND", 1},
{"colons and semicolons in one sequence", "\033[1;38:5:9;4m", 0,
	"C:m[1;38:5:9;4] @GROUND", 1},
/* A leading colon is a sub-parameter of an omitted parameter.  No terminal
 * was measured for this one: it is what the rule says, not what anything
 * does. */
{"a leading colon", "\033[:1m", 0, "C:m[-1:1] @GROUND", 1},
/* The flag is CSI-only.  A colon in a DCS parameter string still poisons the
 * sequence, because nothing outside was measured for DCS sub-parameters. */
{"a colon in a DCS still ignores, even with the flag set", "\033P1:2q", 0,
	"@DCS_IGNORE", 1},
/* --- cursor movement ----------------------------------------------------- */
{"CUP absolute", "\033[10;20H", 0, "C:H[10;20] @GROUND", 0},
{"CUU default param", "\033[A", 0, "C:A[] @GROUND", 0},
{"CUP with omitted first param", "\033[;5H", 0, "C:H[-1;5] @GROUND", 0},
{"ED clear screen then home", "\033[2J\033[H", 0, "C:J[2] C:H[] @GROUND", 0},
{"save/restore cursor (ESC 7 / ESC 8)", "\0337\0338", 0, "E:7 E:8 @GROUND", 0},
/* --- OSC ----------------------------------------------------------------- */
{"OSC 0 set title, ST terminated", "\033]0;hi there\033\\", 0,
	"O{ }O/10=0;hi there E:\\ @GROUND", 0},
/* BEL is a C0 control: the published table IGNOREs it inside OSC_STRING, so
 * xterm's traditional BEL-terminated OSC never closes.  Asserted here as
 * documentation of a known divergence, not as desirable behaviour. */
{"OSC with BEL terminator is NOT closed", "\033]0;hi\007", 0,
	"O{ @OSC_STRING", 0},
{"OSC 8 hyperlink, 8-bit ST", "\033]8;;http://x/\234", 0,
	"O{ }O/12=8;;http://x/ @GROUND", 0},
/* --- private modes ------------------------------------------------------- */
{"DECSET bracketed paste", "\033[?2004h", 0, "C:?h[2004] @GROUND", 0},
{"DECRST bracketed paste", "\033[?2004l", 0, "C:?l[2004] @GROUND", 0},
{"DECSET alt screen", "\033[?1049h", 0, "C:?h[1049] @GROUND", 0},
{"DECRST cursor visibility", "\033[?25l", 0, "C:?l[25] @GROUND", 0},
{"bracketed paste markers around text",
	"\033[200~hi\033[201~", 0, "C:~[200] p:0068 p:0069 C:~[201] @GROUND", 0},
{"DECSCUSR with intermediate", "\033[2 q", 0, "C: q[2] @GROUND", 0},
{"DECSTBM then DECSTR", "\033[1;24r\033[!p", 0,
	"C:r[1;24] C:!p[] @GROUND", 0},
/* --- DCS ----------------------------------------------------------------- */
{"DECRQSS (DCS with intermediate)", "\033P1;2+q7470\033\\", 0,
	"H:+q[1;2] U/4=7470 E:\\ @GROUND", 0},
{"Sixel header, payload passed through", "\033Pq#0;2;0;0;0\033\\", 0,
	"H:q[] U/10=#0;2;0;0;0 E:\\ @GROUND", 0},
/* --- SOS/PM/APC ---------------------------------------------------------- */
/* A Kitty graphics command.  The published machine has no payload callbacks for
 * APC at all, so the entire command is discarded; only the ST's ESC \ shows. */
{"Kitty graphics APC is discarded",
	"\033_Ga=T,f=100,s=1,v=1;iVBORw0KGgo=\033\\", 0, "E:\\ @GROUND", 0},
/* --- 8-bit controls ------------------------------------------------------ */
{"8-bit CSI (0x9B)", "\233""31m", 0, "C:m[31] @GROUND", 0},
{"8-bit OSC (0x9D) and ST (0x9C)", "\235""2;t\234", 0,
	"O{ }O/3=2;t @GROUND", 0},
{"C1 IND executes", "\204", 0, "x:84 @GROUND", 0},
/* --- C0 handling -------------------------------------------------------- */
{"CR LF in ground", "a\r\nb", 0, "p:0061 x:0D x:0A p:0062 @GROUND", 0},
/* "C0 controls are executed immediately during the recognition of a control
 * sequence" -- the CR lands between the parameters and does not break them. */
{"C0 executes mid-sequence without breaking params", "\033[1\r;2m", 0,
	"x:0D C:m[1;2] @GROUND", 0},
{"BEL mid-sequence", "\033[1\0077m", 0, "x:07 C:m[17] @GROUND", 0},
{"CAN aborts a sequence", "\033[1;2\030m", 0, "x:18 p:006D @GROUND", 0},
{"SUB aborts a sequence", "\033[1;2\032m", 0, "x:1A p:006D @GROUND", 0},
{"ESC aborts and restarts", "\033[1;2\033[3m", 0, "C:m[3] @GROUND", 0},
/* --- truncation --------------------------------------------------------- */
/* A truncated sequence must leave the parser mid-sequence: the bytes may be
 * split across read() calls, and throwing the partial sequence away would
 * corrupt the next one. */
{"truncated CSI stays pending", "\033[12;", 0, "@CSI_PARAM", 0},
{"truncated CSI resumes correctly", "\033[12;34m", 0, "C:m[12;34] @GROUND", 0},
{"truncated DCS stays in passthrough", "\033Pq#1", 0, "H:q[] @DCS_PASSTHROUGH", 0},
/* --- parameter limits --------------------------------------------------- */
/* Spec: at most 16 parameters are stored, extras silently ignored. */
{"20 parameters: 16 kept, 4 dropped",
	"\033[1;2;3;4;5;6;7;8;9;10;11;12;13;14;15;16;17;18;19;20m", 0,
	"C:m[1;2;3;4;5;6;7;8;9;10;11;12;13;14;15;16+4] @GROUND", 0},
/* Spec: "any parameter greater than 9999 is set to 9999". */
{"parameter value clamped to 9999", "\033[99999999H", 0,
	"C:H[9999] @GROUND", 0},
{"third intermediate overflows the two-slot buffer", "\033[!\"#p", 0,
	"C:!\"p[] @GROUND", 0},
/* --- DEL and GR --------------------------------------------------------- */
{"DEL prints in ground (table says 20-7F print)", "\177", 0,
	"p:007F @GROUND", 0},
{"DEL is ignored inside CSI", "\033[1\1772m", 0, "C:m[12] @GROUND", 0},
/* The GR byte is ROUTED like its GL twin (both print) but the byte handed to
 * the callback is the original: in a Latin-1 G1 set 0xE1 is a-acute, so the
 * consumer, not the parser, decides what glyph it means. */
{"GR byte routes like its GL twin but keeps its value", "\341", 0,
	"p:00E1 @GROUND", 0},
/* --- charset designation ------------------------------------------------ */
{"designate G0 ASCII", "\033(B", 0, "E:(B @GROUND", 0},
{"designate G0 DEC graphics", "\033(0", 0, "E:(0 @GROUND", 0},
/* --- UTF-8 mode --------------------------------------------------------- */
{"UTF-8 2-byte", "h\303\251llo", 1,
	"p:0068 p:00E9 p:006C p:006C p:006F @GROUND", 0},
{"UTF-8 CJK (wide)", "\346\227\245\346\234\254", 1, "p:65E5 p:672C @GROUND", 0},
{"UTF-8 emoji outside the BMP", "\360\237\221\215", 1, "p:1F44D @GROUND", 0},
{"UTF-8 combining mark", "e\314\201", 1, "p:0065 p:0301 @GROUND", 0},
{"UTF-8 invalid byte becomes U+FFFD", "a\377b", 1,
	"p:0061 p:FFFD p:0062 @GROUND", 0},
{"UTF-8 escape sequence still parses", "\033[31m\303\251", 1,
	"C:m[31] p:00E9 @GROUND", 0},
/* An ESC arriving mid-character must flush the partial character and then be
 * honoured as an escape introducer, or a split write would eat the sequence. */
{"UTF-8 truncated char followed by ESC", "\303\033[0m", 1,
	"p:FFFD C:m[0] @GROUND", 0},
/* Without UTF-8 mode the two bytes of U+00E9 are just two GR graphics. */
{"8-bit mode treats UTF-8 bytes as two GR graphics", "\303\251", 0,
	"p:00C3 p:00A9 @GROUND", 0},
/* The bytes t/run.sh pipes through the CLI, with the event stream derived by
 * hand from the published table rather than from a run.  t/cli.expected is
 * the only file in this suite that the subject wrote, so everything the
 * golden comparison says about events it is also saying about itself; what
 * the golden file uniquely checks is main.c's formatting, which has no
 * oracle.  The expectation below was written out before reading that file
 * and the two agree, down to the five OSC_PUTs and the four PUTs. */
{"the CLI golden input, expected by hand",
	"\033[1;31mhi\033]0;win\033\\\343\201\202\033P+q544e\033\\\n", 1,
	"C:m[1;31] p:0068 p:0069 O{ }O/5=0;win E:\\ p:3042 H:+q[]"
	" U/4=544e E:\\ x:0A @GROUND", 0},
{NULL, NULL, 0, NULL, 0}
};

/* What the corpus has to reach, named here rather than counted.  "53 cases"
 * says how many and not which: the cases[] table can be reduced to 53 copies
 * of one SGR sequence and every assertion in this file still passes, because
 * each case is only ever compared with its own expectation and the only thing
 * written down about the collection is its size.
 *
 * So the constructs are a list of their own, with the token each one shows up
 * as in the notation at the top of this file and the number of cases that
 * reach it as a floor.  The floors are the measured counts, so adding a case
 * never breaks one and deleting a case that carried a construct does.
 * Deliberately not derived from the cases[] table beside it: a required list
 * read off the thing it is meant to require requires whatever that thing
 * happens to hold.
 *
 * And the counting was at the wrong level for as long as it existed.  It
 * searched each case's `want` string, which is text in this file, so "the
 * corpus reaches UNHOOK in 3 cases" was a statement about what had been
 * written down and not about what the parser did.  The mutant that makes
 * UNHOOK emit nothing left that line reading 3 of 3.  It counts the rendered
 * output now, filled in by the main loop as each case runs, so the list
 * describes a run.  With that mutant: 0 of 3, and the line names itself. */
static const struct { const char *what, *tok; int floor; } needed[] = {
	{"PRINT",				"p:",			16},
	{"EXECUTE",				"x:",			 7},
	{"ESC_DISPATCH",			"E:",			 8},
	{"CSI_DISPATCH",			"C:",			28},
	{"HOOK, the start of a DCS",		"H:",			 4},
	{"UNHOOK with its PUT count",		"U/",			 3},
	{"OSC_START",				"O{",			 5},
	{"OSC_END with its OSC_PUT count",	"}O/",			 4},
	{"an omitted parameter",		"[-1",			 1},
	{"the 9999 clamp",			"9999",			 1},
	{"parameters past the sixteenth",	"+4]",			 1},
	{"U+FFFD from ill-formed UTF-8",	"p:FFFD",		 2},
	{"a CSI left pending at end of input",	"@CSI_PARAM",		 1},
	{"a DCS left pending at end of input",	"@DCS_PASSTHROUGH",	 1},
	{"an OSC left open at end of input",	"@OSC_STRING",		 1},
	{"a CSI sub-parameter",			":5:9",			 2},
	{"an omitted sub-parameter",		":-1:",			 2},
};
#define NNEEDED ((int)(sizeof needed / sizeof needed[0]))

/* Cases whose RENDERED output held each construct.  Filled in by the main
 * loop, which is the only place the parser has actually been run. */
static int reached[NNEEDED];

static void count_constructs(const char *rendered)
{
	int k;

	for (k = 0; k < NNEEDED; k++)
		if (strstr(rendered, needed[k].tok))
			reached[k]++;
}

static void needed_constructs(void)
{
	int k, j, dup = 0;

	for (k = 0; k < NNEEDED; k++)
		OK(reached[k] >= needed[k].floor, "the parser reached %s in %d"
		   " of the corpus's cases or more (%d)", needed[k].what,
		   needed[k].floor, reached[k]);
	/* A name or a token listed twice is satisfied twice, and the list then
	 * reads as larger than it is while nothing disagrees.  jrnl's required
	 * constructs had exactly that and it took a count that stopped
	 * matching its own denominator to find it. */
	for (k = 0; k < NNEEDED; k++)
		for (j = k + 1; j < NNEEDED; j++)
			if (!strcmp(needed[k].tok, needed[j].tok) ||
			    !strcmp(needed[k].what, needed[j].what))
				dup++;
	OK(dup == 0, "the %d required constructs are %d distinct tokens and"
	   " names (%d repeated)", NNEEDED, NNEEDED, dup);
}

/* The one write bound in the library that untrusted input can reach, and the
 * one nothing was checking.  str_append() truncates an OSC or DCS payload at
 * VTPARSE_STRING_MAX, and until this function existed no case in the suite
 * drove a payload anywhere near it: the longest is 20 bytes, the 3584-cell
 * oracle pushes one byte per cell, and 400kB of /dev/urandom cannot get there
 * either, because OSC_STRING and DCS_PASSTHROUGH are left by ESC, CAN, SUB or
 * any C1 byte, 35 of the 256, so a random payload is about seven bytes long
 * and reaching 512 has odds around e^-75.
 *
 * Measured with the bound deleted, so that str_append() writes past
 * str[VTPARSE_STRING_MAX]: `make test` and `make test-asan` both reported
 * 199 passed, 0 failed.  This is the shape the collection keeps finding, and
 * the reason ASan cannot see it is the one httpd's static request buffer
 * showed: `str` is a member of `struct vtparse`, so a write past the end of
 * the array never leaves the object and there is no redzone to cross.  What
 * does see it is UBSan, because `str` is a declared array of known size:
 * "index 513 out of bounds for type 'char [513]'".  It reports and continues,
 * exiting 0, which is psh's finding, so the Makefile's halt_on_error=1 is
 * what turns that into a failure -- and only if something drives a long
 * payload, which is what the assertions below are for. */
static void payload_truncation(void)
{
	static const char *const kinds[] = { "OSC", "DCS" };
	int k;

	for (k = 0; k < 2; k++) {
		vtparse p;
		unsigned char buf[VTPARSE_STRING_MAX + 600];
		size_t i, n = 0, want;
		int kept_right = 1;

		/* ESC ] for an OSC, ESC P q for a DCS, then printable bytes
		 * that no state leaves on. */
		buf[n++] = 0x1B;
		if (k == 0) {
			buf[n++] = ']';
		} else {
			buf[n++] = 'P';
			buf[n++] = 'q';
		}
		want = n;		/* payload starts here */
		while (n < sizeof buf) {
			buf[n] = (unsigned char)('a' + (n % 26));
			n++;
		}
		vtparse_init(&p, on_event, NULL, 0);
		nput = 0;
		vtparse_push(&p, buf, n);

		OK(p.strlen == VTPARSE_STRING_MAX && p.str_truncated == 1,
		   "a %zu-byte %s payload stops at the %d-byte buffer and says"
		   " it was truncated (%zu bytes, truncated=%d)",
		   n - want, kinds[k], VTPARSE_STRING_MAX, p.strlen,
		   p.str_truncated);
		/* The kept half must be the FIRST 512 bytes, not the last: a
		 * ring buffer or a restarted write would pass the length
		 * check above and hand the consumer a payload that never
		 * arrived in that order. */
		for (i = 0; i < p.strlen; i++)
			if (p.str[i] != (char)buf[want + i])
				kept_right = 0;
		OK(kept_right && p.str[p.strlen] == '\0',
		   "and what it kept is the first %d bytes, NUL-terminated",
		   VTPARSE_STRING_MAX);
		/* Truncation is of the buffer, not of the event stream: every
		 * byte still reaches the callback, so a consumer that wants
		 * the whole payload can have it. */
		OK(nput == (int)(n - want), "every one of the %d payload bytes"
		   " still reached the callback (%d)", (int)(n - want), nput);
	}
	/* The other side of the boundary, so the assertions above cannot be
	 * met by a parser that calls everything truncated. */
	{
		vtparse p;
		unsigned char buf[2 + VTPARSE_STRING_MAX];
		size_t i;

		buf[0] = 0x1B;
		buf[1] = ']';
		for (i = 2; i < sizeof buf; i++)
			buf[i] = 'x';
		vtparse_init(&p, on_event, NULL, 0);
		vtparse_push(&p, buf, sizeof buf);
		OK(p.strlen == VTPARSE_STRING_MAX && p.str_truncated == 0,
		   "a payload of exactly %d bytes fills the buffer and is not"
		   " truncated (%zu bytes, truncated=%d)", VTPARSE_STRING_MAX,
		   p.strlen, p.str_truncated);
	}
}

/* Widths are a separate oracle (t/width_diff.c); these few are the spot checks
 * that the table is wired up at all. */
static void width_spots(void)
{
	OK(vtwidth('a') == 1, "width 'a' == 1");
	OK(vtwidth(0x0301) == 0, "width U+0301 combining acute == 0");
	OK(vtwidth(0x65E5) == 2, "width U+65E5 CJK == 2");
	OK(vtwidth(0xFF01) == 2, "width U+FF01 fullwidth == 2");
	OK(vtwidth(0x1F44D) == 2, "width U+1F44D emoji == 2");
	OK(vtwidth(0x1B) == -1, "width U+001B ESC == -1");
	OK(vtwidth(0x200B) == 0, "width U+200B zero width space == 0");
	OK(vtwidth(0x1160) == 0, "width U+1160 hangul jamo medial == 0");
	OK(vtwidth(0x110000) == -1, "width above U+10FFFF == -1");
}

/* bytewise: feed through vtparse_push_byte() instead of vtparse_push(), which
 * is how a consumer with a one-byte-at-a-time source (a pty read of 1) would
 * use the library.  The two must be indistinguishable. */
static void render(const struct tcase *c, int bytewise)
{
	vtparse p;
	size_t i, n = strlen(c->in);

	outlen = 0;
	out[0] = '\0';
	nput = 0;
	vtparse_init(&p, on_event, NULL, c->utf8);
	p.csi_subparams = c->sub;
	if (bytewise) {
		for (i = 0; i < n; i++)
			vtparse_push_byte(&p, (unsigned char)c->in[i]);
	} else {
		vtparse_push(&p, (const unsigned char *)c->in, n);
	}
	vtparse_flush(&p);
	add(" @%s", vtparse_state_name(p.state));
}

int main(void)
{
	const struct tcase *c;
	int bytewise_ok = 0, ncases = 0;
#define CORPUS_CASES 61

	for (c = cases; c->name; c++) {
		char whole[sizeof(out)];
		render(c, 0);
		/* out starts with a space; skip it. */
		OK(strcmp(out + 1, c->want) == 0, "%s", c->name);
		if (strcmp(out + 1, c->want) != 0)
			printf("#   want: %s\n#   got:  %s\n", c->want,
			       out + 1);
		memcpy(whole, out, outlen + 1);
		count_constructs(whole);
		render(c, 1);
		ncases++;
		if (strcmp(whole, out) == 0)
			bytewise_ok++;
		else
			printf("# bytewise differs for %s: %s vs %s\n",
			       c->name, whole + 1, out + 1);
	}
	/* The count is pinned, not just printed. `bytewise_ok == ncases` holds
	 * for 53 cases and equally for none: replacing the cases[] table with
	 * a single {NULL} terminator gave "ok - vtparse_push_byte matches
	 * vtparse_push on all 0 cases" and 46 passed, 0 failed. 53 is what the
	 * table holds; it moves when a case is added, in the same commit. */
	OK(ncases == CORPUS_CASES, "the corpus holds its %d cases (found %d)",
	   CORPUS_CASES, ncases);
	OK(bytewise_ok == ncases, "vtparse_push_byte matches vtparse_push on"
	   " all %d cases", ncases);
	needed_constructs();
	payload_truncation();
	width_spots();

	/* Hard invariant: the struct is self-contained, so a parser can live on
	 * the stack and the library can be used with no allocator at all. */
	OK(sizeof(vtparse) < 2048, "vtparse struct is %zu bytes, no heap needed",
	   sizeof(vtparse));
	/* The bound above is the invariant and has 1376 bytes of room in it,
	 * which is where a buffer can be added without anything saying so:
	 * with a 256-byte field appended to the struct it still passes, and
	 * README.md goes on quoting 680 in two places.  So the size is also
	 * written down.  680 is a fact about this ABI (LP64, x86-64) and not
	 * about the source, so a machine that pads differently has to move the
	 * literal; the measured value is in the line either way. */
	OK(sizeof(vtparse) == 680, "and it is the %d bytes README.md quotes"
	   " (%zu on this ABI)", 680, sizeof(vtparse));
	return tap_fail;
}
