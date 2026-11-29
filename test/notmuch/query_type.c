/**
 * @file
 * Test code for nm_string_to_query_type()
 *
 * @authors
 * Copyright (C) 2021 Austin Ray <austin@austinray.io>
 * Copyright (C) 2023 Richard Russon <rich@flatcap.org>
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
#include <string.h>
#include "mutt/lib.h"
#include "notmuch/lib.h"
#include "notmuch/query.h" // IWYU pragma: keep
#include "test_common.h"

struct NmParseTypeTest
{
  char *input;
  enum NmQueryType expected;
};

void test_nm_parse_type_from_query(void)
{
  static const struct NmParseTypeTest tests[] = {
    { "&type=threads", NM_QUERY_TYPE_THREADS },
    { "&type=messages", NM_QUERY_TYPE_MESSAGES },
    { "type=threads&", NM_QUERY_TYPE_THREADS },
    { "type=messages&", NM_QUERY_TYPE_MESSAGES },
    { "type=threads", NM_QUERY_TYPE_THREADS },
    { "type=messages", NM_QUERY_TYPE_MESSAGES },
    { "", NM_QUERY_TYPE_MESSAGES },
    { NULL, NM_QUERY_TYPE_MESSAGES },
    { "type=non-existent", NM_QUERY_TYPE_MESSAGES },
    { "type=threads&type=non-existent", NM_QUERY_TYPE_THREADS },
    { "type=messages&type=non-existent", NM_QUERY_TYPE_MESSAGES },
    { "type=messages&type=threads", NM_QUERY_TYPE_THREADS },
    { "type=messages&type=threads&type=messages", NM_QUERY_TYPE_MESSAGES },
    { "type=messages&type=threads&type=messages&type=threads", NM_QUERY_TYPE_THREADS },
    { "type=messages&type=threads&type=messages&type=threads&type=non-existent", NM_QUERY_TYPE_THREADS },
  };

  // Degenerate test
  TEST_CHECK(nm_parse_type_from_query(NULL, NM_QUERY_TYPE_MESSAGES) == NM_QUERY_TYPE_MESSAGES);
  TEST_CHECK(nm_parse_type_from_query(NULL, NM_QUERY_TYPE_THREADS) == NM_QUERY_TYPE_THREADS);

  char buf[1024];
  for (int i = 0; i < countof(tests); i++)
  {
    const struct NmParseTypeTest *t = &tests[i];
    memset(buf, 0, sizeof(buf));
    mutt_str_copy(buf, t->input, sizeof(buf));
    TEST_CASE(buf);
    TEST_CHECK(nm_parse_type_from_query(buf, NM_QUERY_TYPE_MESSAGES) == t->expected);
  }
}

void test_nm_string_to_query_type(void)
{
  // enum NmQueryType nm_string_to_query_type(const char *str);
  MuttLogger = log_disp_null;

  {
    TEST_CHECK(nm_string_to_query_type("threads") == NM_QUERY_TYPE_THREADS);
  }

  {
    TEST_CHECK(nm_string_to_query_type("messages") == NM_QUERY_TYPE_MESSAGES);
  }

  // Test that we're handling the error condition.
  {
    TEST_CHECK(nm_string_to_query_type("junk") == NM_QUERY_TYPE_MESSAGES);
  }

  MuttLogger = log_disp_terminal;
}

void test_nm_string_to_query_type_mapper(void)
{
  {
    TEST_CHECK(nm_string_to_query_type_mapper("threads") == NM_QUERY_TYPE_THREADS);
  }

  {
    TEST_CHECK(nm_string_to_query_type_mapper("messages") == NM_QUERY_TYPE_MESSAGES);
  }

  {
    TEST_CHECK(nm_string_to_query_type_mapper("junk") == NM_QUERY_TYPE_UNKNOWN);
  }
}

void test_nm_query_type_to_string(void)
{
  {
    TEST_CHECK_STR_EQ(nm_query_type_to_string(NM_QUERY_TYPE_THREADS), "threads");
  }

  {
    TEST_CHECK_STR_EQ(nm_query_type_to_string(NM_QUERY_TYPE_MESSAGES), "messages");
  }
}
