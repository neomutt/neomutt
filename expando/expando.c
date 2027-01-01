/**
 * @file
 * Parsed Expando
 *
 * @authors
 * Copyright (C) 2023-2024 Tóth János <gomba007@gmail.com>
 * Copyright (C) 2023-2024 Richard Russon <rich@flatcap.org>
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
 * @page expando_expando Parsed Expando
 *
 * This represents a fully-parsed Expando Format String.
 */

#include "config.h"
#include <stdbool.h>
#include <stddef.h>
#include "mutt/lib.h"
#include "expando.h"
#include "node.h"
#include "node_container.h"
#include "node_padding.h"
#include "node_text.h"
#include "parse.h"
#include "render.h"

struct ExpandoDefinition;

/**
 * expando_new - Create an Expando from a string
 * @param format Format string to parse
 * @retval ptr New Expando object
 */
struct Expando *expando_new(const char *format)
{
  struct Expando *exp = mutt_mem_calloc_T(1, struct Expando);
  exp->string = mutt_str_dup(format);
  exp->node = node_container_new();
  return exp;
}

/**
 * expando_free - Free an Expando object
 * @param[out] ptr Expando to free
 */
void expando_free(struct Expando **ptr)
{
  if (!ptr || !*ptr)
    return;

  struct Expando *exp = *ptr;

  node_free(&exp->node);
  FREE(&exp->string);

  FREE(ptr);
}

/**
 * node_find - Find a Node in a tree
 * @param node Root Node
 * @param did  Domain ID
 * @param uid  Unique ID
 * @retval ptr Matching Node
 * @retval NULL No matching Node
 */
static const struct ExpandoNode *node_find(const struct ExpandoNode *node, int did, int uid)
{
  if (!node)
    return NULL;

  if ((node->did == did) && (node->uid == uid))
    return node;

  struct ExpandoNode **np = NULL;
  ARRAY_FOREACH(np, &node->children)
  {
    const struct ExpandoNode *match = node_find(*np, did, uid);
    if (match)
      return match;
  }

  return NULL;
}

/**
 * expando_find_node - Find a Node in an Expando tree
 * @param exp Expando to search
 * @param did Domain ID
 * @param uid Unique ID
 * @retval ptr Matching Node
 * @retval NULL No matching Node
 */
const struct ExpandoNode *expando_find_node(const struct Expando *exp, int did, int uid)
{
  if (!exp)
    return NULL;

  return node_find(exp->node, did, uid);
}

/**
 * expando_parse - Parse an Expando string
 * @param str  String to parse
 * @param defs Data defining Expando
 * @param err  Buffer for error messages
 * @retval ptr New Expando
 */
struct Expando *expando_parse(const char *str, const struct ExpandoDefinition *defs,
                              struct Buffer *err)
{
  if (!str || (*str == '\0') || !defs)
    return NULL;

  struct Expando *exp = expando_new(str);

  struct ExpandoParseError error = { 0 };

  const char *parsed_until = NULL;
  node_parse_many(exp->node, str, NTE_NONE, defs, &parsed_until, &error);

  if (error.position)
  {
    buf_strcpy(err, error.message);
    expando_free(&exp);
    return NULL;
  }

  // Optimise the tree layout
  node_padding_repad(&exp->node);
  node_container_collapse_all(&exp->node);

  return exp;
}

/**
 * expando_render - Render an Expando + data into a string
 * @param[in]  exp      Expando containing the expando tree
 * @param[in]  erc      Expando render callback functions
 * @param[in]  data     Callback data
 * @param[in]  flags    Callback flags
 * @param[in]  max_cols Number of screen columns (-1 means unlimited)
 * @param[out] buf      Buffer in which to save string
 * @retval num Number of bytes written to buf and screen columns used
 */
int expando_render(const struct Expando *exp, const struct ExpandoRenderCallback *erc,
                   void *data, MuttFormatFlags flags, int max_cols, struct Buffer *buf)
{
  if (!exp || !exp->node || !erc)
    return 0;

  // Save/restore so a nested render doesn't change the outer width
  const int old_cols = ExpandoRenderCols;
  ExpandoRenderCols = max_cols;

  // Give enough space for a long command line
  if (max_cols == -1)
    max_cols = 8192;

  int rc = node_render(exp->node, erc, buf, max_cols, data, flags);
  ExpandoRenderCols = old_cols;
  return rc;
}

/**
 * expando_equal - Compare two expandos
 * @param a First  Expando
 * @param b Second Expando
 * @retval true They are identical
 */
bool expando_equal(const struct Expando *a, const struct Expando *b)
{
  if (!a && !b) /* both empty */
    return true;
  if (!a ^ !b) /* one is empty, but not the other */
    return false;

  return mutt_str_equal(a->string, b->string);
}
