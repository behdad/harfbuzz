/*
 * Copyright © 2018  Google, Inc.
 *
 *  This is part of HarfBuzz, a text shaping library.
 *
 * Permission is hereby granted, without written agreement and without
 * license or royalty fees, to use, copy, modify, and distribute this
 * software and its documentation for any purpose, provided that the
 * above copyright notice and the following two paragraphs appear in
 * all copies of this software.
 *
 * IN NO EVENT SHALL THE COPYRIGHT HOLDER BE LIABLE TO ANY PARTY FOR
 * DIRECT, INDIRECT, SPECIAL, INCIDENTAL, OR CONSEQUENTIAL DAMAGES
 * ARISING OUT OF THE USE OF THIS SOFTWARE AND ITS DOCUMENTATION, EVEN
 * IF THE COPYRIGHT HOLDER HAS BEEN ADVISED OF THE POSSIBILITY OF SUCH
 * DAMAGE.
 *
 * THE COPYRIGHT HOLDER SPECIFICALLY DISCLAIMS ANY WARRANTIES, INCLUDING,
 * BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND
 * FITNESS FOR A PARTICULAR PURPOSE.  THE SOFTWARE PROVIDED HEREUNDER IS
 * ON AN "AS IS" BASIS, AND THE COPYRIGHT HOLDER HAS NO OBLIGATION TO
 * PROVIDE MAINTENANCE, SUPPORT, UPDATES, ENHANCEMENTS, OR MODIFICATIONS.
 *
 * Google Author(s): Garret Rieger
 */

#include "hb-test.h"
#include "hb-subset-test.h"

static void
test_collect_unicodes_format4 (void)
{
  hb_face_t *face = hb_test_open_font_file ("fonts/Roboto-Regular.abc.format4.ttf");
  hb_set_t *codepoints = hb_set_create();
  hb_codepoint_t cp;

  hb_face_collect_unicodes (face, codepoints);

  cp = HB_SET_VALUE_INVALID;
  g_assert_true (hb_set_next (codepoints, &cp));
  g_assert_cmpuint (0x61, ==, cp);
  g_assert_true (hb_set_next (codepoints, &cp));
  g_assert_cmpuint (0x62, ==, cp);
  g_assert_true (hb_set_next (codepoints, &cp));
  g_assert_cmpuint (0x63, ==, cp);
  g_assert_true (!hb_set_next (codepoints, &cp));

  hb_set_destroy (codepoints);
  hb_face_destroy (face);
}

static void
test_collect_unicodes_format4_with_range_offsets_and_deltas (void)
{
  const char cmap_data[44] = {
    0, 0, 0, 1,		      /* cmap header */
    0, 0, 0, 3, 0, 0, 0, 12,  /* encoding records */
    /* cmap 4 */
    0, 4,          /* format */
    0, 44,          /* length */
    0, 0,          /* lang */
    0, 2,          /* segcountx2 */
    0, 0,          /* search range */
    0, 0,          /* entry selector */
    0, 0,          /* range shift */
    0, 73,         /* end code [0] */
    0, 0,          /* pad */
    0, 70,         /* start code [0] */
    0, 5,          /* id delta [0] */
    0, 2,          /* id range offset [0] */
    0, 8,          /* glyph id u70 */
    0, 5,          /* glyph id u71 */
    0, 0,          /* glyph id u72 */
    0, 12,          /* glyph id u73 */
  };

  hb_blob_t* cmap = hb_blob_create(cmap_data, 44, HB_MEMORY_MODE_READONLY, 0, 0);
  hb_face_t* face = hb_face_builder_create();
  hb_face_builder_add_table(face, HB_TAG('c', 'm', 'a', 'p'), cmap);
  hb_blob_destroy(cmap);

  hb_set_t *codepoints = hb_set_create();
  hb_map_t *mapping = hb_map_create();
  hb_codepoint_t cp;

  hb_face_collect_unicodes (face, codepoints);

  cp = HB_SET_VALUE_INVALID;
  g_assert_true (hb_set_next (codepoints, &cp));
  g_assert_cmpuint (70, ==, cp);
  g_assert_true (hb_set_next (codepoints, &cp));
  g_assert_cmpuint (71, ==, cp);
  g_assert_true (hb_set_next (codepoints, &cp));
  g_assert_cmpuint (73, ==, cp);
  g_assert_false (hb_set_next (codepoints, &cp));

  hb_set_clear(codepoints);
  hb_face_collect_nominal_glyph_mapping(face, mapping, codepoints);

  g_assert_cmpuint (hb_map_get(mapping, 70), ==, 8 + 5);
  g_assert_cmpuint (hb_map_get(mapping, 71), ==, 5 + 5);
  g_assert_false (hb_map_has(mapping, 72));
  g_assert_cmpuint (hb_map_get(mapping, 73), ==, 12 + 5);

  hb_map_destroy(mapping);
  hb_set_destroy (codepoints);
  hb_face_destroy (face);
}

