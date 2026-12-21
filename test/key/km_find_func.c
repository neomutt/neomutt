/**
 * @file
 * Test code for km_find_func()
 *
 * @authors
 * Copyright (C) 2026 Google LLC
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
#include <stddef.h>
#include "mutt/lib.h"
#include "core/lib.h"
#include "gui/lib.h"
#include "editor/lib.h"
#include "index/lib.h"
#include "key/lib.h"
#include "menu/lib.h"
#include "pager/lib.h"
#include "parse/lib.h"
#include "sidebar/lib.h"
#include "key/module_data.h"
#include "test_common.h"

static const struct Command UnBind = { "unbind", CMD_UNBIND, NULL };

static const struct MenuFuncOp OpTest[] = {
  // clang-format off
  { "exit", OP_GDL_EXIT },
  { "quit", OP_GDL_QUIT },
  { NULL, 0 },
  // clang-format on
};

static const struct MenuOpSeq PrimaryBindings[] = {
  // clang-format off
  { OP_GDL_EXIT, "i" },
  { OP_GDL_EXIT, "q", KMF_PRIMARY },
  { OP_GDL_EXIT, "x" },
  { 0, NULL },
  // clang-format on
};

static void check_find_func(const struct MenuDefinition *md, int op, const char *expected)
{
  struct Keymap *km = km_find_func(md, op);
  if (!TEST_CHECK(km != NULL))
    return;

  struct Buffer *buf = buf_pool_get();
  TEST_CHECK(keymap_expand_key(km, buf));
  TEST_CHECK_STR_EQ(buf_string(buf), expected);
  buf_pool_release(&buf);
}

static void run_unbind(const char *args)
{
  struct Buffer *line = buf_pool_get();
  struct ParseContext *pc = parse_context_new();
  struct ParseError *pe = parse_error_new();

  buf_strcpy(line, args);
  buf_seek(line, 0);
  TEST_CHECK_NUM_EQ(parse_unbind(&UnBind, line, pc, pe), MUTT_CMD_SUCCESS);

  parse_context_free(&pc);
  parse_error_free(&pe);
  buf_pool_release(&line);
}

static void test_primary_same_submenu(void)
{
  TEST_CASE("km_find_func() prefers KMF_PRIMARY in the same submenu");
  struct SubMenu *sm = km_register_submenu(OpTest);
  struct MenuDefinition *md = km_register_menu(MENU_GENERIC, "test_primary");
  km_menu_add_submenu(md, sm);
  km_menu_add_bindings(md, PrimaryBindings);

  check_find_func(md, OP_GDL_EXIT, "q");

  TEST_CASE("rebinding primary falls back to non-primary binding");
  TEST_CHECK_NUM_EQ(km_bind(md, "q", OP_GDL_QUIT, NULL, NULL, NULL), MUTT_CMD_SUCCESS);
  check_find_func(md, OP_GDL_EXIT, "i");

  TEST_CASE("unbinding primary falls back to non-primary binding");
  TEST_CHECK_NUM_EQ(km_bind_flags(md, "q", OP_GDL_EXIT, NULL, NULL, KMF_PRIMARY, NULL),
                    MUTT_CMD_SUCCESS);
  check_find_func(md, OP_GDL_EXIT, "q");
  run_unbind("test_primary q");
  check_find_func(md, OP_GDL_EXIT, "i");

  km_cleanup(neomutt_get_module_data(NeoMutt, MODULE_ID_KEY));
}

static void test_primary_submenu_precedence(void)
{
  TEST_CASE("non-primary binding in earlier submenu beats KMF_PRIMARY in later submenu");
  struct SubMenu *sm_parent = km_register_submenu(OpTest);
  struct MenuDefinition *md_parent = km_register_menu(MENU_INDEX, "test_parent");
  km_menu_add_submenu(md_parent, sm_parent);
  TEST_CHECK_NUM_EQ(km_bind(md_parent, "a", OP_GDL_EXIT, NULL, NULL, NULL), MUTT_CMD_SUCCESS);
  TEST_CHECK_NUM_EQ(km_bind_flags(md_parent, "p", OP_GDL_EXIT, NULL, NULL, KMF_PRIMARY, NULL),
                    MUTT_CMD_SUCCESS);

  struct SubMenu *sm_child = km_register_submenu(OpTest);
  struct MenuDefinition *md_child = km_register_menu(MENU_PAGER, "test_child");
  km_menu_add_submenu(md_child, sm_child);
  km_menu_add_submenu(md_child, sm_parent);
  TEST_CHECK_NUM_EQ(km_bind(md_child, "c", OP_GDL_EXIT, NULL, NULL, NULL), MUTT_CMD_SUCCESS);

  check_find_func(md_child, OP_GDL_EXIT, "c");

  TEST_CASE("absent in earlier submenu falls through to KMF_PRIMARY in inherited submenu");
  run_unbind("test_child c");
  check_find_func(md_child, OP_GDL_EXIT, "p");

  km_cleanup(neomutt_get_module_data(NeoMutt, MODULE_ID_KEY));
}

static void test_pager_exit_bindings(void)
{
  TEST_CASE("pager reports q for OP_GDL_EXIT while i resolves to OP_GDL_EXIT");
  struct SubMenu *sm_generic = generic_init_keys(NeoMutt);
  editor_init_keys(NeoMutt, sm_generic);
  sidebar_init_keys(NeoMutt, sm_generic);
  index_init_keys(NeoMutt, sm_generic);
  pager_init_keys(NeoMutt, sm_generic);

  struct MenuDefinition *md_pager = menu_find(MENU_PAGER);
  if (TEST_CHECK(md_pager != NULL))
  {
    check_find_func(md_pager, OP_GDL_EXIT, "q");

    keycode_t key = 'i';
    struct KeymapMatchArray kma = ARRAY_HEAD_INITIALIZER;
    KeyGatherFlags kgf = gather_functions(md_pager, &key, 1, &kma);
    TEST_CHECK(kgf & KEY_GATHER_MATCH);
    if (TEST_CHECK(!ARRAY_EMPTY(&kma)))
    {
      struct KeymapMatch *kmatch = ARRAY_FIRST(&kma);
      TEST_CHECK_NUM_EQ(kmatch->flags, KEY_GATHER_MATCH);
      TEST_CHECK_NUM_EQ(kmatch->keymap->op, OP_GDL_EXIT);
    }
    ARRAY_FREE(&kma);

    TEST_CASE("unbinding q on pager falls back to i");
    run_unbind("pager q");
    check_find_func(md_pager, OP_GDL_EXIT, "i");
  }

  km_cleanup(neomutt_get_module_data(NeoMutt, MODULE_ID_KEY));
}

void test_km_find_func(void)
{
  test_primary_same_submenu();
  test_primary_submenu_precedence();
  test_pager_exit_bindings();
}
