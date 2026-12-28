/**
 * @file
 * Test code for attachment selection helpers
 *
 * @authors
 * Copyright (C) 2026 Richard Russon <rich@flatcap.org>
 *
 * @copyright
 * This program is free software: you can redistribute it and/or modify it under
 * the terms of the GNU General Public License as published by the Free Software
 * Foundation, either version 2 of the License, or (at your option) any later
 * version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE.  See the GNU General Public License for more
 * details.
 *
 * You should have received a copy of the GNU General Public License along with
 * this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#define TEST_NO_MAIN
#include "config.h"
#include "acutest.h"
#include <stdbool.h>
#include <stddef.h>
#include "mutt/lib.h"
#include "email/lib.h"
#include "attach/lib.h"
#include "menu/lib.h"
#include "attach/functions.h"
#include "test_common.h"

static void check_attach_selection(struct AttachPtrArray *aa,
                                   struct AttachPtr *expected[], size_t expected_len)
{
  TEST_CHECK_NUM_EQ(ARRAY_SIZE(aa), expected_len);

  for (size_t i = 0; i < expected_len; i++)
  {
    TEST_CHECK(*ARRAY_GET(aa, i) == expected[i]);
  }
}

static void check_body_selection(struct BodyArray *ba, struct Body *expected[], size_t expected_len)
{
  TEST_CHECK_NUM_EQ(ARRAY_SIZE(ba), expected_len);

  for (size_t i = 0; i < expected_len; i++)
  {
    TEST_CHECK(*ARRAY_GET(ba, i) == expected[i]);
  }
}

void test_aa_add_selection(void)
{
  // int aa_add_selection(struct AttachPtrArray *aa, struct AttachCtx *actx,
  //                      struct Menu *menu, bool use_tagged, int count);

  struct Body b1 = { 0 };
  struct Body b2 = { 0 };
  struct Body b3 = { 0 };
  struct Body b4 = { 0 };
  struct AttachPtr a1 = { .body = &b1 };
  struct AttachPtr a2 = { .body = &b2 };
  struct AttachPtr a3 = { .body = &b3 };
  struct AttachPtr a4 = { .body = &b4 };
  struct AttachPtr *idx[] = { &a1, &a2, &a3, &a4 };
  short v2r[] = { 2, 0, 3, 1 };
  struct AttachCtx actx = {
    .idx = idx,
    .idxlen = 4,
    .v2r = v2r,
    .vcount = 4,
  };
  struct Menu menu = { .current = 1 };

  {
    struct AttachPtrArray aa = ARRAY_HEAD_INITIALIZER;
    struct AttachPtr *expected[] = { &a1 };
    TEST_CHECK_NUM_EQ(aa_add_selection(&aa, &actx, &menu, false, 0), 1);
    check_attach_selection(&aa, expected, sizeof(expected) / sizeof(expected[0]));
    ARRAY_FREE(&aa);
  }

  {
    struct AttachPtrArray aa = ARRAY_HEAD_INITIALIZER;
    struct AttachPtr *expected[] = { &a1 };
    TEST_CHECK_NUM_EQ(aa_add_selection(&aa, &actx, &menu, false, 1), 1);
    check_attach_selection(&aa, expected, sizeof(expected) / sizeof(expected[0]));
    ARRAY_FREE(&aa);
  }

  {
    struct AttachPtrArray aa = ARRAY_HEAD_INITIALIZER;
    struct AttachPtr *expected[] = { &a1, &a4, &a2 };
    TEST_CHECK_NUM_EQ(aa_add_selection(&aa, &actx, &menu, false, 3), 3);
    check_attach_selection(&aa, expected, sizeof(expected) / sizeof(expected[0]));
    ARRAY_FREE(&aa);
  }

  {
    struct AttachPtrArray aa = ARRAY_HEAD_INITIALIZER;
    struct AttachPtr *expected[] = { &a1, &a4, &a2 };
    TEST_CHECK_NUM_EQ(aa_add_selection(&aa, &actx, &menu, false, 99), 3);
    check_attach_selection(&aa, expected, sizeof(expected) / sizeof(expected[0]));
    ARRAY_FREE(&aa);
  }

  {
    struct AttachPtrArray aa = ARRAY_HEAD_INITIALIZER;
    b2.tagged = true;
    b4.tagged = true;
    menu.current = 0;

    struct AttachPtr *expected[] = { &a2, &a4 };
    TEST_CHECK_NUM_EQ(aa_add_selection(&aa, &actx, &menu, true, 99), 2);
    check_attach_selection(&aa, expected, sizeof(expected) / sizeof(expected[0]));

    b2.tagged = false;
    b4.tagged = false;
    ARRAY_FREE(&aa);
  }
}

void test_attach_resolve_index(void)
{
  struct Body bodies[6] = { 0 };
  struct AttachPtr a = { .body = &bodies[0], .level = 1, .parent_type = TYPE_MULTIPART };
  struct AttachPtr b = { .body = &bodies[1], .level = 2, .parent = &a, .parent_type = TYPE_MULTIPART };
  struct AttachPtr c = { .body = &bodies[2], .level = 2, .parent = &a, .parent_type = TYPE_MULTIPART };
  struct AttachPtr d = { .body = &bodies[3], .level = 3, .parent = &c, .parent_type = TYPE_MULTIPART };
  struct AttachPtr e = { .body = &bodies[4], .level = 1, .parent_type = TYPE_MULTIPART };
  struct AttachPtr f = { .body = &bodies[5], .level = 1, .parent_type = TYPE_MULTIPART };
  struct AttachPtr *idx[] = { &a, &b, &c, &d, &e, &f };
  short expanded[] = { 0, 1, 2, 3, 4, 5 };
  short collapsed[] = { 0, 4, 5 };
  struct AttachCtx actx = { .idx = idx, .idxlen = 6, .v2r = expanded, .vcount = 6 };
  struct Menu menu = { .current = 0 };
  struct AttachPtrArray selected = ARRAY_HEAD_INITIALIZER;

  TEST_CASE("Expanded subtree is skipped on delete and undelete");
  aa_add_selection(&selected, &actx, &menu, false, 1);
  TEST_CHECK_NUM_EQ(attach_resolve_index(&actx, &selected, 0, 1, true), 4);
  TEST_CHECK_NUM_EQ(attach_resolve_index(&actx, &selected, 0, 1, false), 4);
  TEST_CHECK_NUM_EQ(attach_resolve_index(&actx, &selected, 0, 0, true), 4);
  actx.vcount = 4;
  TEST_CHECK_NUM_EQ(attach_resolve_index(&actx, &selected, 0, 1, true), 0);
  actx.vcount = 6;
  ARRAY_FREE(&selected);

  TEST_CASE("Repeat count includes selected ancestors and descendants");
  aa_add_selection(&selected, &actx, &menu, false, 2);
  TEST_CHECK_NUM_EQ(attach_resolve_index(&actx, &selected, 0, 2, true), 4);
  ARRAY_FREE(&selected);
  menu.current = 1;
  aa_add_selection(&selected, &actx, &menu, false, 2);
  TEST_CHECK_NUM_EQ(attach_resolve_index(&actx, &selected, 1, 2, false), 4);
  ARRAY_FREE(&selected);

  TEST_CASE("Collapsed descendants do not count as visible entries");
  a.collapsed = true;
  actx.v2r = collapsed;
  actx.vcount = 3;
  menu.current = 0;
  aa_add_selection(&selected, &actx, &menu, false, 1);
  TEST_CHECK_NUM_EQ(attach_resolve_index(&actx, &selected, 0, 1, true), 1);
  ARRAY_FREE(&selected);
  aa_add_selection(&selected, &actx, &menu, false, 2);
  TEST_CHECK_NUM_EQ(attach_resolve_index(&actx, &selected, 0, 2, false), 2);
  ARRAY_FREE(&selected);

  TEST_CASE("No following item leaves the cursor in place");
  menu.current = 2;
  aa_add_selection(&selected, &actx, &menu, false, 1);
  TEST_CHECK_NUM_EQ(attach_resolve_index(&actx, &selected, 2, 1, true), 2);
  ARRAY_FREE(&selected);

  TEST_CASE("A rejected selection does not cause its descendants to be skipped");
  a.collapsed = false;
  actx.v2r = expanded;
  actx.vcount = 6;
  a.parent_type = TYPE_MESSAGE;
  menu.current = 0;
  aa_add_selection(&selected, &actx, &menu, false, 2);
  TEST_CHECK_NUM_EQ(attach_resolve_index(&actx, &selected, 0, 2, true), 2);
  ARRAY_FREE(&selected);
}

void test_ba_add_selection(void)
{
  // int ba_add_selection(struct BodyArray *ba, struct AttachCtx *actx,
  //                      struct Menu *menu, bool use_tagged, int count);

  struct Body b1 = { 0 };
  struct Body b2 = { 0 };
  struct Body b3 = { 0 };
  struct AttachPtr a1 = { .body = &b1 };
  struct AttachPtr a2 = { .body = &b2 };
  struct AttachPtr a3 = { .body = &b3 };
  struct AttachPtr *idx[] = { &a1, &a2, &a3 };
  short v2r[] = { 1, 2, 0 };
  struct AttachCtx actx = {
    .idx = idx,
    .idxlen = 3,
    .v2r = v2r,
    .vcount = 3,
  };
  struct Menu menu = { .current = 1 };

  struct BodyArray ba = ARRAY_HEAD_INITIALIZER;
  struct Body *expected[] = { &b3, &b1 };
  TEST_CHECK_NUM_EQ(ba_add_selection(&ba, &actx, &menu, false, 2), 2);
  check_body_selection(&ba, expected, sizeof(expected) / sizeof(expected[0]));
  ARRAY_FREE(&ba);
}
