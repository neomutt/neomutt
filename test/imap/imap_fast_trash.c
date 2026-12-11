/**
 * @file
 * Test code for imap_copy_messages() and imap_fast_trash()
 *
 * @authors
 * Copyright (C) 2026 NeoMutt Contributors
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
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "mutt/lib.h"
#include "config/lib.h"
#include "email/lib.h"
#include "core/lib.h"
#include "conn/lib.h"
#include "gui/module_data.h"
#include "gui/msgcont.h"
#include "gui/mutt_window.h"
#include "mutt.h"
#include "imap/lib.h"
#include "imap/adata.h"
#include "imap/edata.h"
#include "imap/mdata.h"
#include "imap/private.h"
#include "key/get.h"
#include "test_common.h"

struct FakeImapConn
{
  struct Buffer *sent;
  const char *resp;
  size_t resp_pos;
  size_t resp_len;
  const char *reconnect_resp;
  bool fail_write;
};

static struct ConfigDef TestImapVars[] = {
  // clang-format off
  { "confirm_create", DT_BOOL, true, 0, NULL },
  { NULL },
  // clang-format on
};

static struct Buffer *CapturedErrors = NULL;
static struct Buffer *CapturedMessages = NULL;
static int FlagSetCount = 0;
static struct Email *LastFlagEmails[8] = { 0 };
static int LastFlagTypes[8] = { 0 };
static bool LastFlagValues[8] = { false };

void mutt_set_flag(struct Mailbox *m, struct Email *e, enum MessageType flag,
                   bool bf, bool upd_mbox)
{
  if (FlagSetCount < 8)
  {
    LastFlagEmails[FlagSetCount] = e;
    LastFlagTypes[FlagSetCount] = flag;
    LastFlagValues[FlagSetCount] = bf;
  }
  if (flag == MUTT_DELETE)
    e->deleted = bf;
  else if (flag == MUTT_PURGE)
    e->purge = bf;
  FlagSetCount++;
}

static void reset_flag_capture(void)
{
  FlagSetCount = 0;
  memset(LastFlagEmails, 0, sizeof(LastFlagEmails));
  memset(LastFlagTypes, 0, sizeof(LastFlagTypes));
  memset(LastFlagValues, 0, sizeof(LastFlagValues));
}

static void append_log(struct Buffer *dst, const char *format, va_list ap)
{
  if (!dst)
    return;

  char buf[1024] = { 0 };
  vsnprintf(buf, sizeof(buf), format, ap);
  if (!buf_is_empty(dst))
    buf_addch(dst, '\n');
  buf_addstr(dst, buf);
}

static int capture_logger(time_t stamp, const char *file, int line, const char *function,
                          enum LogLevel level, const char *format, ...)
{
  va_list ap;
  va_start(ap, format);
  if (level == LL_ERROR)
    append_log(CapturedErrors, format, ap);
  else if (level == LL_MESSAGE)
    append_log(CapturedMessages, format, ap);
  va_end(ap);
  return 0;
}

static void start_log_capture(void)
{
  CapturedErrors = buf_pool_get();
  CapturedMessages = buf_pool_get();
  MuttLogger = capture_logger;
}

static void reset_log_capture(void)
{
  buf_reset(CapturedErrors);
  buf_reset(CapturedMessages);
}

static void stop_log_capture(void)
{
  MuttLogger = log_disp_terminal;
  buf_pool_release(&CapturedMessages);
  buf_pool_release(&CapturedErrors);
}

static int fake_conn_read(struct Connection *conn, char *buf, size_t count)
{
  struct FakeImapConn *fake = conn->sockdata;
  if (!fake || !fake->resp || (fake->resp_pos >= fake->resp_len))
    return -1;

  size_t avail = fake->resp_len - fake->resp_pos;
  size_t n = (avail < count) ? avail : count;
  memcpy(buf, fake->resp + fake->resp_pos, n);
  fake->resp_pos += n;
  return (int) n;
}

static int fake_conn_write(struct Connection *conn, const char *buf, size_t count)
{
  struct FakeImapConn *fake = conn->sockdata;
  if (!fake || !fake->sent || fake->fail_write)
    return -1;

  buf_addstr_n(fake->sent, buf, count);
  return (int) count;
}

static int fake_conn_poll(struct Connection *conn, time_t wait_secs)
{
  struct FakeImapConn *fake = conn->sockdata;
  if (!fake || !fake->resp || (fake->resp_pos >= fake->resp_len))
    return 0;

  return (int) (fake->resp_len - fake->resp_pos);
}

static void fake_conn_set_response(struct FakeImapConn *fake, const char *resp)
{
  fake->resp = resp;
  fake->resp_pos = 0;
  fake->resp_len = resp ? strlen(resp) : 0;
}

static int fake_conn_close(struct Connection *conn)
{
  return 0;
}

static int fake_conn_open(struct Connection *conn)
{
  struct FakeImapConn *fake = conn->sockdata;
  if (fake && fake->reconnect_resp)
  {
    fake_conn_set_response(fake, fake->reconnect_resp);
    fake->reconnect_resp = NULL;
    conn->fd = 1;
  }
  /* Returning -1 triggers imap_reopen_mailbox() on origin/main because
   * cmd_handle_fatal() has an inverted if (imap_login(adata)) check. */
  return -1;
}

