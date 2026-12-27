/**
 * @file
 * Test Expando Filter
 *
 * @authors
 * Copyright (C) 2024 Richard Russon <rich@flatcap.org>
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
#include <stdbool.h>
#include <stddef.h>
#include "mutt/lib.h"
#include "email/lib.h"
#include "expando/lib.h"
#include "common.h" // IWYU pragma: keep
#include "test_common.h"

extern char **EnvList;

bool check_for_pipe(struct ExpandoNode *root);
void filter_text(struct Buffer *buf, char **env_list);

static void test_a(const struct ExpandoNode *node, void *data,
                   MuttFormatFlags flags, struct Buffer *buf)
{
  buf_addstr(buf, "apple");
}

void test_expando_filter(void)
{
  // bool check_for_pipe(struct ExpandoNode *root);
  {
    static const struct Mapping tests[] = {
      // clang-format off
      { "|",           true  },
      { "\\|",         false }, // one   backslash
      { "\\\\|",       true  }, // two   backslashes
      { "\\\\\\|",     false }, // three backslashes
      { "\\\\\\\\|",   true  }, // four  backslashes
      { "\\\\\\\\\\|", false }, // five  backslashes
      // clang-format on
    };
    TEST_CHECK(!check_for_pipe(NULL));

    struct ExpandoNode *root = node_new();
    struct ExpandoNode *first = node_new();
    struct ExpandoNode *last = node_new();

    node_add_child(root, first);
    node_add_child(root, last);

    TEST_CHECK(!check_for_pipe(root));

    first->type = ENT_TEXT;
    TEST_CHECK(!check_for_pipe(root));

    last->type = ENT_TEXT;
    TEST_CHECK(!check_for_pipe(root));

    last->text = "";
    TEST_CHECK(!check_for_pipe(root));

    last->text = "hello";
    TEST_CHECK(!check_for_pipe(root));

    for (size_t i = 0; i < countof(tests); i++)
    {
      TEST_CASE(tests[i].name);
      last->text = tests[i].name;
      TEST_CHECK(check_for_pipe(root) == tests[i].value);
    }

    last->text = NULL; // we own the string
    node_free(&root);
  }

  // void filter_text(struct Buffer *buf, char **env_list)
  {
    struct Buffer *buf = buf_pool_get();

    filter_text(NULL, NULL);
    filter_text(buf, NULL);

    // buf_strcpy(buf, "xyz-rst apple|"); // doesn't exist
    // filter_text(buf, NULL);

    buf_strcpy(buf, "false|");
    filter_text(buf, NULL);

    buf_strcpy(buf, "echo apple|");
    filter_text(buf, NULL);

    buf_pool_release(&buf);
  }

  // int expando_filter(const struct Expando *exp, const struct ExpandoRenderCallback *rdata, void *data, MuttFormatFlags flags, int max_cols, struct Buffer *buf);
  {
    const struct ExpandoDefinition TestFormatDef[] = {
      // clang-format off
      { "a", "from", ED_ENVELOPE, ED_ENV_FROM, NULL },
      { NULL, NULL, 0, -1, NULL }
      // clang-format on
    };

    const struct ExpandoRenderCallback TestRenderCallback[] = {
      // clang-format off
      { ED_ENVELOPE, ED_ENV_FROM, test_a, NULL },
      { -1, -1, NULL, NULL },
      // clang-format on
    };

    TEST_CHECK(expando_filter(NULL, NULL, NULL, MUTT_FORMAT_NONE, 0, EnvList, NULL) == 0);

    struct Buffer *err = buf_pool_get();
    struct Buffer *buf = buf_pool_get();
    struct Expando *exp = NULL;
    int rc;

    const char *str = ">%a<";
    exp = expando_parse(str, TestFormatDef, err);
    TEST_CHECK(exp != NULL);
    rc = expando_filter(exp, TestRenderCallback, NULL, MUTT_FORMAT_NONE, -1, EnvList, buf);
    TEST_CHECK_NUM_EQ(rc, 7);
    TEST_MSG("rc = %d", rc);
    TEST_CHECK_STR_EQ(buf_string(buf), ">apple<");
    expando_free(&exp);

    str = "echo '>%a<'|";
    buf_reset(buf);
    exp = expando_parse(str, TestFormatDef, err);
    TEST_CHECK(exp != NULL);
    rc = expando_filter(exp, TestRenderCallback, NULL, MUTT_FORMAT_NONE, -1, EnvList, buf);
    TEST_CHECK_NUM_EQ(rc, 7);
    TEST_MSG("rc = %d", rc);
    TEST_CHECK_STR_EQ(buf_string(buf), ">apple<");
    expando_free(&exp);

    // If the output of the filter ends in %, it's parsed as a format string
    static const struct Mapping filter_tests[] = {
      // clang-format off
      { "echo '>%%a<%%'|",   7 }, // >%a<%  -> >apple<
      { "echo '>%%3a<%%'|",  7 }, // >%3a<% -> >apple<
      { "echo '>%%a<'|",     4 }, // >%a<   -> unchanged
      { "echo '>%%a<%%%%'|", 5 }, // >%a<%% -> >%a<%
      { "echo '>%%z<%%'|",   5 }, // >%z<%  -> unchanged, unknown expando
      { "echo '%%'|",        0 }, // %      -> empty
      // clang-format on
    };
    static const char *filter_results[] = {
      ">apple<", ">apple<", ">%a<", ">%a<%", ">%z<%", "",
    };

    for (size_t i = 0; i < countof(filter_tests); i++)
    {
      TEST_CASE(filter_tests[i].name);
      buf_reset(buf);
      exp = expando_parse(filter_tests[i].name, TestFormatDef, err);
      TEST_CHECK(exp != NULL);
      rc = expando_filter(exp, TestRenderCallback, NULL, MUTT_FORMAT_NONE, -1, EnvList, buf);
      TEST_CHECK_NUM_EQ(rc, filter_tests[i].value);
      TEST_CHECK_STR_EQ(buf_string(buf), filter_results[i]);
      expando_free(&exp);
    }

    // The parsed output has to fit the screen, too
    buf_reset(buf);
    exp = expando_parse("echo '>%%a<%%'|", TestFormatDef, err);
    TEST_CHECK(exp != NULL);
    rc = expando_filter(exp, TestRenderCallback, NULL, MUTT_FORMAT_NONE, 4, EnvList, buf);
    TEST_CHECK_NUM_EQ(rc, 4);
    TEST_CHECK_STR_EQ(buf_string(buf), ">app");
    expando_free(&exp);

    buf_pool_release(&buf);
    buf_pool_release(&err);
  }

  TEST_CHECK(true);
}
