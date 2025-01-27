/**
 * @file
 * Global functions
 *
 * @authors
 * Copyright (C) 2022 Pietro Cerutti <gahr@gahr.ch>
 * Copyright (C) 2022-2025 Richard Russon <rich@flatcap.org>
 * Copyright (C) 2023 Dennis Schön <mail@dennis-schoen.de>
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
 * @page gui_global Global functions
 *
 * Global functions
 */

#include "config.h"
#include <stdbool.h>
#include "mutt/lib.h"
#include "core/lib.h"
#include "global.h"
#include "color/lib.h"
#include "index/lib.h"
#include "key/lib.h"
#include "ncrypt/lib.h"
#include "pfile/lib.h"
#include "spager/lib.h"
#include "curs_lib.h"
#include "external.h"
#include "mutt_curses.h"
#include "mutt_mailbox.h"
#include "mutt_window.h"
#include "opcodes.h"
#include "version.h"

/**
 * op_check_stats - Calculate message statistics for all mailboxes - Implements ::global_function_t - @ingroup global_function_api
 */
static int op_check_stats(struct MuttWindow *win, const struct KeyEvent *event)
{
  mutt_mailbox_check(get_current_mailbox(),
                     MUTT_MAILBOX_CHECK_POSTPONED | MUTT_MAILBOX_CHECK_STATS);
  return FR_SUCCESS;
}

/**
 * op_run_command - Enter a neomuttrc command - Implements ::global_function_t - @ingroup global_function_api
 */
static int op_run_command(struct MuttWindow *win, const struct KeyEvent *event)
{
  mutt_enter_command(win);
  window_redraw(NULL);
  return FR_SUCCESS;
}

/**
 * op_forget_passphrase - Wipe passphrases from memory - Implements ::global_function_t - @ingroup global_function_api
 */
static int op_forget_passphrase(struct MuttWindow *win, const struct KeyEvent *event)
{
  crypt_forget_passphrase();
  return FR_SUCCESS;
}

/**
 * op_redraw_screen - Clear and redraw the screen - Implements ::global_function_t - @ingroup global_function_api
 */
static int op_redraw_screen(struct MuttWindow *win, const struct KeyEvent *event)
{
  clearok(stdscr, true);
  mutt_resize_screen();
  window_invalidate_all();
  window_redraw(NULL);
  return FR_SUCCESS;
}

/**
 * op_run_shell_command - Invoke a command in a subshell - Implements ::global_function_t - @ingroup global_function_api
 */
static int op_run_shell_command(struct MuttWindow *win, const struct KeyEvent *event)
{
  if (mutt_shell_escape())
  {
    struct Mailbox *m_cur = get_current_mailbox();
    if (m_cur)
    {
      m_cur->last_checked = 0; // force a check on the next mx_mbox_check() call
      mutt_mailbox_check(m_cur, MUTT_MAILBOX_CHECK_POSTPONED);
    }
  }
  return FR_SUCCESS;
}

/**
 * op_display_log - Show log (and debug) messages - Implements ::global_function_t - @ingroup global_function_api
 */
static int op_display_log(struct MuttWindow *win, const struct KeyEvent *event)
{
  struct PagedFile *pf = paged_file_new(NULL);
  struct Buffer *buf = buf_pool_get();

  struct LogLine *ll = NULL;
  const struct LogLineList lll = log_queue_get();
  STAILQ_FOREACH(ll, &lll, entries)
  {
    struct PagedRow *pr = paged_file_new_row(pf);

    if (ll->level <= LL_ERROR)
      pr->cid = MT_COLOR_ERROR;
    else if (ll->level == LL_WARNING)
      pr->cid = MT_COLOR_WARNING;
    else if (ll->level == LL_MESSAGE)
      pr->cid = MT_COLOR_MESSAGE;
    else
      pr->cid = MT_COLOR_DEBUG;

    mutt_date_localtime_format(buf->data, buf->dsize, "[%H:%M:%S]", ll->time);
    paged_row_add_text(pr, buf_string(buf));

    buf_printf(buf, "<%c> %s", LogLevelAbbr[ll->level + 3], ll->message);
    paged_row_add_text(pr, buf_string(buf));

    if (ll->level <= LL_MESSAGE)
      paged_row_add_newline(pr);
  }

  //QWQ pview.flags = MUTT_PAGER_BOTTOM;

  dlg_spager(pf, "messages", NeoMutt->sub);

  buf_pool_release(&buf);
  paged_file_free(&pf);

  return FR_SUCCESS;
}

/**
 * op_show_version - Show the NeoMutt version number - Implements ::global_function_t - @ingroup global_function_api
 */
static int op_show_version(struct MuttWindow *win, const struct KeyEvent *event)
{
  mutt_message("NeoMutt %s", mutt_make_version());
  return FR_SUCCESS;
}

/**
 * op_view_keycodes - display the keycode for a key press - Implements ::global_function_t - @ingroup global_function_api
 */
static int op_view_keycodes(struct MuttWindow *win, const struct KeyEvent *event)
{
  mw_what_key();
  return FR_SUCCESS;
}

// -----------------------------------------------------------------------------

/**
 * GlobalFunctions - All the NeoMutt functions that the Global supports
 */
static const struct GlobalFunction GlobalFunctions[] = {
  // clang-format off
  { OP_GGL_CHECK_STATS,         op_check_stats },
  { OP_GGL_DISPLAY_LOG,         op_display_log },
  { OP_GGL_FORGET_PASSPHRASE,   op_forget_passphrase },
  { OP_GGL_REDRAW_SCREEN,       op_redraw_screen },
  { OP_GGL_RUN_COMMAND,         op_run_command },
  { OP_GGL_RUN_SHELL_COMMAND,   op_run_shell_command },
  { OP_GGL_SHOW_VERSION,        op_show_version },
  { OP_GGL_VIEW_KEYCODES,       op_view_keycodes },
  { 0, NULL },
  // clang-format on
};

/**
 * global_function_dispatcher - Perform a Global function - Implements ::function_dispatcher_t - @ingroup dispatcher_api
 *
 * @note @a win Should be the currently focused Window
 */
int global_function_dispatcher(struct MuttWindow *win, const struct KeyEvent *event)
{
  if (!event || !win)
    return FR_UNKNOWN;

  const int op = event->op;
  int rc = FR_UNKNOWN;
  for (size_t i = 0; GlobalFunctions[i].op != OP_NULL; i++)
  {
    const struct GlobalFunction *fn = &GlobalFunctions[i];
    if (fn->op == op)
    {
      rc = fn->function(win, event);
      break;
    }
  }

  if (rc == FR_UNKNOWN) // Not our function
    return rc;

  const char *result = dispatcher_get_retval_name(rc);
  mutt_debug(LL_DEBUG1, "Handled %s (%d) -> %s\n", opcodes_get_name(op), op, NONULL(result));

  dispatcher_flush_on_error(rc);
  return FR_SUCCESS; // Whatever the outcome, we handled it
}