static void setup_imap_mailbox(struct Account **out_a, struct Mailbox **out_m,
                               struct FakeImapConn *fake, const char *host,
                               const char *user, char delim, const char *resp)
{
  fake->sent = buf_pool_get();
  fake->fail_write = false;
  fake_conn_set_response(fake, resp);

  struct Account *a = account_new("imap", NeoMutt->sub);
  TEST_ASSERT(a != NULL);
  a->type = MUTT_IMAP;

  struct ImapAccountData *adata = imap_adata_new(a);
  TEST_ASSERT(adata != NULL);
  adata->state = IMAP_SELECTED;
  adata->delim = delim;
  adata->unicode = true;
  adata->seqid = 'a';
  adata->blen = 512;
  adata->buf = MUTT_MEM_CALLOC(adata->blen, char);

  struct Connection *conn = MUTT_MEM_CALLOC(1, struct Connection);
  conn->fd = 1;
  conn->account.type = MUTT_ACCT_TYPE_IMAP;
  conn->account.port = IMAP_SSL_PORT;
  conn->account.flags = MUTT_ACCT_SSL | MUTT_ACCT_USER;
  mutt_str_copy(conn->account.host, host, sizeof(conn->account.host));
  mutt_str_copy(conn->account.user, user, sizeof(conn->account.user));
  conn->sockdata = fake;
  conn->open = fake_conn_open;
  conn->read = fake_conn_read;
  conn->write = fake_conn_write;
  conn->poll = fake_conn_poll;
  conn->close = fake_conn_close;

  adata->conn = conn;
  a->adata = adata;
  a->adata_free = imap_adata_free;

  struct Mailbox *m = mailbox_new();
  TEST_ASSERT(m != NULL);
  m->type = MUTT_IMAP;
  buf_printf(&m->pathbuf, "imaps://%s@%s/INBOX", user, host);
  m->mdata = imap_mdata_new(adata, "INBOX");
  m->mdata_free = imap_mdata_free;
  account_mailbox_add(a, m);
  adata->mailbox = m;

  *out_a = a;
  *out_m = m;
}

static void teardown_imap_mailbox(struct Account **a, struct FakeImapConn *fake)
{
  account_free(a);
  if (fake && fake->sent)
    buf_pool_release(&fake->sent);
}

static struct Email *add_imap_email(struct Mailbox *m, unsigned int uid,
                                    int index, bool active, bool deleted,
                                    bool purge, bool changed, bool edata_deleted)
{
  TEST_ASSERT(m->msg_count < m->email_max);

  struct Email *e = email_new();
  struct ImapEmailData *edata = imap_edata_new();
  edata->uid = uid;
  edata->deleted = edata_deleted;

  e->edata = edata;
  e->edata_free = imap_edata_free;
  e->index = index;
  e->active = active;
  e->deleted = deleted;
  e->purge = purge;
  e->changed = changed;

  m->emails[m->msg_count++] = e;
  return e;
}

static void test_degenerate(void)
{
  TEST_CASE("invalid destinations and wrong mailbox type");

  start_log_capture();

  struct FakeImapConn fake = { 0 };
  struct Account *a = NULL;
  struct Mailbox *m = NULL;
  setup_imap_mailbox(&a, &m, &fake, "imap.gmail.com", "alice", '/', NULL);
  add_imap_email(m, 1, 0, true, true, false, false, false);

  reset_log_capture();
  TEST_CHECK_NUM_EQ(imap_fast_trash(m, "/tmp/local-trash"), -1);
  TEST_CHECK_STR_EQ(buf_string(CapturedErrors), "/tmp/local-trash is an invalid IMAP path");

  reset_log_capture();
  TEST_CHECK_NUM_EQ(imap_fast_trash(m, "pop://alice@pop.example.com/Trash"), -1);
  TEST_CHECK_STR_EQ(buf_string(CapturedErrors),
                    "pop://alice@pop.example.com/Trash is an invalid IMAP path");

  /* Passes imap_path_probe() but fails imap_parse_path() due to empty host */
  TEST_CHECK_NUM_EQ(imap_path_probe("imaps:///Trash", NULL), MUTT_IMAP);
  reset_log_capture();
  TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps:///Trash"), -1);
  TEST_CHECK_STR_EQ(buf_string(CapturedErrors), "imaps:///Trash is an invalid IMAP path");

  m->type = MUTT_MAILDIR;
  reset_log_capture();
  TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.gmail.com/Trash"), -1);
  m->type = MUTT_IMAP;

  TEST_CHECK_STR_EQ(buf_string(fake.sent), "");
  stop_log_capture();
  teardown_imap_mailbox(&a, &fake);
}

