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

#ifndef MUTT_GUI_VIEW_KEYCODES_H
#define MUTT_GUI_VIEW_KEYCODES_H

#include <stdbool.h>
#include <stddef.h>
#include <wchar.h>

struct Buffer;

/**
 * struct ViewKeycodesState - Pending Escape and UTF-8 input
 */
struct ViewKeycodesState
{
  unsigned char bytes[4]; ///< Bytes received so far
  size_t len;             ///< Number of pending bytes
  bool escape;            ///< Escape prefix waiting for a following key
};

/**
 * struct ViewKeycodesEvent - A decoded character, raw bytes, or a curses key
 */
struct ViewKeycodesEvent
{
  unsigned char bytes[4]; ///< Original input bytes
  size_t len;             ///< Number of bytes, or zero for a curses key
  int key;                ///< Curses keycode when len is zero
  wchar_t wc;             ///< Decoded character when valid and len is nonzero
  bool valid;             ///< Character was decoded, or event is a curses key
  bool alt;               ///< Input was preceded by Escape
};

/**
 * enum ViewKeycodesResult - Result of processing a raw input value
 */
enum ViewKeycodesResult
{
  VKC_MORE,  ///< Input consumed; more bytes are needed
  VKC_EVENT, ///< Input consumed; an event was returned
  VKC_RETRY, ///< A pending event was returned; retry the same input
};

void                    view_keycodes_fit   (const char *text, int cols, struct Buffer *out);
bool                    view_keycodes_flush (struct ViewKeycodesState *state, struct ViewKeycodesEvent *event);
void                    view_keycodes_format(const struct ViewKeycodesEvent *event, int first_cols, int second_cols, struct Buffer *first, struct Buffer *second);
enum ViewKeycodesResult view_keycodes_input (struct ViewKeycodesState *state, int ch, bool utf8, struct ViewKeycodesEvent *event);
void                    view_keycodes_log   (const struct ViewKeycodesEvent *event);

#endif /* MUTT_GUI_VIEW_KEYCODES_H */
