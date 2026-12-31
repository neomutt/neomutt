/**
 * @file
 * Certificate Verification Dialog
 *
 * @authors
 * Copyright (C) 2020-2023 Richard Russon <rich@flatcap.org>
 * Copyright (C) 2022 Pietro Cerutti <gahr@gahr.ch>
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
 * @page conn_dlg_verifycert Certificate Verification Dialog
 *
 * The Certificate Verification Dialog lets the user check the details of a
 * certificate.
 *
 * This is a @ref gui_simple
 *
 * ## Windows
 *
 * | Name                            | Type               | See Also                 |
 * | :------------------------------ | :----------------- | :----------------------- |
 * | Certificate Verification Dialog | WT_DLG_CERTIFICATE | dlg_certificate() |
 *
 * **Parent**
 * - @ref gui_dialog
 *
 * **Children**
 * - See: @ref gui_simple
 *
 * ## Data
 *
 * None.
 *
 * ## Events
 *
 * None.  Once constructed, the events are handled by the Menu
 * (part of the @ref gui_simple).
 */

#include "config.h"
#include <stdbool.h>
#include <string.h>
#include "mutt/lib.h"
#include "gui/lib.h"
#include "color/lib.h"
#include "key/lib.h"
#include "menu/lib.h"
#include "ssl.h"

/// Help Bar for the Certificate Verification dialog
static const struct Mapping VerifyHelp[] = {
  // clang-format off
  { N_("Exit"), OP_GDL_EXIT },
  { N_("Help"), OP_GGL_DISPLAY_HELP },
  { NULL, 0 },
  // clang-format on
};

/**
 * menu_dialog_dokey - Check if there are any menu key events to process
 * @param menu Current Menu
 * @param id   KeyEvent ID
 * @retval  0 An event occurred for the menu, or a timeout
 * @retval -1 There was an event, but not for menu
 */
static int menu_dialog_dokey(struct Menu *menu, int *id)
{
  struct KeyEvent event = mutt_getch(GETCH_IGNORE_MACRO);

  if ((event.op == OP_SYS_TIMEOUT) || (event.op == OP_SYS_ABORT))
  {
    *id = event.op;
    return 0;
  }

  struct CertMenuData *mdata = menu->mdata;
  char *p = NULL;
  if ((event.ch != 0) && (p = strchr(mdata->keys, event.ch)))
  {
    *id = OP_MAX + (p - mdata->keys + 1);
    return 0;
  }

  if (event.op == OP_NULL)
    mutt_unget_ch(event.ch);
  else
    mutt_unget_op(event.op);
  return -1;
}

/**
 * menu_dialog_translate_op - Convert menubar movement to scrolling
 * @param op Action requested, e.g. OP_GSL_SELECT_NEXT_ENTRY
 * @retval num Action to perform, e.g. OP_GSC_SCROLL_LINE_DOWN
 */
static int menu_dialog_translate_op(int op)
{
  switch (op)
  {
    case OP_GSL_SELECT_NEXT_ENTRY:
      return OP_GSC_SCROLL_LINE_DOWN;
    case OP_GSL_SELECT_PREVIOUS_ENTRY:
      return OP_GSC_SCROLL_LINE_UP;
    case OP_GSC_SCROLL_SELECTION_TO_TOP:
      return OP_GSL_SELECT_PAGE_TOP;
    case OP_GSC_SCROLL_SELECTION_TO_BOTTOM:
      return OP_GSL_SELECT_PAGE_BOTTOM;
    case OP_GSC_SCROLL_SELECTION_TO_MIDDLE:
      return OP_GSL_SELECT_PAGE_MIDDLE;
    default:
      break;
  }

  return op;
}

/**
 * cert_make_entry - Create a Certificate for the Menu - Implements Menu::make_entry() - @ingroup menu_make_entry
 */
static int cert_make_entry(struct Menu *menu, int line, int max_cols, struct Buffer *buf)
{
  struct CertMenuData *mdata = menu->mdata;

  int total_cols = 0;

  const char **line_ptr = ARRAY_GET(mdata->carr, line);
  if (line_ptr)
  {
    const int bytes = buf_addstr(buf, *line_ptr);
    total_cols = mutt_strnwidth(buf_string(buf), bytes);
  }

  return total_cols;
}

/**
 * dlg_certificate - Ask the user to validate the certificate - @ingroup gui_dlg
 * @param title        Menu title
 * @param carr         Certificate text to display
 * @param allow_always If true, allow the user to always accept the certificate
 * @param allow_skip   If true, allow the user to skip the verification
 * @retval 1 Reject certificate (or menu aborted)
 * @retval 2 Accept certificate once
 * @retval 3 Accept certificate always/skip (see notes)
 * @retval 4 Accept certificate skip
 *
 * The Verify Certificate Dialog shows a list of signatures for a domain certificate.
 * They can choose whether to accept or reject it.
 *
 * The possible retvals will depend on the parameters.
 * The options are given in the order: Reject, Once, Always, Skip.
 * The retval represents the chosen option.
 */