static void test_cross_account_fallback(void)
{
  TEST_CASE("cross-account destination falls back with 1");

  struct FakeImapConn fake = { 0 };
  struct Account *a = NULL;
  struct Mailbox *m = NULL;
  setup_imap_mailbox(&a, &m, &fake, "imap.gmail.com", "alice", '/', NULL);
  add_imap_email(m, 101, 0, true, true, false, false, false);

  /* Unopened remote server should return 1 (non-fatal fallback), not -1 */
  TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.other.com/Trash"), 1);
  /* Different user on the same host should also return 1 */
  TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://bob@imap.gmail.com/Trash"), 1);
  /* Different port should also return 1 */
  TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imap://alice@imap.gmail.com/Trash"), 1);

  TEST_CHECK_STR_EQ(buf_string(fake.sent), "");
  teardown_imap_mailbox(&a, &fake);
}

static void test_checkpoint_deleted_fallback(void)
{
  TEST_CASE("checkpoint-deleted message falls back with 1 before any I/O");

  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.gmail.com", "alice", '/', NULL);
    add_imap_email(m, 101, 0, true, true, false, false, true);

    TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.gmail.com/[Gmail]/Trash"), 1);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "");

    teardown_imap_mailbox(&a, &fake);
  }

  /* Email 0 has changed flags, email 1 is checkpoint-deleted: no UID STORE sent */
  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.gmail.com", "alice", '/', NULL);

    struct ImapMboxData *mdata = imap_mdata_get(m);
    m->rights = MUTT_ACL_SEEN;
    mutt_list_insert_tail(&mdata->flags, mutt_str_dup("\\Seen"));

    struct Email *e0 = add_imap_email(m, 100, 0, true, true, false, true, false);
    e0->read = true;
    add_imap_email(m, 101, 1, true, true, false, false, true);

    TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.gmail.com/[Gmail]/Trash"), 1);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "");

    teardown_imap_mailbox(&a, &fake);
  }
}

static void test_pending_expunge(void)
{
  TEST_CASE("pending-expunge messages succeed cleanly without copying");

  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.gmail.com", "alice", '/', NULL);

    /* Pending expunge (even with edata->deleted), inactive, and already-purged */
    add_imap_email(m, 10, INT_MAX, true, true, false, true, true);
    add_imap_email(m, 11, 1, false, true, false, false, false);
    add_imap_email(m, 12, 2, true, true, true, false, false);

    TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.gmail.com/[Gmail]/Trash"), 0);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "");

    teardown_imap_mailbox(&a, &fake);
  }

  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.gmail.com", "alice", '/',
                       "a0000 OK COPY completed\r\n");

    /* Expunged checkpoint-deleted email must be ignored while active email copies */
    add_imap_email(m, 10, INT_MAX, true, true, false, true, true);
    add_imap_email(m, 20, 1, true, true, false, false, false);

    TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.gmail.com/[Gmail]/Trash"), 0);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "a0000 UID COPY 20 \"[Gmail]/Trash\"\r\n");

    teardown_imap_mailbox(&a, &fake);
  }
}

