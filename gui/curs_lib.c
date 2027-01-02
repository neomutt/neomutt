/**
 * @file
 * GUI miscellaneous curses (window drawing) routines
 *
 * @authors
 * Copyright (C) 2017-2025 Richard Russon <rich@flatcap.org>
 * Copyright (C) 2019-2020 Pietro Cerutti <gahr@gahr.ch>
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
 * @page gui_curs_lib Window drawing code
 *
 * GUI miscellaneous curses (window drawing) routines
 *
 * The following unused functions were removed:
 * - mutt_perror_debug()
 */

#include "config.h"
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <termios.h>
#include <unistd.h>
#include <wchar.h>
#include "mutt/lib.h"
#include "config/lib.h"
#include "core/lib.h"
#include "mutt.h"
#include "curs_lib.h"
#include "browser/lib.h"
#include "color/lib.h"
#include "editor/lib.h"
#include "history/lib.h"
#include "key/lib.h"
#include "question/lib.h"
#include "globals.h"
#include "msgcont.h"
#include "msgwin.h"
#include "mutt_curses.h"
#include "mutt_logging.h"
#include "mutt_window.h"
#include "opcodes.h"
#include "thread.h"
#include "view_keycodes.h"

/**
 * mutt_beep - Irritate the user
 * @param force If true, ignore the "$beep" config variable
 */
void mutt_beep(bool force)
{
  const bool c_beep = cs_subset_bool(NeoMutt->sub, "beep");
  if (force || c_beep)
    beep();
}

/**
 * mutt_refresh - Force a refresh of the screen
 */
void mutt_refresh(void)
{
  /* don't refresh when we are waiting for a child. */
  if (OptKeepQuiet)
    return;

  /* don't refresh in the middle of macros unless necessary */
  struct KeyModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_KEY);
  if (!ARRAY_EMPTY(&mod_data->macro_events) && !OptForceRefresh)
    return;

  /* else */
  refresh();
}

/**
 * mutt_need_hard_redraw - Force a hard refresh
 *
 * Make sure that the next refresh does a full refresh.  This could be
 * optimized by not doing it at all if DISPLAY is set as this might indicate
 * that a GUI based pinentry was used.  Having an option to customize this is
 * of course the NeoMutt way.
 */
void mutt_need_hard_redraw(void)
{
  // Forcibly switch to the alternate screen.
  // Using encryption can leave ncurses confused about which mode it's in.
  fputs("\033[?1049h", stdout);
  fflush(stdout);
  keypad(stdscr, true);
  clearok(stdscr, true);
  window_redraw(NULL);
}

/**
 * mutt_edit_file - Let the user edit a file
 * @param editor User's editor config
 * @param file   File to edit
 */
void mutt_edit_file(const char *editor, const char *file)
{
  struct Buffer *cmd = buf_pool_get();

  mutt_endwin();
  buf_file_expand_fmt_quote(cmd, editor, file);
  if (mutt_system(buf_string(cmd)) != 0)
  {
    mutt_error(_("Error running \"%s\""), buf_string(cmd));
  }
  /* the terminal may have been resized while the editor owned it */
  mutt_resize_screen();

  buf_pool_release(&cmd);
}

/**
 * mutt_query_exit - Ask the user if they want to leave NeoMutt
 *
 * This function is called when the user presses the abort key.
 */
void mutt_query_exit(void)
{
  mutt_flushinp();
  if (query_yesorno(_("Exit NeoMutt without saving?"), MUTT_YES) == MUTT_YES)
  {
    mutt_exit(0); /* This call never returns */
  }
  mutt_clear_error();
  SigInt = false;
}

/**
 * mutt_endwin - Shutdown curses
 */
void mutt_endwin(void)
{
  if (!OptGui)
    return;

  int e = errno;

  /* at least in some situations (screen + xterm under SuSE11/12) endwin()
   * doesn't properly flush the screen without an explicit call.  */
  mutt_refresh();
  endwin();
  SigWinch = true;

  errno = e;
}

/**
 * mutt_any_key_to_continue - Prompt the user to 'press any key' and wait
 * @param s Message prompt
 * @retval num Key pressed
 * @retval EOF Error, or prompt aborted
 */
