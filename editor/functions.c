/**
 * @file
 * Editor functions
 *
 * @authors
 * Copyright (C) 2022-2026 Richard Russon <rich@flatcap.org>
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
 * @page editor_functions Editor functions
 *
 * Editor functions
 */

#include "config.h"
#include <wchar.h>
#include "mutt/lib.h"
#include "config/lib.h"
#include "core/lib.h"
#include "gui/lib.h"
#include "mutt.h"
#include "functions.h"
#include "complete/lib.h"
#include "history/lib.h"
#include "key/lib.h"
#include "menu/lib.h"
#include "enter.h"
#include "module_data.h"
#include "mutt_logging.h"
#include "state.h"
#include "wdata.h"

// clang-format off
/**
 * @anchor op_editor
 * OpEditor - Functions for the Editor Menu
 */
static const struct MenuFuncOp OpEditor[] = { /* map: editor */
  // Editor NeoMutt
  { "capitalize-word",               OP_EDI_CAPITALIZE_WORD },
  { "delete-line",                   OP_EDI_DELETE_LINE },
  { "delete-next-char",              OP_EDI_DELETE_NEXT_CHAR },
  { "delete-prev-char",              OP_EDI_DELETE_PREV_CHAR },
  { "delete-prev-word",              OP_EDI_DELETE_PREV_WORD },
  { "delete-to-line-end",            OP_EDI_DELETE_TO_LINE_END },
  { "delete-to-line-start",          OP_EDI_DELETE_TO_LINE_START },
  { "delete-to-word-end",            OP_EDI_DELETE_TO_WORD_END },
  { "lowercase-word",                OP_EDI_LOWERCASE_WORD },
  { "move-char-left",                OP_EDI_MOVE_CHAR_LEFT },
  { "move-char-right",               OP_EDI_MOVE_CHAR_RIGHT },
  { "move-line-end",                 OP_EDI_MOVE_LINE_END },
  { "move-line-start",               OP_EDI_MOVE_LINE_START },
  { "move-word-left",                OP_EDI_MOVE_WORD_LEFT },
  { "move-word-right",               OP_EDI_MOVE_WORD_RIGHT },
  { "quote-next-char",               OP_EDI_QUOTE_NEXT_CHAR },
  { "transpose-chars",               OP_EDI_TRANSPOSE_CHARS },
  { "uppercase-word",                OP_EDI_UPPERCASE_WORD },

  // Editor Readline Compatibility
  { "backspace",                     OP_EDI_DELETE_PREV_CHAR },
  { "backward-char",                 OP_EDI_MOVE_CHAR_LEFT },
  { "backward-word",                 OP_EDI_MOVE_WORD_LEFT },
  { "bol",                           OP_EDI_MOVE_LINE_START },
  { "capitalize-word",               OP_EDI_CAPITALIZE_WORD },
  { "delete-char",                   OP_EDI_DELETE_NEXT_CHAR },
  { "downcase-word",                 OP_EDI_LOWERCASE_WORD },
  { "eol",                           OP_EDI_MOVE_LINE_END },
  { "forward-char",                  OP_EDI_MOVE_CHAR_RIGHT },
  { "forward-word",                  OP_EDI_MOVE_WORD_RIGHT },
  { "kill-eol",                      OP_EDI_DELETE_TO_LINE_END },
  { "kill-eow",                      OP_EDI_DELETE_TO_WORD_END },
  { "kill-line",                     OP_EDI_DELETE_TO_LINE_START },
  { "kill-whole-line",               OP_EDI_DELETE_LINE },
  { "kill-word",                     OP_EDI_DELETE_PREV_WORD },
  { "quote-char",                    OP_EDI_QUOTE_NEXT_CHAR },
  { "transpose-chars",               OP_EDI_TRANSPOSE_CHARS },
  { "upcase-word",                   OP_EDI_UPPERCASE_WORD },

  // Editor Misc
  { "complete",                      OP_EDI_COMPLETE },
  { "complete-mailbox",              OP_EDI_COMPLETE_MAILBOX },
  { "complete-query",                OP_EDI_COMPLETE_QUERY },
  { "history-search",                OP_EDI_HISTORY_SEARCH },
  { "history-select-next-entry",     OP_EDI_HISTORY_SELECT_NEXT_ENTRY },
  { "history-select-previous-entry", OP_EDI_HISTORY_SELECT_PREVIOUS_ENTRY },

  // Generic Global
  { "display-help",                  OP_GGL_DISPLAY_HELP },
  { "redraw-screen",                 OP_GGL_REDRAW_SCREEN },
  { "screenshot",                    OP_GGL_SCREENSHOT },

  // Deprecated
  { "buffy-cycle",                   OP_EDI_COMPLETE_MAILBOX,              MFF_DEPRECATED },
  { "help",                          OP_GGL_DISPLAY_HELP,                  MFF_DEPRECATED },
  { "history-down",                  OP_EDI_HISTORY_SELECT_NEXT_ENTRY,     MFF_DEPRECATED },
  { "history-up",                    OP_EDI_HISTORY_SELECT_PREVIOUS_ENTRY, MFF_DEPRECATED },
  { "mailbox-cycle",                 OP_EDI_COMPLETE_MAILBOX,              MFF_DEPRECATED },
  { NULL, 0 },
};

