/**
 * @file
 * GUI display the mailboxes in a side panel
 *
 * @authors
 * Copyright (C) 2016-2017 Kevin J. McCarthy <kevin@8t8.us>
 * Copyright (C) 2018-2026 Richard Russon <rich@flatcap.org>
 * Copyright (C) 2022 Pietro Cerutti <gahr@gahr.ch>
 * Copyright (C) 2023 Whitney Cumber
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
 * @page sidebar_sidebar GUI display the mailboxes in a side panel
 *
 * GUI display the mailboxes in a side panel
 */

#include "config.h"
#include <stdbool.h>
#include <stdio.h>
#include "private.h"
#include "mutt/lib.h"
#include "config/lib.h"
#include "core/lib.h"
#include "gui/lib.h"
#include "lib.h"
#include "color/lib.h"
#include "index/lib.h"
#include "key/get.h"

/**
 * SbCommands - Sidebar Commands
 */
const struct Command SbCommands[] = {
  // clang-format off
  { "sidebar-pin", CMD_SIDEBAR_PIN, parse_sidebar_pin,
        N_("Pin a mailbox in the sidebar (keep visible)"),
        N_("sidebar-pin <mailbox> [ <mailbox> ... ]"),
        "optionalfeatures.html#sidebar-pin" },
  { "sidebar-unpin", CMD_SIDEBAR_UNPIN, parse_sidebar_unpin,
        N_("Unpin a previously pinned mailbox in the sidebar"),
        N_("sidebar-unpin { * | <mailbox> ... }"),
        "optionalfeatures.html#sidebar-pin" },

  // Deprecated
  { "sidebar_pin",         CMD_NONE, NULL, "sidebar-pin",   NULL, NULL, CF_SYNONYM },
  { "sidebar_unpin",       CMD_NONE, NULL, "sidebar-unpin", NULL, NULL, CF_SYNONYM },
  { "sidebar_whitelist",   CMD_NONE, NULL, "sidebar-pin",   NULL, NULL, CF_SYNONYM },
  { "unsidebar_whitelist", CMD_NONE, NULL, "sidebar-unpin", NULL, NULL, CF_SYNONYM },

  { NULL, CMD_NONE, NULL, NULL, NULL, NULL, CF_NONE },
  // clang-format on
};

/**
 * sb_get_highlight - Get the Mailbox that's highlighted in the sidebar
 * @param win Sidebar Window
 * @retval ptr Mailbox
 */
struct Mailbox *sb_get_highlight(struct MuttWindow *win)
{
  const bool c_sidebar_visible = cs_subset_bool(NeoMutt->sub, "sidebar_visible");
  if (!c_sidebar_visible)
    return NULL;

  struct SidebarWindowData *wdata = sb_wdata_get(win);
  if (!wdata || (wdata->hil_index < 0))
    return NULL;

  struct SbEntry **sbep = ARRAY_GET(&wdata->entries, wdata->hil_index);
  if (!sbep)
    return NULL;

  return (*sbep)->mailbox;
}

/**
 * sb_select_by_coords - Select the Sidebar entry at screen coordinates
 * @param win Sidebar Window
 * @param row Screen row
 * @param col Screen column
 * @retval 1  Highlight changed
 * @retval 0  Highlight already on the clicked entry
 * @retval -1 Click is outside the visible Sidebar entries
 */
int sb_select_by_coords(struct MuttWindow *win, int row, int col)
{
  if (!win || !mutt_window_is_visible(win))
    return -1;

  struct SidebarWindowData *wdata = sb_wdata_get(win);
  if (!wdata || wdata->top_index < 0)
    return -1;

  const struct WindowState *wstate = &win->state;
  if ((row < wstate->row_offset) || (row >= (wstate->row_offset + wstate->rows)) ||
      (col < wstate->col_offset) || (col >= (wstate->col_offset + wstate->cols)))
    return -1;

  const int wanted_row = row - wstate->row_offset;
  int visible_row = 0;

  struct SbEntry **sbep = NULL;
  ARRAY_FOREACH_FROM(sbep, &wdata->entries, wdata->top_index)
  {
    if (visible_row >= wstate->rows)
      break;
    if ((*sbep)->is_hidden)
      continue;

    if (visible_row == wanted_row)
    {
      if (wdata->hil_index == ARRAY_FOREACH_IDX_sbep)
        return 0;

      wdata->hil_index = ARRAY_FOREACH_IDX_sbep;
      win->actions |= WA_RECALC;
      return 1;
    }

    visible_row++;
  }

  return -1;
}

/**
 * sb_mouse_translate - Translate a mouse event for the Sidebar window
 * @param win           Sidebar Window
 * @param event         KeyEvent (may be a mouse event)
 * @retval out  consumed_only Set true if the event was a sidebar click that only
 *                           moved the highlight (caller should consume it)
 *
 * Returns a real opcode to dispatch, or #OP_NULL when the event is not a Sidebar
 * mouse event.  When the click fell inside the Sidebar but should only move the
 * highlight (a single click on a different entry), @a consumed_only is set and
 * #OP_NULL is returned so the caller can consume the event without "opening".
 */
bool sb_mouse_translate(struct MuttWindow *win, struct KeyEvent *event)
{
  if (!win || !event)
    return false;

  /* Only mouse events are handled here. */
  if ((event->op < OP_MOUSE_CLICK) || (event->op > OP_MOUSE_WHEEL_DOWN))
    return false;

  const int sb_rc = sb_select_by_coords(win, event->mouse_row, event->mouse_col);
  if (sb_rc < 0)
    return false; /* click outside the Sidebar */

  /* sb_select_by_coords() has already moved the highlight (sb_rc == 1) or
   * confirmed it was already on the clicked entry (sb_rc == 0). */
  if ((sb_rc == 0) || (event->op == OP_MOUSE_DOUBLE_CLICK))
  {
    event->op = OP_SID_ACTIVATE_ENTRY;
    return false;
  }

  return true;
}

