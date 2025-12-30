/**
 * @file
 * Parse user-defined Hooks
 *
 * @authors
 * Copyright (C) 2025 Richard Russon <rich@flatcap.org>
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
 * @page hooks_parse Parse user-defined Hooks
 *
 * Parse user-defined Hooks
 */

#include "config.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "mutt/lib.h"
#include "config/lib.h"
#include "core/lib.h"
#include "commands/lib.h"
#include "compmbox/lib.h"
#include "expando/lib.h"
#include "index/lib.h"
#include "parse/lib.h"
#include "pattern/lib.h"
#include "globals.h"
#include "hook.h"
#include "module_data.h"
#include "muttlib.h"
#include "parse.h"

extern const struct ExpandoDefinition IndexFormatDef[];
extern const struct ExpandoDefinition CompressFormatDef[];

/**
 * parse_charset_hook - Parse charset Hook commands - Implements Command::parse() - @ingroup command_parse
 *
 * Parse:
 * - `charset-hook <alias>   <charset>`
 * - `iconv-hook   <charset> <local-charset>`
 */
enum CommandResult parse_charset_hook(const struct Command *cmd, struct Buffer *line,
                                      const struct ParseContext *pc, struct ParseError *pe)
{
  struct Buffer *err = pe->message;

  if (!MoreArgs(line))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    return MUTT_CMD_WARNING;
  }

  struct Buffer *alias = buf_pool_get();
  struct Buffer *charset = buf_pool_get();
  enum CommandResult rc = MUTT_CMD_ERROR;

  if (parse_extract_token(alias, line, TOKEN_NONE) < 0)
    goto done;
  if (parse_extract_token(charset, line, TOKEN_NONE) < 0)
    goto done;

  const enum LookupType type = (cmd->id == CMD_ICONV_HOOK) ? MUTT_LOOKUP_ICONV :
                                                             MUTT_LOOKUP_CHARSET;

  if (buf_is_empty(alias) || buf_is_empty(charset))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
  }
  else if (MoreArgs(line))
  {
    buf_printf(err, _("%s: too many arguments"), cmd->name);
    buf_reset(line); // clean up buffer to avoid a mess with further rcfile processing
    rc = MUTT_CMD_WARNING;
  }
  else if (mutt_ch_lookup_add(type, buf_string(alias), buf_string(charset), err))
  {
    rc = MUTT_CMD_SUCCESS;
  }

done:
  buf_pool_release(&alias);
  buf_pool_release(&charset);

  return rc;
}

/**
 * parse_global_hook - Parse global Hook commands - Implements Command::parse() - @ingroup command_parse
 *
 * Parse:
 * - `shutdown-hook <command>`
 * - `startup-hook  <command>`
 * - `timeout-hook  <command>`
 */