int mutt_any_key_to_continue(const char *s)
{
  struct termios term = { 0 };
  struct termios old = { 0 };

  int fd = open("/dev/tty", O_RDONLY);
  if (fd < 0)
    return EOF;

  tcgetattr(fd, &old); // Save the current tty settings

  term = old;
  term.c_lflag &= ~(ICANON | ECHO); // Canonical (not line-buffered), don't echo the characters
  term.c_cc[VMIN] = 1;  // Wait for at least one character
  term.c_cc[VTIME] = 0; // Block indefinitely without timeout
  tcsetattr(fd, TCSANOW, &term);

  if (s)
    fputs(s, stdout);
  else
    fputs(_("Press any key to continue..."), stdout);
  fflush(stdout);

  char ch = '\0';
  const ssize_t n = MUTT_RETRY_EINTR(read(fd, &ch, 1));

  // Change the tty settings to be non-blocking
  term.c_cc[VMIN] = 0;  // Returning with zero characters is acceptable
  term.c_cc[VTIME] = 0; // Don't wait
  tcsetattr(fd, TCSANOW, &term);

  char buf[64] = { 0 };
  while (MUTT_RETRY_EINTR(read(fd, buf, sizeof(buf))) > 0)
    ; // Mop up any remaining chars

  tcsetattr(fd, TCSANOW, &old); // Restore the previous tty settings
  close(fd);

  fputs("\r\n", stdout);
  mutt_clear_error();
  return (n > 0) ? (unsigned char) ch : EOF;
}

/**
 * mutt_wait_for_key - Wait for a key press if "$wait_key" is set or forced
 * @param force True to force a wait even if "$wait_key" is unset
 */
void mutt_wait_for_key(bool force)
{
  if (force || cs_subset_bool(NeoMutt->sub, "wait_key"))
    mutt_any_key_to_continue(NULL);
}

/**
 * mw_enter_fname - Ask the user to select a file - @ingroup gui_mw
 * @param[in]  prompt   Prompt
 * @param[in]  fname    Buffer for the result
 * @param[in]  mailbox  If true, select mailboxes
 * @param[in]  multiple Allow multiple selections
 * @param[in]  m        Mailbox
 * @param[out] files    List of files selected
 * @param[out] numfiles Number of files selected
 * @param[in]  flags    Flags, see #SelectFileFlags
 * @retval  0 Success
 * @retval -1 Error
 *
 * This function uses the message window.
 *
 * Allow the user to enter a filename.
 * If they hit '?' then the browser will be started.  See: dlg_browser()
 */
int mw_enter_fname(const char *prompt, struct Buffer *fname, bool mailbox,
                   struct Mailbox *m, bool multiple, char ***files,
                   int *numfiles, SelectFileFlags flags)
{
  struct MuttWindow *win = msgwin_new(true);
  if (!win)
    return -1;

  int rc = -1;

  struct Buffer *text = buf_pool_get();
  const struct AttrColor *ac_normal = simple_color_get(MT_COLOR_NORMAL);
  const struct AttrColor *ac_prompt = merged_color_overlay(ac_normal,
                                                           simple_color_get(MT_COLOR_PROMPT));

  msgwin_add_text(win, prompt, ac_prompt);
  msgwin_add_text(win, _(" ('?' for list): "), ac_prompt);
  if (!buf_is_empty(fname))
    msgwin_add_text(win, buf_string(fname), ac_normal);

  msgcont_push_window(win);
  struct MuttWindow *old_focus = window_set_focus(win);

  struct KeyEvent event = { 0, OP_NULL };
  do
  {
    window_redraw(NULL);
    event = mutt_getch(GETCH_NONE);
  } while ((event.op == OP_TIMEOUT) || (event.op == OP_REPAINT));

  mutt_refresh();
  win = msgcont_pop_window();
  window_set_focus(old_focus);
  mutt_window_free(&win);

  if (event.ch < 0)
    goto done;

  if (event.ch == '?')
  {
    buf_reset(fname);

    if (flags == MUTT_SEL_NONE)
      flags = MUTT_SEL_FOLDER;
    if (multiple)
      flags |= MUTT_SEL_MULTI;
    if (mailbox)
      flags |= MUTT_SEL_MAILBOX;
    dlg_browser(fname, flags, m, files, numfiles);
  }
  else
  {
    char *pc = NULL;
    mutt_str_asprintf(&pc, "%s: ", prompt);
    if (event.op == OP_NULL)
      mutt_unget_ch(event.ch);
    else
      mutt_unget_op(event.op);

    buf_alloc(fname, 1024);
    struct FileCompletionData cdata = { multiple, m, files, numfiles, NULL };
    enum HistoryClass hclass = mailbox ? HC_MAILBOX : HC_FILE;
    if (mw_get_field(pc, fname, MUTT_COMP_CLEAR, hclass, &CompleteMailboxOps, &cdata) != 0)
    {
      buf_reset(fname);
    }
    FREE(&pc);
  }

  rc = 0;

done:
  buf_pool_release(&text);
  return rc;
}

