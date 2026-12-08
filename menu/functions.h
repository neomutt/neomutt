/**
 * @file
 * Menu functions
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

#ifndef MUTT_MENU_FUNCTIONS_H
#define MUTT_MENU_FUNCTIONS_H

#include "key/lib.h"

/**
 * struct MenuFunctionData - Data passed to Menu worker functions
 */
struct MenuFunctionData
{
  struct NeoMutt *n; ///< NeoMutt application data
  struct Menu *menu; ///< Menu data
};

/**
 * @defgroup menu_function_api Menu Function API
 * @ingroup dispatcher_api
 *
 * Prototype for a Menu Function
 *
 * @param fdata   Menu Function context data
 * @param event Event to process
 * @retval enum #FunctionRetval
 *
 * @pre fdata   is not NULL
 * @pre event is not NULL
 */
typedef int (*menu_function_t)(struct MenuFunctionData *fdata, const struct KeyEvent *event);

/**
 * struct MenuFunction - A NeoMutt function
 */
struct MenuFunction
{
  int op;                    ///< Op code, e.g. OP_GSR_SEARCH_FORWARD
  menu_function_t function; ///< Function to call
};

#endif /* MUTT_MENU_FUNCTIONS_H */
