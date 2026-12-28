/**
 * @file
 * Test code for the Index Subject Expando
 *
 * @authors
 * Copyright (C) 2026 Anshul Desai <anshuldesai@outlook.com>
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
#include <stdio.h>
#include "mutt/lib.h"
#include "config/lib.h"
#include "email/lib.h"
#include "core/lib.h"
#include "expando/lib.h"
#include "hooks/lib.h"
#include "index/lib.h"
#include "parse/lib.h"
#include "send/lib.h"
#include "hooks/module_data.h"
#include "index/module_data.h"
#include "test_common.h"

extern const struct ExpandoDefinition IndexFormatDef[];

static void check_subject(struct Email *e, MuttFormatFlags flags, const char *expected)
{
  const struct ExpandoDefinition defs[] = {
    { "s", "subject", ED_ENVELOPE, ED_ENV_SUBJECT, NULL },
    { NULL, NULL, 0, 0, NULL },
  };

  struct Buffer *buf = buf_pool_get();
  struct Expando *exp = expando_parse("%s", defs, buf);
  TEST_CHECK(exp != NULL);

  mutt_make_string(buf, -1, exp, NULL, -1, e, flags, NULL);
  TEST_CHECK_STR_EQ(buf_string(buf), expected);

  expando_free(&exp);
  buf_pool_release(&buf);
}

void test_expando_index_subject(void)
{
  struct IndexModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_INDEX);
  struct ReplaceList *rl = &mod_data->subject_rx_list;

  struct Buffer *buf = buf_pool_get();
  struct Email *e = email_new();
  e->env = mutt_env_new();
  mutt_env_set_subject(e->env, "[list] apple");
  mutt_addrlist_parse(&e->env->from, "user@example.com");

  {
    TEST_CASE("no rules");
    check_subject(e, MUTT_FORMAT_NONE, "[list] apple");
    check_subject(e, MUTT_FORMAT_RAW_SUBJECT, "[list] apple");
  }

  TEST_CHECK(mutt_replacelist_add(rl, "\\[[^]]*\\] *", "%L%R", buf) == 0);

  {
    TEST_CASE("rule not applied yet");
    check_subject(e, MUTT_FORMAT_RAW_SUBJECT, "[list] apple");
    TEST_CHECK(e->env->disp_subj == NULL);
  }

  {
    TEST_CASE("rule applied");
    check_subject(e, MUTT_FORMAT_NONE, "apple");
    check_subject(e, MUTT_FORMAT_RAW_SUBJECT, "[list] apple");
  }

  {
    TEST_CASE("forwarded subject");
    struct Envelope *env = mutt_env_new();
    mutt_make_forward_subject(env, e, NeoMutt->sub);
    TEST_CHECK_STR_EQ(env->subject, "[user@example.com: [list] apple]");
    mutt_env_free(&env);
  }

  {
    TEST_CASE("nested index-format-hook and mailbox hooks");
    const struct Command idx_cmd = { "index-format-hook", CMD_INDEX_FORMAT_HOOK, NULL };
    const struct Command mailbox_cmd = { "fcc-save-hook", CMD_FCC_SAVE_HOOK, NULL };
    struct ParseContext *pc = parse_context_new();
    struct ParseError *pe = parse_error_new();
    struct HooksModuleData *hooks = neomutt_get_module_data(NeoMutt, MODULE_ID_HOOKS);

    buf_strcpy(buf, "raw_subject '~A' '%s'");
    buf_seek(buf, 0);
    TEST_CHECK_NUM_EQ(parse_index_hook(&idx_cmd, buf, pc, pe), MUTT_CMD_SUCCESS);

    struct Expando *exp = expando_parse("%@raw_subject@", IndexFormatDef, pe->message);
    TEST_CHECK(exp != NULL);
    buf_reset(buf);
    mutt_make_string(buf, -1, exp, NULL, -1, e, MUTT_FORMAT_NONE, NULL);
    TEST_CHECK_STR_EQ(buf_string(buf), "apple");
    buf_reset(buf);
    mutt_make_string(buf, -1, exp, NULL, -1, e, MUTT_FORMAT_RAW_SUBJECT, NULL);
    TEST_CHECK_STR_EQ(buf_string(buf), "[list] apple");
    expando_free(&exp);

    TEST_CHECK(CSR_RESULT(cs_subset_str_string_set(NeoMutt->sub, "forward_format", "%@raw_subject@",
                                                   pe->message)) == CSR_SUCCESS);
    struct Envelope *env = mutt_env_new();
    mutt_make_forward_subject(env, e, NeoMutt->sub);
    TEST_CHECK_STR_EQ(env->subject, "[list] apple");
    mutt_env_free(&env);
    cs_str_reset(NeoMutt->sub->cs, "forward_format", NULL);

    buf_strcpy(buf, "'~A' '%s'");
    buf_seek(buf, 0);
    TEST_CHECK_NUM_EQ(parse_mailbox_hook(&mailbox_cmd, buf, pc, pe), MUTT_CMD_SUCCESS);
    buf_reset(buf);
    mutt_default_save(buf, e);
    TEST_CHECK_STR_EQ(buf_string(buf), "[list] apple");
    buf_reset(buf);
    mutt_select_fcc(buf, e);
    TEST_CHECK_STR_EQ(buf_string(buf), "[list] apple");

    buf_strcpy(buf, "'~A' '%@raw_subject@'");
    buf_seek(buf, 0);
    TEST_CHECK_NUM_EQ(parse_mailbox_hook(&mailbox_cmd, buf, pc, pe), MUTT_CMD_SUCCESS);
    buf_reset(buf);
    mutt_default_save(buf, e);
    TEST_CHECK_STR_EQ(buf_string(buf), "[list] apple");
    buf_reset(buf);
    mutt_select_fcc(buf, e);
    TEST_CHECK_STR_EQ(buf_string(buf), "[list] apple");

    mutt_delete_hooks(&hooks->hooks, CMD_FCC_HOOK);
    mutt_delete_hooks(&hooks->hooks, CMD_SAVE_HOOK);
    delete_idxfmt_hooks(&hooks->idx_fmt_hooks);
    parse_context_free(&pc);
    parse_error_free(&pe);
  }

  mutt_replacelist_free(rl);
  email_free(&e);
  buf_pool_release(&buf);
}
