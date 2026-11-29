/*
 * regex-search.c
 * This file is part of pluma
 *
 * Copyright (C) 2026 MATE Developers
 *
 * pluma is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * pluma is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with pluma; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor,
 * Boston, MA  02110-1301  USA
 */

#include "pluma-utils.h"
#include <gtk/gtk.h>
#include <glib.h>
#include <string.h>

#define SEARCH_FLAGS (GTK_TEXT_SEARCH_VISIBLE_ONLY | GTK_TEXT_SEARCH_TEXT_ONLY)

static const gchar *sample_text =
	"![pluma-icon](pixmaps/pluma.ico)\n"
	"\n"
	"## General Information\n"
	"\n"
	"Pluma (pluma) is a small and lightweight UTF-8 text editor for the MATE environment. "
	"It started as a fork of Gedit (at version 2.30) in 2011, "
	"back then the text editor for the GNOME 2 environment.\n"
	"\n"
	"Pluma is part of MATE and uses the latest GTK+ and MATE libraries.\n"
	"Complete MATE integration is featured, with support for Drag and Drop from\n";

static GtkTextBuffer *
create_buffer (const gchar *text)
{
	GtkTextBuffer *buffer;

	buffer = gtk_text_buffer_new (NULL);
	gtk_text_buffer_set_text (buffer, text, -1);

	return buffer;
}

/* Collects "line:offset" of all forward matches, as the Find dialog does
 * when "Find" is pressed repeatedly. */
static gchar *
collect_forward_matches (GtkTextBuffer     *buffer,
                         const gchar       *pattern,
                         GtkTextSearchFlags flags)
{
	GtkTextIter iter;
	GtkTextIter m_start;
	GtkTextIter m_end;
	GString *result;
	gboolean skip_empty_at_start;

	result = g_string_new (NULL);
	gtk_text_buffer_get_start_iter (buffer, &iter);

	/* The first search starts from the buffer start, the next ones resume
	 * from the end of the previous match.
	 */
	skip_empty_at_start = FALSE;

	while (pluma_gtk_text_iter_regex_search (&iter, pattern, flags,
	                                         &m_start, &m_end,
	                                         NULL, TRUE, skip_empty_at_start,
	                                         NULL))
	{
		g_assert_true (gtk_text_iter_compare (&m_start, &m_end) <= 0);

		g_string_append_printf (result, "%s%d:%d",
		                        result->len > 0 ? " " : "",
		                        gtk_text_iter_get_line (&m_start),
		                        gtk_text_iter_get_line_offset (&m_start));
		iter = m_end;
		skip_empty_at_start = TRUE;
	}

	return g_string_free (result, FALSE);
}

static void
test_line_start_anchor (void)
{
	GtkTextBuffer *buffer;
	gchar *matches;

	buffer = create_buffer (sample_text);

	/* Only "Complete" is at line start with a "c": "pluma-icon", "pluma.ico"
	 * and "back" must not match. */
	matches = collect_forward_matches (buffer, "^c",
	                                   SEARCH_FLAGS | GTK_TEXT_SEARCH_CASE_INSENSITIVE);
	g_assert_cmpstr (matches, ==, "7:0");
	g_free (matches);

	matches = collect_forward_matches (buffer, "^c", SEARCH_FLAGS);
	g_assert_cmpstr (matches, ==, "");
	g_free (matches);

	matches = collect_forward_matches (buffer, "^C", SEARCH_FLAGS);
	g_assert_cmpstr (matches, ==, "7:0");
	g_free (matches);

	g_object_unref (buffer);
}

static void
test_start_in_middle_of_line (void)
{
	GtkTextBuffer *buffer;
	GtkTextIter iter;
	GtkTextIter m_start;
	GtkTextIter m_end;
	gboolean found;

	buffer = create_buffer ("abc\ncd\n");

	/* Searching from just before the "c" of "abc" must not treat the
	 * search position as the start of a line. */
	gtk_text_buffer_get_iter_at_line_offset (buffer, &iter, 0, 2);
	found = pluma_gtk_text_iter_regex_search (&iter, "^c", SEARCH_FLAGS,
	                                          &m_start, &m_end,
	                                          NULL, TRUE, FALSE, NULL);
	g_assert_true (found);
	g_assert_cmpint (gtk_text_iter_get_line (&m_start), ==, 1);
	g_assert_cmpint (gtk_text_iter_get_line_offset (&m_start), ==, 0);
	g_assert_cmpint (gtk_text_iter_get_line_offset (&m_end), ==, 1);

	/* A limit in the middle of a line is not an end of line. */
	gtk_text_buffer_get_start_iter (buffer, &iter);
	gtk_text_buffer_get_iter_at_line_offset (buffer, &m_end, 0, 2);
	found = pluma_gtk_text_iter_regex_search (&iter, "b$", SEARCH_FLAGS,
	                                          &m_start, NULL,
	                                          &m_end, TRUE, FALSE, NULL);
	g_assert_false (found);

	g_object_unref (buffer);
}