/**
 * mutt_addwch - Addwch would be provided by an up-to-date curses library
 * @param win Window
 * @param wc  Wide char to display
 * @retval  0 Success
 * @retval -1 Error
 */
int mutt_addwch(struct MuttWindow *win, wchar_t wc)
{
  char buf[MB_LEN_MAX * 2] = { 0 };
  mbstate_t mbstate = { 0 };
  size_t n1;
  size_t n2;

  if (((n1 = wcrtomb(buf, wc, &mbstate)) == ICONV_ILLEGAL_SEQ) ||
      ((n2 = wcrtomb(buf + n1, 0, &mbstate)) == ICONV_ILLEGAL_SEQ))
  {
    return -1; /* ERR */
  }
  else
  {
    return mutt_window_addstr(win, buf);
  }
}

/**
 * mutt_paddstr - Display a string on screen, padded if necessary
 * @param win Window
 * @param n   Final width of field
 * @param s   String to display
 */
void mutt_paddstr(struct MuttWindow *win, int n, const char *s)
{
  wchar_t wc = 0;
  size_t k;
  size_t len = mutt_str_len(s);
  mbstate_t mbstate = { 0 };

  for (; len && (k = mbrtowc(&wc, s, len, &mbstate)); s += k, len -= k)
  {
    if ((k == ICONV_ILLEGAL_SEQ) || (k == ICONV_BUF_TOO_SMALL))
    {
      if (k == ICONV_ILLEGAL_SEQ)
        memset(&mbstate, 0, sizeof(mbstate));
      k = (k == ICONV_ILLEGAL_SEQ) ? 1 : len;
      wc = ReplacementChar;
    }
    if (!IsWPrint(wc))
      wc = '?';
    const int w = wcwidth(wc);
    if (w >= 0)
    {
      if (w > n)
        break;
      mutt_addwch(win, wc);
      n -= w;
    }
  }
  while (n-- > 0)
    mutt_window_addch(win, ' ');
}

/**
 * mutt_wstr_trunc - Work out how to truncate a widechar string
 * @param[in]  src    String to measure
 * @param[in]  maxlen Maximum length of string in bytes
 * @param[in]  maxwid Maximum width in screen columns
 * @param[out] width  Save the truncated screen column width
 * @retval num Bytes to use
 *
 * See how many bytes to copy from string so it's at most maxlen bytes long and
 * maxwid columns wide
 */
size_t mutt_wstr_trunc(const char *src, size_t maxlen, size_t maxwid, size_t *width)
{
  wchar_t wc = 0;
  size_t n;
  size_t w = 0;
  size_t l = 0;
  size_t cl;
  int cw;
  mbstate_t mbstate = { 0 };

  if (!src)
    goto out;

  n = mutt_str_len(src);

  for (w = 0; n && (cl = mbrtowc(&wc, src, n, &mbstate)); src += cl, n -= cl)
  {
    if (cl == ICONV_ILLEGAL_SEQ)
    {
      memset(&mbstate, 0, sizeof(mbstate));
      cl = 1;
      wc = ReplacementChar;
    }
    else if (cl == ICONV_BUF_TOO_SMALL)
    {
      cl = n;
      wc = ReplacementChar;
    }

    cw = wcwidth(wc);
    /* hack because MUTT_TREE symbols aren't turned into characters
     * until rendered by print_enriched_string() */
    if ((cw < 0) && (src[0] == MUTT_SPECIAL_INDEX))
    {
      cl = 2; /* skip the index coloring sequence */
      cw = 0;
    }
    else if ((cw < 0) && (cl == 1) && (src[0] != '\0') && (src[0] < MUTT_TREE_MAX))
    {
      cw = 1;
    }
    else if (cw < 0)
    {
      cw = 0; /* unprintable wchar */
    }
    if (wc == '\n')
      break;
    if (((cl + l) > maxlen) || ((cw + w) > maxwid))
      break;
    l += cl;
    w += cw;
  }
out:
  if (width)
    *width = w;
  return l;
}