static void
test_collect_unicodes_format4_overlapping_segments (void)
{
  /* Segments overlap and one lies entirely inside an earlier one; each
   * codepoint must be collected once, from the first segment covering it. */
  const char cmap_data[60] = {
    0, 0, 0, 1,		      /* cmap header */
    0, 0, 0, 3, 0, 0, 0, 12,  /* encoding records */
    /* cmap 4 */
    0, 4,          /* format */
    0, 48,         /* length */
    0, 0,          /* lang */
    0, 8,          /* segcountx2 */
    0, 0,          /* search range */
    0, 0,          /* entry selector */
    0, 0,          /* range shift */
    0, 0x45,       /* end code [0] */
    0, 0x47,       /* end code [1] */
    0, 0x47,       /* end code [2] */
    -1, -1,        /* end code [3] */
    0, 0,          /* pad */
    0, 0x41,       /* start code [0] */
    0, 0x43,       /* start code [1] */
    0, 0x40,       /* start code [2] */
    -1, -1,        /* start code [3] */
    0, 0,          /* id delta [0] */
    1, 0,          /* id delta [1] */
    2, 0,          /* id delta [2] */
    0, 1,          /* id delta [3] */
    0, 0,          /* id range offset [0] */
    0, 0,          /* id range offset [1] */
    0, 0,          /* id range offset [2] */
    0, 0,          /* id range offset [3] */
  };

  hb_blob_t* cmap = hb_blob_create(cmap_data, 60, HB_MEMORY_MODE_READONLY, 0, 0);
  hb_face_t* face = hb_face_builder_create();
  hb_face_builder_add_table(face, HB_TAG('c', 'm', 'a', 'p'), cmap);
  hb_blob_destroy(cmap);

  hb_set_t *codepoints = hb_set_create();
  hb_map_t *mapping = hb_map_create();
  hb_codepoint_t cp;

  hb_face_collect_unicodes (face, codepoints);

  g_assert_cmpuint (hb_set_get_population (codepoints), ==, 7);
  g_assert_cmpuint (hb_set_get_min (codepoints), ==, 0x41);
  g_assert_cmpuint (hb_set_get_max (codepoints), ==, 0x47);

  hb_set_clear(codepoints);
  hb_face_collect_nominal_glyph_mapping(face, mapping, codepoints);

  g_assert_cmpuint (hb_set_get_population (codepoints), ==, 7);
  g_assert_cmpuint (hb_map_get_population (mapping), ==, 7);
  for (cp = 0x41; cp <= 0x45; cp++)
    g_assert_cmpuint (hb_map_get(mapping, cp), ==, cp);
  g_assert_cmpuint (hb_map_get(mapping, 0x46), ==, 0x146);
  g_assert_cmpuint (hb_map_get(mapping, 0x47), ==, 0x147);

  hb_map_destroy(mapping);
  hb_set_destroy (codepoints);
  hb_face_destroy (face);
}