/**
 * EditorDefaultBindings - Key bindings for the Editor Menu
 */
static const struct MenuOpSeq EditorDefaultBindings[] = { /* map: editor */
  // Editor Readline
  { OP_EDI_CAPITALIZE_WORD,                "\033c" },         // <Alt-c>
  { OP_EDI_DELETE_NEXT_CHAR,               "<delete>" },
  { OP_EDI_DELETE_NEXT_CHAR,               "\004" },          // <Ctrl-D>
  { OP_EDI_DELETE_PREV_CHAR,               "<backspace>" },
  { OP_EDI_DELETE_PREV_CHAR,               "\010" },          // <Ctrl-H>
  { OP_EDI_DELETE_PREV_CHAR,               "\177" },          // <Backspace>
  { OP_EDI_DELETE_PREV_WORD,               "\027" },          // <Ctrl-W>
  { OP_EDI_DELETE_TO_LINE_END,             "\013" },          // <Ctrl-K>
  { OP_EDI_DELETE_TO_LINE_START,           "\025" },          // <Ctrl-U>
  { OP_EDI_DELETE_TO_WORD_END,             "\033d" },         // <Alt-d>
  { OP_EDI_LOWERCASE_WORD,                 "\033l" },         // <Alt-l>
  { OP_EDI_MOVE_CHAR_LEFT,                 "<left>" },
  { OP_EDI_MOVE_CHAR_LEFT,                 "\002" },          // <Ctrl-B>
  { OP_EDI_MOVE_CHAR_RIGHT,                "<right>" },
  { OP_EDI_MOVE_CHAR_RIGHT,                "\006" },          // <Ctrl-F>
  { OP_EDI_MOVE_LINE_END,                  "<end>" },
  { OP_EDI_MOVE_LINE_END,                  "\005" },          // <Ctrl-E>
  { OP_EDI_MOVE_LINE_START,                "<home>" },
  { OP_EDI_MOVE_LINE_START,                "\001" },          // <Ctrl-A>
  { OP_EDI_MOVE_WORD_LEFT,                 "\033b" },         // <Alt-b>
  { OP_EDI_MOVE_WORD_RIGHT,                "\033f" },         // <Alt-f>
  { OP_EDI_QUOTE_NEXT_CHAR,                "\026" },          // <Ctrl-V>
  { OP_EDI_UPPERCASE_WORD,                 "\033u" },         // <Alt-u>

  // Editor Misc
  { OP_EDI_COMPLETE,                       "\t" },            // <Tab>
  { OP_EDI_COMPLETE_MAILBOX,               " " },             // <Space>
  { OP_EDI_COMPLETE_QUERY,                 "\024" },          // <Ctrl-T>
  { OP_EDI_HISTORY_SEARCH,                 "\022" },          // <Ctrl-R>
  { OP_EDI_HISTORY_SELECT_NEXT_ENTRY,      "<down>" },
  { OP_EDI_HISTORY_SELECT_NEXT_ENTRY,      "\016" },          // <Ctrl-N>
  { OP_EDI_HISTORY_SELECT_PREVIOUS_ENTRY,  "<up>" },
  { OP_EDI_HISTORY_SELECT_PREVIOUS_ENTRY,  "\020" },          // <Ctrl-P>

  // Generic Global
  { OP_GGL_DISPLAY_HELP,                   "\033?" },         // <Alt-?>
  { OP_GGL_REDRAW_SCREEN,                  "\014" },          // <Ctrl-L>
  { 0, NULL },
};
// clang-format on

/**
 * editor_init_keys - Initialise the Editor Keybindings - Implements ::init_keys_api
 */
