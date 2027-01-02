/**
 * @file
 * Maniplate Menus and SubMenus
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

/**
 * @page key_menu Maniplate Menus and SubMenus
 *
 * Maniplate Menus and SubMenus
 */

#include "config.h"
#include <string.h>
#include "mutt/lib.h"
#include "core/lib.h"
#include "gui/lib.h"
#include "menu.h"
#include "commands.h"
#include "get.h"
#include "keymap.h"
#include "module_data.h"

/**
 * km_bind_flags - Set up a key binding with flags
 * @param md      Menu Definition
 * @param key_str Key string
 * @param op      Operation, e.g. OP_IND_DELETE_MESSAGE
 * @param macro   Macro string
 * @param desc    Description of macro (OPTIONAL)
 * @param flags   Flags, e.g. #KMF_PRIMARY
 * @param err     Buffer for error message
 * @retval #CommandResult Result e.g. #MUTT_CMD_SUCCESS
 *
 * Insert a key sequence into the specified map.
 * The map is sorted by ASCII value (lowest to highest)
 */
enum CommandResult km_bind_flags(const struct MenuDefinition *md,
                                 const char *key_str, int op, char *macro,
                                 char *desc, KeymapFlags flags, struct Buffer *err)
{
  if (!md || ARRAY_EMPTY(&md->submenus))
    return MUTT_CMD_ERROR;

  enum CommandResult rc = MUTT_CMD_SUCCESS;
  struct Keymap *last = NULL;
  struct Keymap *np = NULL;
  struct Keymap *compare = NULL;
  keycode_t buf[KEY_SEQ_MAX_LEN] = { 0 };
  size_t pos = 0;
  size_t lastpos = 0;

  struct SubMenu *sm = *ARRAY_FIRST(&md->submenus);
  struct KeymapList *kml = &sm->keymaps;

  size_t len = parse_keys(key_str, buf, KEY_SEQ_MAX_LEN);

  struct Keymap *map = keymap_alloc(len, buf);
  map->op = op;
  map->flags = flags;
  map->macro = mutt_str_dup(macro);
  map->desc = mutt_str_dup(desc);

  /* find position to place new keymap */
  STAILQ_FOREACH(np, kml, entries)
  {
    compare = keymap_compare(map, np, &pos);

    if (compare == map) /* map's keycode is bigger */
    {
      last = np;
      lastpos = pos;
      if (pos > np->eq)
        pos = np->eq;
    }
    else if (compare == np) /* np's keycode is bigger, found insert location */
    {
      map->eq = pos;
      break;
    }
    else /* equal keycodes */
    {
      if (np->len < len)
      {
        // Prefix-compatible binding, continue looking for insertion point.
        last = np;
        lastpos = np->len;
        if (pos > np->eq)
          pos = np->eq;
        continue;
      }
      else if (np->len > len)
      {
        // Prefix-compatible binding, insert before the longer sequence.
        map->eq = len;
        break;
      }

      // Exact same key sequence: replace existing mapping.
      map->eq = np->eq;
      STAILQ_REMOVE(kml, np, Keymap, entries);
      keymap_free(&np);
      break;
    }
  }

  if (last) /* if queue has at least one entry */
  {
    if (STAILQ_NEXT(last, entries))
      STAILQ_INSERT_AFTER(kml, last, map, entries);
    else /* last entry in the queue */
      STAILQ_INSERT_TAIL(kml, map, entries);
    last->eq = lastpos;
  }
  else /* queue is empty, so insert from head */
  {
    STAILQ_INSERT_HEAD(kml, map, entries);
  }

  return rc;
}

/**
 * km_bind - Set up a key binding
 * @param md      Menu Definition
 * @param key_str Key string
 * @param op      Operation, e.g. OP_IND_DELETE_MESSAGE
 * @param macro   Macro string
 * @param desc    Description of macro (OPTIONAL)
 * @param err     Buffer for error message
 * @retval #CommandResult Result e.g. #MUTT_CMD_SUCCESS
 *
 * Insert a key sequence into the specified map.
 * The map is sorted by ASCII value (lowest to highest)
 */
enum CommandResult km_bind(const struct MenuDefinition *md, const char *key_str,
                           int op, char *macro, char *desc, struct Buffer *err)
{
  return km_bind_flags(md, key_str, op, macro, desc, KMF_NONE, err);
}