static void
test_collect_unicodes_format12_notdef (void)
{
  hb_face_t *face = hb_test_open_font_file ("fonts/cmunrm.otf");
  hb_set_t *codepoints = hb_set_create();
  hb_codepoint_t cp;

  hb_face_collect_unicodes (face, codepoints);

  cp = HB_SET_VALUE_INVALID;
  g_assert_true (hb_set_next (codepoints, &cp));
  g_assert_cmpuint (0x20, ==, cp);
  g_assert_true (hb_set_next (codepoints, &cp));
  g_assert_cmpuint (0x21, ==, cp);
  g_assert_true (hb_set_next (codepoints, &cp));
  g_assert_cmpuint (0x22, ==, cp);

  hb_set_destroy (codepoints);
  hb_face_destroy (face);
}

static void
test_collect_unicodes_format12 (void)
{
  hb_face_t *face = hb_test_open_font_file ("fonts/Roboto-Regular.abc.format12.ttf");
  hb_set_t *codepoints = hb_set_create();
  hb_codepoint_t cp;

  hb_face_collect_unicodes (face, codepoints);

  cp = HB_SET_VALUE_INVALID;
  g_assert_true (hb_set_next (codepoints, &cp));
  g_assert_cmpuint (0x61, ==, cp);
  g_assert_true (hb_set_next (codepoints, &cp));
  g_assert_cmpuint (0x62, ==, cp);
  g_assert_true (hb_set_next (codepoints, &cp));
  g_assert_cmpuint (0x63, ==, cp);
  g_assert_true (!hb_set_next (codepoints, &cp));

  hb_set_destroy (codepoints);
  hb_face_destroy (face);
}

static hb_face_t *
face_with_long_segmented_cmap (unsigned format, unsigned num_glyphs)
{
  /* One (3,10) cmap subtable with a single group U+0041..U+0045 -> glyph 1. */
  const char data[40] = {
    0, 0, 0, 1,                 /* cmap header */
    0, 3, 0, 10, 0, 0, 0, 12,   /* encoding record */
    0, (char) format,           /* format */
    0, 0,                       /* reserved */
    0, 0, 0, 28,                /* length */
    0, 0, 0, 0,                 /* language */
    0, 0, 0, 1,                 /* num groups */
    0, 0, 0, 0x41,              /* start char code */
    0, 0, 0, 0x45,              /* end char code */
    0, 0, 0, 1,                 /* glyph id */
  };

  const char maxp[6] = { 0, 0, 0x50, 0, 0, (char) num_glyphs }; /* maxp 0.5 */

  hb_face_t *face = hb_face_builder_create ();
  hb_blob_t *blob = hb_blob_create (data, sizeof (data), HB_MEMORY_MODE_DUPLICATE, 0, 0);
  hb_face_builder_add_table (face, HB_TAG ('c','m','a','p'), blob);
  hb_blob_destroy (blob);
  blob = hb_blob_create (maxp, sizeof (maxp), HB_MEMORY_MODE_DUPLICATE, 0, 0);
  hb_face_builder_add_table (face, HB_TAG ('m','a','x','p'), blob);
  hb_blob_destroy (blob);
  return face;
}

static void
test_collect_unicodes_format12_clamped (void)
{
  /* Glyph ids 1..5 with only 3 glyphs: only U+0041 (gid 1) and U+0042 (gid 2) are valid. */
  hb_face_t *face = face_with_long_segmented_cmap (12, 3);
  hb_set_t *codepoints = hb_set_create ();
  hb_map_t *mapping = hb_map_create ();

  hb_face_collect_unicodes (face, codepoints);
  g_assert_cmpuint (hb_set_get_population (codepoints), ==, 2);
  g_assert_true (hb_set_has (codepoints, 0x41));
  g_assert_true (hb_set_has (codepoints, 0x42));

  hb_set_clear (codepoints);
  hb_face_collect_nominal_glyph_mapping (face, mapping, codepoints);
  g_assert_cmpuint (hb_set_get_population (codepoints), ==, 2);
  g_assert_cmpuint (hb_map_get_population (mapping), ==, 2);
  g_assert_cmpuint (hb_map_get (mapping, 0x41), ==, 1);
  g_assert_cmpuint (hb_map_get (mapping, 0x42), ==, 2);

  hb_map_destroy (mapping);
  hb_set_destroy (codepoints);
  hb_face_destroy (face);
}

