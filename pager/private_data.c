/**
 * @file
 * Private state data for the Pager
 *
 * @authors
 * Copyright (C) 2021-2023 Richard Russon <rich@flatcap.org>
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
 * @page pager_private_data Private state data for the Pager
 *
 * Private state data for the Pager
 */

#include "config.h"
#include <regex.h>
#include <stddef.h>
#include <string.h>
#include "mutt/lib.h"
#include "private_data.h"
#include "lib.h"
#include "color/lib.h"
#include "display.h"

/**
 * pager_private_data_clear - Clear Pager Data
 * @param priv Pager Data to clear
 */
void pager_private_data_clear(struct PagerPrivateData *priv)
{
  if (!priv)
    return;

  mutt_file_fclose(&priv->fp);
  qstyle_free_tree(&priv->quote_list);

  if (priv->lines)
  {
    for (int i = 0; i < priv->lines_max; i++)
    {
      FREE(&(priv->lines[i].syntax));
      FREE(&(priv->lines[i].search));
    }
    FREE(&priv->lines);
  }

  if (priv->search_compiled)
  {
    regfree(&priv->search_re);
    priv->search_compiled = false;
  }

  if (!TAILQ_EMPTY(&priv->ansi_list))
  {
    struct AttrColor *ac = NULL;
    int count = 0;
    TAILQ_FOREACH(ac, &priv->ansi_list, entries)
    {
      count++;
    }
    color_debug(LL_DEBUG5, "AnsiColors %d\n", count);
    attr_color_list_clear(&priv->ansi_list);
  }

  struct Notify *notify = priv->notify;
  memset(priv, 0, sizeof(*priv));
  priv->notify = notify;
  TAILQ_INIT(&priv->ansi_list);
}

/**
 * pager_private_data_free - Free Pager Data
 * @param win Window
 * @param ptr Pager Data to free
 */
void pager_private_data_free(struct MuttWindow *win, void **ptr)
{
  if (!ptr || !*ptr)
    return;

  struct PagerPrivateData *priv = *ptr;

  mutt_debug(LL_NOTIFY, "NT_PAGER_DELETE: %p\n", (void *) priv);
  notify_send(priv->notify, NT_PAGER, NT_PAGER_DELETE, priv);
  notify_free(&priv->notify);

  pager_private_data_clear(priv);

  FREE(ptr);
}

/**
 * pager_private_data_new - Create new Pager Data
 * @retval ptr New PagerPrivateData
 */
struct PagerPrivateData *pager_private_data_new(void)
{
  struct PagerPrivateData *priv = mutt_mem_calloc_T(1, struct PagerPrivateData);

  priv->notify = notify_new();

  // TODO initialize fields

  TAILQ_INIT(&priv->ansi_list);

  return priv;
}