/**
 * km_find_func - Find a function's mapping in a Menu
 * @param md    Menu Definition
 * @param func  Function, e.g. OP_IND_DELETE_MESSAGE
 * @retval ptr Keymap for the function
 */
struct Keymap *km_find_func(const struct MenuDefinition *md, int func)
{
  if (!md)
    return NULL;

  struct SubMenu **smp = NULL;

  ARRAY_FOREACH(smp, &md->submenus)
  {
    struct SubMenu *sm = *smp;
    struct Keymap *fallback = NULL;

    struct Keymap *map = NULL;
    STAILQ_FOREACH(map, &sm->keymaps, entries)
    {
      if (map->op != func)
        continue;

      if (map->flags & KMF_PRIMARY)
        return map;

      if (!fallback)
        fallback = map;
    }

    if (fallback)
      return fallback;
  }

  return NULL;
}

/**
 * km_get_op - Get the OpCode for a Function
 * @param func Function name, e.g. "exit"
 * @retval num OpCode, e.g. OP_GDL_EXIT
 */
int km_get_op(const char *func)
{
  struct KeyModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_KEY);
  struct MenuDefinition **mdp = NULL;
  ARRAY_FOREACH(mdp, &mod_data->menu_defs)
  {
    struct MenuDefinition *md = *mdp;
    struct SubMenu **smp = NULL;

    ARRAY_FOREACH(smp, &md->submenus)
    {
      struct SubMenu *sm = *smp;

      for (int i = 0; sm->functions[i].name; i++)
      {
        if (mutt_str_equal(sm->functions[i].name, func))
          return sm->functions[i].op;
      }
    }
  }

  return OP_NULL;
}

/**
 * km_get_op_menu - Get the OpCode for a Function from a Menu
 * @param mtype Menu Type, e.g. #MENU_INDEX
 * @param func  Function name, e.g. "exit"
 * @retval num OpCode, e.g. OP_GDL_EXIT
 */
int km_get_op_menu(int mtype, const char *func)
{
  struct KeyModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_KEY);
  struct MenuDefinition **mdp = NULL;
  ARRAY_FOREACH(mdp, &mod_data->menu_defs)
  {
    struct MenuDefinition *md = *mdp;

    if (md->id != mtype)
      continue;

    struct SubMenu **smp = NULL;

    ARRAY_FOREACH(smp, &md->submenus)
    {
      struct SubMenu *sm = *smp;

      for (int i = 0; sm->functions[i].name; i++)
      {
        if (mutt_str_equal(sm->functions[i].name, func))
          return sm->functions[i].op;
      }
    }
  }

  return OP_NULL;
}

/**
 * menu_find - Find a Menu Definition by Menu type
 * @param menu Menu Type, e.g. #MENU_INDEX
 * @retval ptr Menu Definition
 */
struct MenuDefinition *menu_find(int menu)
{
  struct KeyModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_KEY);
  struct MenuDefinition **mdp = NULL;
  ARRAY_FOREACH(mdp, &mod_data->menu_defs)
  {
    struct MenuDefinition *md = *mdp;

    if (md->id == menu)
      return md;
  }

  return NULL;
}

/**
 * menu_find_by_name - Find a Menu Definition by its name
 * @param name Menu name, e.g. "index"
 * @retval ptr Menu Definition
 */
struct MenuDefinition *menu_find_by_name(const char *name)
{
  if (!name)
    return NULL;

  struct KeyModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_KEY);
  struct MenuDefinition **mdp = NULL;
  ARRAY_FOREACH(mdp, &mod_data->menu_defs)
  {
    struct MenuDefinition *md = *mdp;

    if (mutt_str_equal(md->name, name))
      return md;
  }

  return NULL;
}

/**
 * is_bound - Does a function have a keybinding?
 * @param md Menu Definition
 * @param op Operation, e.g. OP_IND_DELETE_MESSAGE
 * @retval true A key is bound to that operation
 */
bool is_bound(const struct MenuDefinition *md, int op)
{
  struct SubMenu **smp = NULL;

  ARRAY_FOREACH(smp, &md->submenus)
  {
    struct SubMenu *sm = *smp;

    struct Keymap *map = NULL;
    STAILQ_FOREACH(map, &sm->keymaps, entries)
    {
      if (map->op == op)
        return true;
    }
  }

  return false;
}