static void test_server_error_aborts(void)
{
  TEST_CASE("same-server UID COPY failure and fatal write errors return -1");

  start_log_capture();

  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.gmail.com", "alice", '/',
                       "a0000 NO System Error (Failure)\r\n");
    add_imap_email(m, 42, 0, true, true, false, false, false);

    reset_log_capture();
    const int rc = imap_fast_trash(m, "imaps://alice@imap.gmail.com/[Gmail]/Trash");

    TEST_CHECK_NUM_EQ(rc, -1);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "a0000 UID COPY 42 \"[Gmail]/Trash\"\r\n");
    TEST_CHECK(strstr(buf_string(CapturedErrors), "imap_copy_messages") != NULL);
    TEST_CHECK(strstr(buf_string(CapturedErrors), "System Error (Failure)") != NULL);

    teardown_imap_mailbox(&a, &fake);
  }

  /* Write failure with empty adata->buf */
  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.gmail.com", "alice", '/', NULL);
    add_imap_email(m, 43, 0, true, true, false, false, false);

    TEST_CHECK(imap_adata_get(m)->buf != NULL);
    TEST_CHECK_STR_EQ(imap_adata_get(m)->buf, "");
    fake.fail_write = true;

    reset_log_capture();
    const int rc = imap_fast_trash(m, "imaps://alice@imap.gmail.com/[Gmail]/Trash");

    TEST_CHECK_NUM_EQ(rc, -1);
    TEST_CHECK(!buf_is_empty(CapturedErrors));

    teardown_imap_mailbox(&a, &fake);
  }

  /* Write failure after prior OK: must not clobber reconnect error with stale OK */
  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.gmail.com", "alice", '/',
                       "a0000 OK COPY completed\r\n");
    add_imap_email(m, 44, 0, true, true, false, false, false);

    TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.gmail.com/[Gmail]/Trash"), 0);
    TEST_CHECK(strstr(imap_adata_get(m)->buf, "OK COPY completed") != NULL);

    fake.fail_write = true;
    reset_log_capture();
    const int rc = imap_fast_trash(m, "imaps://alice@imap.gmail.com/[Gmail]/Trash");

    TEST_CHECK_NUM_EQ(rc, -1);
    TEST_CHECK(!buf_is_empty(CapturedErrors));
    TEST_CHECK(strstr(buf_string(CapturedErrors), "OK COPY completed") == NULL);

    teardown_imap_mailbox(&a, &fake);
  }

  /* Write failure after prior OK while recovering: emits fallback, not stale OK */
  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.gmail.com", "alice", '/',
                       "a0000 OK COPY completed\r\n");
    add_imap_email(m, 45, 0, true, true, false, false, false);

    TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.gmail.com/[Gmail]/Trash"), 0);
    TEST_CHECK(strstr(imap_adata_get(m)->buf, "OK COPY completed") != NULL);

    imap_adata_get(m)->recovering = true;
    fake.fail_write = true;
    reset_log_capture();
    const int rc = imap_fast_trash(m, "imaps://alice@imap.gmail.com/[Gmail]/Trash");

    TEST_CHECK_NUM_EQ(rc, -1);
    TEST_CHECK_STR_EQ(buf_string(CapturedErrors), "Unable to copy messages");

    teardown_imap_mailbox(&a, &fake);
  }

  /* Read failure followed by reconnect leaving IMAP_SELECTED and OK in adata->buf */
  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.gmail.com", "alice", '/', NULL);
    add_imap_email(m, 46, 0, true, true, false, false, false);

    fake.reconnect_resp = "* 0 EXISTS\r\n"
                          "* FLAGS (\\Seen)\r\n"
                          "a0000 OK [READ-WRITE] Select completed\r\n";

    reset_log_capture();
    const int rc = imap_fast_trash(m, "imaps://alice@imap.gmail.com/[Gmail]/Trash");

    TEST_CHECK_NUM_EQ(rc, -1);
    TEST_CHECK_NUM_EQ(imap_adata_get(m)->state, IMAP_SELECTED);
    TEST_CHECK(imap_code(imap_adata_get(m)->buf));
    TEST_CHECK_STR_EQ(buf_string(CapturedErrors), "Unable to copy messages");

    teardown_imap_mailbox(&a, &fake);
  }

  stop_log_capture();
}

