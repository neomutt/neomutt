/**
 * @file
 * Fuzz the Maildir and MH mailbox directory parsers
 *
 * Threat model: maildir and MH mailboxes are directories written by the
 * mail delivery system, so their file names, flag suffixes, .mh_sequences
 * control file and message contents are attacker-influenceable (a hostile
 * or compromised delivery path).  The entry point is the real mx open
 * path: mx_mbox_open() -> maildir_mbox_open()/mh_mbox_open() -> the dir
 * scanners, which parse file names for flags, .mh_sequences ranges, and
 * then each message through mutt_parse_part().
 *
 * The harness turns the fuzz input into a directory tree: the first byte
 * picks Maildir vs MH; the rest is NUL-separated records.  For Maildir,
 * records become messages in new/ (plain names) and cur/ (":2,FLAGS"
 * suffixes derived from the record bytes); for MH, the first record
 * becomes .mh_sequences and the rest become numbered message files.  The
 * tree is then opened through the real mx path and every message body is
 * parsed.  What counts as a real bug: any memory-safety violation
 * (ASan/UBSan) reached from attacker-controlled mailbox contents.
 */

#include "config.h"
#include <limits.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include "mutt/lib.h"
#include "config/lib.h"
#include "email/lib.h"
#include "core/config_cache.h"
#include "core/lib.h"
#include "mutt.h"
#include "mx.h"

bool StartupComplete = true;

// clang-format off
extern const struct Module ModuleMain;
extern const struct Module ModuleAddress;  extern const struct Module ModuleAlias;    extern const struct Module ModuleAttach;   extern const struct Module ModuleAutocrypt;
extern const struct Module ModuleBcache;   extern const struct Module ModuleBrowser;  extern const struct Module ModuleColor;    extern const struct Module ModuleCommands;
extern const struct Module ModuleComplete; extern const struct Module ModuleCompmbox; extern const struct Module ModuleCompose;  extern const struct Module ModuleCompress;
extern const struct Module ModuleConfig;   extern const struct Module ModuleConn;     extern const struct Module ModuleConvert;  extern const struct Module ModuleCore;
extern const struct Module ModuleEditor;   extern const struct Module ModuleEmail;    extern const struct Module ModuleEnvelope; extern const struct Module ModuleExpando;
extern const struct Module ModuleGui;      extern const struct Module ModuleHcache;   extern const struct Module ModuleHelpbar;  extern const struct Module ModuleHistory;
extern const struct Module ModuleHooks;    extern const struct Module ModuleImap;     extern const struct Module ModuleIndex;    extern const struct Module ModuleKey;
extern const struct Module ModuleLua;      extern const struct Module ModuleMaildir;  extern const struct Module ModuleMbox;     extern const struct Module ModuleMenu;
extern const struct Module ModuleMh;       extern const struct Module ModuleMutt;     extern const struct Module ModuleNcrypt;   extern const struct Module ModuleNntp;
extern const struct Module ModuleNotmuch;  extern const struct Module ModulePager;    extern const struct Module ModuleParse;    extern const struct Module ModulePattern;
extern const struct Module ModulePop;      extern const struct Module ModulePostpone; extern const struct Module ModuleProgress; extern const struct Module ModuleQuestion;
extern const struct Module ModuleSend;     extern const struct Module ModuleSidebar;  extern const struct Module ModuleStore;
// clang-format on

static const struct Module *Modules[] = {
  // clang-format off
  &ModuleMain,     &ModuleGui,
  &ModuleAddress,  &ModuleAlias,    &ModuleAttach,   &ModuleBcache,   &ModuleBrowser,
  &ModuleColor,    &ModuleCommands, &ModuleComplete, &ModuleCompmbox, &ModuleCompose,
  &ModuleConfig,   &ModuleConn,     &ModuleConvert,  &ModuleCore,     &ModuleEditor,
  &ModuleEmail,    &ModuleEnvelope, &ModuleExpando,  &ModuleHelpbar,  &ModuleHistory,
  &ModuleHooks,    &ModuleImap,     &ModuleIndex,    &ModuleKey,      &ModuleMaildir,
  &ModuleMbox,     &ModuleMenu,     &ModuleMh,       &ModuleMutt,     &ModuleNcrypt,
  &ModuleNntp,     &ModulePager,    &ModuleParse,    &ModulePattern,  &ModulePop,
  &ModulePostpone, &ModuleProgress, &ModuleQuestion, &ModuleSend,     &ModuleSidebar,
// clang-format on
#ifdef USE_AUTOCRYPT
  &ModuleAutocrypt,
#endif
#ifdef USE_HCACHE_COMPRESSION
  &ModuleCompress,
#endif
#ifdef USE_HCACHE
  &ModuleHcache,
#endif
#ifdef USE_LUA
  &ModuleLua,
#endif
#ifdef USE_NOTMUCH
  &ModuleNotmuch,
#endif
#ifdef USE_HCACHE
  &ModuleStore,
#endif
  NULL,
};

#define MAX_MSGS 32

/**
 * write_file - Write a buffer to a file under the mailbox tree
 * @param dir   Directory (already created)
 * @param name  File name
 * @param data  Buffer to write
 * @param len   Length of the buffer
 * @retval true Success
 */