void editor_init_keys(struct NeoMutt *n, struct SubMenu *sm_generic)
{
  struct EditorModuleData *mod_data = neomutt_get_module_data(n, MODULE_ID_EDITOR);
  ASSERT(mod_data);

  struct MenuDefinition *md = NULL;
  struct SubMenu *sm = NULL;

  sm = km_register_submenu(OpEditor);
  md = km_register_menu(MENU_EDITOR, "editor");
  km_menu_add_submenu(md, sm);
  km_menu_add_bindings(md, EditorDefaultBindings);

  mod_data->md_editor = md;
  mod_data->sm_editor = sm;
}

/**
 * replace_part - Search and replace on a buffer
 * @param es    Current state of the input buffer
 * @param from  Starting point for the replacement
 * @param buf   Replacement string
 */
void replace_part(struct EnterState *es, size_t from, const char *buf)
{
  /* Save the suffix */
  size_t savelen = es->lastchar - es->curpos;
  wchar_t *savebuf = NULL;

  if (savelen)
  {
    savebuf = MUTT_MEM_CALLOC(savelen, wchar_t);
    wmemcpy(savebuf, es->wbuf + es->curpos, savelen);
  }

  /* Convert to wide characters */
  es->curpos = mutt_mb_mbstowcs(&es->wbuf, &es->wbuflen, from, buf);

  if (savelen)
  {
    /* Make space for suffix */
    if (es->curpos + savelen > es->wbuflen)
    {
      es->wbuflen = es->curpos + savelen;
      MUTT_MEM_REALLOC(&es->wbuf, es->wbuflen, wchar_t);
    }

    /* Restore suffix */
    wmemcpy(es->wbuf + es->curpos, savebuf, savelen);
    FREE(&savebuf);
  }

  es->lastchar = es->curpos + savelen;
}

// -----------------------------------------------------------------------------

/**
 * op_editor_complete - Complete filename or alias - Implements ::enter_function_t - @ingroup enter_function_api
 *
 * This function handles:
 * - OP_EDI_COMPLETE
 * - OP_EDI_COMPLETE_MAILBOX
 * - OP_EDI_COMPLETE_QUERY
 */
static int op_editor_complete(struct EnterFunctionData *fdata, const struct KeyEvent *event)
{
  struct EnterWindowData *wdata = fdata->wdata;
  if (wdata->tabs == 0)
  {
    if (wdata->cd)
      completion_data_reset(wdata->cd);
    else
      wdata->cd = completion_data_new();
  }

  wdata->tabs++;
  wdata->redraw = ENTER_REDRAW_LINE;

  if (wdata->comp_api && wdata->comp_api->complete)
    return wdata->comp_api->complete(wdata, event->op);

  return FR_NO_ACTION;
}

// -----------------------------------------------------------------------------

/**
 * op_history_select_next_entry - Scroll down through the history list - Implements ::enter_function_t - @ingroup enter_function_api
 */
static int op_history_select_next_entry(struct EnterFunctionData *fdata,
                                        const struct KeyEvent *event)
{
  struct EnterWindowData *wdata = fdata->wdata;
  if (wdata->hclass == HC_NONE)
    return FR_SUCCESS;

  wdata->state->curpos = wdata->state->lastchar;
  if (mutt_hist_at_scratch(wdata->hclass))
  {
    buf_mb_wcstombs(wdata->buffer, wdata->state->wbuf, wdata->state->curpos);
    mutt_hist_save_scratch(wdata->hclass, buf_string(wdata->buffer));
  }
  replace_part(wdata->state, 0, mutt_hist_next(wdata->hclass));
  wdata->redraw = ENTER_REDRAW_INIT;
  return FR_SUCCESS;
}

/**
 * op_history_search - Search through the history list - Implements ::enter_function_t - @ingroup enter_function_api
 */
static int op_history_search(struct EnterFunctionData *fdata, const struct KeyEvent *event)
{
  struct EnterWindowData *wdata = fdata->wdata;
  if (wdata->hclass == HC_NONE)
    return FR_SUCCESS;

  wdata->state->curpos = wdata->state->lastchar;
  buf_mb_wcstombs(wdata->buffer, wdata->state->wbuf, wdata->state->curpos);
  mutt_hist_complete(wdata->buffer, wdata->hclass);
  replace_part(wdata->state, 0, wdata->buffer->data);
  return FR_CONTINUE;
}

/**
 * op_history_select_previous_entry - Scroll up through the history list - Implements ::enter_function_t - @ingroup enter_function_api
 */
