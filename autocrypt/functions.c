/**
 * @file
 * Autocrypt functions
 *
 * @authors
 * Copyright (C) 2022-2026 Richard Russon <rich@flatcap.org>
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
 * @page autocrypt_functions Autocrypt functions
 *
 * Autocrypt functions
 */

#include "config.h"
#include <stdbool.h>
#include <stdio.h>
#include "private.h"
#include "mutt/lib.h"
#include "address/lib.h"
#include "config/lib.h"
#include "core/lib.h"
#include "gui/lib.h"
#include "functions.h"
#include "lib.h"
#include "key/lib.h"
#include "menu/lib.h"
#include "question/lib.h"
#include "autocrypt_data.h"
#include "module_data.h"

// clang-format off
/**
 * OpAutocrypt - Functions for the Autocrypt Account
 */
static const struct MenuFuncOp OpAutocrypt[] = { /* map: autocrypt account */
  { "create-account",                OP_AUT_CREATE_ACCOUNT },
  { "delete-account",                OP_AUT_DELETE_ACCOUNT },
  { "toggle-enabled",                OP_AUT_TOGGLE_ENABLED },
  { "toggle-prefer-encrypt",         OP_AUT_TOGGLE_PREFER_ENCRYPT },

  // Deprecated
  { "create-autocrypt-account",        OP_AUT_CREATE_ACCOUNT,        MFF_DEPRECATED },
  { "delete-autocrypt-account",        OP_AUT_DELETE_ACCOUNT,        MFF_DEPRECATED },
  { "toggle-active",                   OP_AUT_TOGGLE_ENABLED,        MFF_DEPRECATED },
  { "toggle-autocrypt-enabled",        OP_AUT_TOGGLE_ENABLED,        MFF_DEPRECATED },
  { "toggle-autocrypt-prefer-encrypt", OP_AUT_TOGGLE_PREFER_ENCRYPT, MFF_DEPRECATED },
  { NULL, 0 }
};

/**
 * AutocryptDefaultBindings - Key bindings for the Autocrypt Account
 */
static const struct MenuOpSeq AutocryptDefaultBindings[] = { /* map: autocrypt account */
  { OP_AUT_CREATE_ACCOUNT,           "c" },
  { OP_AUT_DELETE_ACCOUNT,           "D" },
  { OP_AUT_TOGGLE_ENABLED,           "a" },
  { OP_AUT_TOGGLE_PREFER_ENCRYPT,    "p" },
  { 0, NULL }
};
// clang-format on

/**
 * autocrypt_init_keys - Initialise the Autocrypt Keybindings - Implements ::init_keys_api
 */
void autocrypt_init_keys(struct NeoMutt *n, struct SubMenu *sm_generic)
{
  struct AutocryptModuleData *mod_data = neomutt_get_module_data(n, MODULE_ID_AUTOCRYPT);
  ASSERT(mod_data);

  struct MenuDefinition *md = NULL;
  struct SubMenu *sm = NULL;

  sm = km_register_submenu(OpAutocrypt);
  md = km_register_menu(MENU_AUTOCRYPT, "autocrypt");
  km_menu_add_submenu(md, sm);
  km_menu_add_submenu(md, sm_generic);
  km_menu_add_bindings(md, AutocryptDefaultBindings);

  mod_data->menu_autocrypt = md;
}

/**
 * toggle_enabled - Toggle whether an Autocrypt account is enabled
 * @param entry Menu Entry for the account
 * @retval true  Success
 * @retval false Error
 */
static bool toggle_enabled(struct AccountEntry *entry)
{
  entry->account->enabled = !entry->account->enabled;
  if (mutt_autocrypt_db_account_update(entry->account) != 0)
  {
    entry->account->enabled = !entry->account->enabled;
    /* L10N: This error message is displayed if a database update of an
       account record fails for some odd reason.  */
    mutt_error(_("Error updating account record"));
    return false;
  }

  return true;
}

/**
 * toggle_prefer_encrypt - Toggle whether an Autocrypt account prefers encryption
 * @param entry Menu Entry for the account
 * @retval true  Success
 * @retval false Error
 */
static bool toggle_prefer_encrypt(struct AccountEntry *entry)
{
  entry->account->prefer_encrypt = !entry->account->prefer_encrypt;
  if (mutt_autocrypt_db_account_update(entry->account))
  {
    entry->account->prefer_encrypt = !entry->account->prefer_encrypt;
    mutt_error(_("Error updating account record"));
    return false;
  }

  return true;
}

// -----------------------------------------------------------------------------

/**
 * op_create_account - Create a new autocrypt account - Implements ::autocrypt_function_t - @ingroup autocrypt_function_api
 */
static int op_create_account(struct AutocryptData *ad, const struct KeyEvent *event)
{
  if (mutt_autocrypt_account_init(false) == 0)
    populate_menu(ad->menu);

  return FR_SUCCESS;
}

