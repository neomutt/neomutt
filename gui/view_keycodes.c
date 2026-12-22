/**
 * @file
 * Input and formatting for the keycode viewer
 *
 * @authors
 * Copyright (C) 2026 Richard Russon <rich@flatcap.org>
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
 * @page gui_view_keycodes Input and formatting for the keycode viewer
 *
 * Input and formatting for the keycode viewer
 */

#include "config.h"
#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <wchar.h>
#include <wctype.h>
#include "mutt/lib.h"
#include "view_keycodes.h"
#include "key/lib.h"
#include "curs_lib.h"

/**
 * view_keycodes_flush - Return pending Escape or incomplete bytes
 * @param state Pending input
 * @param event Result
 * @retval true A sequence was returned
 */
bool view_keycodes_flush(struct ViewKeycodesState *state, struct ViewKeycodesEvent *event)
{
  if ((state->len == 0) && !state->escape)
    return false;

  *event = (struct ViewKeycodesEvent) { 0 };
  if (state->len > 0)
  {
    memcpy(event->bytes, state->bytes, state->len);
    event->len = state->len;
    event->alt = state->escape;
  }
  else
  {
    event->bytes[0] = '\033';
    event->len = 1;
    event->wc = L'\033';
    event->valid = true;
  }
  state->len = 0;
  state->escape = false;
  return true;
}

/**
 * view_keycodes_input - Decode one raw curses input value
 * @param state Pending input
 * @param ch Raw input value
 * @param utf8 Whether the display locale is UTF-8
 * @param event Result when available
 * @retval VKC_MORE More bytes are required
 * @retval VKC_EVENT The input was consumed and an event returned
 * @retval VKC_RETRY A pending event was returned; retry the same input
 */
enum ViewKeycodesResult view_keycodes_input(struct ViewKeycodesState *state, int ch,
                                            bool utf8, struct ViewKeycodesEvent *event)
{
  if ((ch == '\033') && (state->len == 0))
  {
    if (view_keycodes_flush(state, event))
      return VKC_RETRY;
    state->escape = true;
    return VKC_MORE;
  }

  if ((ch < 0) || (ch > 255) || !utf8)
  {
    if ((state->len > 0) && view_keycodes_flush(state, event))
      return VKC_RETRY;

    *event = (struct ViewKeycodesEvent) { .key = ch, .valid = true, .alt = state->escape };
    state->escape = false;
    if ((ch >= 0) && (ch <= 255))
    {
      event->bytes[0] = ch;
      event->len = 1;
      event->wc = (wchar_t) ch;
      event->valid = (ch < 128);
    }
    return VKC_EVENT;
  }

  if (state->len > 0)
  {
    const unsigned char lead = state->bytes[0];
    const bool invalid_continuation = (ch < 0x80) || (ch > 0xbf);

    // The first continuation byte also restricts overlong encodings,
    // UTF-16 surrogates, and code points above U+10FFFF.
    const bool first_continuation = (state->len == 1);
    const bool overlong = ((lead == 0xe0) && (ch < 0xa0)) ||
                          ((lead == 0xf0) && (ch < 0x90));
    const bool surrogate = (lead == 0xed) && (ch > 0x9f);
    const bool out_of_range = (lead == 0xf4) && (ch > 0x8f);

    if (invalid_continuation || (first_continuation && (overlong || surrogate || out_of_range)))
    {
      view_keycodes_flush(state, event);
      return VKC_RETRY;
    }
  }
  else if ((ch >= 0x80) && ((ch < 0xc2) || (ch > 0xf4)))
  {
    *event = (struct ViewKeycodesEvent) { .bytes = { ch },
                                          .len = 1,
                                          .alt = state->escape };
    state->escape = false;
    return VKC_EVENT;
  }

  unsigned char bytes[4] = { 0 };
  memcpy(bytes, state->bytes, state->len);
  bytes[state->len] = ch;
  const size_t len = state->len + 1;
  mbstate_t mbstate = { 0 };
  wchar_t wc = 0;
  const size_t rc = mbrtowc(&wc, (const char *) bytes, len, &mbstate);
  if ((rc == (size_t) -2) && (len < sizeof(bytes)))
  {
    memcpy(state->bytes, bytes, len);
    state->len = len;
    return VKC_MORE;
  }

  if ((rc == (size_t) -1) || (rc == (size_t) -2) || (wc > 0x10ffff) ||
      ((wc >= 0xd800) && (wc <= 0xdfff)))
  {
    if (view_keycodes_flush(state, event))
      return VKC_RETRY;

    *event = (struct ViewKeycodesEvent) { .bytes = { ch },
                                          .len = 1,
                                          .alt = state->escape };
    state->escape = false;
    return VKC_EVENT;
  }

  *event = (struct ViewKeycodesEvent) {
    .len = len, .key = ch, .wc = wc, .valid = true, .alt = state->escape
  };
  memcpy(event->bytes, bytes, len);
  state->len = 0;
  state->escape = false;
  return VKC_EVENT;
}