static void
test_backward (void)
{
	GtkTextBuffer *buffer;
	GtkTextIter iter;
	GtkTextIter m_start;
	GtkTextIter m_end;
	gboolean found;

	buffer = create_buffer ("cat\nback\ncow\n");

	/* The closest match before the cursor, not the closest "c". */
	gtk_text_buffer_get_end_iter (buffer, &iter);
	found = pluma_gtk_text_iter_regex_search (&iter, "^c", SEARCH_FLAGS,
	                                          &m_start, &m_end,
	                                          NULL, FALSE, FALSE, NULL);
	g_assert_true (found);
	g_assert_cmpint (gtk_text_iter_get_line (&m_start), ==, 2);
	g_assert_cmpint (gtk_text_iter_get_line_offset (&m_start), ==, 0);

	iter = m_start;
	found = pluma_gtk_text_iter_regex_search (&iter, "^c", SEARCH_FLAGS,
	                                          &m_start, &m_end,
	                                          NULL, FALSE, FALSE, NULL);
	g_assert_true (found);
	g_assert_cmpint (gtk_text_iter_get_line (&m_start), ==, 0);
	g_assert_cmpint (gtk_text_iter_get_line_offset (&m_start), ==, 0);

	g_object_unref (buffer);
}

static void
test_match_position_not_text (void)
{
	GtkTextBuffer *buffer;
	GtkTextIter iter;
	GtkTextIter m_start;
	GtkTextIter m_end;
	gboolean found;

	/* The matched text "o" also appears earlier: the reported position
	 * must be the one of the regex match. */
	buffer = create_buffer ("foo\nbar o\n");

	gtk_text_buffer_get_start_iter (buffer, &iter);
	found = pluma_gtk_text_iter_regex_search (&iter, "(?<= )o", SEARCH_FLAGS,
	                                          &m_start, &m_end,
	                                          NULL, TRUE, FALSE, NULL);
	g_assert_true (found);
	g_assert_cmpint (gtk_text_iter_get_line (&m_start), ==, 1);
	g_assert_cmpint (gtk_text_iter_get_line_offset (&m_start), ==, 4);

	g_object_unref (buffer);
}

static void
test_replace_references (void)
{
	GtkTextBuffer *buffer;
	GtkTextIter iter;
	GtkTextIter m_start;
	GtkTextIter m_end;
	gchar *replace;
	gboolean found;

	buffer = create_buffer (sample_text);

	replace = g_strdup ("[\\1]");
	gtk_text_buffer_get_start_iter (buffer, &iter);
	found = pluma_gtk_text_iter_regex_search (&iter, "^(c)omplete",
	                                          SEARCH_FLAGS | GTK_TEXT_SEARCH_CASE_INSENSITIVE,
	                                          &m_start, &m_end,
	                                          NULL, TRUE, FALSE, &replace);
	g_assert_true (found);
	g_assert_cmpstr (replace, ==, "[C]");
	g_free (replace);

	/* Backward search expands the references of the match it returns. */
	replace = g_strdup ("<\\0>");
	gtk_text_buffer_get_end_iter (buffer, &iter);
	found = pluma_gtk_text_iter_regex_search (&iter, "^\\w+", SEARCH_FLAGS,
	                                          &m_start, &m_end,
	                                          NULL, FALSE, FALSE, &replace);
	g_assert_true (found);
	g_assert_cmpstr (replace, ==, "<Complete>");
	g_free (replace);

	g_object_unref (buffer);
}

static void
test_empty_match (void)
{
	GtkTextBuffer *buffer;
	gchar *matches;

	buffer = create_buffer ("ab\ncd\n");

	/* Zero-width patterns report empty matches, and resuming from an
	 * empty match advances to the next one instead of finding it again.
	 * As in PCRE, "^" doesn't match after the newline ending the text. */
	matches = collect_forward_matches (buffer, "^", SEARCH_FLAGS);
	g_assert_cmpstr (matches, ==, "0:0 1:0");
	g_free (matches);

	matches = collect_forward_matches (buffer, "$", SEARCH_FLAGS);
	g_assert_cmpstr (matches, ==, "0:2 1:2 2:0");
	g_free (matches);

	matches = collect_forward_matches (buffer, "x*", SEARCH_FLAGS);
	g_assert_cmpstr (matches, ==, "0:0 0:1 0:2 1:0 1:1 1:2 2:0");
	g_free (matches);

	g_object_unref (buffer);
}

