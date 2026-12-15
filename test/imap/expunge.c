/**
 * @file
 * Test code for IMAP expunge and email deletion notifications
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
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include "mutt/lib.h"
#include "email/lib.h"
#include "core/lib.h"
#include "conn/lib.h"
#include "gui/lib.h"
#include "bcache/lib.h"
#include "imap/lib.h"
#include "imap/adata.h"
#include "imap/edata.h"
#include "imap/mdata.h"
#include "imap/msn.h"
#include "imap/private.h"
#include "test_common.h"

static struct Email *add_imap_email(struct Mailbox *m, struct ImapMboxData *mdata,
                                    int slot, unsigned int uid, unsigned int msn)
{
  struct Email *e = email_new();
  e->index = slot;
  e->msgno = slot;
  e->vnum = slot;
  e->env = mutt_env_new();
  e->body = mutt_body_new();

  struct ImapEmailData *edata = imap_edata_new();
  edata->uid = uid;
  edata->msn = msn;
  e->edata = edata;
  e->edata_free = imap_edata_free;

  m->emails[slot] = e;
  mutt_hash_int_insert(mdata->uid_hash, uid, e);
  if (msn > 0)
    imap_msn_set(&mdata->msn, msn - 1, e);
  return e;
}

static void setup_imap_mailbox(struct Account **out_a, struct Mailbox **out_m,
                               struct ImapAccountData **out_adata,
                               struct ImapMboxData **out_mdata)
{
  struct Account *a = account_new(NULL, NeoMutt->sub);
  a->type = MUTT_IMAP;
  struct ImapAccountData *adata = mutt_mem_calloc_T(1, struct ImapAccountData);
  adata->conn = mutt_mem_calloc_T(1, struct Connection);
  adata->delim = '/';
  a->adata = adata;
  a->adata_free = NULL;

  struct Mailbox *m = mailbox_new();
  m->type = MUTT_IMAP;
  m->account = a;
  adata->mailbox = m;

  struct ImapMboxData *mdata = mutt_mem_calloc_T(1, struct ImapMboxData);
  mdata->name = mutt_str_dup("INBOX");
  mdata->uid_hash = mutt_hash_int_new(16, MUTT_HASH_NONE);
  imap_msn_reserve(&mdata->msn, 8);
  m->mdata = mdata;
  m->mdata_free = NULL;

  *out_a = a;
  *out_m = m;
  *out_adata = adata;
  *out_mdata = mdata;
}

static void teardown_imap_mailbox(struct Account **a, struct Mailbox **m,
                                  struct ImapAccountData **adata,
                                  struct ImapMboxData **mdata)
{
  mailbox_gc_run();
  mailbox_free(m);
  mutt_bcache_close(&(*mdata)->bcache);
  mutt_hash_free(&(*mdata)->uid_hash);
  imap_msn_free(&(*mdata)->msn);
  FREE(&(*mdata)->name);
  FREE(mdata);
  FREE(&(*adata)->conn);
  FREE(adata);
  account_free(a);
}

static void test_expunge_preserves_local_state(void)
{
  TEST_CASE("imap_expunge_mailbox() keeps locally deleted and modified emails");

  struct Account *a = NULL;
  struct Mailbox *m = NULL;
  struct ImapAccountData *adata = NULL;
  struct ImapMboxData *mdata = NULL;
  setup_imap_mailbox(&a, &m, &adata, &mdata);

  struct Email *e_expunged = add_imap_email(m, mdata, 0, 100, 1);
  // Mirror cmd_parse_expunge(): mark index = INT_MAX and clear MSN slot
  e_expunged->index = INT_MAX;
  imap_msn_remove(&mdata->msn, 0);
  imap_edata_get(e_expunged)->msn = 0;

  struct Email *e_deleted = add_imap_email(m, mdata, 1, 200, 2);
  e_deleted->deleted = true;
  e_deleted->changed = true;

  struct Email *e_modified = add_imap_email(m, mdata, 2, 300, 3);
  e_modified->changed = true;
  e_modified->env->changed = MUTT_ENV_CHANGED_SUBJECT;

  // Expunged email whose edata was already freed (NULL edata guard)
  struct Email *e_null_edata = email_new();
  e_null_edata->index = INT_MAX;
  e_null_edata->msgno = 3;
  e_null_edata->vnum = 3;
  e_null_edata->env = mutt_env_new();
  e_null_edata->body = mutt_body_new();
  m->emails[3] = e_null_edata;

  // Quasi-deleted IMAP email with live edata evicted via update_tables() ->
  // imap_notify_delete_email()
  struct Email *e_quasi = add_imap_email(m, mdata, 4, 400, 4);
  e_quasi->quasi_deleted = true;

  m->msg_count = 5;

  struct MailboxView mv = { 0 };
  mv.mailbox = m;
  mv.notify = notify_new();
  notify_observer_add(m->notify, NT_MAILBOX, mview_mailbox_observer, &mv);

  imap_expunge_mailbox(m, false);

  TEST_CHECK_NUM_EQ(m->msg_count, 2);
  TEST_CHECK(m->emails[0] == e_deleted);
  TEST_CHECK(m->emails[1] == e_modified);
  TEST_CHECK(m->emails[2] == NULL);
  TEST_CHECK(m->emails[3] == NULL);
  TEST_CHECK(m->emails[4] == NULL);

  TEST_CHECK_NUM_EQ(m->msg_deleted, 1);
  TEST_CHECK(m->changed == true);
  TEST_CHECK(e_deleted->deleted == true);
  TEST_CHECK(e_deleted->changed == true);
  TEST_CHECK(e_modified->changed == true);
  TEST_CHECK(e_modified->env->changed == MUTT_ENV_CHANGED_SUBJECT);

  TEST_CHECK(mutt_hash_int_find(mdata->uid_hash, 100) == NULL);
  TEST_CHECK(mutt_hash_int_find(mdata->uid_hash, 200) == e_deleted);
  TEST_CHECK(mutt_hash_int_find(mdata->uid_hash, 300) == e_modified);
  TEST_CHECK(mutt_hash_int_find(mdata->uid_hash, 400) == NULL);

  TEST_CHECK(imap_msn_get(&mdata->msn, 0) == NULL);
  TEST_CHECK(imap_msn_get(&mdata->msn, 1) == e_deleted);
  TEST_CHECK(imap_msn_get(&mdata->msn, 2) == e_modified);
  TEST_CHECK(imap_msn_get(&mdata->msn, 3) == NULL);

  notify_observer_remove(m->notify, mview_mailbox_observer, &mv);
  notify_free(&mv.notify);
  teardown_imap_mailbox(&a, &m, &adata, &mdata);
}

static void test_notify_delete_email_cleanup(void)
{
  TEST_CASE("imap_notify_delete_email() removes uid_hash/msn and guards msn==0");

  struct Account *a = NULL;
  struct Mailbox *m = NULL;
  struct ImapAccountData *adata = NULL;
  struct ImapMboxData *mdata = NULL;
  setup_imap_mailbox(&a, &m, &adata, &mdata);

  struct Email *e_with_msn = add_imap_email(m, mdata, 0, 10, 1);
  struct Email *e_zero_msn = add_imap_email(m, mdata, 1, 20, 0);
  struct Email *e_owner = add_imap_email(m, mdata, 2, 30, 3);
  struct Email *e_stale_msn = add_imap_email(m, mdata, 3, 40, 0);
  // Point e_stale_msn at slot 2 (owned by e_owner)
  imap_edata_get(e_stale_msn)->msn = 3;
  m->msg_count = 4;

  imap_notify_delete_email(m, e_with_msn);
  TEST_CHECK(mutt_hash_int_find(mdata->uid_hash, 10) == NULL);
  TEST_CHECK(imap_msn_get(&mdata->msn, 0) == NULL);
  TEST_CHECK_NUM_EQ(imap_edata_get(e_with_msn)->msn, 0);

  imap_notify_delete_email(m, e_zero_msn);
  TEST_CHECK(mutt_hash_int_find(mdata->uid_hash, 20) == NULL);
  TEST_CHECK_NUM_EQ(imap_edata_get(e_zero_msn)->msn, 0);

  // Stale MSN must not clear another email's slot, but still clears edata->msn
  imap_notify_delete_email(m, e_stale_msn);
  TEST_CHECK(mutt_hash_int_find(mdata->uid_hash, 40) == NULL);
  TEST_CHECK(imap_msn_get(&mdata->msn, 2) == e_owner);
  TEST_CHECK_NUM_EQ(imap_edata_get(e_stale_msn)->msn, 0);

  // NULL uid_hash is handled safely
  struct HashTable *saved_uid_hash = mdata->uid_hash;
  mdata->uid_hash = NULL;
  imap_notify_delete_email(m, e_owner);
  TEST_CHECK(imap_msn_get(&mdata->msn, 2) == NULL);
  TEST_CHECK_NUM_EQ(imap_edata_get(e_owner)->msn, 0);
  mdata->uid_hash = saved_uid_hash;

  teardown_imap_mailbox(&a, &m, &adata, &mdata);
}

void test_imap_expunge(void)
{
  test_expunge_preserves_local_state();
  test_notify_delete_email_cleanup();
}
