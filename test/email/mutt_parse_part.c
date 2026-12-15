/**
 * @file
 * Test code for mutt_parse_part()
 *
 * @authors
 * Copyright (C) 2019-2023 Richard Russon <rich@flatcap.org>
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
#include "email/lib.h"

void test_mutt_parse_part(void)
{
  // void mutt_parse_part(FILE *fp, struct Body *b);

  {
    struct Body body = { 0 };
    mutt_parse_part(NULL, &body);
    TEST_CHECK_(1, "mutt_parse_part(NULL, &body)");
  }

  {
    FILE *fp = fopen("/dev/null", "r");
    mutt_parse_part(fp, NULL);
    TEST_CHECK_(1, "mutt_parse_part(fp, NULL)");
    fclose(fp);
  }

  {
    // Nest message/rfc822 parts deeper than MUTT_MIME_MAX_DEPTH.
    // Every part that is still a message must have an Email, because
    // callers, e.g. mutt_generate_recvattach_list(), use b->email.
    FILE *fp = tmpfile();
    if (!TEST_CHECK(fp != NULL))
      return;

    for (int i = 0; i < (MUTT_MIME_MAX_DEPTH + 10); i++)
    {
      fputs("Subject: nested\n", fp);
      fputs("MIME-Version: 1.0\n", fp);
      fputs("Content-Type: message/rfc822\n", fp);
      fputs("\n", fp);
    }
    fputs("Subject: innermost\n", fp);
    fputs("Content-Type: text/plain\n", fp);
    fputs("\n", fp);
    fputs("hello\n", fp);
    rewind(fp);

    struct Email *e = email_new();
    e->env = mutt_rfc822_read_header(fp, e, false, false);
    struct Body *b = e->body;
    if (TEST_CHECK(b != NULL))
    {
      b->length = mutt_file_get_size_fp(fp) - b->offset;
      mutt_parse_part(fp, b);

      int depth = 0;
      while (b && (depth < (MUTT_MIME_MAX_DEPTH + 20)))
      {
        if (mutt_is_message_type(b->type, b->subtype))
        {
          TEST_CHECK_(b->email != NULL, "message part at depth %d has an Email", depth);
          if (!b->email)
            break;
        }
        b = b->parts;
        depth++;
      }
    }

    email_free(&e);
    fclose(fp);
  }

  {
    // Nest multipart/mixed parts so that a message/external-body part lands
    // at MUTT_MIME_MAX_DEPTH.  An external-body part must have parts,
    // because callers, e.g. external_body_handler(), use b->parts.
    FILE *fp = tmpfile();
    if (!TEST_CHECK(fp != NULL))
      return;

    fputs("MIME-Version: 1.0\n", fp);
    for (int i = 0; i < MUTT_MIME_MAX_DEPTH; i++)
      fprintf(fp, "Content-Type: multipart/mixed; boundary=\"b%d\"\n\n--b%d\n", i, i);
    fputs("Content-Type: message/external-body; access-type=x-mutt-deleted\n", fp);
    fputs("\n", fp);
    fputs("Content-Type: text/plain\n", fp);
    fputs("\n", fp);
    for (int i = MUTT_MIME_MAX_DEPTH - 1; i >= 0; i--)
      fprintf(fp, "--b%d--\n", i);
    rewind(fp);

    struct Email *e = email_new();
    e->env = mutt_rfc822_read_header(fp, e, false, false);
    struct Body *b = e->body;
    if (TEST_CHECK(b != NULL))
    {
      b->length = mutt_file_get_size_fp(fp) - b->offset;
      mutt_parse_part(fp, b);

      int depth = 0;
      while (b && (depth < (MUTT_MIME_MAX_DEPTH + 20)))
      {
        if ((b->type == TYPE_MESSAGE) && mutt_istr_equal(b->subtype, "external-body"))
        {
          TEST_CHECK_(b->parts != NULL, "external-body part at depth %d has parts", depth);
        }
        if (b->type != TYPE_MULTIPART)
          break;
        b = b->parts;
        depth++;
      }
    }

    email_free(&e);
    fclose(fp);
  }
}