/**
 * mutt_strwidth - Measure a string's width in screen cells
 * @param s String to be measured
 * @retval num Screen cells string would use
 */
size_t mutt_strwidth(const char *s)
{
  if (!s)
    return 0;
  return mutt_strnwidth(s, mutt_str_len(s));
}

/**
 * mutt_strnwidth - Measure a string's width in screen cells
 * @param s String to be measured
 * @param n Length of string to be measured
 * @retval num Screen cells string would use
 */
size_t mutt_strnwidth(const char *s, size_t n)
{
  if (!s)
    return 0;

  wchar_t wc = 0;
  int w;
  size_t k;
  mbstate_t mbstate = { 0 };

  for (w = 0; n && (k = mbrtowc(&wc, s, n, &mbstate)); s += k, n -= k)
  {
    if (*s == MUTT_SPECIAL_INDEX)
    {
      if (n < 2)
        break;
      s += 2; /* skip the index coloring sequence */
      n -= 2;
      k = 0;
      continue;
    }

    if ((k == ICONV_ILLEGAL_SEQ) || (k == ICONV_BUF_TOO_SMALL))
    {
      if (k == ICONV_ILLEGAL_SEQ)
        memset(&mbstate, 0, sizeof(mbstate));
      k = (k == ICONV_ILLEGAL_SEQ) ? 1 : n;
      wc = ReplacementChar;
    }
    if (!IsWPrint(wc))
      wc = '?';
    w += wcwidth(wc);
  }
  return w;
}

/**
 * view_keycodes_render - Display the prompt and the latest keycode event
 * @param win Message Window
 * @param prompt Prompt text
 * @param event Latest event, or NULL
 */
static void view_keycodes_render(struct MuttWindow *win, const char *prompt,
                                 const struct ViewKeycodesEvent *event)
{
  struct Buffer *first = buf_pool_get();
  struct Buffer *second = buf_pool_get();
  struct Buffer *fitted_prompt = buf_pool_get();
  const int cols = win->state.cols;

  const struct AttrColor *ac_normal = simple_color_get(MT_COLOR_NORMAL);
  const struct AttrColor *ac_prompt = merged_color_overlay(ac_normal,
                                                           simple_color_get(MT_COLOR_PROMPT));

  view_keycodes_fit(prompt, cols, fitted_prompt);
  msgwin_set_text(win, NULL, MT_COLOR_NORMAL);
  if (event)
  {
    const int prompt_width = mutt_strwidth(buf_string(fitted_prompt));
    view_keycodes_format(event, cols, MAX(cols - prompt_width, 0), first, second);
    msgwin_add_text(win, buf_string(first), ac_normal);
    msgwin_add_text(win, "\n", ac_normal);
  }

  msgwin_add_text(win, buf_string(fitted_prompt), ac_prompt);
  if (event)
    msgwin_add_text(win, buf_string(second), ac_normal);

  msgwin_add_text(win, NULL, NULL);
  window_redraw(NULL);

  buf_pool_release(&fitted_prompt);
  buf_pool_release(&second);
  buf_pool_release(&first);
}

/**
 * mw_view_keycodes - Display the value of a key - @ingroup gui_mw
 *
 * Press the $abort_key (default Ctrl-G) to exit.
 */