/**
 * sb_add_mailbox - Add a Mailbox to the Sidebar
 * @param wdata Sidebar data
 * @param m     Mailbox to add
 *
 * The Sidebar will be re-sorted, and the indices updated, when sb_recalc() is
 * called.
 */
void sb_add_mailbox(struct SidebarWindowData *wdata, struct Mailbox *m)
{
  if (!m)
    return;

  struct SbEntry **sbep = NULL;
  ARRAY_FOREACH(sbep, &wdata->entries)
  {
    if ((*sbep)->mailbox == m)
      return;
  }

  /* Any new/deleted mailboxes will cause a refresh.  As long as
   * they're valid, our pointers will be updated in prepare_sidebar() */

  struct IndexSharedData *shared = wdata->shared;
  struct SbEntry *entry = MUTT_MEM_CALLOC(1, struct SbEntry);
  entry->mailbox = m;
  entry->score = -1;

  if (wdata->top_index < 0)
    wdata->top_index = ARRAY_SIZE(&wdata->entries);
  if (wdata->bot_index < 0)
    wdata->bot_index = ARRAY_SIZE(&wdata->entries);
  if ((wdata->opn_index < 0) && shared->mailbox &&
      mutt_str_equal(m->realpath, shared->mailbox->realpath))
  {
    wdata->opn_index = ARRAY_SIZE(&wdata->entries);
  }

  ARRAY_ADD(&wdata->entries, entry);
}

/**
 * sb_remove_mailbox - Remove a Mailbox from the Sidebar
 * @param wdata Sidebar data
 * @param m     Mailbox to remove
 */
void sb_remove_mailbox(struct SidebarWindowData *wdata, const struct Mailbox *m)
{
  struct SbEntry **sbep = NULL;
  ARRAY_FOREACH(sbep, &wdata->entries)
  {
    if ((*sbep)->mailbox != m)
      continue;

    struct SbEntry *sbe_remove = *sbep;
    ARRAY_REMOVE(&wdata->entries, sbep);
    FREE(&sbe_remove);

    if (wdata->opn_index == ARRAY_FOREACH_IDX_sbep)
    {
      // Open item was deleted
      wdata->opn_index = -1;
    }
    else if ((wdata->opn_index > 0) && (wdata->opn_index > ARRAY_FOREACH_IDX_sbep))
    {
      // Open item is still visible, so adjust the index
      wdata->opn_index--;
    }

    if (wdata->hil_index == ARRAY_FOREACH_IDX_sbep)
    {
      // If possible, keep the highlight where it is
      struct SbEntry **sbep_cur = ARRAY_GET(&wdata->entries, ARRAY_FOREACH_IDX_sbep);
      if (!sbep_cur)
      {
        // The last entry was deleted, so backtrack
        if (!sb_prev(wdata))
          wdata->hil_index = -1;
      }
      else if ((*sbep_cur)->is_hidden)
      {
        // Find the next unhidden entry, or the previous
        if (!sb_next(wdata) && !sb_prev(wdata))
          wdata->hil_index = -1;
      }
    }
    else if ((wdata->hil_index > 0) && (wdata->hil_index > ARRAY_FOREACH_IDX_sbep))
    {
      // Highlighted item is still visible, so adjust the index
      wdata->hil_index--;
    }
    break;
  }
}

/**
 * sb_set_current_mailbox - Set the current Mailbox
 * @param wdata Sidebar data
 * @param m     Mailbox
 */
void sb_set_current_mailbox(struct SidebarWindowData *wdata, struct Mailbox *m)
{
  wdata->opn_index = -1;

  struct SbEntry **sbep = NULL;
  ARRAY_FOREACH(sbep, &wdata->entries)
  {
    if (m && m->visible)
    {
      if (mutt_str_equal((*sbep)->mailbox->realpath, m->realpath))
      {
        wdata->opn_index = ARRAY_FOREACH_IDX_sbep;
        wdata->hil_index = ARRAY_FOREACH_IDX_sbep;
        break;
      }
    }
    (*sbep)->is_hidden = !(*sbep)->mailbox->visible;
  }
}

/**
 * sb_init - Set up the Sidebar
 * @param all_dialogs_window All Dialogs Window
 */
void sb_init(struct MuttWindow *all_dialogs_window)
{
  // Set a default style, if unset
  struct AttrColor *ac = simple_color_get(MT_COLOR_SIDEBAR_HIGHLIGHT);
  if (!attr_color_is_set(ac))
    ac->attrs = A_UNDERLINE;

  if (all_dialogs_window)
  {
    // Listen for dialog creation events
    notify_observer_add(all_dialogs_window->notify, NT_WINDOW,
                        sb_insertion_window_observer, NULL);
  }
}

/**
 * sb_cleanup - Clean up the Sidebar
 * @param sidebar_pinned List of pinned sidebar entries
 * @param all_dialogs_window All Dialogs Window
 */
void sb_cleanup(struct ListHead *sidebar_pinned, struct MuttWindow *all_dialogs_window)
{
  if (all_dialogs_window)
    notify_observer_remove(all_dialogs_window->notify, sb_insertion_window_observer, NULL);
  mutt_list_free(sidebar_pinned);
}
