/**
 * @file
 * Index functions
 *
 * @authors
 * Copyright (C) 2021-2022 Richard Russon <rich@flatcap.org>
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

#ifndef MUTT_INDEX_FUNCTIONS_H
#define MUTT_INDEX_FUNCTIONS_H

#include <stdbool.h>

struct KeyEvent;
struct MuttWindow;

/**
 * struct IndexFunctionData - Data passed to Index worker functions
 */
struct IndexFunctionData
{
  struct NeoMutt *n;                ///< NeoMutt application data
  struct IndexModuleData *mod_data; ///< Index module data
  struct IndexSharedData *shared;   ///< Shared Index data
  struct IndexPrivateData *priv;    ///< Private Index data
};

/**
 * @defgroup index_function_api Index Function API
 * @ingroup dispatcher_api
 *
 * Prototype for an Index Function
 *
 * @param fdata   Index Function context data
 * @param event Event to process
 * @retval num #FunctionRetval or opcode, e.g. OP_GSL_SELECT_NEXT_ENTRY
 *
 * @pre fdata   is not NULL
 * @pre event is not NULL
 */
typedef int (*index_function_t)(struct IndexFunctionData *fdata,
                                const struct KeyEvent *event);

/**
 * struct IndexFunction - A NeoMutt function
 */
struct IndexFunction
{
  int op;                    ///< Op code, e.g. OP_GVW_LIMIT_ENTRIES
  index_function_t function; ///< Function to call
  int flags; ///< Prerequisites for the function, e.g. #CHECK_IN_MAILBOX
};

int index_function_dispatcher(struct MuttWindow *win, const struct KeyEvent *event);
bool index_next_undeleted(struct MuttWindow *win_index);
struct MenuDefinition *index_get_menu_definition(void);
struct SubMenu *index_get_submenu(void);

#endif /* MUTT_INDEX_FUNCTIONS_H */
