/**
 * @file
 * Test code for parse_bind()
 *
 * @authors
 * Copyright (C) 2025-2026 Richard Russon <rich@flatcap.org>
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
#include <ctype.h>
#include <stddef.h>
#include "mutt/lib.h"
#include "core/lib.h"
#include "gui/lib.h"
#include "key/lib.h"
#include "menu/lib.h"
#include "parse/lib.h"
#include "common.h"
#include "test_common.h"

static const struct Command Bind = { "bind", CMD_BIND, NULL };

static const struct CommandTest Tests[] = {
  // clang-format off
  // bind <map>[,<map> ... ] <key> <function>
  { MUTT_CMD_SUCCESS, "" },
  { MUTT_CMD_SUCCESS, "index j next-undeleted" },
  { MUTT_CMD_SUCCESS, "index,pager s sidebar-toggle-visible" },
  { MUTT_CMD_SUCCESS, "pager <F1> help" },
  { MUTT_CMD_ERROR,   "index R apple" },
  { MUTT_CMD_ERROR,   NULL },
  // clang-format on
};

static const struct MenuFuncOp OpIndex[] = {
  // clang-format off
  { "next-undeleted",         OP_IND_SELECT_NEXT_UNDELETED_ENTRY },
  { "sidebar-toggle-visible", OP_SID_TOGGLE_VISIBLE },
  { NULL, 0 },
  // clang-format on
};

static const struct MenuFuncOp OpPager[] = {
  // clang-format off
  { "next-undeleted",         OP_IND_SELECT_NEXT_UNDELETED_ENTRY },
  { "sidebar-toggle-visible", OP_SID_TOGGLE_VISIBLE },
  { "help",                   OP_GGL_DISPLAY_HELP },
  { NULL, 0 },
  // clang-format on
};

void test_parse_bind(void)
{
  // enum CommandResult parse_bind(const struct Command *cmd, struct Buffer *line, const struct ParseContext *pc, struct ParseError *pe)

  struct MenuDefinition *md = NULL;
  struct SubMenu *sm = NULL;

  sm = km_register_submenu(OpIndex);
  md = km_register_menu(MENU_INDEX, "index");
  km_menu_add_submenu(md, sm);

  sm = km_register_submenu(OpPager);
  md = km_register_menu(MENU_PAGER, "pager");
  km_menu_add_submenu(md, sm);

  // ----------------------------------------

  struct Buffer *line = buf_pool_get();
  struct ParseContext *pc = parse_context_new();
  struct ParseError *pe = parse_error_new();
  enum CommandResult rc;

  for (int i = 0; Tests[i].line; i++)
  {
    TEST_CASE(Tests[i].line);
    parse_error_reset(pe);
    buf_strcpy(line, Tests[i].line);
    buf_seek(line, 0);
    rc = parse_bind(&Bind, line, pc, pe);
    TEST_CHECK_NUM_EQ(rc, Tests[i].rc);
  }

  struct Mapping *names = keymap_get_key_names();
  for (size_t i = 0; names[i].name; i++)
  {
    if (names[i].value == -1)
      continue;

    char name[128] = { 0 };
    mutt_str_copy(name, names[i].name, sizeof(name));
    for (size_t j = 0; name[j]; j++)
      name[j] = tolower((unsigned char) name[j]);

    TEST_CASE(name);
    keycode_t keys[2] = { 0 };
    TEST_CHECK_NUM_EQ(parse_keys(name, keys, 2), 1);
    TEST_CHECK_NUM_EQ(keys[0], names[i].value);

    for (size_t j = 0; name[j]; j++)
      name[j] = toupper((unsigned char) name[j]);
    TEST_CASE(name);
    TEST_CHECK_NUM_EQ(parse_keys(name, keys, 2), 1);
    TEST_CHECK_NUM_EQ(keys[0], names[i].value);
  }

  const char *semicolon_bindings[] = {
    "index <Semicolon> next-undeleted",
    "index <semicolon> sidebar-toggle-visible",
    "index <SEMICOLON> next-undeleted",
    "index <sEmIcOlOn> sidebar-toggle-visible",
  };
  struct MenuDefinition *index = menu_find_by_name("index");
  struct SubMenu **index_submenu = ARRAY_GET(&index->submenus, 0);
  for (size_t i = 0; i < countof(semicolon_bindings); i++)
  {
    TEST_CASE(semicolon_bindings[i]);
    parse_error_reset(pe);
    buf_strcpy(line, semicolon_bindings[i]);
    buf_seek(line, 0);
    TEST_CHECK_NUM_EQ(parse_bind(&Bind, line, pc, pe), MUTT_CMD_SUCCESS);
    bool found = false;
    struct Keymap *km = NULL;
    STAILQ_FOREACH(km, &(*index_submenu)->keymaps, entries)
    {
      int op = (i % 2) ? OP_SID_TOGGLE_VISIBLE : OP_IND_SELECT_NEXT_UNDELETED_ENTRY;
      if ((km->len == 1) && (km->keys[0] == ';') && (km->op == op))
        found = true;
    }
    TEST_CHECK(found);
  }

  parse_context_free(&pc);
  parse_error_free(&pe);
  buf_pool_release(&line);
}