static int op_history_select_previous_entry(struct EnterFunctionData *fdata,
                                            const struct KeyEvent *event)
{
  struct EnterWindowData *wdata = fdata->wdata;
  if (wdata->hclass == HC_NONE)
    return FR_SUCCESS;

  wdata->state->curpos = wdata->state->lastchar;
  if (mutt_hist_at_scratch(wdata->hclass))
  {
    buf_mb_wcstombs(wdata->buffer, wdata->state->wbuf, wdata->state->curpos);
    mutt_hist_save_scratch(wdata->hclass, buf_string(wdata->buffer));
  }
  replace_part(wdata->state, 0, mutt_hist_prev(wdata->hclass));
  wdata->redraw = ENTER_REDRAW_INIT;
  return FR_SUCCESS;
}

// -----------------------------------------------------------------------------

/**
 * op_editor_delete_prev_char - Delete the char in front of the cursor - Implements ::enter_function_t - @ingroup enter_function_api
 */
static int op_editor_delete_prev_char(struct EnterFunctionData *fdata,
                                      const struct KeyEvent *event)
{
  struct EnterWindowData *wdata = fdata->wdata;
  int rc = editor_backspace(wdata->state);

  if ((rc == FR_ERROR) && editor_buffer_is_empty(wdata->state))
  {
    const bool c_abort_backspace = cs_subset_bool(fdata->n->sub, "abort_backspace");
    if (c_abort_backspace)
    {
      buf_reset(wdata->buffer);
      wdata->done = true;
      rc = FR_SUCCESS;
    }
  }

  return rc;
}

/**
 * op_editor_move_char_left - Move the cursor one character to the left - Implements ::enter_function_t - @ingroup enter_function_api
 */
static int op_editor_move_char_left(struct EnterFunctionData *fdata,
                                    const struct KeyEvent *event)
{
  struct EnterWindowData *wdata = fdata->wdata;
  return editor_backward_char(wdata->state);
}

/**
 * op_editor_move_word_left - Move the cursor to the beginning of the word - Implements ::enter_function_t - @ingroup enter_function_api
 */
static int op_editor_move_word_left(struct EnterFunctionData *fdata,
                                    const struct KeyEvent *event)
{
  struct EnterWindowData *wdata = fdata->wdata;
  return editor_backward_word(wdata->state);
}

/**
 * op_editor_move_line_start - Jump to the beginning of the line - Implements ::enter_function_t - @ingroup enter_function_api
 */
static int op_editor_move_line_start(struct EnterFunctionData *fdata,
                                     const struct KeyEvent *event)
{
  struct EnterWindowData *wdata = fdata->wdata;
  return editor_bol(wdata->state);
}

/**
 * op_editor_capitalize_word - Capitalize the word - Implements ::enter_function_t - @ingroup enter_function_api
 * This function handles:
 * - OP_EDI_CAPITALIZE_WORD
 * - OP_EDI_LOWERCASE_WORD
 * - OP_EDI_UPPERCASE_WORD
 */
static int op_editor_capitalize_word(struct EnterFunctionData *fdata,
                                     const struct KeyEvent *event)
{
  struct EnterWindowData *wdata = fdata->wdata;
  enum EnterCase ec;
  switch (event->op)
  {
    case OP_EDI_CAPITALIZE_WORD:
      ec = EC_CAPITALIZE;
      break;
    case OP_EDI_LOWERCASE_WORD:
      ec = EC_DOWNCASE;
      break;
    case OP_EDI_UPPERCASE_WORD:
      ec = EC_UPCASE;
      break;
    default:
      return FR_ERROR;
  }
  return editor_case_word(wdata->state, ec);
}

/**
 * op_editor_delete_next_char - Delete the char under the cursor - Implements ::enter_function_t - @ingroup enter_function_api
 */
static int op_editor_delete_next_char(struct EnterFunctionData *fdata,
                                      const struct KeyEvent *event)
{
  struct EnterWindowData *wdata = fdata->wdata;
  return editor_delete_char(wdata->state);
}

/**
 * op_editor_move_line_end - Jump to the end of the line - Implements ::enter_function_t - @ingroup enter_function_api
 */
static int op_editor_move_line_end(struct EnterFunctionData *fdata, const struct KeyEvent *event)
{
  struct EnterWindowData *wdata = fdata->wdata;
  int rc = editor_eol(wdata->state);
  wdata->redraw = ENTER_REDRAW_INIT;
  return rc;
}