/**
 * op_delete_account - Delete the current account - Implements ::autocrypt_function_t - @ingroup autocrypt_function_api
 */
static int op_delete_account(struct AutocryptData *ad, const struct KeyEvent *event)
{
  if (!ad->menu->mdata)
    return FR_ERROR;

  const int index = menu_get_index(ad->menu);
  struct AccountEntry **pentry = ARRAY_GET(&ad->entries, index);
  if (!pentry)
    return 0;

  char msg[128] = { 0 };
  snprintf(msg, sizeof(msg),
           // L10N: Confirmation message when deleting an autocrypt account
           _("Really delete account \"%s\"?"), buf_string((*pentry)->addr->mailbox));
  if (query_yesorno(msg, MUTT_NO) != MUTT_YES)
    return FR_NO_ACTION;

  if (mutt_autocrypt_db_account_delete((*pentry)->account) == 0)
    populate_menu(ad->menu);

  return FR_SUCCESS;
}

/**
 * op_toggle_enabled - Toggle the current account enabled/disabled - Implements ::autocrypt_function_t - @ingroup autocrypt_function_api
 */
static int op_toggle_enabled(struct AutocryptData *ad, const struct KeyEvent *event)
{
  if (!ad->menu->mdata)
    return FR_ERROR;

  const int index = menu_get_index(ad->menu);
  struct AccountEntry **pentry = ARRAY_GET(&ad->entries, index);
  if (!pentry)
    return 0;

  if (!toggle_enabled((*pentry)))
    return FR_ERROR;

  menu_queue_redraw(ad->menu, MENU_REDRAW_FULL);
  return FR_SUCCESS;
}

/**
 * op_toggle_prefer_encrypt - Toggle the current account prefer-encrypt flag - Implements ::autocrypt_function_t - @ingroup autocrypt_function_api
 */
static int op_toggle_prefer_encrypt(struct AutocryptData *ad, const struct KeyEvent *event)
{
  if (!ad->menu->mdata)
    return FR_ERROR;

  const int index = menu_get_index(ad->menu);
  struct AccountEntry **pentry = ARRAY_GET(&ad->entries, index);
  if (!pentry)
    return 0;

  if (!toggle_prefer_encrypt((*pentry)))
    return FR_ERROR;

  menu_queue_redraw(ad->menu, MENU_REDRAW_FULL);
  return FR_SUCCESS;
}

/**
 * op_quit - Save changes and exit this dialog - Implements ::autocrypt_function_t - @ingroup autocrypt_function_api
 *
 * This function handles:
 * - OP_GDL_EXIT
 * - OP_GDL_QUIT
 */
static int op_quit(struct AutocryptData *ad, const struct KeyEvent *event)
{
  ad->done = true;
  return FR_SUCCESS;
}

// -----------------------------------------------------------------------------

/**
 * AutocryptFunctions - All the NeoMutt functions that the Autocrypt supports
 */
static const struct AutocryptFunction AutocryptFunctions[] = {
  // clang-format off
  { OP_AUT_CREATE_ACCOUNT,        op_create_account },
  { OP_AUT_DELETE_ACCOUNT,        op_delete_account },
  { OP_AUT_TOGGLE_ENABLED,        op_toggle_enabled },
  { OP_AUT_TOGGLE_PREFER_ENCRYPT, op_toggle_prefer_encrypt },
  { OP_GDL_EXIT,                  op_quit },
  { OP_GDL_QUIT,                  op_quit },
  { 0, NULL },
  // clang-format on
};

/**
 * autocrypt_function_dispatcher - Perform a Autocrypt function - Implements ::function_dispatcher_t - @ingroup dispatcher_api
 */
int autocrypt_function_dispatcher(struct MuttWindow *win, const struct KeyEvent *event)
{
  // The Dispatcher may be called on any Window in the Dialog
  struct MuttWindow *dlg = dialog_find(win);
  if (!event || !dlg || !dlg->wdata)
  {
    dispatcher_flush_on_error(FR_ERROR);
    return FR_ERROR;
  }

  const int op = event->op;
  struct Menu *menu = dlg->wdata;
  struct AutocryptData *ad = menu->mdata;
  if (!ad)
  {
    dispatcher_flush_on_error(FR_ERROR);
    return FR_ERROR;
  }

  int rc = FR_UNKNOWN;
  for (size_t i = 0; AutocryptFunctions[i].op != OP_NULL; i++)
  {
    const struct AutocryptFunction *fn = &AutocryptFunctions[i];
    if (fn->op == op)
    {
      rc = fn->function(ad, event);
      break;
    }
  }

  if (rc == FR_UNKNOWN) // Not our function
    return rc;

  const char *result = dispatcher_get_retval_name(rc);
  mutt_debug(LL_DEBUG1, "Handled %s (%d) -> %s\n", opcodes_get_name(op), op, NONULL(result));

  dispatcher_flush_on_error(rc);
  return rc;
}
