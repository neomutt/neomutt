/**
 * @file
 * Tests for the keycode viewer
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

#define TEST_NO_MAIN
#include "config.h"
#include "acutest.h"
#include <locale.h>
#include <string.h>
#include "mutt/lib.h"
#include "gui/lib.h"
#include "key/lib.h"
#include "parse/lib.h"
#include "test_common.h"

void test_view_keycodes(void)
{
  const char *old_locale = setlocale(LC_CTYPE, NULL);
  char *saved_locale = mutt_str_dup(old_locale);
  if (!TEST_CHECK(setlocale(LC_CTYPE, "C.UTF-8") || setlocale(LC_CTYPE, "en_US.UTF-8")))
  {
    TEST_MSG("UTF-8 locale unavailable");
    FREE(&saved_locale);
    return;
  }

  struct ViewKeycodesState state = { 0 };
  struct ViewKeycodesEvent event = { 0 };
  struct Buffer *first = buf_pool_get();
  struct Buffer *second = buf_pool_get();

  TEST_CHECK(view_keycodes_input(&state, '\033', true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, 'd', true, &event) == VKC_EVENT);
  TEST_CHECK(event.alt && (event.len == 1) && (event.bytes[0] == 'd'));
  view_keycodes_format(&event, 80, 55, first, second);
  TEST_CHECK_STR_EQ(buf_string(first), "Oct: <033><144>, Hex: 1B 64, Dec: 27 100");
  TEST_CHECK_STR_EQ(buf_string(second), "<Esc>d");
  keycode_t alt_keys[4] = { 0 };
  TEST_CHECK(parse_keys("<033><144>", alt_keys, 4) == 2);
  TEST_CHECK((alt_keys[0] == '\033') && (alt_keys[1] == 'd'));

  TEST_CHECK(view_keycodes_input(&state, '\033', true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, ' ', true, &event) == VKC_EVENT);
  view_keycodes_format(&event, 80, 55, first, second);
  TEST_CHECK_STR_EQ(buf_string(first), "Oct: <033><040>, Hex: 1B 20, Dec: 27 32");
  TEST_CHECK_STR_EQ(buf_string(second), "<Esc><Space>");

  TEST_CHECK(view_keycodes_input(&state, '\033', true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, 'a', true, &event) == VKC_EVENT);
  view_keycodes_format(&event, 80, 55, first, second);
  TEST_CHECK_STR_EQ(buf_string(second), "<Esc>a");

  TEST_CHECK(view_keycodes_input(&state, '\033', true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, 'A', true, &event) == VKC_EVENT);
  view_keycodes_format(&event, 80, 55, first, second);
  TEST_CHECK_STR_EQ(buf_string(second), "<Esc>A");

  TEST_CHECK(view_keycodes_input(&state, '\033', true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, 1, true, &event) == VKC_EVENT);
  view_keycodes_format(&event, 80, 55, first, second);
  TEST_CHECK_STR_EQ(buf_string(first), "Oct: <033><001>, Hex: 1B 01, Dec: 27 1");
  TEST_CHECK_STR_EQ(buf_string(second), "<Esc>\\Ca");
  struct Buffer *token = buf_pool_get();
  buf_seek(second, 0);
  TEST_CHECK(parse_extract_token(token, second, TOKEN_NONE) == 0);
  TEST_CHECK(parse_keys(buf_string(token), alt_keys, 4) == 2);
  TEST_CHECK((alt_keys[0] == '\033') && (alt_keys[1] == 1));
  buf_pool_release(&token);

  TEST_CHECK(view_keycodes_input(&state, '\033', true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_flush(&state, &event));
  TEST_CHECK(!event.alt && event.valid && (event.bytes[0] == '\033'));
  view_keycodes_format(&event, 80, 55, first, second);
  TEST_CHECK_STR_EQ(buf_string(second), "<Esc>");
  TEST_CHECK(!view_keycodes_flush(&state, &event));

  TEST_CHECK(view_keycodes_input(&state, '\033', true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, '\033', true, &event) == VKC_RETRY);
  TEST_CHECK(!event.alt && event.valid && (event.bytes[0] == '\033'));
  TEST_CHECK(view_keycodes_input(&state, '\033', true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_flush(&state, &event));

  TEST_CHECK(view_keycodes_input(&state, '\033', true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, 0xc3, true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, 0x9f, true, &event) == VKC_EVENT);
  TEST_CHECK(event.alt && event.valid && (event.wc == 0xdf));
  view_keycodes_format(&event, 80, 55, first, second);
  TEST_CHECK_STR_EQ(buf_string(first), "Oct: <033><303><237>, Hex: 1B C3 9F, Dec: 27 195 159");
  TEST_CHECK_STR_EQ(buf_string(second), "<Esc>ß");

  TEST_CHECK(view_keycodes_input(&state, '\033', true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, KEY_DOWN, true, &event) == VKC_EVENT);
  view_keycodes_format(&event, 80, 55, first, second);
  TEST_CHECK_STR_EQ(buf_string(first), "Oct: <033><402>, Hex: 1B 102, Dec: 27 258");
  TEST_CHECK_STR_EQ(buf_string(second), "<Esc><Down>");

  TEST_CHECK(view_keycodes_input(&state, '\033', true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, 0xe2, true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, 'a', true, &event) == VKC_RETRY);
  TEST_CHECK(event.alt && !event.valid && (event.bytes[0] == 0xe2));
  TEST_CHECK(view_keycodes_input(&state, 'a', true, &event) == VKC_EVENT);
  TEST_CHECK(!event.alt && event.valid && (event.wc == L'a'));

  TEST_CHECK(view_keycodes_input(&state, '\033', false, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, 'd', false, &event) == VKC_EVENT);
  TEST_CHECK(event.alt && event.valid && (event.wc == L'd'));

  TEST_CHECK(view_keycodes_input(&state, 0xc3, true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, 0x9f, true, &event) == VKC_EVENT);
  TEST_CHECK(event.valid && (event.wc == 0xdf) && (event.len == 2));
  view_keycodes_format(&event, 80, 55, first, second);
  TEST_CHECK_STR_EQ(buf_string(first), "Oct: <303><237>, Hex: C3 9F, Dec: 195 159");
  TEST_CHECK_STR_EQ(buf_string(second), "ß");
  log_queue_empty();
  view_keycodes_log(&event);
  view_keycodes_log(&event);
  struct LogLineList logs = log_queue_get();
  struct LogLine *entry = NULL;
  int count = 0;
  STAILQ_FOREACH(entry, &logs, entries)
  {
    TEST_CHECK(entry->level == LL_MESSAGE);
    TEST_CHECK_STR_EQ(entry->message, "view-keycodes: ß  Oct: <303><237>, Hex: C3 9F, Dec: 195 159");
    TEST_CHECK(strchr(entry->message, '\n') == NULL);
    count++;
  }
  TEST_CHECK(count == 2);
  log_queue_empty();
  keycode_t keys[4] = { 0 };
  TEST_CHECK(parse_keys("<303><237>", keys, 4) == 2);
  TEST_CHECK((keys[0] == 0xc3) && (keys[1] == 0x9f));

  TEST_CHECK(view_keycodes_input(&state, 0xe2, true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, 0x99, true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, 0xa5, true, &event) == VKC_EVENT);
  TEST_CHECK(event.valid && (event.wc == 0x2665) && (event.len == 3));
  view_keycodes_format(&event, 80, 55, first, second);
  TEST_CHECK_STR_EQ(buf_string(first), "Oct: <342><231><245>, Hex: E2 99 A5, Dec: 226 153 165");
  TEST_CHECK_STR_EQ(buf_string(second), "♥");
  TEST_CHECK(view_keycodes_input(&state, 0xf0, true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, 0x9f, true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, 0x98, true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, 0x80, true, &event) == VKC_EVENT);
  TEST_CHECK(event.valid && (event.wc == 0x1f600) && (event.len == 4));
  view_keycodes_format(&event, 80, 55, first, second);
  TEST_CHECK_STR_EQ(buf_string(first),
                    "Oct: <360><237><230><200>, Hex: F0 9F 98 80, Dec: 240 159 152 128");
  TEST_CHECK_STR_EQ(buf_string(second), "😀");
  view_keycodes_format(&event, 10, 5, first, second);
  TEST_CHECK_STR_EQ(buf_string(first), "Oct: <360~");
  TEST_CHECK_STR_EQ(buf_string(second), "😀");

  // Soft hyphen is printable, but would corrupt the display
  TEST_CHECK(view_keycodes_input(&state, 0xc2, true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, 0xad, true, &event) == VKC_EVENT);
  view_keycodes_format(&event, 80, 55, first, second);
  TEST_CHECK_STR_EQ(buf_string(second), "U+00AD");

  TEST_CHECK(view_keycodes_input(&state, 0xc3, true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, 'a', true, &event) == VKC_RETRY);
  TEST_CHECK(!event.valid && (event.len == 1) && (event.bytes[0] == 0xc3));
  TEST_CHECK(view_keycodes_input(&state, 'a', true, &event) == VKC_EVENT);
  view_keycodes_format(&event, 80, 55, first, second);
  TEST_CHECK_STR_EQ(buf_string(first), "Oct: <141>, Hex: 61, Dec: 97");
  TEST_CHECK_STR_EQ(buf_string(second), "a");
  TEST_CHECK(view_keycodes_input(&state, 0xe2, true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_flush(&state, &event));
  TEST_CHECK(!event.valid && (event.bytes[0] == 0xe2));
  view_keycodes_log(&event);
  logs = log_queue_get();
  entry = STAILQ_FIRST(&logs);
  if (TEST_CHECK(entry != NULL))
  {
    TEST_CHECK(entry->level == LL_MESSAGE);
    TEST_CHECK_STR_EQ(entry->message, "view-keycodes: ?  Oct: <342>, Hex: E2, Dec: 226");
    TEST_CHECK(STAILQ_NEXT(entry, entries) == NULL);
  }
  log_queue_empty();
  TEST_CHECK(!view_keycodes_flush(&state, &event));
  TEST_CHECK(view_keycodes_input(&state, 0xe2, true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, KEY_DOWN, true, &event) == VKC_RETRY);
  TEST_CHECK(view_keycodes_input(&state, KEY_DOWN, true, &event) == VKC_EVENT);
  view_keycodes_format(&event, 80, 55, first, second);
  TEST_CHECK_STR_EQ(buf_string(first), "Oct: <402>, Hex: 102, Dec: 258");
  TEST_CHECK_STR_EQ(buf_string(second), "<Down>");
  view_keycodes_log(&event);
  logs = log_queue_get();
  entry = STAILQ_FIRST(&logs);
  if (TEST_CHECK(entry != NULL))
  {
    TEST_CHECK(entry->level == LL_MESSAGE);
    TEST_CHECK_STR_EQ(entry->message, "view-keycodes: <Down>  Oct: <402>, Hex: 102, Dec: 258");
    TEST_CHECK(STAILQ_NEXT(entry, entries) == NULL);
  }
  log_queue_empty();

  TEST_CHECK(view_keycodes_input(&state, 0xc0, true, &event) == VKC_EVENT);
  TEST_CHECK(!event.valid);
  TEST_CHECK(view_keycodes_input(&state, 0xed, true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, 0xa0, true, &event) == VKC_RETRY);
  TEST_CHECK(!event.valid && (event.bytes[0] == 0xed));
  TEST_CHECK(view_keycodes_input(&state, 0xa0, true, &event) == VKC_EVENT);
  TEST_CHECK(!event.valid && (event.bytes[0] == 0xa0));
  TEST_CHECK(view_keycodes_input(&state, 0xf4, true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, 0x90, true, &event) == VKC_RETRY);
  TEST_CHECK(!event.valid && (event.bytes[0] == 0xf4));
  TEST_CHECK(view_keycodes_input(&state, 0x90, true, &event) == VKC_EVENT);
  TEST_CHECK(!event.valid);
  TEST_CHECK(view_keycodes_input(&state, 0xc3, false, &event) == VKC_EVENT);
  TEST_CHECK(!event.valid && (event.bytes[0] == 0xc3));
  TEST_CHECK(view_keycodes_input(&state, 0, true, &event) == VKC_EVENT);
  view_keycodes_format(&event, 80, 55, first, second);
  TEST_CHECK_STR_EQ(buf_string(first), "Oct: 000, Hex: 00, Dec: 0");
  TEST_CHECK_STR_EQ(buf_string(second), "^@");

  TEST_CHECK(view_keycodes_input(&state, 0xcc, true, &event) == VKC_MORE);
  TEST_CHECK(view_keycodes_input(&state, 0x81, true, &event) == VKC_EVENT);
  view_keycodes_format(&event, 80, 55, first, second);
  TEST_CHECK_STR_EQ(buf_string(second), "U+0301");

  view_keycodes_fit("♥ abc", 3, first);
  TEST_CHECK_STR_EQ(buf_string(first), "♥ ~");
  buf_pool_release(&second);
  buf_pool_release(&first);
  setlocale(LC_CTYPE, saved_locale);
  FREE(&saved_locale);
}