/**
 * op_editor_move_char_right - Move the cursor one character to the right - Implements ::enter_function_t - @ingroup enter_function_api
 */
static int op_editor_move_char_right(struct EnterFunctionData *fdata,
                                     const struct KeyEvent *event)
{
  struct EnterWindowData *wdata = fdata->wdata;
  return editor_forward_char(wdata->state);
}

/**
 * op_editor_move_word_right - Move the cursor to the end of the word - Implements ::enter_function_t - @ingroup enter_function_api
 */
static int op_editor_move_word_right(struct EnterFunctionData *fdata,
                                     const struct KeyEvent *event)
{
  struct EnterWindowData *wdata = fdata->wdata;
  return editor_forward_word(wdata->state);
}

/**
 * op_editor_delete_to_line_end - Delete chars from cursor to end of line - Implements ::enter_function_t - @ingroup enter_function_api
 */
static int op_editor_delete_to_line_end(struct EnterFunctionData *fdata,
                                        const struct KeyEvent *event)
{
  struct EnterWindowData *wdata = fdata->wdata;
  return editor_kill_eol(wdata->state);
}

/**
 * op_editor_delete_to_word_end - Delete chars from the cursor to the end of the word - Implements ::enter_function_t - @ingroup enter_function_api
 */
static int op_editor_delete_to_word_end(struct EnterFunctionData *fdata,
                                        const struct KeyEvent *event)
{
  struct EnterWindowData *wdata = fdata->wdata;
  return editor_kill_eow(wdata->state);
}

/**
 * op_editor_delete_to_line_start - Delete all chars on the line - Implements ::enter_function_t - @ingroup enter_function_api
 */
static int op_editor_delete_to_line_start(struct EnterFunctionData *fdata,
                                          const struct KeyEvent *event)
{
  struct EnterWindowData *wdata = fdata->wdata;
  return editor_kill_line(wdata->state);
}

/**
 * op_editor_delete_line - Delete all chars on the line - Implements ::enter_function_t - @ingroup enter_function_api
 */
static int op_editor_delete_line(struct EnterFunctionData *fdata, const struct KeyEvent *event)
{
  struct EnterWindowData *wdata = fdata->wdata;
  return editor_kill_whole_line(wdata->state);
}

/**
 * op_editor_delete_prev_word - Delete the word in front of the cursor - Implements ::enter_function_t - @ingroup enter_function_api
 */
static int op_editor_delete_prev_word(struct EnterFunctionData *fdata,
                                      const struct KeyEvent *event)
{
  struct EnterWindowData *wdata = fdata->wdata;
  return editor_kill_word(wdata->state);
}

/**
 * op_editor_quote_next_char - Quote the next typed key - Implements ::enter_function_t - @ingroup enter_function_api
 *
 * As part of the line-editor, this function uses the message window.
 *
 * @sa #gui_mw
 */
static int op_editor_quote_next_char(struct EnterFunctionData *fdata,
                                     const struct KeyEvent *event)
{
  struct EnterWindowData *wdata = fdata->wdata;
  struct KeyEvent event_q = { 0, OP_NULL };
  do
  {
    window_redraw(NULL);
    event_q = mutt_getch(GETCH_NONE);
  } while ((event_q.op == OP_TIMEOUT) || (event_q.op == OP_REPAINT));

  if (event_q.op != OP_ABORT)
  {
    if (self_insert(wdata, event_q.ch))
    {
      wdata->done = true;
      return FR_SUCCESS;
    }
  }
  return FR_SUCCESS;
}

/**
 * op_editor_transpose_chars - Transpose character under cursor with previous - Implements ::enter_function_t - @ingroup enter_function_api
 */
static int op_editor_transpose_chars(struct EnterFunctionData *fdata,
                                     const struct KeyEvent *event)
{
  struct EnterWindowData *wdata = fdata->wdata;
  return editor_transpose_chars(wdata->state);
}

/**
 * op_display_help - Display Help - Implements ::enter_function_t - @ingroup enter_function_api
 */
static int op_display_help(struct EnterFunctionData *fdata, const struct KeyEvent *event)
{
  mutt_help(fdata->mod_data->md_editor);
  return FR_SUCCESS;
}

/**
 * op_redraw_screen - Redraw the screen - Implements ::enter_function_t - @ingroup enter_function_api
 */
static int op_redraw_screen(struct EnterFunctionData *fdata, const struct KeyEvent *event)
{
  mutt_clear_error();
  clearok(stdscr, true);
  mutt_resize_screen();
  window_invalidate_all();
  window_redraw(NULL);
  return FR_SUCCESS;
}

