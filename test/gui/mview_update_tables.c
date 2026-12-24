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
#include "index/lib.h"
#include "index/shared_data.h"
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
  mv->msg_in_pager = -1;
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

struct DeleteObsData
{
  struct Mailbox *m;
  struct Email *kept[3];
  int delete_count;
  int kept_delete_count;
  bool all_finalized;
};

static int delete_notify_observer(struct NotifyCallback *nc)
{
  if ((nc->event_type != NT_EMAIL) || (nc->event_subtype != NT_EMAIL_DELETE))
    return 0;

  struct DeleteObsData *obs = nc->global_data;
  struct EventEmail *ev_e = nc->event_data;

  obs->delete_count++;
  for (int i = 0; i < countof(obs->kept); i++)
  {
    if (ev_e->emails[0] == obs->kept[i])
      obs->kept_delete_count++;
  }

  if ((obs->m->msg_count != 3) || (obs->m->vcount != 3) ||
      (obs->m->emails[0] != obs->kept[0]) ||
      (obs->m->emails[1] != obs->kept[1]) || (obs->m->emails[2] != obs->kept[2]))
  {
    obs->all_finalized = false;
  }
  for (int i = 3; i < 15; i++)
  {
    if (obs->m->emails[i] != NULL)
      obs->all_finalized = false;
  }
  return 0;
}

static void test_email_delete_post_compaction_and_gc(void)
{
  TEST_CASE("NT_EMAIL_DELETE fires post-compaction (>10 evicted) and once across GC");

  struct Mailbox *m = mailbox_new();
  m->type = MUTT_MBOX;

  struct Email *emails[15] = { 0 };
  for (int i = 0; i < countof(emails); i++)
  {
    emails[i] = make_test_email(i);
    if ((i != 0) && (i != 7) && (i != 14))
      emails[i]->deleted = true;
    m->emails[i] = emails[i];
  }
  m->msg_count = countof(emails);

  struct DeleteObsData obs = {
    .m = m,
    .kept = { emails[0], emails[7], emails[14] },
    .all_finalized = true,
  };
  for (int i = 0; i < countof(emails); i++)
    notify_observer_add(emails[i]->notify, NT_EMAIL, delete_notify_observer, &obs);

  struct MailboxView mv = { 0 };
  setup_mview(m, &mv);

  mailbox_changed(m, NT_MAILBOX_COMMIT);

  TEST_CHECK_NUM_EQ(obs.delete_count, 12);
  TEST_CHECK_NUM_EQ(obs.kept_delete_count, 0);
  TEST_CHECK(obs.all_finalized);

  // Deferred freeing via mailbox_gc_run() must not re-emit NT_EMAIL_DELETE
  mailbox_gc_run();
  TEST_CHECK_NUM_EQ(obs.delete_count, 12);

  for (int i = 0; i < countof(obs.kept); i++)
    notify_observer_remove(obs.kept[i]->notify, delete_notify_observer, &obs);

  teardown_mview(m, &mv);
  mailbox_free(&m);
}

struct SharedObsData
{
  int index_email_count;
  int email_delete_count;
};

static int shared_notify_observer(struct NotifyCallback *nc)
{
  struct SharedObsData *obs = nc->global_data;
  if ((nc->event_type == NT_INDEX) && (nc->event_subtype & NT_INDEX_EMAIL))
    obs->index_email_count++;
  else if ((nc->event_type == NT_EMAIL) && (nc->event_subtype == NT_EMAIL_DELETE))
    obs->email_delete_count++;
  return 0;
}

static void test_shared_data_detaches_on_eviction(void)
{
  TEST_CASE("IndexSharedData detaches on eviction and rejects sequence 0 match");

  struct Mailbox *m = mailbox_new();
  m->type = MUTT_MBOX;

  struct Email *e_cur = make_test_email(0);
  e_cur->sequence = 1;
  struct Email *e_other = make_test_email(1);
  e_other->sequence = 0;

  m->emails[0] = e_cur;
  m->emails[1] = e_other;
  m->msg_count = 2;

  struct MailboxView mv = { 0 };
  setup_mview(m, &mv);

  struct IndexSharedData *shared = index_shared_data_new();
  index_shared_data_set_mview(shared, &mv);
  index_shared_data_set_email(shared, e_cur);
  TEST_CHECK(index_shared_data_is_cur_email(shared, e_cur));
  TEST_CHECK(!index_shared_data_is_cur_email(shared, e_other));

  struct SharedObsData obs = { 0 };
  notify_observer_add(shared->notify, NT_ALL, shared_notify_observer, &obs);

  e_cur->deleted = true;
  mailbox_changed(m, NT_MAILBOX_COMMIT);

  // Detached immediately before mailbox_gc_run()
  TEST_CHECK(shared->email == NULL);
  TEST_CHECK_NUM_EQ(shared->email_seq, 0);
  TEST_CHECK_NUM_EQ(obs.index_email_count, 1);
  TEST_CHECK_NUM_EQ(obs.email_delete_count, 1);
  TEST_CHECK(!index_shared_data_is_cur_email(shared, e_other));
  TEST_CHECK(!index_shared_data_is_cur_email(shared, NULL));

  notify_observer_remove(shared->notify, shared_notify_observer, &obs);
  index_shared_data_free(NULL, (void **) &shared);
  teardown_mview(m, &mv);
  mailbox_free(&m);
}

void test_mview_update_tables(void)
{
  test_commit_evicts_and_clears();
  test_commit_maildir_trash();
  test_update_non_committing();
  test_email_delete_post_compaction_and_gc();
  test_shared_data_detaches_on_eviction();
}
