/**
 * @file
 * Set up the extended keys
 *
 * @authors
 * Copyright (C) 2025 Richard Russon <rich@flatcap.org>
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
 * @page key_extended Set up the extended keys
 *
 * Set up the extended keys
 */

#include "config.h"
#include <stdbool.h>
#include <strings.h>
#include "mutt/lib.h"
#include "gui/lib.h"
#include "extended.h"

/**
 * struct Extkey - Map key names from NeoMutt's style to Curses style
 */
struct Extkey
{
  const char *name; ///< NeoMutt key name
  const char *sym;  ///< Curses key name
};

/**
 * struct ExtKeys - Mapping between NeoMutt and Curses key names
 */
static const struct Extkey ExtKeys[] = {
  { "<C-Up>", "kUP5" },
  { "<S-Up>", "kUP" },
  { "<A-Up>", "kUP3" },

  { "<S-Down>", "kDN" },
  { "<A-Down>", "kDN3" },
  { "<C-Down>", "kDN5" },

  { "<C-Right>", "kRIT5" },
  { "<S-Right>", "kRIT" },
  { "<A-Right>", "kRIT3" },

  { "<S-Left>", "kLFT" },
  { "<A-Left>", "kLFT3" },
  { "<C-Left>", "kLFT5" },

  { "<S-Home>", "kHOM" },
  { "<A-Home>", "kHOM3" },
  { "<C-Home>", "kHOM5" },

  { "<S-End>", "kEND" },
  { "<A-End>", "kEND3" },
  { "<C-End>", "kEND5" },

  { "<S-Next>", "kNXT" },
  { "<A-Next>", "kNXT3" },
  { "<C-Next>", "kNXT5" },

  { "<S-Prev>", "kPRV" },
  { "<A-Prev>", "kPRV3" },
  { "<C-Prev>", "kPRV5" },

  { 0, 0 },
};

/**
 * ext_key_find - Find the curses name for a key
 * @param key Key name
 * @retval ptr Curses name
 *
 * Look up NeoMutt's name for a key and find the ncurses extended name for it.
 *
 * @note This returns a static string.
 */
const char *ext_key_find(const char *key)
{
  for (int i = 0; ExtKeys[i].name; i++)
  {
    if (strcasecmp(key, ExtKeys[i].name) == 0)
      return ExtKeys[i].sym;
  }
  return 0;
}

/**
 * ext_keys_init - Initialise map of ncurses extended keys
 * @param key_names Array of key name/value mappings to populate
 *
 * Determine the keycodes for ncurses extended keys and fill in the KeyNames array.
 *
 * This function must be called *after* initscr(), or mutt_tigetstr() fails.
 * This creates a bit of a chicken-and-egg problem because km_init() is called
 * prior to start_curses().  This means that the default keybindings can't
 * include any of the extended keys because they won't be defined until later.
 */
void ext_keys_init(struct Mapping *key_names)
{
  use_extended_names(true);

  for (int i = 0; key_names[i].name; i++)
  {
    if (key_names[i].value == -1)
    {
      const char *keyname = ext_key_find(key_names[i].name);

      if (keyname)
      {
        const char *s = mutt_tigetstr((char *) keyname);
        if (s && ((long) (s) != -1))
        {
          int code = key_defined(s);
          if (code > 0)
            key_names[i].value = code;
        }
      }
    }
  }
}