static void test_sync_for_copy(void)
{
  TEST_CASE("flag sync before UID COPY");

  start_log_capture();

  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.example.com", "alice", '/', NULL);
    add_imap_email(m, 55, 0, true, true, false, true, false);

    /* Unselected mailbox with changed flags fails before network I/O */
    imap_adata_get(m)->mailbox = NULL;

    reset_log_capture();
    TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.example.com/Trash"), -1);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "");
    TEST_CHECK_STR_EQ(buf_string(CapturedErrors), "Unable to copy messages");

    teardown_imap_mailbox(&a, &fake);
  }

  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.example.com", "alice", '/', NULL);
    add_imap_email(m, 55, 0, true, true, false, false, false);

    /* Unselected mailbox without changed flags also fails before UID COPY */
    imap_adata_get(m)->mailbox = NULL;

    reset_log_capture();
    TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.example.com/Trash"), -1);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "");
    TEST_CHECK_STR_EQ(buf_string(CapturedErrors), "Unable to copy messages");

    teardown_imap_mailbox(&a, &fake);
  }

  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.example.com", "alice", '/',
                       "a0000 NO Store failed\r\n");

    struct ImapMboxData *mdata = imap_mdata_get(m);
    m->rights = MUTT_ACL_SEEN;
    mutt_list_insert_tail(&mdata->flags, mutt_str_dup("\\Seen"));

    struct Email *e = add_imap_email(m, 55, 0, true, true, false, true, false);
    e->read = true;

    reset_log_capture();
    struct GuiModuleData *gui_data = neomutt_get_module_data(NeoMutt, MODULE_ID_GUI);
    struct MuttWindow *saved_mc = gui_data ? gui_data->message_container : NULL;
    struct MuttWindow *mc = msgcont_new();
    mutt_push_macro_event('n', 0);
    TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.example.com/Trash"), -1);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "a0000 UID STORE 55 FLAGS.SILENT (\\Seen)\r\n");
    TEST_CHECK(!buf_is_empty(CapturedErrors));
    mutt_window_free(&mc);
    if (gui_data)
      gui_data->message_container = saved_mc;

    teardown_imap_mailbox(&a, &fake);
  }

  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.example.com", "alice", '/',
                       "a0000 OK STORE completed\r\na0001 OK COPY completed\r\n");

    struct ImapMboxData *mdata = imap_mdata_get(m);
    m->rights = MUTT_ACL_SEEN;
    mutt_list_insert_tail(&mdata->flags, mutt_str_dup("\\Seen"));

    struct Email *e = add_imap_email(m, 55, 0, true, true, false, true, false);
    e->read = true;

    TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.example.com/Trash"), 0);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "a0000 UID STORE 55 FLAGS.SILENT (\\Seen)\r\n"
                                             "a0001 UID COPY 55 \"Trash\"\r\n");

    teardown_imap_mailbox(&a, &fake);
  }

  stop_log_capture();
}