enum CommandResult parse_global_hook(const struct Command *cmd, struct Buffer *line,
                                     const struct ParseContext *pc, struct ParseError *pe)
{
  struct Buffer *err = pe->message;

  struct HooksModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_HOOKS);
  struct Hook *hook = NULL;
  enum CommandResult rc = MUTT_CMD_ERROR;

  struct Buffer *command = buf_pool_get();

  // TOKEN_SPACE allows the command to contain whitespace, without quoting
  parse_extract_token(command, line, TOKEN_SPACE);

  if (buf_is_empty(command))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  if (MoreArgs(line))
  {
    buf_printf(err, _("%s: too many arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  /* check to make sure that a matching Hook doesn't already exist */
  TAILQ_FOREACH(hook, &mod_data->hooks, entries)
  {
    /* Ignore duplicate global Hooks */
    if ((hook->id == cmd->id) && mutt_str_equal(hook->command, buf_string(command)))
    {
      rc = MUTT_CMD_SUCCESS;
      goto cleanup;
    }
  }

  hook = hook_new();
  hook->id = cmd->id;
  hook->command = buf_strdup(command);
  hook->source_file = mutt_get_sourced_cwd();
  hook->pattern = NULL;
  hook->regex.pattern = NULL;
  hook->regex.regex = NULL;
  hook->regex.pat_not = false;
  hook->expando = NULL;

  TAILQ_INSERT_TAIL(&mod_data->hooks, hook, entries);
  rc = MUTT_CMD_SUCCESS;

cleanup:
  buf_pool_release(&command);
  return rc;
}

/**
 * parse_pattern_hook - Parse pattern-based Hook commands - Implements Command::parse() - @ingroup command_parse
 *
 * Parse:
 * - `message-hook <pattern> <command>`
 * - `reply-hook   <pattern> <command>`
 * - `send-hook    <pattern> <command>`
 * - `send2-hook   <pattern> <command>`
 */
enum CommandResult parse_pattern_hook(const struct Command *cmd, struct Buffer *line,
                                      const struct ParseContext *pc, struct ParseError *pe)
{
  struct Buffer *err = pe->message;

  struct HooksModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_HOOKS);
  struct Hook *hook = NULL;
  enum CommandResult rc = MUTT_CMD_ERROR;
  bool pat_not = false;
  struct PatternList *pat = NULL;

  struct Buffer *command = buf_pool_get();
  struct Buffer *pattern = buf_pool_get();

  if (*line->dptr == '!')
  {
    line->dptr++;
    SKIPWS(line->dptr);
    pat_not = true;
  }

  parse_extract_token(pattern, line, TOKEN_NONE);

  if (!MoreArgs(line))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  // TOKEN_SPACE allows the command to contain whitespace, without quoting
  parse_extract_token(command, line, TOKEN_SPACE);

  if (buf_is_empty(command))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  if (MoreArgs(line))
  {
    buf_printf(err, _("%s: too many arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  const char *const c_default_hook = cs_subset_string(NeoMutt->sub, "default_hook");
  if (c_default_hook)
  {
    mutt_check_simple(pattern, c_default_hook);
  }

  /* check to make sure that a matching hook doesn't already exist */
  TAILQ_FOREACH(hook, &mod_data->hooks, entries)
  {
    if ((hook->id == cmd->id) && (hook->regex.pat_not == pat_not) &&
        mutt_str_equal(buf_string(pattern), hook->regex.pattern))
    {
      /* these hooks allow multiple commands with the same pattern,
       * so if we've already seen this pattern/command pair,
       * just ignore it instead of creating a duplicate */
      if (mutt_str_equal(hook->command, buf_string(command)))
      {
        rc = MUTT_CMD_SUCCESS;
        goto cleanup;
      }
    }
  }

  PatternCompFlags comp_flags;
  if (cmd->id == CMD_SEND2_HOOK)
    comp_flags = MUTT_PC_SEND_MODE_SEARCH;
  else if (cmd->id == CMD_SEND_HOOK)
    comp_flags = MUTT_PC_NONE;
  else
    comp_flags = MUTT_PC_FULL_MSG;

  struct MailboxView *mv_cur = get_current_mailbox_view();
  pat = mutt_pattern_comp(mv_cur, buf_string(pattern), comp_flags, err);
  if (!pat)
    goto cleanup;

  hook = hook_new();
  hook->id = cmd->id;
  hook->command = buf_strdup(command);
  hook->source_file = mutt_get_sourced_cwd();
  hook->pattern = pat;
  hook->regex.pattern = buf_strdup(pattern);
  hook->regex.regex = NULL;
  hook->regex.pat_not = pat_not;
  hook->expando = NULL;

  TAILQ_INSERT_TAIL(&mod_data->hooks, hook, entries);
  rc = MUTT_CMD_SUCCESS;

cleanup:
  buf_pool_release(&command);
  buf_pool_release(&pattern);
  return rc;
}

/**
 * add_mailbox_hook - Add a Mailbox Hook
 * @param id      CommandId, e.g. CMD_FCC_SAVE_HOOK
 * @param mailbox Mailbox
 * @param pattern Pattern to match
 * @param pat_not true of Pattern is inverted
 * @param err     Buffer for error message
 * @retval enum CommandResult, e.g. MUTT_CMD_SUCCESS
 */
enum CommandResult add_mailbox_hook(enum CommandId id, struct Buffer *mailbox,
                                    struct Buffer *pattern, bool pat_not, struct Buffer *err)
{
  struct HooksModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_HOOKS);
  struct Hook *hook = NULL;
  struct PatternList *pat = NULL;

  /* check to make sure that a matching hook doesn't already exist */
  TAILQ_FOREACH(hook, &mod_data->hooks, entries)
  {
    if ((hook->id == id) && (hook->regex.pat_not == pat_not) &&
        mutt_str_equal(buf_string(pattern), hook->regex.pattern))
    {
      // Update an existing hook
      FREE(&hook->command);
      hook->command = buf_strdup(mailbox);
      FREE(&hook->source_file);
      hook->source_file = mutt_get_sourced_cwd();

      expando_free(&hook->expando);
      hook->expando = expando_parse(buf_string(mailbox), IndexFormatDef, err);

      return MUTT_CMD_SUCCESS;
    }
  }

  PatternCompFlags comp_flags;
  if (id == CMD_FCC_HOOK)
    comp_flags = MUTT_PC_NONE;
  else
    comp_flags = MUTT_PC_FULL_MSG;

  struct MailboxView *mv_cur = get_current_mailbox_view();
  pat = mutt_pattern_comp(mv_cur, buf_string(pattern), comp_flags, err);
  if (!pat)
    return MUTT_CMD_ERROR;

  struct Expando *exp = expando_parse(buf_string(mailbox), IndexFormatDef, err);

  hook = hook_new();
  hook->id = id;
  hook->command = buf_strdup(mailbox);
  hook->source_file = mutt_get_sourced_cwd();
  hook->pattern = pat;
  hook->regex.pattern = buf_strdup(pattern);
  hook->regex.regex = NULL;
  hook->regex.pat_not = pat_not;
  hook->expando = exp;

  TAILQ_INSERT_TAIL(&mod_data->hooks, hook, entries);
  return MUTT_CMD_SUCCESS;
}

/**
 * parse_mailbox_hook - Parse mailbox pattern hook commands - Implements Command::parse() - @ingroup command_parse
 *
 * Parse:
 * - `fcc-hook      <pattern> <mailbox>`
 * - `fcc-save-hook <pattern> <mailbox>`
 * - `save-hook     <pattern> <mailbox>`
 */
enum CommandResult parse_mailbox_hook(const struct Command *cmd, struct Buffer *line,
                                      const struct ParseContext *pc, struct ParseError *pe)
{
  struct Buffer *err = pe->message;

  enum CommandResult rc = MUTT_CMD_ERROR;
  bool pat_not = false;

  struct Buffer *pattern = buf_pool_get();
  struct Buffer *mailbox = buf_pool_get();

  if (*line->dptr == '!')
  {
    line->dptr++;
    SKIPWS(line->dptr);
    pat_not = true;
  }

  parse_extract_token(pattern, line, TOKEN_NONE);

  if (!MoreArgs(line))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  parse_extract_token(mailbox, line, TOKEN_NONE);

  if (buf_is_empty(mailbox))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  if (MoreArgs(line))
  {
    buf_printf(err, _("%s: too many arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  const char *const c_default_hook = cs_subset_string(NeoMutt->sub, "default_hook");
  if (c_default_hook)
  {
    mutt_check_simple(pattern, c_default_hook);
  }

  expand_path(mailbox, false);

  if ((cmd->id == CMD_FCC_HOOK) || (cmd->id == CMD_FCC_SAVE_HOOK))
  {
    rc = add_mailbox_hook(CMD_FCC_HOOK, mailbox, pattern, pat_not, err);
    if (rc != MUTT_CMD_SUCCESS)
      goto cleanup;
  }

  if ((cmd->id == CMD_SAVE_HOOK) || (cmd->id == CMD_FCC_SAVE_HOOK))
  {
    rc = add_mailbox_hook(CMD_SAVE_HOOK, mailbox, pattern, pat_not, err);
    if (rc != MUTT_CMD_SUCCESS)
      goto cleanup;
  }

  rc = MUTT_CMD_SUCCESS;

cleanup:
  buf_pool_release(&pattern);
  buf_pool_release(&mailbox);
  return rc;
}

/**
 * parse_regex_hook - Parse regex-based hook command - Implements Command::parse() - @ingroup command_parse
 *
 * Parse:
 * - `account-hook <regex> <command>`
 */
enum CommandResult parse_regex_hook(const struct Command *cmd, struct Buffer *line,
                                    const struct ParseContext *pc, struct ParseError *pe)
{
  struct Buffer *err = pe->message;

  struct HooksModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_HOOKS);
  struct Hook *hook = NULL;
  enum CommandResult rc = MUTT_CMD_ERROR;
  bool pat_not = false;
  regex_t *rx = NULL;

  struct Buffer *regex = buf_pool_get();
  struct Buffer *command = buf_pool_get();

  if (*line->dptr == '!')
  {
    line->dptr++;
    SKIPWS(line->dptr);
    pat_not = true;
  }

  parse_extract_token(regex, line, TOKEN_NONE);

  if (!MoreArgs(line))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  parse_extract_token(command, line, TOKEN_SPACE);

  if (buf_is_empty(command))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  if (MoreArgs(line))
  {
    buf_printf(err, _("%s: too many arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  /* check to make sure that a matching hook doesn't already exist */
  TAILQ_FOREACH(hook, &mod_data->hooks, entries)
  {
    if ((hook->id == cmd->id) && (hook->regex.pat_not == pat_not) &&
        mutt_str_equal(buf_string(regex), hook->regex.pattern))
    {
      // Ignore duplicate hooks
      if (mutt_str_equal(hook->command, buf_string(command)))
      {
        rc = MUTT_CMD_SUCCESS;
        goto cleanup;
      }
    }
  }

  /* Hooks not allowing full patterns: Check syntax of regex */
  rx = MUTT_MEM_CALLOC(1, regex_t);
  int rc2 = REG_COMP(rx, buf_string(regex), 0);
  if (rc2 != 0)
  {
    regerror(rc2, rx, err->data, err->dsize);
    buf_fix_dptr(err);
    FREE(&rx);
    goto cleanup;
  }

  hook = hook_new();
  hook->id = cmd->id;
  hook->command = buf_strdup(command);
  hook->source_file = mutt_get_sourced_cwd();
  hook->pattern = NULL;
  hook->regex.pattern = buf_strdup(regex);
  hook->regex.regex = rx;
  hook->regex.pat_not = pat_not;
  hook->expando = NULL;

  TAILQ_INSERT_TAIL(&mod_data->hooks, hook, entries);
  rc = MUTT_CMD_SUCCESS;

cleanup:
  buf_pool_release(&regex);
  buf_pool_release(&command);
  return rc;
}

/**
 * parse_folder_hook_line - Parse a folder-hook command line
 * @param line  Command line to parse (without the "folder-hook" prefix)
 * @param error Optional pointer to receive error information
 * @retval ptr  Newly allocated Hook on success (caller must free with hook_free())
 * @retval NULL On error (check error->message for details)
 *
 * Parse a folder-hook command line of the form:
 * - `[ ! ] [ -noregex ] <regex> <command>`
 *
 * This function performs pure parsing without:
 * - Path/mailbox shortcut expansion
 * - Duplicate hook detection
 * - Adding to global hook lists
 *
 * The returned Hook will have:
 * - hook->id set to CMD_FOLDER_HOOK
 * - hook->regex.pat_not set based on leading '!'
 * - hook->regex.pattern set to the regex string (caller may need to expand paths)
 * - hook->regex.regex set to compiled regex
 * - hook->command set to the command string
 * - hook->source_file set to NULL (caller should set if needed)
 * - hook->pattern set to NULL
 * - hook->expando set to NULL
 */
struct Hook *parse_folder_hook_line(const char *line, struct HookParseError *error)
{
  if (!line)
  {
    if (error)
    {
      error->message = _("empty line");
      error->position = 0;
    }
    return NULL;
  }

  struct Hook *hook = NULL;
  bool pat_not = false;
  bool use_regex = true;
  regex_t *rx = NULL;

  struct Buffer *linebuf = buf_pool_get();
  struct Buffer *regex = buf_pool_get();
  struct Buffer *command = buf_pool_get();

  buf_strcpy(linebuf, line);
  buf_seek(linebuf, 0);

  // Check for pattern negation
  if (*linebuf->dptr == '!')
  {
    linebuf->dptr++;
    SKIPWS(linebuf->dptr);
    pat_not = true;
  }

  // Extract first token (may be -noregex or the regex)
  if (parse_extract_token(regex, linebuf, TOKEN_NONE) < 0)
  {
    if (error)
    {
      error->message = _("failed to extract token");
      error->position = linebuf->dptr - linebuf->data;
    }
    goto cleanup;
  }

  // Check if it's the -noregex flag
  if (mutt_str_equal(buf_string(regex), "-noregex"))
  {
    use_regex = false;
    if (!MoreArgs(linebuf))
    {
      if (error)
      {
        error->message = _("too few arguments");
        error->position = linebuf->dptr - linebuf->data;
      }
      goto cleanup;
    }
    if (parse_extract_token(regex, linebuf, TOKEN_NONE) < 0)
    {
      if (error)
      {
        error->message = _("failed to extract regex");
        error->position = linebuf->dptr - linebuf->data;
      }
      goto cleanup;
    }
  }

  // Check if regex is empty (i.e., no arguments provided)
  if (buf_is_empty(regex))
  {
    if (error)
    {
      error->message = _("too few arguments");
      error->position = 0;
    }
    goto cleanup;
  }

  // Check for command argument
  if (!MoreArgs(linebuf))
  {
    if (error)
    {
      error->message = _("too few arguments");
      error->position = linebuf->dptr - linebuf->data;
    }
    goto cleanup;
  }

  // Save position before extracting command (for error reporting)
  size_t cmd_start_pos = linebuf->dptr - linebuf->data;

  // Extract the command (TOKEN_SPACE allows whitespace without quoting)
  if (parse_extract_token(command, linebuf, TOKEN_SPACE) < 0)
  {
    if (error)
    {
      error->message = _("failed to extract command");
      error->position = cmd_start_pos;
    }
    goto cleanup;
  }

  if (buf_is_empty(command))
  {
    if (error)
    {
      error->message = _("too few arguments");
      error->position = cmd_start_pos;
    }
    goto cleanup;
  }

  // Check for extra arguments
  if (MoreArgs(linebuf))
  {
    if (error)
    {
      error->message = _("too many arguments");
      error->position = linebuf->dptr - linebuf->data;
    }
    goto cleanup;
  }

  // If -noregex was used, sanitize the regex pattern
  if (!use_regex)
  {
    struct Buffer *tmp = buf_pool_get();
    buf_copy(tmp, regex);
    mutt_file_sanitize_regex(regex, buf_string(tmp));
    buf_pool_release(&tmp);
  }

  // Compile the regex
  rx = MUTT_MEM_CALLOC(1, regex_t);
  int rc2 = REG_COMP(rx, buf_string(regex), 0);
  if (rc2 != 0)
  {
    if (error)
    {
      // Get regex error message
      // Note: Using thread-local storage would be ideal for multi-threaded use,
      // but NeoMutt is single-threaded, so static buffer is acceptable.
      static char regerr_buf[256];
      regerror(rc2, rx, regerr_buf, sizeof(regerr_buf));
      error->message = regerr_buf;
      // Position 0 since we can't easily determine the regex token position
      // after parsing. The error message from regerror describes the issue.
      error->position = 0;
    }
    regfree(rx);
    FREE(&rx);
    goto cleanup;
  }

  // Create the hook
  hook = hook_new();
  hook->id = CMD_FOLDER_HOOK;
  hook->command = buf_strdup(command);
  hook->source_file = NULL; // Caller should set this if needed
  hook->pattern = NULL;
  hook->regex.pattern = buf_strdup(regex);
  hook->regex.regex = rx;
  hook->regex.pat_not = pat_not;
  hook->expando = NULL;

  buf_pool_release(&linebuf);
  buf_pool_release(&regex);
  buf_pool_release(&command);
  return hook;

cleanup:
  buf_pool_release(&linebuf);
  buf_pool_release(&regex);
  buf_pool_release(&command);
  return NULL;
}

/**
 * parse_folder_hook - Parse folder hook command - Implements Command::parse() - @ingroup command_parse
 *
 * Parse:
 * - `folder-hook [ -noregex ] <regex> <command>`
 */
enum CommandResult parse_folder_hook(const struct Command *cmd, struct Buffer *line,
                                     const struct ParseContext *pc, struct ParseError *pe)
{
  struct Buffer *err = pe->message;

  struct HooksModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_HOOKS);
  struct Hook *hook = NULL;
  enum CommandResult rc = MUTT_CMD_ERROR;
  bool pat_not = false;
  bool use_regex = true;
  regex_t *rx = NULL;

  struct Buffer *regex = buf_pool_get();
  struct Buffer *command = buf_pool_get();

  if (*line->dptr == '!')
  {
    line->dptr++;
    SKIPWS(line->dptr);
    pat_not = true;
  }

  parse_extract_token(regex, line, TOKEN_NONE);
  if (mutt_str_equal(buf_string(regex), "-noregex"))
  {
    use_regex = false;
    if (!MoreArgs(line))
    {
      buf_printf(err, _("%s: too few arguments"), cmd->name);
      rc = MUTT_CMD_WARNING;
      goto cleanup;
    }
    parse_extract_token(regex, line, TOKEN_NONE);
  }

  if (!MoreArgs(line))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  parse_extract_token(command, line, TOKEN_SPACE);

  if (buf_is_empty(command))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  if (MoreArgs(line))
  {
    buf_printf(err, _("%s: too many arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  /* Accidentally using the ^ mailbox shortcut in the .neomuttrc is a
   * common mistake */
  if ((buf_at(regex, 0) == '^') && !CurrentFolder)
  {
    buf_strcpy(err, _("current mailbox shortcut '^' is unset"));
    goto cleanup;
  }

  struct Buffer *tmp = buf_pool_get();
  buf_copy(tmp, regex);
  expand_path(tmp, use_regex);

  /* Check for other mailbox shortcuts that expand to the empty string.
   * This is likely a mistake too */
  if (buf_is_empty(tmp) && !buf_is_empty(regex))
  {
    buf_strcpy(err, _("mailbox shortcut expanded to empty regex"));
    buf_pool_release(&tmp);
    goto cleanup;
  }

  if (use_regex)
  {
    buf_copy(regex, tmp);
  }
  else
  {
    mutt_file_sanitize_regex(regex, buf_string(tmp));
  }
  buf_pool_release(&tmp);

  /* check to make sure that a matching hook doesn't already exist */
  TAILQ_FOREACH(hook, &mod_data->hooks, entries)
  {
    if ((hook->id == cmd->id) && (hook->regex.pat_not == pat_not) &&
        mutt_str_equal(buf_string(regex), hook->regex.pattern))
    {
      // Ignore duplicate hooks
      if (mutt_str_equal(hook->command, buf_string(command)))
      {
        rc = MUTT_CMD_SUCCESS;
        goto cleanup;
      }
    }
  }

  /* Hooks not allowing full patterns: Check syntax of regex */
  rx = MUTT_MEM_CALLOC(1, regex_t);
  int rc2 = REG_COMP(rx, buf_string(regex), 0);
  if (rc2 != 0)
  {
    regerror(rc2, rx, err->data, err->dsize);
    buf_fix_dptr(err);
    FREE(&rx);
    goto cleanup;
  }

  hook = hook_new();
  hook->id = cmd->id;
  hook->command = buf_strdup(command);
  hook->source_file = mutt_get_sourced_cwd();
  hook->pattern = NULL;
  hook->regex.pattern = buf_strdup(regex);
  hook->regex.regex = rx;
  hook->regex.pat_not = pat_not;
  hook->expando = NULL;

  TAILQ_INSERT_TAIL(&mod_data->hooks, hook, entries);
  rc = MUTT_CMD_SUCCESS;

cleanup:
  buf_pool_release(&regex);
  buf_pool_release(&command);
  return rc;
}

/**
 * parse_crypt_hook - Parse crypt hook commands - Implements Command::parse() - @ingroup command_parse
 *
 * Parse:
 * - `crypt-hook <regex> <keyid>`
 * - `pgp-hook` is a deprecated synonym for `crypt-hook`
 */
enum CommandResult parse_crypt_hook(const struct Command *cmd, struct Buffer *line,
                                    const struct ParseContext *pc, struct ParseError *pe)
{
  struct Buffer *err = pe->message;

  struct HooksModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_HOOKS);
  struct Hook *hook = NULL;
  enum CommandResult rc = MUTT_CMD_ERROR;
  bool pat_not = false;
  regex_t *rx = NULL;

  struct Buffer *regex = buf_pool_get();
  struct Buffer *keyid = buf_pool_get();

  if (*line->dptr == '!')
  {
    line->dptr++;
    SKIPWS(line->dptr);
    pat_not = true;
  }

  parse_extract_token(regex, line, TOKEN_NONE);

  if (!MoreArgs(line))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  parse_extract_token(keyid, line, TOKEN_NONE);

  if (buf_is_empty(keyid))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  if (MoreArgs(line))
  {
    buf_printf(err, _("%s: too many arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  /* check to make sure that a matching hook doesn't already exist */
  TAILQ_FOREACH(hook, &mod_data->hooks, entries)
  {
    if ((hook->id == cmd->id) && (hook->regex.pat_not == pat_not) &&
        mutt_str_equal(buf_string(regex), hook->regex.pattern))
    {
      // Ignore duplicate hooks
      if (mutt_str_equal(hook->command, buf_string(keyid)))
      {
        rc = MUTT_CMD_SUCCESS;
        goto cleanup;
      }
    }
  }

  /* Hooks not allowing full patterns: Check syntax of regex */
  rx = MUTT_MEM_CALLOC(1, regex_t);
  int rc2 = REG_COMP(rx, buf_string(regex), REG_ICASE);
  if (rc2 != 0)
  {
    regerror(rc2, rx, err->data, err->dsize);
    buf_fix_dptr(err);
    FREE(&rx);
    goto cleanup;
  }

  hook = hook_new();
  hook->id = cmd->id;
  hook->command = buf_strdup(keyid);
  hook->source_file = mutt_get_sourced_cwd();
  hook->pattern = NULL;
  hook->regex.pattern = buf_strdup(regex);
  hook->regex.regex = rx;
  hook->regex.pat_not = pat_not;
  hook->expando = NULL;

  TAILQ_INSERT_TAIL(&mod_data->hooks, hook, entries);
  rc = MUTT_CMD_SUCCESS;

cleanup:
  buf_pool_release(&regex);
  buf_pool_release(&keyid);
  return rc;
}

/**
 * parse_mbox_hook - Parse mbox hook command - Implements Command::parse() - @ingroup command_parse
 *
 * Parse:
 * - `mbox-hook [ -noregex ] <regex> <mailbox>`
 */
enum CommandResult parse_mbox_hook(const struct Command *cmd, struct Buffer *line,
                                   const struct ParseContext *pc, struct ParseError *pe)
{
  struct Buffer *err = pe->message;

  struct HooksModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_HOOKS);
  struct Hook *hook = NULL;
  enum CommandResult rc = MUTT_CMD_ERROR;
  bool pat_not = false;
  bool use_regex = true;
  regex_t *rx = NULL;

  struct Buffer *regex = buf_pool_get();
  struct Buffer *command = buf_pool_get();

  if (*line->dptr == '!')
  {
    line->dptr++;
    SKIPWS(line->dptr);
    pat_not = true;
  }

  parse_extract_token(regex, line, TOKEN_NONE);
  if (mutt_str_equal(buf_string(regex), "-noregex"))
  {
    use_regex = false;
    if (!MoreArgs(line))
    {
      buf_printf(err, _("%s: too few arguments"), cmd->name);
      rc = MUTT_CMD_WARNING;
      goto cleanup;
    }
    parse_extract_token(regex, line, TOKEN_NONE);
  }

  if (!MoreArgs(line))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  parse_extract_token(command, line, TOKEN_NONE);

  if (buf_is_empty(command))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  if (MoreArgs(line))
  {
    buf_printf(err, _("%s: too many arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  /* Accidentally using the ^ mailbox shortcut in the .neomuttrc is a
   * common mistake */
  if ((buf_at(regex, 0) == '^') && !CurrentFolder)
  {
    buf_strcpy(err, _("current mailbox shortcut '^' is unset"));
    goto cleanup;
  }

  struct Buffer *tmp = buf_pool_get();
  buf_copy(tmp, regex);
  expand_path(tmp, use_regex);

  /* Check for other mailbox shortcuts that expand to the empty string.
   * This is likely a mistake too */
  if (buf_is_empty(tmp) && !buf_is_empty(regex))
  {
    buf_strcpy(err, _("mailbox shortcut expanded to empty regex"));
    buf_pool_release(&tmp);
    goto cleanup;
  }

  if (use_regex)
  {
    buf_copy(regex, tmp);
  }
  else
  {
    mutt_file_sanitize_regex(regex, buf_string(tmp));
  }
  buf_pool_release(&tmp);

  expand_path(command, false);

  /* check to make sure that a matching hook doesn't already exist */
  TAILQ_FOREACH(hook, &mod_data->hooks, entries)
  {
    if ((hook->id == cmd->id) && (hook->regex.pat_not == pat_not) &&
        mutt_str_equal(buf_string(regex), hook->regex.pattern))
    {
      // Update an existing hook
      FREE(&hook->command);
      hook->command = buf_strdup(command);
      FREE(&hook->source_file);
      hook->source_file = mutt_get_sourced_cwd();

      expando_free(&hook->expando);
      hook->expando = expando_parse(buf_string(command), IndexFormatDef, err);

      rc = MUTT_CMD_SUCCESS;
      goto cleanup;
    }
  }

  /* Hooks not allowing full patterns: Check syntax of regex */
  rx = MUTT_MEM_CALLOC(1, regex_t);
  int rc2 = REG_COMP(rx, buf_string(regex), 0);
  if (rc2 != 0)
  {
    regerror(rc2, rx, err->data, err->dsize);
    buf_fix_dptr(err);
    FREE(&rx);
    goto cleanup;
  }

  struct Expando *exp = expando_parse(buf_string(command), IndexFormatDef, err);

  hook = hook_new();
  hook->id = cmd->id;
  hook->command = buf_strdup(command);
  hook->source_file = mutt_get_sourced_cwd();
  hook->pattern = NULL;
  hook->regex.pattern = buf_strdup(regex);
  hook->regex.regex = rx;
  hook->regex.pat_not = pat_not;
  hook->expando = exp;

  TAILQ_INSERT_TAIL(&mod_data->hooks, hook, entries);
  rc = MUTT_CMD_SUCCESS;

cleanup:
  buf_pool_release(&regex);
  buf_pool_release(&command);
  return rc;
}

/**
 * parse_compress_hook - Parse compress hook commands - Implements Command::parse() - @ingroup command_parse
 *
 * Parse:
 * - `append-hook <regex> <shell-command>`
 * - `close-hook  <regex> <shell-command>`
 * - `open-hook   <regex> <shell-command>`
 */
enum CommandResult parse_compress_hook(const struct Command *cmd, struct Buffer *line,
                                       const struct ParseContext *pc, struct ParseError *pe)
{
  struct Buffer *err = pe->message;

  struct HooksModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_HOOKS);
  struct Hook *hook = NULL;
  struct Expando *exp = NULL;
  enum CommandResult rc = MUTT_CMD_ERROR;
  bool pat_not = false;
  regex_t *rx = NULL;

  struct Buffer *regex = buf_pool_get();
  struct Buffer *command = buf_pool_get();

  if (*line->dptr == '!')
  {
    line->dptr++;
    SKIPWS(line->dptr);
    pat_not = true;
  }

  parse_extract_token(regex, line, TOKEN_NONE);

  if (!MoreArgs(line))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  // TOKEN_SPACE allows the command to contain whitespace, without quoting
  parse_extract_token(command, line, TOKEN_SPACE);

  if (buf_is_empty(command))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  if (MoreArgs(line))
  {
    buf_printf(err, _("%s: too many arguments"), cmd->name);
    rc = MUTT_CMD_WARNING;
    goto cleanup;
  }

  exp = expando_parse(buf_string(command), CompressFormatDef, err);
  if (!exp)
    goto cleanup;

  if (!expando_find_node(exp, ED_COMPRESS, ED_CMP_FROM) ||
      !expando_find_node(exp, ED_COMPRESS, ED_CMP_TO))
  {
    buf_strcpy(err, _("badly formatted command string"));
    goto cleanup;
  }

  /* check to make sure that a matching hook doesn't already exist */
  TAILQ_FOREACH(hook, &mod_data->hooks, entries)
  {
    if ((hook->id == cmd->id) && (hook->regex.pat_not == pat_not) &&
        mutt_str_equal(buf_string(regex), hook->regex.pattern))
    {
      // Update an existing hook
      FREE(&hook->command);
      hook->command = buf_strdup(command);
      FREE(&hook->source_file);
      hook->source_file = mutt_get_sourced_cwd();
      expando_free(&hook->expando);
      hook->expando = exp;
      exp = NULL;

      rc = MUTT_CMD_SUCCESS;
      goto cleanup;
    }
  }

  /* Hooks not allowing full patterns: Check syntax of regex */
  rx = MUTT_MEM_CALLOC(1, regex_t);
  int rc2 = REG_COMP(rx, buf_string(regex), 0);
  if (rc2 != 0)
  {
    regerror(rc2, rx, err->data, err->dsize);
    buf_fix_dptr(err);
    FREE(&rx);
    goto cleanup;
  }

  hook = hook_new();
  hook->id = cmd->id;
  hook->command = buf_strdup(command);
  hook->source_file = mutt_get_sourced_cwd();
  hook->pattern = NULL;
  hook->regex.pattern = buf_strdup(regex);
  hook->regex.regex = rx;
  hook->regex.pat_not = pat_not;
  hook->expando = exp;
  exp = NULL;

  TAILQ_INSERT_TAIL(&mod_data->hooks, hook, entries);
  rc = MUTT_CMD_SUCCESS;

cleanup:
  expando_free(&exp);
  buf_pool_release(&regex);
  buf_pool_release(&command);
  return rc;
}

/**
 * mutt_delete_hooks - Delete matching hooks
 * @param hooks Hook list to modify
 * @param id    Hook CommandId to delete, e.g. #CMD_SEND_HOOK
 *
 * If CMD_NONE is passed, all the hooks will be deleted.
 */
void mutt_delete_hooks(struct HookList *hooks, enum CommandId id)
{
  struct Hook *h = NULL;
  struct Hook *tmp = NULL;

  TAILQ_FOREACH_SAFE(h, hooks, entries, tmp)
  {
    if ((id == CMD_NONE) || (id == h->id))
    {
      TAILQ_REMOVE(hooks, h, entries);
      hook_free(&h);
    }
  }
}

/**
 * idxfmt_hashelem_free - Free our hash table data - Implements ::hash_hdata_free_t - @ingroup hash_hdata_free_api
 */
static void idxfmt_hashelem_free(int type, void *obj, intptr_t data)
{
  struct HookList *hl = obj;
  struct Hook *h = NULL;
  struct Hook *tmp = NULL;

  TAILQ_FOREACH_SAFE(h, hl, entries, tmp)
  {
    TAILQ_REMOVE(hl, h, entries);
    hook_free(&h);
  }

  FREE(&hl);
}

/**
 * delete_idxfmt_hooks - Delete all the index-format-hooks
 * @param idx_fmt_hooks Pointer to the hash table to free
 */
void delete_idxfmt_hooks(struct HashTable **idx_fmt_hooks)
{
  mutt_hash_free(idx_fmt_hooks);
}

/**
 * parse_index_hook - Parse the index format hook command - Implements Command::parse() - @ingroup command_parse
 *
 * Parse:
 * - `index-format-hook <name> [!]<pattern> <format-string>`
 */
enum CommandResult parse_index_hook(const struct Command *cmd, struct Buffer *line,
                                    const struct ParseContext *pc, struct ParseError *pe)
{
  struct Buffer *err = pe->message;

  if (!MoreArgs(line))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    return MUTT_CMD_WARNING;
  }

  struct HooksModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_HOOKS);
  enum CommandResult rc = MUTT_CMD_ERROR;
  bool pat_not = false;

  struct Buffer *name = buf_pool_get();
  struct Buffer *pattern = buf_pool_get();
  struct Buffer *fmt = buf_pool_get();
  struct Expando *exp = NULL;

  if (!mod_data->idx_fmt_hooks)
  {
    mod_data->idx_fmt_hooks = mutt_hash_new(30, MUTT_HASH_STRDUP_KEYS);
    mutt_hash_set_destructor(mod_data->idx_fmt_hooks, idxfmt_hashelem_free, 0);
  }

  parse_extract_token(name, line, TOKEN_NONE);
  struct HookList *hl = mutt_hash_find(mod_data->idx_fmt_hooks, buf_string(name));

  if (*line->dptr == '!')
  {
    line->dptr++;
    SKIPWS(line->dptr);
    pat_not = true;
  }
  parse_extract_token(pattern, line, TOKEN_NONE);

  if (!MoreArgs(line))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    goto out;
  }
  parse_extract_token(fmt, line, TOKEN_NONE);

  exp = expando_parse(buf_string(fmt), IndexFormatDef, err);
  if (!buf_is_empty(err))
    goto out;

  if (MoreArgs(line))
  {
    buf_printf(err, _("%s: too many arguments"), cmd->name);
    goto out;
  }

  const char *const c_default_hook = cs_subset_string(NeoMutt->sub, "default_hook");
  if (c_default_hook)
    mutt_check_simple(pattern, c_default_hook);

  /* check to make sure that a matching hook doesn't already exist */
  struct Hook *hook = NULL;
  if (hl)
  {
    TAILQ_FOREACH(hook, hl, entries)
    {
      // Update an existing hook
      if ((hook->regex.pat_not == pat_not) &&
          mutt_str_equal(buf_string(pattern), hook->regex.pattern))
      {
        expando_free(&hook->expando);
        hook->expando = exp;
        exp = NULL;
        rc = MUTT_CMD_SUCCESS;
        goto out;
      }
    }
  }

  /* MUTT_PC_PATTERN_DYNAMIC sets so that date ranges are regenerated during
   * matching.  This of course is slower, but index-format-hook is commonly
   * used for date ranges, and they need to be evaluated relative to "now", not
   * the hook compilation time.  */
  struct MailboxView *mv_cur = get_current_mailbox_view();
  struct PatternList *pat = mutt_pattern_comp(mv_cur, buf_string(pattern),
                                              MUTT_PC_FULL_MSG | MUTT_PC_PATTERN_DYNAMIC,
                                              err);
  if (!pat)
    goto out;

  hook = hook_new();
  hook->id = CMD_INDEX_FORMAT_HOOK;
  hook->command = NULL;
  hook->source_file = mutt_get_sourced_cwd();
  hook->pattern = pat;
  hook->regex.pattern = buf_strdup(pattern);
  hook->regex.regex = NULL;
  hook->regex.pat_not = pat_not;
  hook->expando = exp;
  exp = NULL;

  if (!hl)
  {
    hl = MUTT_MEM_CALLOC(1, struct HookList);
    TAILQ_INIT(hl);
    mutt_hash_insert(mod_data->idx_fmt_hooks, buf_string(name), hl);
  }

  TAILQ_INSERT_TAIL(hl, hook, entries);
  rc = MUTT_CMD_SUCCESS;

out:
  buf_pool_release(&name);
  buf_pool_release(&pattern);
  buf_pool_release(&fmt);
  expando_free(&exp);

  return rc;
}

/**
 * parse_unhook - Parse the unhook command - Implements Command::parse() - @ingroup command_parse
 *
 * Parse:
 * - `unhook { * | <hook-type> }`
 */
enum CommandResult parse_unhook(const struct Command *cmd, struct Buffer *line,
                                const struct ParseContext *pc, struct ParseError *pe)
{
  struct Buffer *err = pe->message;

  if (!MoreArgs(line))
  {
    buf_printf(err, _("%s: too few arguments"), cmd->name);
    return MUTT_CMD_WARNING;
  }

  struct HooksModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_HOOKS);
  struct Buffer *token = buf_pool_get();
  enum CommandResult rc = MUTT_CMD_WARNING;

  while (MoreArgs(line))
  {
    parse_extract_token(token, line, TOKEN_NONE);
    if (mutt_str_equal("*", buf_string(token)))
    {
      if (mod_data->current_hook_id != CMD_NONE)
      {
        buf_addstr(err, _("unhook: Can't do unhook * from within a hook"));
        goto done;
      }
      mutt_delete_hooks(&mod_data->hooks, CMD_NONE);
      delete_idxfmt_hooks(&mod_data->idx_fmt_hooks);
      mutt_ch_lookup_remove();
      break;
    }
    else
    {
      const struct Command *hook = command_find_by_name(&NeoMutt->commands,
                                                        buf_string(token));
      if (!hook)
      {
        buf_printf(err, _("unhook: unknown hook type: %s"), buf_string(token));
        rc = MUTT_CMD_ERROR;
        goto done;
      }

      if ((hook->id == CMD_CHARSET_HOOK) || (hook->id == CMD_ICONV_HOOK))
      {
        mutt_ch_lookup_remove();
      }
      else if ((mod_data->current_hook_id == hook->id) ||
               ((hook->id == CMD_FCC_SAVE_HOOK) &&
                ((mod_data->current_hook_id == CMD_FCC_HOOK) ||
                 (mod_data->current_hook_id == CMD_SAVE_HOOK))))
      {
        buf_printf(err, _("unhook: Can't delete a %s from within a %s"),
                   buf_string(token), buf_string(token));
        rc = MUTT_CMD_WARNING;
        goto done;
      }
      else if (hook->id == CMD_INDEX_FORMAT_HOOK)
      {
        delete_idxfmt_hooks(&mod_data->idx_fmt_hooks);
      }
      else if (hook->id == CMD_FCC_SAVE_HOOK)
      {
        mutt_delete_hooks(&mod_data->hooks, CMD_FCC_HOOK);
        mutt_delete_hooks(&mod_data->hooks, CMD_SAVE_HOOK);
      }
      else
      {
        mutt_delete_hooks(&mod_data->hooks, hook->id);
      }
    }
  }

  rc = MUTT_CMD_SUCCESS;

done:
  buf_pool_release(&token);
  return rc;
}