static void
test_collect_unicodes_format13 (void)
{
  /* Format 13 maps every code point of the group to glyph 1, which exists. */
  hb_face_t *face = face_with_long_segmented_cmap (13, 2);
  hb_set_t *codepoints = hb_set_create ();
  hb_map_t *mapping = hb_map_create ();

  hb_face_collect_unicodes (face, codepoints);
  g_assert_cmpuint (hb_set_get_population (codepoints), ==, 5);
  g_assert_cmpuint (hb_set_get_min (codepoints), ==, 0x41);
  g_assert_cmpuint (hb_set_get_max (codepoints), ==, 0x45);

  hb_set_clear (codepoints);
  hb_face_collect_nominal_glyph_mapping (face, mapping, codepoints);
  g_assert_cmpuint (hb_set_get_population (codepoints), ==, 5);
  g_assert_cmpuint (hb_map_get_population (mapping), ==, 5);
  for (hb_codepoint_t u = 0x41; u <= 0x45; u++)
    g_assert_cmpuint (hb_map_get (mapping, u), ==, 1);

  hb_map_destroy (mapping);
  hb_set_destroy (codepoints);
  hb_face_destroy (face);
}

static void
put_u32_be (unsigned char *p, uint32_t v)
{
  p[0] = (unsigned char) (v >> 24);
  p[1] = (unsigned char) (v >> 16);
  p[2] = (unsigned char) (v >> 8);
  p[3] = (unsigned char) v;
}

static hb_face_t *
face_with_long_segmented_groups (unsigned format,
				 unsigned num_glyphs,
				 const uint32_t (*groups)[3],
				 unsigned num_groups)
{
  unsigned subtable_len = 16 + 12 * num_groups;
  unsigned total_len = 12 + subtable_len;
  unsigned char *data = (unsigned char *) g_malloc0 (total_len);
  data[3] = 1;                  /* numTables = 1 */
  data[5] = 3;                  /* platformID = 3 */
  data[7] = 10;                 /* encodingID = 10 */
  put_u32_be (data + 8, 12);    /* subtable offset = 12 */
  data[13] = (unsigned char) format;
  put_u32_be (data + 16, subtable_len);
  put_u32_be (data + 24, num_groups);
  for (unsigned i = 0; i < num_groups; i++)
  {
    unsigned char *g = data + 28 + 12 * i;
    put_u32_be (g + 0, groups[i][0]);
    put_u32_be (g + 4, groups[i][1]);
    put_u32_be (g + 8, groups[i][2]);
  }

  unsigned char maxp[6] = {
    0, 0, 0x50, 0,
    (unsigned char) (num_glyphs >> 8),
    (unsigned char) (num_glyphs & 0xFF),
  };

  hb_face_t *face = hb_face_builder_create ();
  hb_blob_t *blob = hb_blob_create ((const char *) data, total_len, HB_MEMORY_MODE_DUPLICATE, 0, 0);
  hb_face_builder_add_table (face, HB_TAG ('c','m','a','p'), blob);
  hb_blob_destroy (blob);
  g_free (data);
  blob = hb_blob_create ((const char *) maxp, sizeof (maxp), HB_MEMORY_MODE_DUPLICATE, 0, 0);
  hb_face_builder_add_table (face, HB_TAG ('m','a','x','p'), blob);
  hb_blob_destroy (blob);
  return face;
}