/**
 * view_keycodes_fit - Fit text to a row, indicating truncation
 * @param text Text to fit
 * @param cols Available cells
 * @param out Result
 */
void view_keycodes_fit(const char *text, int cols, struct Buffer *out)
{
  buf_reset(out);
  if (cols <= 0)
    return;

  if (mutt_strwidth(text) <= (size_t) cols)
  {
    buf_addstr(out, text);
    return;
  }
  const size_t bytes = mutt_wstr_trunc(text, mutt_str_len(text), cols - 1, NULL);
  buf_addstr_n(out, text, bytes);
  buf_addch(out, '~');
}

/**
 * view_keycodes_format - Format an input event in at most two rows
 * @param event Input event
 * @param first_cols Available cells on the first row
 * @param second_cols Available cells after the prompt
 * @param first Octal, hexadecimal, and decimal values
 * @param second Character or key name
 */
void view_keycodes_format(const struct ViewKeycodesEvent *event, int first_cols,
                          int second_cols, struct Buffer *first, struct Buffer *second)
{
  struct Buffer *name = buf_pool_get();
  struct Buffer *octal = buf_pool_get();
  struct Buffer *decimal = buf_pool_get();
  struct Buffer *line = buf_pool_get();

  buf_addstr(line, "Hex:");
  buf_addstr(decimal, ", Dec:");
  if (event->alt)
  {
    buf_addstr(octal, "<033>");
    buf_addstr(line, " 1B");
    buf_addstr(decimal, " 27");
  }
  if (event->len == 0)
  {
    keymap_get_name(event->key, name);
    buf_add_printf(octal, "<%o>", event->key);
    buf_add_printf(line, " %X", event->key);
    buf_add_printf(decimal, " %d", event->key);
  }
  else
  {
    if (event->valid && (event->len == 1) && (event->bytes[0] < 128))
    {
      keymap_get_name(event->bytes[0], name);
    }
    else if (event->valid && iswprint(event->wc) && (wcwidth(event->wc) > 0) &&
             !mutt_mb_is_display_corrupting_utf8(event->wc))
    {
      buf_addstr_n(name, (const char *) event->bytes, event->len);
    }
    else if (event->valid && (event->len > 1))
    {
      buf_printf(name, "U+%04X", (unsigned int) event->wc);
    }
    else
    {
      buf_addch(name, '?');
    }

    for (size_t i = 0; i < event->len; i++)
    {
      if (event->bytes[i] == 0)
        buf_addstr(octal, "000");
      else
        buf_add_printf(octal, "<%03o>", event->bytes[i]);

      buf_add_printf(line, " %02X", event->bytes[i]);
      buf_add_printf(decimal, " %u", event->bytes[i]);
    }
  }

  if (event->alt)
  {
    struct Buffer *alt_name = buf_pool_get();
    buf_addstr(alt_name, "<Esc>");
    if ((event->len == 1) && (event->bytes[0] >= 1) && (event->bytes[0] <= 26))
      buf_add_printf(alt_name, "\\C%c", 'a' + event->bytes[0] - 1);
    else
      buf_addstr(alt_name, buf_string(name));
    buf_strcpy(name, buf_string(alt_name));
    buf_pool_release(&alt_name);
  }
  buf_addstr(line, buf_string(decimal));
  buf_printf(decimal, "Oct: %s, %s", buf_string(octal), buf_string(line));
  view_keycodes_fit(buf_string(decimal), first_cols, first);
  view_keycodes_fit(buf_string(name), second_cols, second);

  buf_pool_release(&line);
  buf_pool_release(&decimal);
  buf_pool_release(&octal);
  buf_pool_release(&name);
}

/**
 * view_keycodes_log - Record a key event without changing the message window
 * @param event Input event
 */
void view_keycodes_log(const struct ViewKeycodesEvent *event)
{
  struct Buffer *numbers = buf_pool_get();
  struct Buffer *key = buf_pool_get();

  view_keycodes_format(event, INT_MAX, INT_MAX, numbers, key);
  log_disp_file(0, __FILE__, __LINE__, __func__, LL_MESSAGE,
                "view-keycodes: %s  %s", buf_string(key), buf_string(numbers));
  log_disp_queue(0, __FILE__, __LINE__, __func__, LL_MESSAGE,
                 "view-keycodes: %s  %s", buf_string(key), buf_string(numbers));

  buf_pool_release(&key);
  buf_pool_release(&numbers);
}
