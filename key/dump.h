/**
 * @file
 * Dump key bindings
 *
 * @authors
 * Copyright (C) 2025-2026 Richard Russon <rich@flatcap.org>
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

#ifndef MUTT_KEY_DUMP_H
#define MUTT_KEY_DUMP_H

#include <stdbool.h>
#include <stdio.h>
#include "mutt/lib.h"

struct Command;
struct MenuDefinition;

/**
 * struct BindingInfo - Info about one keybinding
 *
 * - `bind`:  [key, function,   description]
 * - `macro`: [key, macro-text, description]
 */
struct BindingInfo
{
  int order;        ///< SubMenu sorting order
  const char *a[3]; ///< Array of info
};
ARRAY_HEAD(BindingInfoArray, struct BindingInfo);

int                binding_sort        (const void *a, const void *b, void *sdata);
void               dump_bind_macro     (const struct Command *cmd, const struct MenuDefinition *md, struct Buffer *buf, struct Buffer *err);
void               escape_macro        (const char *macro, struct Buffer *buf);
void               gather_menu         (const struct MenuDefinition *md, struct BindingInfoArray *bia_bind, struct BindingInfoArray *bia_macro, bool one_submenu);
int                gather_unbound      (const struct MenuDefinition *md, struct BindingInfoArray *bia_unbound);
const char *       help_lookup_function(const struct MenuDefinition *md, int op);
struct StringArray km_get_func_array   (const struct MenuDefinition *md);
int                measure_column      (struct BindingInfoArray *bia, int col);

#endif /* MUTT_KEY_DUMP_H */
