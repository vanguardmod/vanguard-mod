/*
 * SPDX-License-Identifier: GPL-3.0-or-later
 * SPDX-FileCopyrightText: 2026 VanguardMod Project Contributors
 *
 * This file is part of VanguardMod.
 *
 * VanguardMod is built on ETLegacy (https://www.etlegacy.com),
 * which is licensed under GPL-3.0-or-later.
 *
 * VanguardMod is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * VanguardMod is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with VanguardMod. If not, see <https://www.gnu.org/licenses/>.
 */


/*
 * g_vg_censor_core.c - the word filter's matching, see g_vg_censor_core.h.
 */

#include <string.h>

#include "g_vg_censor_core.h"

/* The text without colour codes; at[i] = where character i stands in the
 * original, so a hit can be starred out there. */
typedef struct
{
	int n;
	unsigned char c[VG_CEN_MAX_TEXT];
	short at[VG_CEN_MAX_TEXT];
} vg_cen_text_t;

typedef struct
{
	int from, to;   /* original positions, both included */
} vg_cen_span_t;

#define VG_CEN_MAX_ALLOWED 32   /* allowed words remembered per line */

/* ASCII only, not <ctype.h>: its answer depends on the server's locale. */
static int vg_Cen_Lower(int c)
{
	return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

static int vg_Cen_IsDigit(int c)
{
	return c >= '0' && c <= '9';
}

/** Letters, digits and every byte of a non-English letter. */
static int vg_Cen_IsWord(int c)
{
	c = vg_Cen_Lower(c);
	return (c >= 'a' && c <= 'z') || vg_Cen_IsDigit(c) || c >= 0x80;
}

static int vg_Cen_IsSpace(int c)
{
	return c == ' ' || c == '\t';
}

/** Does the character c (lower case) stand for the letter want? */
static int vg_Cen_Looks(int want, int c)
{
	switch (want)
	{
	case 'a': return c == '4' || c == '@';
	case 'b': return c == '8';
	case 'c': return c == '(';
	case 'e': return c == '3';
	case 'g': return c == '9' || c == '6';
	case 'i': return c == '1' || c == '!' || c == '|';
	case 'l': return c == '1' || c == '|';
	case 'o': return c == '0';
	case 's': return c == '5' || c == '$';
	case 't': return c == '7' || c == '+';
	case 'u': return c == 'v';
	case 'z': return c == '2';
	default:  return 0;
	}
}

void vg_Cen_Parse(const char *text, vg_cen_list_t *out)
{
	memset(out, 0, sizeof(*out));
	while (text && *text)
	{
		vg_cen_word_t w;
		int           bad = 0, wl = 0, real = 0;

		memset(&w, 0, sizeof(w));
		while (*text && *text != ',')
		{
			int c = (unsigned char)*text;

			if (c == '^' && text[1] && text[1] != '^' && text[1] != ',')
			{
				text += 2;
				continue;
			}
			text++;
			if (vg_Cen_IsSpace(c) && !w.len && !w.star)
			{
				continue;   /* blanks before the entry */
			}
			if (wl < (int)sizeof(w.word) - 1)
			{
				w.word[wl++] = (char)c;
			}
			if (c == '*')
			{
				w.star |= 1u << w.len;
				continue;
			}
			if (w.len >= VG_CEN_MAX_LEN)
			{
				bad = 1;
				continue;
			}
			c              = vg_Cen_Lower(c);
			w.any[w.len]   = c == '?';
			w.ch[w.len]    = (unsigned char)c;
			w.hasDigit    |= (unsigned char)vg_Cen_IsDigit(c);
			real          |= c != '?' && !vg_Cen_IsSpace(c);
			w.len++;
		}
		if (*text == ',')
		{
			text++;
		}
		/* blanks after the entry (a star after them stays where it is) */
		while (w.len > 0 && vg_Cen_IsSpace(w.ch[w.len - 1]) && !(w.star >> w.len))
		{
			w.len--;
			wl--;
		}
		if (!w.len && !w.star)
		{
			continue;       /* ",," or a blank entry */
		}
		/* "*" or "???" alone would star out everything. */
		if (bad || !real || out->count >= VG_CEN_MAX_WORDS)
		{
			out->skipped++;
			continue;
		}
		w.word[wl]           = '\0';
		out->w[out->count++] = w;
	}
}

/* Which letters of an entry each character of the text can be. Worked out
 * once per entry and line, so that trying the next start costs almost
 * nothing. */
typedef struct
{
	unsigned int eat[VG_CEN_MAX_TEXT];     /* bit i: it can be letter i           */
	unsigned int again[VG_CEN_MAX_TEXT];   /* bit i: letter i - 1 once more       */
} vg_cen_masks_t;

static void vg_Cen_Masks(const vg_cen_word_t *w, const vg_cen_text_t *t, int tolerant, vg_cen_masks_t *m)
{
	int i, j;

	for (j = 0; j < t->n; j++)
	{
		int c = t->c[j];

		m->eat[j] = m->again[j] = 0;
		for (i = 0; i < w->len; i++)
		{
			if (w->any[i])
			{
				if (vg_Cen_IsWord(c))
				{
					m->eat[j] |= 1u << i;
				}
			}
			else if (w->ch[i] == c || (tolerant && vg_Cen_Looks(w->ch[i], c)))
			{
				m->eat[j]   |= 1u << i;
				m->again[j] |= 2u << i;
			}
		}
	}
}

/**
 * One entry against the text from position s on. S holds the states the
 * machine can be in: bit i = the first i letters are matched.
 *
 * @return the position after the longest hit, 0 = none
 */
static int vg_Cen_MatchAt(const vg_cen_word_t *w, const vg_cen_text_t *t, const vg_cen_masks_t *m, int s, int tolerant)
{
	unsigned int S      = 1, final = 1u << w->len;
	int          digits = 0, letters = 0, symbols = 0, best = 0, j;

	for (j = s; j < t->n; j++)
	{
		int          c    = t->c[j];
		int          word = vg_Cen_IsWord(c);
		unsigned int next = (S & m->eat[j]) << 1;

		if (word)
		{
			next |= S & w->star;
		}
		if (tolerant)
		{
			next |= S & m->again[j];
			if (!word && !vg_Cen_IsSpace(c))
			{
				/* a.s.s: a symbol in the middle of the word */
				next |= S & ~1u & ~final;
			}
		}
		S = next;
		if (!S)
		{
			break;
		}
		if (vg_Cen_IsDigit(c))
		{
			digits++;
		}
		else if (word)
		{
			letters++;
		}
		else
		{
			symbols++;
		}
		/* "455 hp" is a number, not "ass": a hit needs a real letter and
		 * must not be mostly digits, unless the entry has digits itself. */
		if ((S & final) && (j + 1 == t->n || !vg_Cen_IsWord(t->c[j + 1]))
		    && (w->hasDigit || (letters > 0 && digits <= letters + symbols + 1)))
		{
			best = j + 1;
		}
	}
	return best;
}

static void vg_Cen_Strip(const char *text, vg_cen_text_t *t)
{
	int i = 0;

	t->n = 0;
	while (text[i] && t->n < VG_CEN_MAX_TEXT && i < 32000)
	{
		if (text[i] == '^' && text[i + 1] && text[i + 1] != '^')
		{
			i += 2;
			continue;
		}
		t->at[t->n]  = (short)i;
		t->c[t->n++] = (unsigned char)vg_Cen_Lower((unsigned char)text[i]);
		i++;
	}
}

/**
 * The next run of at least three single characters with blanks between
 * them ("a s s"), written into run as one word.
 * @param pos in/out: where to go on searching
 */
static int vg_Cen_Spelled(const vg_cen_text_t *t, int *pos, vg_cen_text_t *run)
{
	int i = *pos;

	run->n = 0;
	while (i < t->n)
	{
		int end;

		while (i < t->n && vg_Cen_IsSpace(t->c[i]))
		{
			i++;
		}
		for (end = i; end < t->n && !vg_Cen_IsSpace(t->c[end]); end++)
		{
		}
		if (end - i == 1)
		{
			run->at[run->n]  = t->at[i];
			run->c[run->n++] = t->c[i];
		}
		else if (run->n >= 3)
		{
			break;
		}
		else
		{
			run->n = 0;
		}
		i = end;
	}
	*pos = i;
	return run->n >= 3;
}

/** All hits of the list in one text; stars them out, or collects them. */
static int vg_Cen_Scan(const vg_cen_text_t *t, const vg_cen_list_t *l, int tolerant,
                       const vg_cen_span_t *ok, int numOk,          /* allowed places    */
                       char *text, const char **first,              /* star out here ... */
                       vg_cen_span_t *spans, int *numSpans)         /* ... or collect    */
{
	vg_cen_masks_t m;
	int            hits = 0, k, s, i;

	for (k = 0; k < l->count; k++)
	{
		vg_Cen_Masks(&l->w[k], t, tolerant, &m);
		for (s = 0; s < t->n; s++)
		{
			int e;

			/* An entry starts where a word starts. */
			if (vg_Cen_IsSpace(t->c[s]) || (s > 0 && vg_Cen_IsWord(t->c[s - 1])))
			{
				continue;
			}
			e = vg_Cen_MatchAt(&l->w[k], t, &m, s, tolerant);
			if (!e)
			{
				continue;
			}
			if (spans)
			{
				if (*numSpans < VG_CEN_MAX_ALLOWED)
				{
					spans[*numSpans].from = t->at[s];
					spans[(*numSpans)++].to = t->at[e - 1];
				}
				s = e - 1;
				continue;
			}
			for (i = 0; i < numOk; i++)
			{
				if (ok[i].from <= t->at[s] && ok[i].to >= t->at[e - 1])
				{
					break;
				}
			}
			if (i < numOk)
			{
				s = e - 1;
				continue;
			}
			for (i = s; i < e; i++)
			{
				text[t->at[i]] = '*';
			}
			if (!hits++ && !*first)
			{
				*first = l->w[k].word;
			}
			s = e - 1;
		}
	}
	return hits;
}

int vg_Cen_Filter(char *text, const vg_cen_list_t *bad, const vg_cen_list_t *allow, int tolerant,
                  char *first, int firstSize)
{
	vg_cen_text_t t, run;
	vg_cen_span_t ok[VG_CEN_MAX_ALLOWED];
	const char    *word = NULL;
	int           hits, numOk = 0, pos = 0;

	if (first && firstSize > 0)
	{
		first[0] = '\0';
	}
	if (!text || !bad || !bad->count)
	{
		return 0;
	}
	vg_Cen_Strip(text, &t);
	if (allow && allow->count)
	{
		/* Exact, not tolerant: "class" allows "class", not "c1a55". */
		vg_Cen_Scan(&t, allow, 0, NULL, 0, NULL, NULL, ok, &numOk);
	}
	hits = vg_Cen_Scan(&t, bad, tolerant, ok, numOk, text, &word, NULL, NULL);
	while (tolerant && vg_Cen_Spelled(&t, &pos, &run))
	{
		hits += vg_Cen_Scan(&run, bad, tolerant, ok, numOk, text, &word, NULL, NULL);
	}
	if (word && first && firstSize > 0)
	{
		strncpy(first, word, (size_t)firstSize - 1);
		first[firstSize - 1] = '\0';
	}
	return hits;
}
