/*
 * Test the deletion marker of a multipart attachment and its descendants.
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#define TEST_NO_MAIN
#include "config.h"
#include "acutest.h"
#include "mutt/lib.h"
#include "email/lib.h"
#include "attach/lib.h"
#include "expando/lib.h"
#include "attach/functions.h"
#include "test_common.h"

static void check_deleted(struct Expando *exp, struct AttachPtr *ap, const char *expected)
{
  struct Buffer *buf = buf_pool_get();
  expando_render(exp, AttachRenderCallbacks, ap, MUTT_FORMAT_NONE, 20, buf);
  TEST_CHECK_STR_EQ(buf_string(buf), expected);
  buf_pool_release(&buf);
}

void test_attach_deleted(void)
{
  const struct ExpandoDefinition defs[] = {
    { "D", "deleted", ED_BODY, ED_BOD_DELETED, NULL },
    { NULL, NULL, 0, 0, NULL },
  };
  struct Buffer *err = buf_pool_get();
  struct Expando *exp = expando_parse("%D|%<D?yes&no>", defs, err);
  if (!TEST_CHECK(exp != NULL))
  {
    buf_pool_release(&err);
    return;
  }

  struct Email e = { 0 };
  struct Body leaf = { .type = TYPE_TEXT };
  struct Body nested = { .type = TYPE_MULTIPART, .parts = &leaf };
  struct Body sibling = { .type = TYPE_TEXT };
  struct Body group = { .type = TYPE_MULTIPART, .parts = &nested, .next = &sibling };
  struct Body root = { .type = TYPE_MULTIPART, .parts = &group };
  struct AttachCtx *actx = mutt_actx_new();
  mutt_generate_recvattach_list(actx, &e, &root, NULL, -1, 0, false);

  group.deleted = true;
  check_deleted(exp, group.aptr, "D|yes");
  check_deleted(exp, nested.aptr, "D|yes");
  check_deleted(exp, leaf.aptr, "D|yes");
  check_deleted(exp, sibling.aptr, " |no");
  TEST_CHECK(!leaf.deleted);

  group.deleted = false;
  check_deleted(exp, leaf.aptr, " |no");
  nested.deleted = true;
  check_deleted(exp, leaf.aptr, "D|yes");
  check_deleted(exp, sibling.aptr, " |no");

  TEST_CASE("Delete and undelete the entire selected subtree");
  struct AttachPtrArray selected = ARRAY_HEAD_INITIALIZER;
  ARRAY_ADD(&selected, group.aptr);
  int changed = 0;
  int blocked = 0;
  attach_apply_set_deleted(actx, &selected, true, &changed, &blocked);
  TEST_CHECK_NUM_EQ(changed, 1);
  TEST_CHECK_NUM_EQ(blocked, 0);
  TEST_CHECK(group.deleted && nested.deleted && leaf.deleted);
  TEST_CHECK(!sibling.deleted);

  ARRAY_FREE(&selected);
  ARRAY_ADD(&selected, leaf.aptr);
  attach_apply_set_deleted(actx, &selected, true, NULL, NULL);
  ARRAY_FREE(&selected);
  ARRAY_ADD(&selected, group.aptr);
  attach_apply_set_deleted(actx, &selected, false, NULL, NULL);
  TEST_CHECK(!group.deleted && !nested.deleted && !leaf.deleted);
  check_deleted(exp, leaf.aptr, " |no");

  TEST_CASE("Undeleting a subtree clears previously deleted descendants");
  leaf.deleted = true;
  sibling.deleted = true;
  attach_apply_set_deleted(actx, &selected, false, NULL, NULL);
  TEST_CHECK(!leaf.deleted);
  TEST_CHECK(sibling.deleted);

  TEST_CASE("Undeleting a child leaves an independent sibling deleted");
  nested.deleted = true;
  leaf.deleted = true;
  ARRAY_FREE(&selected);
  ARRAY_ADD(&selected, nested.aptr);
  attach_apply_set_deleted(actx, &selected, false, NULL, NULL);
  TEST_CHECK(!nested.deleted && !leaf.deleted);
  TEST_CHECK(sibling.deleted);

  TEST_CASE("A covered non-multipart child is not rejected");
  nested.aptr->parent_type = TYPE_MESSAGE;
  ARRAY_FREE(&selected);
  ARRAY_ADD(&selected, group.aptr);
  ARRAY_ADD(&selected, nested.aptr);
  attach_apply_set_deleted(actx, &selected, true, &changed, &blocked);
  TEST_CHECK_NUM_EQ(changed, 1);
  TEST_CHECK_NUM_EQ(blocked, 0);
  TEST_CHECK(group.deleted && nested.deleted && leaf.deleted);
  ARRAY_FREE(&selected);
  ARRAY_ADD(&selected, nested.aptr);
  attach_apply_set_deleted(actx, &selected, true, &changed, &blocked);
  TEST_CHECK_NUM_EQ(changed, 0);
  TEST_CHECK_NUM_EQ(blocked, 1);
  ARRAY_FREE(&selected);

  mutt_actx_free(&actx);
  expando_free(&exp);
  buf_pool_release(&err);
}
