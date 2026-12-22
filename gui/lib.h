/**
 * @file
 * Convenience wrapper for the gui headers
 *
 * @authors
 * Copyright (C) 2019 Richard Russon <rich@flatcap.org>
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
 * @page lib_gui Graphical code
 *
 * Curses and Window code
 *
 * | File                | Description                |
 * | :------------------ | :------------------------- |
 * | gui/bottombar.c     | @subpage gui_bottombar     |
 * | gui/config.c        | @subpage gui_config        |
 * | gui/curs_lib.c      | @subpage gui_curs_lib      |
 * | gui/dialog.c        | @subpage gui_dialog        |
 * | gui/functions.c     | @subpage gui_functions     |
 * | gui/global.c        | @subpage gui_global        |
 * | gui/module.c        | @subpage gui_module        |
 * | gui/msgcont.c       | @subpage gui_msgcont       |
 * | gui/msgwin.c        | @subpage gui_msgwin        |
 * | gui/msgwin_wdata.c  | @subpage gui_msgwin_wdata  |
 * | gui/mutt_curses.c   | @subpage gui_curses        |
 * | gui/mutt_window.c   | @subpage gui_window        |
 * | gui/mview.c         | @subpage gui_mview         |
 * | gui/opcodes.c       | @subpage gui_opcode        |
 * | gui/reflow.c        | @subpage gui_reflow        |
 * | gui/resize.c        | @subpage gui_resize        |
 * | gui/rootwin.c       | @subpage gui_rootwin       |
 * | gui/sbar.c          | @subpage gui_sbar          |
 * | gui/selection.c     | @subpage gui_selection     |
 * | gui/simple.c        | @subpage gui_simple        |
 * | gui/terminal.c      | @subpage gui_terminal      |
 * | gui/thread.c        | @subpage gui_thread        |
 * | gui/utilwin.c       | @subpage gui_utilwin       |
 * | gui/view_keycodes.c | @subpage gui_view_keycodes |
 */

#ifndef MUTT_GUI_LIB_H
#define MUTT_GUI_LIB_H

// IWYU pragma: begin_keep
#include "bottombar.h"
#include "curs_lib.h"
#include "dialog.h"
#include "functions.h"
#include "global.h"
#include "module_data.h"
#include "msgcont.h"
#include "msgwin.h"
#include "mutt_curses.h"
#include "mutt_window.h"
#include "mview.h"
#include "opcodes.h"
#include "reflow.h"
#include "rootwin.h"
#include "sbar.h"
#include "simple.h"
#include "terminal.h"
#include "thread.h"
#include "utilwin.h"
#include "view_keycodes.h"
// IWYU pragma: end_keep

#endif /* MUTT_GUI_LIB_H */