static void
test_collect_unicodes_long_segmented_overlapping (void)
{
  /* Format 12: glyph-0 trimming, overlap, clamping, disorder, and U+10FFFF cap. */
  const uint32_t f12_groups[][3] = {
    { 0x20, 0x29, 0 },            /* U+0021..=U+0029 */
    { 0x25, 0x30, 1 },            /* U+002A..=U+0030 */
    { 0x50, 0x90, 60 },           /* U+0050..=U+0053 (num_glyphs = 64) */
    { 0x10, 0x60, 1 },            /* disordered/behind next */
    { 0x10FFF0, 0xFFFFFFFFu, 1 }, /* U+10FFF0..=U+10FFFF */
  };
  hb_face_t *face = face_with_long_segmented_groups (12, 64, f12_groups, 5);
  hb_set_t *codepoints = hb_set_create ();
  hb_face_collect_unicodes (face, codepoints);
  hb_codepoint_t first = HB_SET_VALUE_INVALID, last = HB_SET_VALUE_INVALID;
  g_assert_true (hb_set_next_range (codepoints, &first, &last));
  g_assert_cmpuint (first, ==, 0x21);
  g_assert_cmpuint (last, ==, 0x30);
  g_assert_true (hb_set_next_range (codepoints, &first, &last));
  g_assert_cmpuint (first, ==, 0x50);
  g_assert_cmpuint (last, ==, 0x53);
  g_assert_true (hb_set_next_range (codepoints, &first, &last));
  g_assert_cmpuint (first, ==, 0x10FFF0);
  g_assert_cmpuint (last, ==, 0x10FFFF);
  g_assert_false (hb_set_next_range (codepoints, &first, &last));
  hb_set_destroy (codepoints);
  hb_face_destroy (face);

  /* Format 13: repeated full-Unicode groups stop after the first. */
  uint32_t (*f13_groups)[3] = (uint32_t (*)[3]) g_malloc (1000 * sizeof (*f13_groups));
  for (unsigned i = 0; i < 1000; i++)
  {
    f13_groups[i][0] = 0;
    f13_groups[i][1] = 0x10FFFF;
    f13_groups[i][2] = 1;
  }
  face = face_with_long_segmented_groups (13, 2, (const uint32_t (*)[3]) f13_groups, 1000);
  g_free (f13_groups);
  codepoints = hb_set_create ();
  hb_face_collect_unicodes (face, codepoints);
  g_assert_cmpuint (hb_set_get_population (codepoints), ==, 0x110000);
  hb_set_destroy (codepoints);
  hb_face_destroy (face);
}

static void
test_collect_unicodes (void)
{
  hb_face_t *face = hb_test_open_font_file ("fonts/Roboto-Regular.abc.ttf");
  hb_set_t *codepoints = hb_set_create();
  hb_set_t *codepoints2 = hb_set_create();
  hb_map_t *mapping = hb_map_create();
  hb_codepoint_t cp;

  hb_face_collect_unicodes (face, codepoints);
  hb_face_collect_nominal_glyph_mapping (face, mapping, codepoints2);

  g_assert_true (hb_set_is_equal (codepoints, codepoints2));
  g_assert_cmpuint (hb_set_get_population (codepoints), ==, 3);
  g_assert_cmpuint (hb_map_get_population (mapping), ==, 3);

  cp = HB_SET_VALUE_INVALID;
  g_assert_true (hb_set_next (codepoints, &cp));
  g_assert_true (hb_map_has (mapping, cp));
  g_assert_cmpuint (0x61, ==, cp);
  g_assert_true (hb_set_next (codepoints, &cp));
  g_assert_true (hb_map_has (mapping, cp));
  g_assert_cmpuint (0x62, ==, cp);
  g_assert_true (hb_set_next (codepoints, &cp));
  g_assert_true (hb_map_has (mapping, cp));
  g_assert_cmpuint (0x63, ==, cp);
  g_assert_true (!hb_set_next (codepoints, &cp));

  hb_set_destroy (codepoints);
  hb_set_destroy (codepoints2);
  hb_map_destroy (mapping);
  hb_face_destroy (face);
}

int
main (int argc, char **argv)
{
  hb_test_init (&argc, &argv);

  hb_test_add (test_collect_unicodes);
  hb_test_add (test_collect_unicodes_format4);
  hb_test_add (test_collect_unicodes_format12);
  hb_test_add (test_collect_unicodes_format12_notdef);
  hb_test_add (test_collect_unicodes_format12_clamped);
  hb_test_add (test_collect_unicodes_format13);
  hb_test_add (test_collect_unicodes_long_segmented_overlapping);
  hb_test_add (test_collect_unicodes_format4_with_range_offsets_and_deltas);
  hb_test_add (test_collect_unicodes_format4_overlapping_segments);

  return hb_test_run();
}