static void test_trycreate_and_paths(void)
{
  TEST_CASE("TRYCREATE handling, sorting, verbose output, and path encoding");

  if (!cs_get_elem(NeoMutt->sub->cs, "confirm_create"))
    TEST_CHECK(cs_register_variables(NeoMutt->sub->cs, TestImapVars));

  cs_str_native_set(NeoMutt->sub->cs, "confirm_create", false, NULL);
  start_log_capture();

  /* TRYCREATE -> CREATE OK -> UID COPY OK */
  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.gmail.com", "alice", '/',
                       "a0000 NO [TRYCREATE] No such mailbox\r\n"
                       "a0001 OK CREATE completed\r\n"
                       "a0002 OK COPY completed\r\n");
    add_imap_email(m, 77, 0, true, true, false, false, false);

    reset_log_capture();
    TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.gmail.com/[Gmail]/Trash"), 0);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "a0000 UID COPY 77 \"[Gmail]/Trash\"\r\n"
                                             "a0001 CREATE \"[Gmail]/Trash\"\r\n"
                                             "a0002 UID COPY 77 \"[Gmail]/Trash\"\r\n");

    teardown_imap_mailbox(&a, &fake);
  }

  /* TRYCREATE -> CREATE fails -> -1, no retry COPY, CREATE failed preserved */
  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.gmail.com", "alice", '/',
                       "a0000 NO [TRYCREATE] No such mailbox\r\n"
                       "a0001 NO Permission denied\r\n");
    add_imap_email(m, 77, 0, true, true, false, false, false);

    reset_log_capture();
    TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.gmail.com/[Gmail]/Trash"), -1);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "a0000 UID COPY 77 \"[Gmail]/Trash\"\r\n"
                                             "a0001 CREATE \"[Gmail]/Trash\"\r\n");
    TEST_CHECK(strstr(buf_string(CapturedErrors), "CREATE failed") != NULL);
    TEST_CHECK(strstr(buf_string(CapturedErrors), "imap_copy_messages") == NULL);

    teardown_imap_mailbox(&a, &fake);
  }

  /* Repeated TRYCREATE after CREATE succeeds -> -1, no second CREATE */
  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.gmail.com", "alice", '/',
                       "a0000 NO [TRYCREATE] No such mailbox\r\n"
                       "a0001 OK CREATE completed\r\n"
                       "a0002 NO [TRYCREATE] Still missing\r\n");
    add_imap_email(m, 77, 0, true, true, false, false, false);

    reset_log_capture();
    TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.gmail.com/[Gmail]/Trash"), -1);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "a0000 UID COPY 77 \"[Gmail]/Trash\"\r\n"
                                             "a0001 CREATE \"[Gmail]/Trash\"\r\n"
                                             "a0002 UID COPY 77 \"[Gmail]/Trash\"\r\n");
    TEST_CHECK(strstr(buf_string(CapturedErrors), "imap_copy_messages") != NULL);
    TEST_CHECK(strstr(buf_string(CapturedErrors), "Still missing") != NULL);

    teardown_imap_mailbox(&a, &fake);
  }

  /* Unsorted multi-UID range compression with m->verbose = true */
  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.gmail.com", "alice", '/',
                       "a0000 OK COPY completed\r\n");
    m->verbose = true;
    add_imap_email(m, 30, 0, true, true, false, false, false);
    add_imap_email(m, 10, 1, true, true, false, false, false);
    add_imap_email(m, 12, 2, true, true, false, false, false);
    add_imap_email(m, 11, 3, true, true, false, false, false);
    add_imap_email(m, 25, 4, true, true, false, false, false);

    reset_log_capture();
    TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.gmail.com/[Gmail]/Trash"), 0);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "a0000 UID COPY 10:12,25,30 \"[Gmail]/Trash\"\r\n");
    TEST_CHECK_STR_EQ(buf_string(CapturedMessages), "Copying 5 messages to [Gmail]/Trash...");

    teardown_imap_mailbox(&a, &fake);
  }

  /* Delimiter normalization and empty path -> INBOX */
  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.example.com", "alice", '.',
                       "a0000 OK COPY completed\r\n");
    add_imap_email(m, 88, 0, true, true, false, false, false);

    TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.example.com/Folder//Trash/"), 0);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "a0000 UID COPY 88 \"Folder.Trash\"\r\n");

    buf_reset(fake.sent);
    fake_conn_set_response(&fake, "a0001 OK COPY completed\r\n");
    TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.example.com/"), 0);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "a0001 UID COPY 88 \"INBOX\"\r\n");

    teardown_imap_mailbox(&a, &fake);
  }

  /* mUTF-7 encoding (unicode = false) and quote/backslash escaping */
  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.example.com", "alice", '/',
                       "a0000 OK COPY completed\r\n");
    imap_adata_get(m)->unicode = false;
    add_imap_email(m, 89, 0, true, true, false, false, false);

    TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.example.com/Trash & Caf\xC3\xA9"), 0);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "a0000 UID COPY 89 \"Trash &- Caf&AOk-\"\r\n");

    imap_adata_get(m)->unicode = true;
    buf_reset(fake.sent);
    fake_conn_set_response(&fake, "a0001 OK COPY completed\r\n");
    TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.example.com/Box%22A%5CB"), 0);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "a0001 UID COPY 89 \"Box\\\"A\\\\B\"\r\n");

    teardown_imap_mailbox(&a, &fake);
  }

  /* Queue failure during imap_exec_msg_set() and fatal read failure both return -1 */
  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.gmail.com", "alice", '/', NULL);
    add_imap_email(m, 91, 0, true, true, false, false, false);
    add_imap_email(m, 92, 1, true, true, false, false, false);

    struct ImapAccountData *adata = imap_adata_get(m);
    adata->recovering = true;
    adata->status = IMAP_FATAL;

    reset_log_capture();
    TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.gmail.com/[Gmail]/Trash"), -1);
    TEST_CHECK_STR_EQ(buf_string(CapturedErrors), "Unable to copy messages");

    teardown_imap_mailbox(&a, &fake);
  }

  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.gmail.com", "alice", '/', NULL);
    add_imap_email(m, 93, 0, true, true, false, false, false);

    imap_adata_get(m)->recovering = true;

    reset_log_capture();
    TEST_CHECK_NUM_EQ(imap_fast_trash(m, "imaps://alice@imap.gmail.com/[Gmail]/Trash"), -1);
    TEST_CHECK_STR_EQ(buf_string(CapturedErrors), "Unable to copy messages");

    teardown_imap_mailbox(&a, &fake);
  }

  stop_log_capture();
  cs_str_reset(NeoMutt->sub->cs, "confirm_create", NULL);
}