int dlg_certificate(const char *title, struct StringArray *carr, bool allow_always, bool allow_skip)
{
  const struct MenuDefinition *md_generic = generic_get_menu_definition();
  struct SimpleDialogWindows sdw = simple_dialog_new(md_generic, WT_DLG_CERTIFICATE, VerifyHelp);

  struct CertMenuData mdata = { carr };

  struct Menu *menu = sdw.menu;
  menu->mdata = &mdata;
  menu->mdata_free = NULL; // Menu doesn't own the data
  menu->make_entry = cert_make_entry;
  menu->max = ARRAY_SIZE(carr);
  menu->show_indicator = false;

  sbar_set_title(sdw.sbar, title);

  if (allow_always)
  {
    if (allow_skip)
    {
      mdata.prompt = _("(r)eject, accept (o)nce, (a)ccept always, (s)kip");
      /* L10N: The letters correspond to the choices in the string:
         "(r)eject, accept (o)nce, (a)ccept always, (s)kip"
         This is an interactive certificate confirmation prompt for an SSL connection. */
      mdata.keys = _("roas");
    }
    else
    {
      mdata.prompt = _("(r)eject, accept (o)nce, (a)ccept always");
      /* L10N: The letters correspond to the choices in the string:
         "(r)eject, accept (o)nce, (a)ccept always"
         This is an interactive certificate confirmation prompt for an SSL connection. */
      mdata.keys = _("roa");
    }
  }
  else
  {
    if (allow_skip)
    {
      mdata.prompt = _("(r)eject, accept (o)nce, (s)kip");
      /* L10N: The letters correspond to the choices in the string:
         "(r)eject, accept (o)nce, (s)kip"
         This is an interactive certificate confirmation prompt for an SSL connection. */
      mdata.keys = _("ros");
    }
    else
    {
      mdata.prompt = _("(r)eject, accept (o)nce");
      /* L10N: The letters correspond to the choices in the string:
         "(r)eject, accept (o)nce"
         This is an interactive certificate confirmation prompt for an SSL connection. */
      mdata.keys = _("ro");
    }
  }
  msgwin_set_text(NULL, mdata.prompt, MT_COLOR_PROMPT);

  struct MuttWindow *old_focus = window_set_focus(menu->win);
  // ---------------------------------------------------------------------------
  // Event Loop
  int choice = 0;
  int op = OP_NULL;
  struct KeyEvent event = { 0, OP_NULL };
  do
  {
    window_redraw(NULL);
    msgwin_set_text(NULL, mdata.prompt, MT_COLOR_PROMPT);

    // Try to catch dialog keys before ops
    if (menu_dialog_dokey(menu, &op) != 0)
    {
      event = km_dokey(md_generic, GETCH_IGNORE_MACRO);
      op = event.op;
    }

    if (op == OP_SYS_TIMEOUT)
      continue;

    // Convert menubar movement to scrolling
    op = menu_dialog_translate_op(op);

    if (op <= OP_MAX)
      mutt_debug(LL_DEBUG1, "Got op %s (%d)\n", opcodes_get_name(op), op);
    else
      mutt_debug(LL_DEBUG1, "Got choice %d\n", op - OP_MAX);

    switch (op)
    {
      case OP_SYS_ABORT: // Abort: Ctrl-G
      case OP_GDL_QUIT:  // Q)uit
      case OP_MAX + 1:   // R)eject
        choice = 1;
        break;
      case OP_MAX + 2: // O)nce
        choice = 2;
        break;
      case OP_MAX + 3: // A)lways / S)kip
        choice = 3;
        break;
      case OP_MAX + 4: // S)kip
        choice = 4;
        break;

      case OP_GSL_SELECT_ENTRY_BY_NUMBER:
        mutt_error(_("Jumping is not implemented for dialogs"));
        continue;

      case OP_GSR_SEARCH_BACKWARD:
      case OP_GSR_SEARCH_FORWARD:
      case OP_GSR_SEARCH_NEXT:
      case OP_GSR_SEARCH_PREVIOUS:
        mutt_error(_("Search is not implemented for this menu"));
        continue;

      default:
        break;
    }

    (void) menu_function_dispatcher(menu->win, &event);
  } while (choice == 0);
  // ---------------------------------------------------------------------------

  window_set_focus(old_focus);
  simple_dialog_free(&sdw.dlg);

  return choice;
}
