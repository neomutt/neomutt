/**
 * @file
 * Test code for MailboxView update_tables() notifications
 *
 * @authors
 * Copyright (C) 2026 Google LLC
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
#include "config/lib.h"
#include "email/lib.h"
#include "core/lib.h"
#include "gui/lib.h"
#include "test_common.h"

static struct Email *make_test_email(int index)
{
  struct Email *e = email_new();
  e->index = index;
  e->env = mutt_env_new();
  e->body = mutt_body_new();
  e->vnum = index;
  e->msgno = index;
  return e;
}

static void setup_mview(struct Mailbox *m, struct MailboxView *mv)
{
  mv->mailbox = m;
  mv->notify = notify_new();
  notify_observer_add(m->notify, NT_MAILBOX, mview_mailbox_observer, mv);
}

static void teardown_mview(struct Mailbox *m, struct MailboxView *mv)
{
  notify_observer_remove(m->notify, mview_mailbox_observer, mv);
  notify_free(&mv->notify);
  mailbox_gc_run();
}

static void test_commit_evicts_and_clears(void)
{
  TEST_CASE("NT_MAILBOX_COMMIT evicts deleted/quasi_deleted and clears dirty flags");

  struct Mailbox *m = mailbox_new();
  m->type = MUTT_MBOX;

  struct Email *e_keep = make_test_email(0);
  e_keep->changed = true;
  e_keep->env->changed = MUTT_ENV_CHANGED_SUBJECT;

  struct Email *e_deleted = make_test_email(1);
  e_deleted->deleted = true;
  e_deleted->changed = true;

  struct Email *e_quasi = make_test_email(2);
  e_quasi->quasi_deleted = true;

  m->emails[0] = e_keep;
  m->emails[1] = e_deleted;
  m->emails[2] = e_quasi;
  m->msg_count = 3;
  m->msg_deleted = 1;
  m->changed = true;

  struct MailboxView mv = { 0 };
  setup_mview(m, &mv);

  mailbox_changed(m, NT_MAILBOX_COMMIT);

  TEST_CHECK_NUM_EQ(m->msg_count, 1);
  TEST_CHECK(m->emails[0] == e_keep);
  TEST_CHECK(m->emails[1] == NULL);
  TEST_CHECK(m->emails[2] == NULL);
  TEST_CHECK(e_keep->changed == false);
  TEST_CHECK(e_keep->env->changed == 0);
  TEST_CHECK(m->changed == false);
  TEST_CHECK_NUM_EQ(m->msg_deleted, 0);

  teardown_mview(m, &mv);
  mailbox_free(&m);
}

static void test_commit_maildir_trash(void)
{
  TEST_CASE("NT_MAILBOX_COMMIT preserves deleted emails for maildir with maildir_trash");

  const bool old_trash = cs_subset_bool(NeoMutt->sub, "maildir_trash");
  cs_subset_str_native_set(NeoMutt->sub, "maildir_trash", true, NULL);

  struct Mailbox *m = mailbox_new();
  m->type = MUTT_MAILDIR;

  struct Email *e_keep = make_test_email(0);
  e_keep->changed = true;

  struct Email *e_deleted = make_test_email(1);
  e_deleted->deleted = true;
  e_deleted->changed = true;

  struct Email *e_quasi = make_test_email(2);
  e_quasi->quasi_deleted = true;

  m->emails[0] = e_keep;
  m->emails[1] = e_deleted;
  m->emails[2] = e_quasi;
  m->msg_count = 3;
  m->msg_deleted = 1;
  m->changed = true;

  struct MailboxView mv = { 0 };
  setup_mview(m, &mv);

  mailbox_changed(m, NT_MAILBOX_COMMIT);

  TEST_CHECK_NUM_EQ(m->msg_count, 2);
  TEST_CHECK(m->emails[0] == e_keep);
  TEST_CHECK(m->emails[1] == e_deleted);
  TEST_CHECK(m->emails[2] == NULL);
  TEST_CHECK(e_keep->changed == false);
  TEST_CHECK(e_deleted->changed == false);
  TEST_CHECK(e_deleted->deleted == true);
  TEST_CHECK(m->changed == false);
  TEST_CHECK_NUM_EQ(m->msg_deleted, 1);

  teardown_mview(m, &mv);
  mailbox_free(&m);
  cs_subset_str_native_set(NeoMutt->sub, "maildir_trash", old_trash, NULL);
}

static void test_update_non_committing(void)
{
  TEST_CASE("NT_MAILBOX_UPDATE keeps deleted/dirty emails and evicts quasi_deleted/inactive");

  struct Mailbox *m = mailbox_new();
  m->type = MUTT_MBOX;

  struct Email *e_deleted = make_test_email(0);
  e_deleted->deleted = true;

  struct Email *e_quasi = make_test_email(1);
  e_quasi->quasi_deleted = true;

  struct Email *e_inactive = make_test_email(2);
  e_inactive->active = false;

  struct Email *e_dirty = make_test_email(3);
  e_dirty->changed = true;
  e_dirty->env->changed = MUTT_ENV_CHANGED_SUBJECT;

  m->emails[0] = e_deleted;
  m->emails[1] = e_quasi;
  m->emails[2] = e_inactive;
  m->emails[3] = e_dirty;
  m->msg_count = 4;
  m->changed = true;

  struct MailboxView mv = { 0 };
  setup_mview(m, &mv);

  mailbox_changed(m, NT_MAILBOX_UPDATE);

  TEST_CHECK_NUM_EQ(m->msg_count, 2);
  TEST_CHECK(m->emails[0] == e_deleted);
  TEST_CHECK(m->emails[1] == e_dirty);
  TEST_CHECK(m->emails[2] == NULL);
  TEST_CHECK(m->emails[3] == NULL);
  TEST_CHECK_NUM_EQ(m->vcount, 2);
  TEST_CHECK_NUM_EQ(m->v2r[0], 0);
  TEST_CHECK_NUM_EQ(m->v2r[1], 1);
  TEST_CHECK_NUM_EQ(e_deleted->msgno, 0);
  TEST_CHECK_NUM_EQ(e_deleted->vnum, 0);
  TEST_CHECK_NUM_EQ(e_dirty->msgno, 1);
  TEST_CHECK_NUM_EQ(e_dirty->vnum, 1);
  TEST_CHECK(e_deleted->deleted == true);
  TEST_CHECK(e_dirty->changed == true);
  TEST_CHECK(e_dirty->env->changed == MUTT_ENV_CHANGED_SUBJECT);
  TEST_CHECK_NUM_EQ(m->msg_deleted, 1);
  TEST_CHECK(m->changed == true);

  // When no surviving email is changed, m->changed is cleared
  e_dirty->changed = false;
  mailbox_changed(m, NT_MAILBOX_UPDATE);
  TEST_CHECK(m->changed == false);
  TEST_CHECK_NUM_EQ(m->msg_deleted, 1);

  teardown_mview(m, &mv);
  mailbox_free(&m);
}

void test_mview_update_tables(void)
{
  test_commit_evicts_and_clears();
  test_commit_maildir_trash();
  test_update_non_committing();
}
