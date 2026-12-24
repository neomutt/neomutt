/**
 * @file
 * Fuzz the URL parser
 *
 * Threat model: URLs arrive from untrusted sources -- mailto: links inside
 * emails, account paths parsed from remote-provided strings, notmuch://
 * and imap:// paths built from configuration and from server data.  The
 * entry point is url_parse(): it splits scheme, user, password, host,
 * port, path and %-encoded query parameters on an arbitrary string, and
 * url_pct_decode() expands %XX escapes in place.
 *
 * The harness runs the parse direction and a round-trip: url_parse() ->
 * url_tostring() -> url_parse() on the re-encoded string, plus direct
 * url_pct_decode() on a mutable copy and url_check_scheme() on the raw
 * bytes.  What counts as a real bug: any memory-safety violation
 * (ASan/UBSan) reached from attacker-controlled URL text.
 */

#include "config.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "mutt/lib.h"
#include "email/lib.h"

bool StartupComplete = true;

/**
 * LLVMFuzzerTestOneInput - Fuzz the URL parser
 * @param data Fuzz input
 * @param size Size of the fuzz input
 * @retval 0  Success
 * @retval -1 Input rejected (size limits)
 */
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  MuttLogger = log_disp_null;

  if (size > 4096)
    return -1;

  char *str = mutt_strn_dup((const char *) data, size);
  if (!str)
    return -1;

  // 1. Parse the raw string.
  struct Url *url = url_parse(str);
  if (url)
  {
    // 2. Round-trip: re-encode and parse the result again.
    char buf[4096] = { 0 };
    url_tostring(url, buf, sizeof(buf), U_PATH);
    struct Url *url2 = url_parse(buf);
    url_free(&url2);

    // 3. Serialise into a Buffer as well.
    struct Buffer dest;
    buf_init(&dest);
    url_tobuffer(url, &dest, U_PATH);
    buf_dealloc(&dest);

    url_free(&url);
  }

  // 4. %-decode a mutable copy directly.
  char *pct = mutt_str_dup(str);
  if (pct)
  {
    url_pct_decode(pct);
    FREE(&pct);
  }

  // 5. Scheme sniffing on the raw bytes.
  (void) url_check_scheme(str);

  FREE(&str);
  return 0;
}
