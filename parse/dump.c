/**
 * @file
 * Functions to parse commands in a config file
 *
 * @authors
 * Copyright (C) 1996-2016 Michael R. Elkins <me@mutt.org>
 * Copyright (C) 2004 g10 Code GmbH
 * Copyright (C) 2019-2025 Richard Russon <rich@flatcap.org>
 * Copyright (C) 2020 Aditya De Saha <adityadesaha@gmail.com>
 * Copyright (C) 2020 Matthew Hughes <matthewhughes934@gmail.com>
 * Copyright (C) 2020 R Primus <rprimus@gmail.com>
 * Copyright (C) 2020-2022 Pietro Cerutti <gahr@gahr.ch>
 * Copyright (C) 2022 Marco Sirabella <marco@sirabella.org>
 * Copyright (C) 2023 Dennis Schön <mail@dennis-schoen.de>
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
 * @page parse_dump Functions to parse commands in a config file
 *
 * Functions to parse commands in a config file
 */

#include "config.h"
#include <stdio.h>
#include "mutt/lib.h"
#include "config/lib.h"
#include "core/lib.h"
#include "dump.h"
#include "color/lib.h"
#include "pfile/lib.h"
#include "spager/lib.h"
#ifdef USE_DEBUG_SPAGER
#include "debug/lib.h"
#endif

/**
 * set_dump - Dump list of config variables into a file/pager
 * @param flags Which config to dump, e.g. #GEL_CHANGED_CONFIG
 * @param err   Buffer for error message
 * @return num See #CommandResult
 *
 * FIXME: Move me into parse/set.c.  Note: this function currently depends on
 * pager, which is the reason it is not included in the parse library.
 */
enum CommandResult set_dump(enum GetElemListFlags flags, struct Buffer *err)
{
  struct PagedFile *pf = paged_file_new(NULL);

  struct Buffer *value = buf_pool_get();
  struct Buffer *tmp = buf_pool_get();

  struct HashElemArray hea = get_elem_list(NeoMutt->sub->cs, flags);

  dump_config2(NeoMutt->sub->cs, &hea, CS_DUMP_ALIGN_TEXT | CS_DUMP_HIDE_SENSITIVE, pf);
  ARRAY_FREE(&hea);

  // Apply striping
  struct PagedRow *pr = NULL;
  ARRAY_FOREACH(pr, &pf->rows)
  {
    if ((ARRAY_FOREACH_IDX_pr % 2) == 0)
      pr->cid = MT_COLOR_STRIPE_ODD;
    else
      pr->cid = MT_COLOR_STRIPE_EVEN;
  }

#ifdef USE_DEBUG_SPAGER
  dump_spager(pf);
#endif
  const char *banner = (flags == GEL_ALL_CONFIG) ? "set all" : "set";
  dlg_spager(pf, banner, NeoMutt->sub);

  buf_pool_release(&value);
  buf_pool_release(&tmp);
  paged_file_free(&pf);

  return MUTT_CMD_SUCCESS;
}
