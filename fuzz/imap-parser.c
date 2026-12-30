/**
 * @file
 * Fuzz the IMAP server-response parser
 *
 * Threat model: an IMAP server is untrusted.  Every line it sends --
 * untagged responses, capability lists, mailbox names in modified UTF-7,
 * FETCH envelopes, literals -- is attacker-controlled when the server (or
 * a man-in-the-middle) is hostile.  The entry point for those bytes is
 * imap_cmd_step(): it reads one response line through the connection and
 * dispatches untagged responses to cmd_handle_untagged(), which drives the
 * CAPABILITY/LIST/STATUS/FETCH/SEARCH/EXPUNGE parsers.
 *
 * The harness mounts a memory-backed Connection whose read callback serves
 * the fuzz input as the byte stream (the real read callback serves a
 * socket), then repeatedly calls imap_cmd_step() until the input is
 * exhausted or the parser reports a fatal error.  What counts as a real
 * bug: any memory-safety violation (ASan/UBSan) reached from server bytes,
 * plus hangs (per-line progress is bounded).
 *
 * Connection state chosen: IMAP_AUTHENTICATED with no selected mailbox --
 * the state in which a hostile server can push unsolicited untagged
 * responses.  Command queue slots are pre-initialised by imap_adata_new().
 * On exhaustion the mock read returns -1, so every input terminates
 * deterministically through cmd_handle_fatal().
 */

#include "config.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "mutt/lib.h"
#include "config/lib.h"
#include "core/lib.h"
#include "conn/connection.h"
#include "imap/lib.h"
#include "imap/adata.h"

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

static const uint8_t *FuzzData = NULL; ///< Fuzzer input
static size_t FuzzSize = 0;            ///< Total size of the fuzzer input
static size_t FuzzPos = 0;             ///< Read position in the fuzzer input

/**
 * mock_read - Serve the fuzz input as the connection byte stream
 * @param conn  Connection to a server (unused)
 * @param buf   Buffer to store the data
 * @param count Number of bytes to read
 * @retval >0 Success, number of bytes served
 * @retval -1 Simulated EOF, nothing left to serve
 *
 * Bytes are served in small chunks so the line reader sees several
 * partial reads, like a real socket.
 */
static int mock_read(struct Connection *conn, char *buf, size_t count)
{
  (void) conn;
  if (FuzzPos >= FuzzSize)
    return -1;

  size_t chunk = (count < 8) ? count : 8;
  if (chunk > (FuzzSize - FuzzPos))
    chunk = FuzzSize - FuzzPos;

  memcpy(buf, FuzzData + FuzzPos, chunk);
  FuzzPos += chunk;
  return (int) chunk;
}

/**
 * mock_close - Simulate closing the connection
 * @param conn Connection to a server
 * @retval 0 Success
 *
 * mutt_socket_readchar() closes the connection when the peer hits EOF
 * (socket.c:218-221), so the mock must provide a close callback too.
 */
static int mock_close(struct Connection *conn)
{
  conn->fd = -1;
  return 0;
}

/**
 * mock_write - Accept outbound bytes without a socket
 * @param conn  Connection to a server (unused)
 * @param buf   Buffer to write (unused)
 * @param count Number of bytes to write
 * @retval count Success
 */
static int mock_write(struct Connection *conn, const char *buf, size_t count)
{
  (void) conn;
  (void) buf;
  return (int) count;
}

/**
 * LLVMFuzzerTestOneInput - Fuzz the IMAP server-response parser
 * @param data Fuzz input
 * @param size Size of the fuzz input
 * @retval 0  Success
 * @retval -1 Input rejected (size limits)
 */
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  if (size < 2)
    return -1;
  if (size > 16384)
    return -1;

  MuttLogger = log_disp_null;

  NeoMutt = neomutt_new();
  char **tmp_env = mutt_mem_calloc_T(2, char *);
  neomutt_init(NeoMutt, tmp_env, Modules);
  FREE(&tmp_env);

  struct Connection conn = { 0 };
  conn.fd = 42; // non-negative: mutt_socket_readchar() requires it
  conn.read = mock_read;
  conn.write = mock_write;
  conn.close = mock_close;
  mutt_str_copy(conn.account.host, "fuzz.invalid", sizeof(conn.account.host));

  // imap_adata_new() registers observers on an Account and dereferences it,
  // so it needs a real Account object; build the minimal adata by hand
  // instead (zeroed command slots are IMAP_RES_OK, which keeps the tagged
  // completion loop a no-op), and use the official imap_adata_free() to
  // release whatever the parser allocated (buf, capstr, cmds).
  struct ImapAccountData *adata = mutt_mem_calloc_T(1, struct ImapAccountData);
  adata->cmdslots = 2;
  adata->cmds = mutt_mem_calloc_T(adata->cmdslots, struct ImapCommand);
  adata->conn = &conn;
  adata->state = IMAP_AUTHENTICATED;

  FuzzData = data;
  FuzzSize = size;
  FuzzPos = 0;

  // Bounded: each imap_cmd_step() consumes at least one line; when the
  // input is exhausted the mock read fails and adata->status goes fatal.
  for (int i = 0; i < 64; i++)
  {
    if (adata->status == IMAP_FATAL)
      break;
    imap_cmd_step(adata);
  }

  adata->conn = NULL;
  imap_adata_free((void **) &adata);

  neomutt_cleanup(NeoMutt);
  neomutt_free(&NeoMutt);
  return 0;
}
