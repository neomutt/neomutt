/**
 * @file
 * Parse Subject-regex Commands
 *
 * @authors
 * Copyright (C) 2021-2026 Richard Russon <rich@flatcap.org>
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

/**
 * @page index_subjectrx Parse subject-regex Commands
 *
 * Parse subject-regex Commands
 */

#include "config.h"
#include <errno.h>
#include <limits.h>
#include <stddef.h>
#include <wchar.h>
#include "mutt/lib.h"
#include "email/lib.h"
#include "core/lib.h"
#include "gui/lib.h"
#include "subjectrx.h"
#include "parse/lib.h"
#include "module_data.h"

/**
 * subjectrx_init - Create new Subject Regex List
 */
void subjectrx_init(struct NeoMutt *n, struct IndexModuleData *mod_data)
{
  STAILQ_INIT(&mod_data->subject_rx_list);

  mod_data->subject_rx_notify = notify_new();
  notify_set_parent(mod_data->subject_rx_notify, n->notify);
}

/**
 * subjectrx_cleanup - Free the Subject Regex List
 */
void subjectrx_cleanup(struct IndexModuleData *mod_data)
{
  notify_free(&mod_data->subject_rx_notify);

  mutt_replacelist_free(&mod_data->subject_rx_list);
}

/**
 * parse_unreplace_list - Remove a string replacement rule
 * @param cmd  Command being parsed
 * @param line Buffer containing string to be parsed
 * @param list ReplaceList to be updated
 * @param err  Buffer for error messages
 * @retval #CommandResult Result e.g. #MUTT_CMD_SUCCESS
 */
static enum CommandResult parse_unreplace_list(const struct Command *cmd,
                                               struct Buffer *line,
                                               struct ReplaceList *list, struct Buffer *err)
{
  if (!MoreArgs(line))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    return MUTT_CMD_WARNING;
  }

  struct Buffer *token = buf_pool_get();

  /* First token is a regex. */
  parse_extract_token(token, line, TOKEN_NONE);

  /* "*" is a special case. */
  if (mutt_str_equal(buf_string(token), "*"))
  {
    mutt_replacelist_free(list);
    buf_pool_release(&token);
    return MUTT_CMD_SUCCESS;
  }

  mutt_replacelist_remove(list, buf_string(token));
  buf_pool_release(&token);
  return MUTT_CMD_SUCCESS;
}

/**
 * parse_replace_list - Parse a string replacement rule
 * @param cmd  Command being parsed
 * @param line Buffer containing string to be parsed
 * @param list ReplaceList to be updated
 * @param err  Buffer for error messages
 * @retval #CommandResult Result e.g. #MUTT_CMD_SUCCESS
 */
static enum CommandResult parse_replace_list(const struct Command *cmd, struct Buffer *line,
                                             struct ReplaceList *list, struct Buffer *err)
{
  struct Buffer *templ = buf_pool_get();
  struct Buffer *regex = buf_pool_get();
  int rc = MUTT_CMD_WARNING;

  if (!MoreArgs(line))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    goto done;
  }

  /* First token is a regex. */
  parse_extract_token(regex, line, TOKEN_NONE);

  if (!MoreArgs(line))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    goto done;
  }

  /* Second token is a replacement template */
  parse_extract_token(templ, line, TOKEN_NONE);

  if (mutt_replacelist_add(list, buf_string(regex), buf_string(templ), err) != 0)
  {
    rc = MUTT_CMD_ERROR;
    goto done;
  }

  rc = MUTT_CMD_SUCCESS;

done:
  buf_pool_release(&regex);
  buf_pool_release(&templ);
  return rc;
}

/**
 * subject_sanitizer - Replace characters like new lines into whitespace
 * @param subject Original (unmodified) subject
 * @param n Size of the subject
 * @retval true Subject modified
 */