static bool write_file(const char *dir, const char *name, const uint8_t *data, size_t len)
{
  char path[PATH_MAX] = { 0 };
  snprintf(path, sizeof(path), "%s/%s", dir, name);
  FILE *fp = fopen(path, "wb");
  if (!fp)
    return false;
  fwrite(data, 1, len, fp);
  fclose(fp);
  return true;
}

/**
 * LLVMFuzzerTestOneInput - Fuzz the Maildir/MH directory parsers
 * @param data Fuzz input
 * @param size Size of the fuzz input
 * @retval 0  Success
 * @retval -1 Input rejected (size limits)
 */
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  if (size < 8)
    return -1;
  if (size > 32768)
    return -1;

  const char *tmpdir = getenv("TMPDIR");
  if (!tmpdir || !*tmpdir)
    tmpdir = "/tmp";

  char base_dir[PATH_MAX - 256] = { 0 };

  int len = snprintf(base_dir, sizeof(base_dir), "%s/mutt-fuzz-md-XXXXXX", tmpdir);
  if ((len < 0) || ((size_t) len >= sizeof(base_dir)))
    return -1;

  if (!mkdtemp(base_dir))
    return -1;

  MuttLogger = log_disp_null;

  NeoMutt = neomutt_new();
  char **tmp_env = mutt_mem_calloc_T(2, char *);
  neomutt_init(NeoMutt, tmp_env, Modules);
  FREE(&tmp_env);

  // The config cache (core/config_cache.c) snapshots $maildir_field_delimiter
  // on its first cc_* call, which module init can trigger before the maildir
  // module registers its config -- leaving the cached value NULL.  Production
  // refreshes it through rc-file sets; do the equivalent here so the
  // NT_CONFIG observer fills the cache.
  bool startup = StartupComplete;
  StartupComplete = false;
  cs_subset_str_string_set(NeoMutt->sub, "maildir_field_delimiter", ":", NULL);
  StartupComplete = startup;

  enum MailboxType type = (data[0] & 1) ? MUTT_MAILDIR : MUTT_MH;
  const uint8_t *p = data + 1;
  size_t remain = size - 1;

  // Split the input into NUL-separated records and lay out the tree.
  if (type == MUTT_MAILDIR)
  {
    char sub[PATH_MAX] = { 0 };
    static const char *const subdirs[3] = { "tmp", "new", "cur" };
    for (int i = 0; i < 3; i++)
    {
      snprintf(sub, sizeof(sub), "%s/%s", base_dir, subdirs[i]);
      mkdir(sub, 0777);
    }
  }

  int msg = 0;
  while ((remain > 0) && (msg < MAX_MSGS))
  {
    const uint8_t *rec = p;
    size_t rec_len = 0;
    while ((rec_len < remain) && (p[rec_len] != 0))
      rec_len++;

    if (rec_len > 0)
    {
      char name[256] = { 0 };
      if (type == MUTT_MAILDIR)
      {
        if (msg & 1)
        {
          // cur/: name carries a flag suffix derived from the record
          static const char flags[] = "FRsrST";
          char fs[7] = { 0 };
          for (int k = 0; (k < 6) && ((rec[0] >> k) & 1); k++)
            fs[k] = flags[k];
          snprintf(name, sizeof(name), "cur/%d.mutt.fuzz:2,%s", msg, fs);
        }
        else
        {
          snprintf(name, sizeof(name), "new/%d.mutt.fuzz", msg);
        }
        write_file(base_dir, name, rec, rec_len);
      }
      else if (msg == 0)
      {
        // MH: first record becomes the .mh_sequences control file
        write_file(base_dir, ".mh_sequences", rec, rec_len);
      }
      else
      {
        snprintf(name, sizeof(name), "%d", msg);
        write_file(base_dir, name, rec, rec_len);
      }
      msg++;
    }

    p += rec_len + 1;
    remain -= rec_len + (remain > rec_len ? 1 : 0);
  }

  // Open the tree through the real mx path and parse every message body.
  struct Mailbox *m = mailbox_new();
  buf_addstr(&m->pathbuf, base_dir);
  m->type = type;
  m->mx_ops = mx_get_ops(m->type);

  if (mx_mbox_open(m, MUTT_QUIET | MUTT_NOSORT | MUTT_PEEK))
  {
    for (int i = 0; i < m->msg_count; i++)
    {
      struct Email *e = m->emails[i];
      if (!e)
        continue;
      struct Message *msgp = mx_msg_open(m, e);
      if (!msgp)
        continue;
      mutt_parse_part(msgp->fp, e->body);
      mx_msg_close(m, &msgp);
    }
    mx_mbox_close(m);
  }
  mailbox_free(&m);

  mutt_file_rmtree(base_dir);

  neomutt_cleanup(NeoMutt);
  neomutt_free(&NeoMutt);
  // The global config cache (core/config_cache.c) holds pointers into the
  // NeoMutt instance's config storage; free them before the next iteration
  // re-creates the instance, or the cached value dangles.
  config_cache_cleanup();
  return 0;
}