static void
test_empty_match_skip_at_start (void)
{
	GtkTextBuffer *buffer;
	GtkTextIter iter;
	GtkTextIter m_start;
	GtkTextIter m_end;
	gboolean found;

	buffer = create_buffer ("xab\ncd");

	/* Forward search, starting where "^" has an empty match (offset 0):
	 * - skip_empty_at_start = FALSE, a fresh search (e.g. "Replace All" from
	 *   the buffer start): the empty match at offset 0 is returned.
	 * - skip_empty_at_start = TRUE, a search resumed from the previous match
	 *   (e.g. "Find next"): that empty match is the one just found, so it is
	 *   skipped and the "^" of the next line is returned instead. */
	gtk_text_buffer_get_iter_at_line_offset (buffer, &iter, 0, 0);
	found = pluma_gtk_text_iter_regex_search (&iter, "^", SEARCH_FLAGS,
	                                          &m_start, &m_end,
	                                          NULL, TRUE, FALSE, NULL);
	g_assert_true (found);
	g_assert_cmpint (gtk_text_iter_get_offset (&m_start), ==, 0);
	g_assert_cmpint (gtk_text_iter_get_offset (&m_end), ==, 0);

	found = pluma_gtk_text_iter_regex_search (&iter, "^", SEARCH_FLAGS,
	                                          &m_start, &m_end,
	                                          NULL, TRUE, TRUE, NULL);
	g_assert_true (found);
	g_assert_cmpint (gtk_text_iter_get_line (&m_start), ==, 1);
	g_assert_cmpint (gtk_text_iter_get_line_offset (&m_start), ==, 0);

	/* Skipping the empty match still allows a non-empty one there. */
	found = pluma_gtk_text_iter_regex_search (&iter, "x*", SEARCH_FLAGS,
	                                          &m_start, &m_end,
	                                          NULL, TRUE, TRUE, NULL);
	g_assert_true (found);
	g_assert_cmpint (gtk_text_iter_get_offset (&m_start), ==, 0);
	g_assert_cmpint (gtk_text_iter_get_offset (&m_end), ==, 1);

	/* Backward search, starting from the buffer end, where "$" has an empty
	 * match (line 1, offset 2). A backward search returns the closest match
	 * before the search position, which here is that empty match itself:
	 * - skip_empty_at_start = FALSE, a fresh search (e.g. "Find previous"
	 *   wrapping around from the buffer end): the empty match at the buffer
	 *   end is returned.
	 * - skip_empty_at_start = TRUE, a search resumed from the previous match
	 *   (e.g. "Find previous" again): that empty match is the one just found,
	 *   so it is skipped and the "$" of the previous line (line 0, offset 3)
	 *   is returned instead. */
	gtk_text_buffer_get_end_iter (buffer, &iter);
	found = pluma_gtk_text_iter_regex_search (&iter, "$", SEARCH_FLAGS,
	                                          &m_start, &m_end,
	                                          NULL, FALSE, FALSE, NULL);
	g_assert_true (found);
	g_assert_cmpint (gtk_text_iter_get_line (&m_start), ==, 1);
	g_assert_cmpint (gtk_text_iter_get_line_offset (&m_start), ==, 2);

	found = pluma_gtk_text_iter_regex_search (&iter, "$", SEARCH_FLAGS,
	                                          &m_start, &m_end,
	                                          NULL, FALSE, TRUE, NULL);
	g_assert_true (found);
	g_assert_cmpint (gtk_text_iter_get_line (&m_start), ==, 0);
	g_assert_cmpint (gtk_text_iter_get_line_offset (&m_start), ==, 3);

	/* Find previous "^" from the end: line 1, then line 0, then nothing. */
	found = pluma_gtk_text_iter_regex_search (&iter, "^", SEARCH_FLAGS,
	                                          &m_start, &m_end,
	                                          NULL, FALSE, TRUE, NULL);
	g_assert_true (found);
	g_assert_cmpint (gtk_text_iter_get_line (&m_start), ==, 1);
	g_assert_cmpint (gtk_text_iter_get_line_offset (&m_start), ==, 0);

	iter = m_start;
	found = pluma_gtk_text_iter_regex_search (&iter, "^", SEARCH_FLAGS,
	                                          &m_start, &m_end,
	                                          NULL, FALSE, TRUE, NULL);
	g_assert_true (found);
	g_assert_cmpint (gtk_text_iter_get_offset (&m_start), ==, 0);

	iter = m_start;
	found = pluma_gtk_text_iter_regex_search (&iter, "^", SEARCH_FLAGS,
	                                          &m_start, &m_end,
	                                          NULL, FALSE, TRUE, NULL);
	g_assert_false (found);

	g_object_unref (buffer);
}

int main (int   argc,
          char *argv[])
{
	g_test_init (&argc, &argv, NULL);

	g_test_add_func ("/regex-search/line-start-anchor", test_line_start_anchor);
	g_test_add_func ("/regex-search/start-in-middle-of-line", test_start_in_middle_of_line);
	g_test_add_func ("/regex-search/backward", test_backward);
	g_test_add_func ("/regex-search/match-position-not-text", test_match_position_not_text);
	g_test_add_func ("/regex-search/replace-references", test_replace_references);
	g_test_add_func ("/regex-search/empty-match", test_empty_match);
	g_test_add_func ("/regex-search/empty-match-skip-at-start", test_empty_match_skip_at_start);

	return g_test_run ();
}
