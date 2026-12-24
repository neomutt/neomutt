/**
 * @file
 * Fuzz the NNTP .newsrc parser
 *
 * Threat model: a .newsrc file records newsgroup subscriptions and read-
 * article ranges ("group.name: 1-100,105").  It lives next to mail spools
 * and NFS-shared home directories, so its bytes must not be trusted: the
 * parser walks the whole file, splits group names on :/!, parses article
 * range lists with sscanf and reallocates its entry array per line.
 * The entry point is nntp_newsrc_parse(): open, lock, stat, read line by
 * line, store into the account's group hash.
 *
 * The harness writes the fuzz bytes to a temp .newsrc file, points a
 * fresh NntpAccountData (the official nntp_adata_new()) at it, and runs
 * the parse twice -- the second pass exercises the size/mtime cache path.
 * What counts as a real bug: any memory-safety violation (ASan/UBSan)
 * reached from attacker-controlled newsrc text, plus hangs.
 */

#include "config.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <unistd.h>
#include "mutt/lib.h"
#include "nntp/adata.h"
#include "nntp/lib.h"

bool StartupComplete = true;

/**
 * LLVMFuzzerTestOneInput - Fuzz the NNTP .newsrc parser
 * @param data Fuzz input
 * @param size Size of the fuzz input
 * @retval 0  Success
 * @retval -1 Input rejected (size limits)
 */
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  MuttLogger = log_disp_null;

  if (size > 16384)
    return -1;

  char file[] = "/tmp/mutt-fuzz-newsrc";
  FILE *fp = fopen(file, "wb");
  if (!fp)
    return -1;
  fwrite(data, 1, size, fp);
  fclose(fp);

  struct NntpAccountData *adata = nntp_adata_new(NULL);
  adata->newsrc_file = mutt_str_dup(file);

  // First pass: full parse of the file contents.
  nntp_newsrc_parse(adata);
  // Second pass: the file is unchanged, exercise the cached path.
  nntp_newsrc_parse(adata);

  nntp_newsrc_close(adata);
  FREE(&adata->newsrc_file);
  nntp_adata_free((void **) &adata);
  unlink(file);
  return 0;
}