char *subject_sanitizer(const char *subject, size_t n)
{
  struct Buffer *buf = buf_pool_get();
  wchar_t wc = 0;
  size_t k = 0;
  char scratch[MB_LEN_MAX] = { 0 };
  mbstate_t mbstate1 = { 0 };
  mbstate_t mbstate2 = { 0 };

  for (; (n > 0) && (k = mbrtowc(&wc, subject, n, &mbstate1)); subject += k, n -= k)
  {
    if ((k == ICONV_ILLEGAL_SEQ) || (k == ICONV_BUF_TOO_SMALL))
    {
      if ((k == ICONV_ILLEGAL_SEQ) && (errno == EILSEQ))
        memset(&mbstate1, 0, sizeof(mbstate1));

      k = (k == ICONV_ILLEGAL_SEQ) ? 1 : n;
      wc = ReplacementChar;
    }

    if (iswspace(wc))
    {
      wc = ' ';
    }

    size_t k2 = wcrtomb(scratch, wc, &mbstate2);
    if (k2 == ICONV_ILLEGAL_SEQ)
      continue; // LCOV_EXCL_LINE

    buf_addstr_n(buf, scratch, k2);
  }

  char *result = buf_strdup(buf);
  buf_pool_release(&buf);
  return result;
}

/**
 * subjectrx_apply_mods - Apply regex modifications to the subject
 * @param env Envelope of Email
 */
void subjectrx_apply_mods(struct Envelope *env)
{
  if (!env || !env->subject || (*env->subject == '\0') || env->disp_subj)
    return;

  struct IndexModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_INDEX);
  ASSERT(mod_data);

  env->disp_subj = subject_sanitizer(env->subject, strlen(env->subject));

  if (!STAILQ_EMPTY(&mod_data->subject_rx_list))
    env->disp_subj = mutt_replacelist_apply(&mod_data->subject_rx_list, env->disp_subj);
}

/**
 * subjectrx_clear_mods - Clear out all modified email subjects
 * @param mv Mailbox view
 */
void subjectrx_clear_mods(struct MailboxView *mv)
{
  if (!mv || !mv->mailbox)
    return;

  struct Mailbox *m = mv->mailbox;

  for (int i = 0; i < m->msg_count; i++)
  {
    struct Email *e = m->emails[i];
    if (!e || !e->env)
      continue;
    FREE(&e->env->disp_subj);
  }
}

/**
 * parse_subjectrx_list - Parse the 'subject-regex' command - Implements Command::parse() - @ingroup command_parse
 *
 * Parse:
 * - `subject-regex <regex> <replacement>`
 */
enum CommandResult parse_subjectrx_list(const struct Command *cmd, struct Buffer *line,
                                        const struct ParseContext *pc,
                                        struct ParseError *pe)
{
  struct Buffer *err = pe->message;

  if (!MoreArgs(line))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    return MUTT_CMD_WARNING;
  }

  struct IndexModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_INDEX);
  ASSERT(mod_data);

  enum CommandResult rc;

  rc = parse_replace_list(cmd, line, &mod_data->subject_rx_list, err);
  if (rc == MUTT_CMD_SUCCESS)
  {
    mutt_debug(LL_NOTIFY, "NT_SUBJECTRX_ADD: %s\n", cmd->name);
    notify_send(mod_data->subject_rx_notify, NT_SUBJECTRX, NT_SUBJECTRX_ADD, NULL);
  }
  return rc;
}

/**
 * parse_unsubjectrx_list - Parse the 'unsubject-regex' command - Implements Command::parse() - @ingroup command_parse
 *
 * Parse:
 * - `unsubject-regex { * | <regex> }`
 */
enum CommandResult parse_unsubjectrx_list(const struct Command *cmd, struct Buffer *line,
                                          const struct ParseContext *pc,
                                          struct ParseError *pe)
{
  struct Buffer *err = pe->message;

  if (!MoreArgs(line))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    return MUTT_CMD_WARNING;
  }

  struct IndexModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_INDEX);
  ASSERT(mod_data);

  enum CommandResult rc;

  rc = parse_unreplace_list(cmd, line, &mod_data->subject_rx_list, err);
  if (rc == MUTT_CMD_SUCCESS)
  {
    mutt_debug(LL_NOTIFY, "NT_SUBJECTRX_DELETE: %s\n", cmd->name);
    notify_send(mod_data->subject_rx_notify, NT_SUBJECTRX, NT_SUBJECTRX_DELETE, NULL);
  }
  return rc;
}