void mw_view_keycodes(void)
{
  struct MuttWindow *win = msgwin_new(true);
  if (!win)
    return;

  struct KeyModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_KEY);
  struct Buffer *key = buf_pool_get();
  struct Buffer *prompt = buf_pool_get();

  keymap_get_name(mod_data->abort_key, key);

  buf_printf(prompt, _("Enter keys (%s to abort): "), buf_string(key));

  msgcont_push_window(win);
  struct MuttWindow *old_focus = window_set_focus(win);
  view_keycodes_render(win, buf_string(prompt), NULL);

  char *charset = mutt_ch_get_langinfo_charset();
  const bool utf8 = mutt_ch_is_utf8(charset);
  FREE(&charset);
  struct ViewKeycodesState state = { 0 };
  struct ViewKeycodesEvent event = { 0 };
  bool have_event = false;

  // ---------------------------------------------------------------------------
  // Event Loop
  timeout(1000); // 1 second
  while (true)
  {
    // Terminals encode Alt as Escape followed by another key.
    // Don't wait long for the rest of an Alt or UTF-8 sequence.
    const bool pending = state.escape || (state.len > 0);
    timeout(pending ? 100 : 1000);
    int ch = getch();
    if (ch == mod_data->abort_key)
      break;

    bool resized = (ch == KEY_RESIZE);
    if (resized)
    {
      timeout(0);
      while ((ch = getch()) == KEY_RESIZE)
      {
        // do nothing
      }
      timeout(1000);
      if (ch == mod_data->abort_key)
        break;
    }

    // Handle this even if a key arrived, so it's rendered at the new width
    if (SigWinch)
    {
      SigWinch = false;
      resized = true;
      notify_send(NeoMutt->notify_resize, NT_RESIZE, 0, NULL);
      mutt_window_reflow(NULL); // update win->state.cols
      view_keycodes_render(win, buf_string(prompt), have_event ? &event : NULL);
    }

    if (ch == ERR)
    {
      if (!isatty(STDIN_FILENO)) // terminal was lost
        mutt_exit(1);

      // A resize isn't a timeout; resizeterm() also queues KEY_RESIZE
      if (!resized)
      {
        if (view_keycodes_flush(&state, &event))
        {
          have_event = true;
          view_keycodes_log(&event);
          view_keycodes_render(win, buf_string(prompt), &event);
        }
        else
        {
          notify_send(NeoMutt->notify_timeout, NT_TIMEOUT, 0, NULL);
        }
      }

      continue;
    }

    enum ViewKeycodesResult result = VKC_MORE;
    do
    {
      result = view_keycodes_input(&state, ch, utf8, &event);
      if (result != VKC_MORE)
      {
        have_event = true;
        view_keycodes_log(&event);
        view_keycodes_render(win, buf_string(prompt), &event);
      }
    } while (result == VKC_RETRY);
  }
  // ---------------------------------------------------------------------------

  buf_pool_release(&key);
  buf_pool_release(&prompt);

  win = msgcont_pop_window();
  window_set_focus(old_focus);
  mutt_window_free(&win);
}

/**
 * mutt_str_expand_tabs - Convert tabs to spaces in a string
 * @param str       Input/output string
 * @param len       Length of the string
 * @param tabwidth  The number of spaces per indentation-level
 *
 * Replace tab characters (`\t`) with spaces in the string. The string will be
 * resized to fit the expanded version if necessary.
 */
void mutt_str_expand_tabs(char **str, size_t *len, int tabwidth)
{
  if (!str || !*str || !len || (tabwidth < 1))
  {
    return;
  }

  char *in = *str;

  // calculate how much space we need
  size_t required_len = 0;
  bool found_tabs = false;
  for (int i = 0; (i < *len) && (in[i] != '\0'); i++)
  {
    if (in[i] == '\t')
    {
      found_tabs = true;
      required_len += tabwidth; // cheat, just assume full tab width
    }
    else
    {
      required_len++;
    }
  }

  if (!found_tabs)
  {
    return;
  }

  // tab expansion can fill in the whole buffer; we need to make some more room
  // for the \0-terminator.
  if (required_len == *len)
  {
    ++required_len;
  }

  // resize the string if there isn't enough space
  if (required_len > *len)
  {
    *len = ROUND_UP(required_len, 256);
  }
  char *out = mutt_mem_calloc_T(*len, char);

  // expand tabs
  for (int i = 0, o = 0; in[i] != '\0'; i++)
  {
    if (in[i] == '\t')
    {
      // TODO - we could keep a running width instead of recomputing this from
      // scratch for each encountered tab.
      int num_cells = mutt_strnwidth(out, o);
      int indent = abs((num_cells % tabwidth) - tabwidth);
      memset(out + o, ' ', indent);
      o += indent;
    }
    else
    {
      out[o] = in[i];
      ++o;
    }
  }

  FREE(str);
  *str = out;
}