static void test_copy_messages_direct(void)
{
  TEST_CASE("imap_copy_messages() SAVE_COPY, SAVE_MOVE, pre-scan, and TRYCREATE cancel");

  if (!cs_get_elem(NeoMutt->sub->cs, "confirm_create"))
    TEST_CHECK(cs_register_variables(NeoMutt->sub->cs, TestImapVars));

  start_log_capture();

  /* Single-message SAVE_COPY does not set delete/purge flags */
  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.example.com", "alice", '/',
                       "a0000 OK COPY completed\r\n");
    struct Email *e = add_imap_email(m, 71, 0, true, false, false, false, false);

    struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
    ARRAY_ADD(&ea, e);

    reset_flag_capture();
    reset_log_capture();
    TEST_CHECK_NUM_EQ(imap_copy_messages(m, &ea, "imaps://alice@imap.example.com/Archive", SAVE_COPY),
                      0);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "a0000 UID COPY 71 \"Archive\"\r\n");
    TEST_CHECK_NUM_EQ(FlagSetCount, 0);

    ARRAY_FREE(&ea);
    teardown_imap_mailbox(&a, &fake);
  }

  /* Single-message SAVE_MOVE sets MUTT_DELETE and MUTT_PURGE */
  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.example.com", "alice", '/',
                       "a0000 OK COPY completed\r\n");
    struct Email *e = add_imap_email(m, 72, 0, true, false, false, false, false);

    struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
    ARRAY_ADD(&ea, e);

    reset_flag_capture();
    reset_log_capture();
    TEST_CHECK_NUM_EQ(imap_copy_messages(m, &ea, "imaps://alice@imap.example.com/Archive", SAVE_MOVE),
                      0);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "a0000 UID COPY 72 \"Archive\"\r\n");
    TEST_CHECK_NUM_EQ(FlagSetCount, 2);
    TEST_CHECK(LastFlagEmails[0] == e);
    TEST_CHECK_NUM_EQ(LastFlagTypes[0], MUTT_DELETE);
    TEST_CHECK(LastFlagValues[0]);
    TEST_CHECK(LastFlagEmails[1] == e);
    TEST_CHECK_NUM_EQ(LastFlagTypes[1], MUTT_PURGE);
    TEST_CHECK(LastFlagValues[1]);
    TEST_CHECK(e->deleted);
    TEST_CHECK(e->purge);

    ARRAY_FREE(&ea);
    teardown_imap_mailbox(&a, &fake);
  }

  /* Multi-message SAVE_MOVE skips pending-expunge INT_MAX in copy and cleanup */
  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.example.com", "alice", '/',
                       "a0000 OK COPY completed\r\n");
    struct Email *e_exp = add_imap_email(m, 73, INT_MAX, true, false, false, false, false);
    struct Email *e_act = add_imap_email(m, 74, 0, true, false, false, false, false);

    struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
    ARRAY_ADD(&ea, e_exp);
    ARRAY_ADD(&ea, e_act);

    reset_flag_capture();
    reset_log_capture();
    TEST_CHECK_NUM_EQ(imap_copy_messages(m, &ea, "imaps://alice@imap.example.com/Archive", SAVE_MOVE),
                      0);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "a0000 UID COPY 74 \"Archive\"\r\n");
    TEST_CHECK_NUM_EQ(FlagSetCount, 2);
    TEST_CHECK(LastFlagEmails[0] == e_act);
    TEST_CHECK_NUM_EQ(LastFlagTypes[0], MUTT_DELETE);
    TEST_CHECK(LastFlagValues[0]);
    TEST_CHECK(LastFlagEmails[1] == e_act);
    TEST_CHECK_NUM_EQ(LastFlagTypes[1], MUTT_PURGE);
    TEST_CHECK(LastFlagValues[1]);
    TEST_CHECK(e_act->deleted);
    TEST_CHECK(e_act->purge);
    TEST_CHECK(!e_exp->deleted);
    TEST_CHECK(!e_exp->purge);

    ARRAY_FREE(&ea);
    teardown_imap_mailbox(&a, &fake);
  }

  /* All pending-expunge messages in ea return 0 with no I/O or flag changes */
  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.example.com", "alice", '/', NULL);
    struct Email *e_exp = add_imap_email(m, 75, INT_MAX, true, false, false, false, false);

    struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
    ARRAY_ADD(&ea, e_exp);

    reset_flag_capture();
    reset_log_capture();
    TEST_CHECK_NUM_EQ(imap_copy_messages(m, &ea, "imaps://alice@imap.example.com/Archive", SAVE_MOVE),
                      0);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "");
    TEST_CHECK_NUM_EQ(FlagSetCount, 0);

    ARRAY_FREE(&ea);
    teardown_imap_mailbox(&a, &fake);
  }

  /* attach_del pre-scan returns 1 before sending UID STORE for earlier email */
  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.example.com", "alice", '/', NULL);

    struct ImapMboxData *mdata = imap_mdata_get(m);
    m->rights = MUTT_ACL_SEEN;
    mutt_list_insert_tail(&mdata->flags, mutt_str_dup("\\Seen"));

    struct Email *e0 = add_imap_email(m, 76, 0, true, false, false, true, false);
    e0->read = true;
    struct Email *e1 = add_imap_email(m, 77, 1, true, false, false, false, false);
    e1->attach_del = true;

    struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
    ARRAY_ADD(&ea, e0);
    ARRAY_ADD(&ea, e1);

    reset_log_capture();
    TEST_CHECK_NUM_EQ(imap_copy_messages(m, &ea, "imaps://alice@imap.example.com/Archive", SAVE_COPY),
                      1);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "");

    ARRAY_FREE(&ea);
    teardown_imap_mailbox(&a, &fake);
  }

  /* TRYCREATE declined by user returns -1 (not +1) and clears error */
  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.example.com", "alice", '/',
                       "a0000 NO [TRYCREATE] No such mailbox\r\n");
    struct Email *e = add_imap_email(m, 78, 0, true, false, false, false, false);

    struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
    ARRAY_ADD(&ea, e);

    cs_str_native_set(NeoMutt->sub->cs, "confirm_create", true, NULL);
    reset_log_capture();
    struct GuiModuleData *gui_data = neomutt_get_module_data(NeoMutt, MODULE_ID_GUI);
    struct MuttWindow *saved_mc = gui_data ? gui_data->message_container : NULL;
    struct MuttWindow *mc = msgcont_new();
    mutt_push_macro_event('n', 0);

    const int rc = imap_copy_messages(m, &ea, "imaps://alice@imap.example.com/NewBox", SAVE_COPY);
    TEST_CHECK_NUM_EQ(rc, -1);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "a0000 UID COPY 78 \"NewBox\"\r\n");
    TEST_CHECK_STR_EQ(buf_string(CapturedErrors), "");

    mutt_window_free(&mc);
    if (gui_data)
      gui_data->message_container = saved_mc;

    ARRAY_FREE(&ea);
    teardown_imap_mailbox(&a, &fake);
  }

  /* adata->mailbox == m with state < IMAP_SELECTED fails before UID COPY */
  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.example.com", "alice", '/', NULL);
    struct Email *e = add_imap_email(m, 79, 0, true, false, false, false, false);

    struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
    ARRAY_ADD(&ea, e);

    imap_adata_get(m)->state = IMAP_AUTHENTICATED;
    reset_log_capture();
    TEST_CHECK_NUM_EQ(imap_copy_messages(m, &ea, "imaps://alice@imap.example.com/Archive", SAVE_COPY),
                      -1);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "");
    TEST_CHECK_STR_EQ(buf_string(CapturedErrors), "Unable to copy messages");

    imap_adata_get(m)->state = IMAP_DISCONNECTED;
    reset_log_capture();
    TEST_CHECK_NUM_EQ(imap_copy_messages(m, &ea, "imaps://alice@imap.example.com/Archive", SAVE_COPY),
                      -1);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "");
    TEST_CHECK_STR_EQ(buf_string(CapturedErrors), "Unable to copy messages");

    ARRAY_FREE(&ea);
    teardown_imap_mailbox(&a, &fake);
  }

  /* Untagged * BYE during UID COPY while recovering returns -1 cleanly */
  {
    struct FakeImapConn fake = { 0 };
    struct Account *a = NULL;
    struct Mailbox *m = NULL;
    setup_imap_mailbox(&a, &m, &fake, "imap.example.com", "alice", '/',
                       "* BYE Server shutting down\r\n");
    struct Email *e = add_imap_email(m, 80, 0, true, false, false, false, false);

    struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
    ARRAY_ADD(&ea, e);

    imap_adata_get(m)->recovering = true;
    reset_log_capture();
    TEST_CHECK_NUM_EQ(imap_copy_messages(m, &ea, "imaps://alice@imap.example.com/Archive", SAVE_COPY),
                      -1);
    TEST_CHECK_STR_EQ(buf_string(fake.sent), "a0000 UID COPY 80 \"Archive\"\r\n");
    TEST_CHECK(strstr(buf_string(CapturedErrors), "Server shutting down") != NULL);
    TEST_CHECK(strstr(buf_string(CapturedErrors), "Unable to copy messages") != NULL);
    TEST_CHECK(strstr(buf_string(CapturedErrors), "imap_copy_messages") == NULL);

    ARRAY_FREE(&ea);
    teardown_imap_mailbox(&a, &fake);
  }

  stop_log_capture();
  cs_str_reset(NeoMutt->sub->cs, "confirm_create", NULL);
}

void test_imap_fast_trash(void)
{
  test_degenerate();
  test_cross_account_fallback();
  test_checkpoint_deleted_fallback();
  test_pending_expunge();
  test_server_error_aborts();
  test_sync_for_copy();
  test_trycreate_and_paths();
  test_copy_messages_direct();

  MuttLogger = log_disp_terminal;
}