// -----------------------------------------------------------------------------

/**
 * EnterFunctions - All the NeoMutt functions that Enter supports
 */
static const struct EnterFunction EnterFunctions[] = {
  // clang-format off
  { OP_EDI_CAPITALIZE_WORD,               op_editor_capitalize_word },
  { OP_EDI_COMPLETE,                      op_editor_complete },
  { OP_EDI_COMPLETE_MAILBOX,              op_editor_complete },
  { OP_EDI_COMPLETE_QUERY,                op_editor_complete },
  { OP_EDI_DELETE_LINE,                   op_editor_delete_line },
  { OP_EDI_DELETE_NEXT_CHAR,              op_editor_delete_next_char },
  { OP_EDI_DELETE_PREV_CHAR,              op_editor_delete_prev_char },
  { OP_EDI_DELETE_PREV_WORD,              op_editor_delete_prev_word },
  { OP_EDI_DELETE_TO_LINE_END,            op_editor_delete_to_line_end },
  { OP_EDI_DELETE_TO_LINE_START,          op_editor_delete_to_line_start },
  { OP_EDI_DELETE_TO_WORD_END,            op_editor_delete_to_word_end },
  { OP_EDI_HISTORY_SEARCH,                op_history_search },
  { OP_EDI_HISTORY_SELECT_NEXT_ENTRY,     op_history_select_next_entry },
  { OP_EDI_HISTORY_SELECT_PREVIOUS_ENTRY, op_history_select_previous_entry },
  { OP_EDI_LOWERCASE_WORD,                op_editor_capitalize_word },
  { OP_EDI_MOVE_CHAR_LEFT,                op_editor_move_char_left },
  { OP_EDI_MOVE_CHAR_RIGHT,               op_editor_move_char_right },
  { OP_EDI_MOVE_LINE_END,                 op_editor_move_line_end },
  { OP_EDI_MOVE_LINE_START,               op_editor_move_line_start },
  { OP_EDI_MOVE_WORD_LEFT,                op_editor_move_word_left },
  { OP_EDI_MOVE_WORD_RIGHT,               op_editor_move_word_right },
  { OP_EDI_QUOTE_NEXT_CHAR,               op_editor_quote_next_char },
  { OP_EDI_TRANSPOSE_CHARS,               op_editor_transpose_chars },
  { OP_EDI_UPPERCASE_WORD,                op_editor_capitalize_word },
  { OP_GGL_DISPLAY_HELP,                  op_display_help },
  { OP_GGL_REDRAW_SCREEN,                 op_redraw_screen },
  { 0, NULL },
  // clang-format on
};

/**
 * enter_function_dispatcher - Perform an Enter function - Implements ::function_dispatcher_t - @ingroup dispatcher_api
 */
int enter_function_dispatcher(struct MuttWindow *win, const struct KeyEvent *event)
{
  if (!event || !win || !win->wdata)
    return FR_UNKNOWN;

  const int op = event->op;

  struct EditorModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_EDITOR);

  struct EnterFunctionData fdata = {
    .n = NeoMutt,
    .mod_data = mod_data,
    .wdata = win->wdata,
  };

  int rc = FR_UNKNOWN;
  for (size_t i = 0; EnterFunctions[i].op != OP_NULL; i++)
  {
    const struct EnterFunction *fn = &EnterFunctions[i];
    if (fn->op == op)
    {
      rc = fn->function(&fdata, event);
      break;
    }
  }

  if (rc == FR_UNKNOWN) // Not our function
    return rc;

  const char *result = dispatcher_get_retval_name(rc);
  mutt_debug(LL_DEBUG1, "Handled %s (%d) -> %s\n", opcodes_get_name(op), op, NONULL(result));

  dispatcher_flush_on_error(rc);
  return rc;
}

/**
 * editor_get_menu_definition - Get the Editor Menu Definition
 * @retval ptr Editor Menu Definition
 */
struct MenuDefinition *editor_get_menu_definition(void)
{
  struct EditorModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_EDITOR);
  ASSERT(mod_data);

  return mod_data->md_editor;
}

/**
 * editor_get_submenu - Get the Editor SubMenu
 * @retval ptr Editor SubMenu
 */
struct SubMenu *editor_get_submenu(void)
{
  struct EditorModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_EDITOR);
  ASSERT(mod_data);

  return mod_data->sm_editor;
}
