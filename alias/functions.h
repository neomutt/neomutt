/**
 * @file
 * Alias functions
 *
 * @authors
 * Copyright (C) 2022 Richard Russon <rich@flatcap.org>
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

#ifndef MUTT_ALIAS_FUNCTIONS_H
#define MUTT_ALIAS_FUNCTIONS_H

#include <stdbool.h>

struct AddressList;
struct Alias;
struct AliasArray;
struct AliasViewArray;
struct ConfigSubset;
struct KeyEvent;
struct MuttWindow;

/**
 * struct AliasFunctionData - Data passed to Alias worker functions
 */
struct AliasFunctionData
{
  struct NeoMutt *n; ///< NeoMutt application data
  struct AliasMenuData *wdata; ///< Alias menu data
};

/**
 * @defgroup alias_function_api Alias Function API
 * @ingroup dispatcher_api
 *
 * Prototype for a Alias Function
 *
 * @param fdata   Alias Function context data
 * @param event Event to process
 * @retval enum #FunctionRetval
 *
 * @pre fdata   is not NULL
 * @pre event is not NULL
 */
typedef int (*alias_function_t)(struct AliasFunctionData *fdata, const struct KeyEvent *event);

/**
 * struct AliasFunction - A NeoMutt function
 */
struct AliasFunction
{
  int op;                    ///< Op code, e.g. OP_GSR_SEARCH_FORWARD
  alias_function_t function; ///< Function to call
};

void alias_array_sort(struct AliasViewArray *ava, const struct ConfigSubset *sub);
int alias_function_dispatcher(struct MuttWindow *win, const struct KeyEvent *event);
bool alias_to_addrlist(struct AddressList *al, struct Alias *alias);
int query_run(const char *s, bool verbose, struct AliasArray *aa, const struct ConfigSubset *sub);

#endif /* MUTT_ALIAS_FUNCTIONS_H */
