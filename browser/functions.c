/**
 * @file
 * Browser functions
 *
 * @authors
 * Copyright (C) 2021-2026 Richard Russon <rich@flatcap.org>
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
 * @page browser_functions Browser functions
 *
 * Browser functions
 */

#include "config.h"
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "mutt/lib.h"
#include "config/lib.h"
#include "email/lib.h"
#include "core/lib.h"
#include "gui/lib.h"
#include "functions.h"
#include "lib.h"
#include "attach/lib.h"
#include "editor/lib.h"
#include "history/lib.h"
#include "imap/lib.h"
#include "key/lib.h"
#include "menu/lib.h"
#include "nntp/lib.h"
#include "pattern/lib.h"
#include "question/lib.h"
#include "send/lib.h"
#include "globals.h"
#include "module_data.h"
#include "mutt_mailbox.h"
#include "muttlib.h"
#include "mx.h"
#include "nntp/adata.h" // IWYU pragma: keep
#include "nntp/mdata.h" // IWYU pragma: keep
#include "private_data.h"
#include "sort.h"

static int op_subscribe_pattern(struct BrowserPrivateData *priv, const struct KeyEvent *event);

// clang-format off
/**
 * OpBrowser - Functions for the file Browser Menu
 */
static const struct MenuFuncOp OpBrowser[] = { /* map: browser */
  { "choose-entry",                  OP_BRO_CHOOSE_ENTRY },
  { "create-mailbox",                OP_BRO_CREATE_MAILBOX },
  { "delete-mailbox",                OP_BRO_DELETE_MAILBOX },
  { "display-file",                  OP_BRO_DISPLAY_FILE },
  { "enter-new-filename",            OP_BRO_ENTER_NEW_FILENAME },
  { "goto-directory",                OP_BRO_GOTO_DIRECTORY },
  { "goto-folder",                   OP_BRO_GOTO_FOLDER },
  { "goto-home",                     OP_BRO_GOTO_HOME },
  { "goto-parent",                   OP_BRO_GOTO_PARENT },
  { "goto-root",                     OP_BRO_GOTO_ROOT },
  { "goto-selected-directory",       OP_BRO_GOTO_SELECTED_DIRECTORY },
  { "nntp-mark-newsgroup-read",      OP_BRO_NNTP_MARK_NEWSGROUP_READ },
  { "nntp-mark-newsgroup-unread",    OP_BRO_NNTP_MARK_NEWSGROUP_UNREAD },
  { "reload-active",                 OP_BRO_RELOAD_ACTIVE },
  { "rename-mailbox",                OP_BRO_RENAME_MAILBOX },
  { "show-full-path",                OP_BRO_SHOW_FULL_PATH },
  { "show-mailboxes",                OP_IND_SHOW_MAILBOXES },
  { "subscribe",                     OP_BRO_SUBSCRIBE },
  { "subscribe-pattern",             OP_BRO_SUBSCRIBE_PATTERN },
  { "toggle-mailboxes",              OP_BRO_TOGGLE_MAILBOXES },
  { "toggle-subscribed",             OP_BRO_TOGGLE_SUBSCRIBED },
  { "unsubscribe",                   OP_BRO_UNSUBSCRIBE },
  { "unsubscribe-pattern",           OP_BRO_UNSUBSCRIBE_PATTERN },

  // Deprecated
  { "buffy-list",                    OP_IND_SHOW_MAILBOXES,             MFF_DEPRECATED },
  { "catchup",                       OP_BRO_NNTP_MARK_NEWSGROUP_READ,   MFF_DEPRECATED },
  { "change-dir",                    OP_BRO_GOTO_DIRECTORY,             MFF_DEPRECATED },
  { "check-new",                     OP_GGL_CHECK_STATS,                MFF_DEPRECATED },
  { "descend-directory",             OP_BRO_GOTO_SELECTED_DIRECTORY,    MFF_DEPRECATED },
  { "display-filename",              OP_BRO_SHOW_FULL_PATH,             MFF_DEPRECATED },
  { "enter-mask",                    OP_GVW_LIMIT_ENTRIES,              MFF_DEPRECATED },
  { "mailbox-list",                  OP_IND_SHOW_MAILBOXES,             MFF_DEPRECATED },
  { "select-new",                    OP_BRO_ENTER_NEW_FILENAME,         MFF_DEPRECATED },
  { "sort",                          OP_GVW_SORT_ENTRIES,               MFF_DEPRECATED },
  { "sort-reverse",                  OP_GVW_SORT_ENTRIES_REVERSE,       MFF_DEPRECATED },
  { "uncatchup",                     OP_BRO_NNTP_MARK_NEWSGROUP_UNREAD, MFF_DEPRECATED },
  { "view-file",                     OP_BRO_DISPLAY_FILE,               MFF_DEPRECATED },
  { NULL, 0 },
};

/**
 * BrowserDefaultBindings - Key bindings for the file Browser Menu
 */
static const struct MenuOpSeq BrowserDefaultBindings[] = { /* map: browser */
  { OP_BRO_CREATE_MAILBOX,                 "C" },
  { OP_BRO_DELETE_MAILBOX,                 "d" },
  { OP_BRO_DISPLAY_FILE,                   " " },              // <Space>
  { OP_BRO_ENTER_NEW_FILENAME,             "N" },
  { OP_BRO_GOTO_DIRECTORY,                 "c" },
  { OP_BRO_GOTO_FOLDER,                    "=" },
  { OP_BRO_GOTO_PARENT,                    "p" },
  { OP_BRO_RENAME_MAILBOX,                 "r" },
  { OP_BRO_SHOW_FULL_PATH,                 "@" },
  { OP_BRO_SUBSCRIBE,                      "s" },
  { OP_BRO_TOGGLE_MAILBOXES,               "\t" },             // <Tab>
  { OP_BRO_TOGGLE_SUBSCRIBED,              "T" },
  { OP_BRO_UNSUBSCRIBE,                    "u" },
  { OP_GVW_LIMIT_ENTRIES,                  "m" },
  { OP_GVW_SORT_ENTRIES,                   "o" },
  { OP_GVW_SORT_ENTRIES_REVERSE,           "O" },
  { OP_IND_SHOW_MAILBOXES,                 "." },
  { 0, NULL },
};
// clang-format on

/**
 * browser_init_keys - Initialise the Browser Keybindings - Implements ::init_keys_api
 */
void browser_init_keys(struct NeoMutt *n, struct SubMenu *sm_generic)
{
  struct BrowserModuleData *mod_data = neomutt_get_module_data(n, MODULE_ID_BROWSER);
  ASSERT(mod_data);

  struct MenuDefinition *md = NULL;
  struct SubMenu *sm = NULL;

  sm = km_register_submenu(OpBrowser);
  md = km_register_menu(MENU_BROWSER, "browser");
  km_menu_add_submenu(md, sm);
  km_menu_add_submenu(md, sm_generic);
  km_menu_add_bindings(md, BrowserDefaultBindings);

  mod_data->menu_browser = md;
}

/**
 * destroy_state - Free the BrowserState
 * @param state State to free
 *
 * Frees up the memory allocated for the local-global variables.
 */
void destroy_state(struct BrowserState *state)
{
  struct FolderFile *ff = NULL;
  ARRAY_FOREACH(ff, &state->entry)
  {
    FREE(&ff->name);
    FREE(&ff->desc);
  }
  ARRAY_FREE(&state->entry);
  FREE(&state->folder);
}

// -----------------------------------------------------------------------------

/**
 * browser_add_selection - Build a working set of FolderFile pointers for an action
 * @param ffpa   FolderFile Array to populate
 * @param state  Browser state (source of entries)
 * @param menu   Menu
 * @param tagged Use tagged entries (tag-prefix)
 * @param count  Repeat-count (0 or 1 == just the current selection)
 * @retval num Number of entries added
 *
 * If @a tagged is true, the array is filled with the tagged entries (in
 * source order) and @a count is ignored.
 *
 * Otherwise the array is filled with the current selection and the next
 * @a count - 1 entries. Overruns are silently capped at the end of the list.
 */
static int browser_add_selection(struct FolderFilePtrArray *ffpa, struct BrowserState *state,
                                 struct Menu *menu, bool tagged, int count)
{
  if (!ffpa || !state || !menu)
    return 0;

  const int max = ARRAY_SIZE(&state->entry);

  if (tagged)
  {
    struct FolderFile *ff = NULL;
    ARRAY_FOREACH(ff, &state->entry)
    {
      if (ff->tagged)
        ARRAY_ADD(ffpa, ff);
    }
  }
  else
  {
    const int index = menu_get_index(menu);
    if ((index < 0) || (index >= max))
      return 0;

    int n = (count > 1) ? count : 1;
    if ((index + n) > max)
      n = max - index;

    for (int i = 0; i < n; i++)
    {
      struct FolderFile *ff = ARRAY_GET(&state->entry, index + i);
      if (ff)
        ARRAY_ADD(ffpa, ff);
    }
  }

  return ARRAY_SIZE(ffpa);
}

/**
 * op_enter_new_filename - Select a new file in this directory - Implements ::browser_function_t - @ingroup browser_function_api
 */
static int op_enter_new_filename(struct BrowserPrivateData *priv, const struct KeyEvent *event)
{
  struct BrowserModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_BROWSER);
  struct Buffer *buf = buf_pool_get();
  buf_printf(buf, "%s/", buf_string(&mod_data->last_dir));

  struct FileCompletionData cdata = { false, priv->mailbox, NULL, NULL, NULL };
  const int rc = mw_get_field(_("New file name: "), buf, MUTT_COMP_NONE,
                              HC_FILE, &CompleteMailboxOps, &cdata);
  if (rc != 0)
  {
    buf_pool_release(&buf);
    return FR_NO_ACTION;
  }

  buf_copy(priv->file, buf);
  buf_pool_release(&buf);
  priv->done = true;
  return FR_DONE;
}

/**
 * browser_apply_subscribe_nntp - Subscribe/unsubscribe to NNTP newsgroups
 * @param ffpa      Working set of FolderFiles
 * @param adata     NNTP account
 * @param subscribe true to subscribe, false to unsubscribe
 */
static void browser_apply_subscribe_nntp(struct FolderFilePtrArray *ffpa,
                                         struct NntpAccountData *adata, bool subscribe)
{
  if (!ffpa || !adata)
    return;

  struct FolderFile **ffp = NULL;
  ARRAY_FOREACH(ffp, ffpa)
  {
    struct FolderFile *ff = *ffp;
    if (!ff || !ff->name)
      continue;
    if (subscribe)
      mutt_newsgroup_subscribe(adata, ff->name);
    else
      mutt_newsgroup_unsubscribe(adata, ff->name);
  }
}

/**
 * browser_apply_subscribe_imap - Subscribe/unsubscribe to IMAP mailboxes
 * @param ffpa      Working set of FolderFiles
 * @param subscribe true to subscribe, false to unsubscribe
 */
static void browser_apply_subscribe_imap(struct FolderFilePtrArray *ffpa, bool subscribe)
{
  if (!ffpa)
    return;

  struct Buffer *buf = buf_pool_get();
  struct FolderFile **ffp = NULL;
  ARRAY_FOREACH(ffp, ffpa)
  {
    struct FolderFile *ff = *ffp;
    if (!ff || !ff->name)
      continue;
    buf_strcpy(buf, ff->name);
    expand_path(buf, false);
    imap_subscribe(buf_string(buf), subscribe);
  }
  buf_pool_release(&buf);
}

/**
 * op_browser_subscribe - Subscribe to current mbox (IMAP/NNTP only) - Implements ::browser_function_t - @ingroup browser_function_api
 *
 * This function handles:
 * - OP_BRO_SUBSCRIBE
 * - OP_BRO_UNSUBSCRIBE
 *
 * Supports repeat-count: `5<subscribe>` operates on the current entry and the
 * next 4. Overruns are silently capped at the end of the list.
 */
static int op_browser_subscribe(struct BrowserPrivateData *priv, const struct KeyEvent *event)
{
  struct NntpModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_NNTP);
  const bool subscribe = (event->op == OP_BRO_SUBSCRIBE);
  const bool tagged = priv->menu->tag_prefix && (priv->menu->num_tagged > 0);

  if (ARRAY_EMPTY(&priv->state.entry))
  {
    mutt_error(OptNews ? _("No newsgroups match the browser limit") :
                         _("There are no mailboxes"));
    return FR_ERROR;
  }

  struct FolderFilePtrArray ffpa = ARRAY_HEAD_INITIALIZER;
  browser_add_selection(&ffpa, &priv->state, priv->menu, tagged, event->count);
  if (ARRAY_EMPTY(&ffpa))
  {
    ARRAY_FREE(&ffpa);
    return FR_NO_ACTION;
  }
  const int num = ARRAY_SIZE(&ffpa);

  if (OptNews)
  {
    struct NntpAccountData *adata = mod_data->current_news_srv;
    int rc = nntp_newsrc_parse(adata);
    if (rc < 0)
    {
      ARRAY_FREE(&ffpa);
      return FR_ERROR;
    }

    browser_apply_subscribe_nntp(&ffpa, adata, subscribe);

    if (!tagged)
    {
      const int index = menu_get_index(priv->menu);
      const int next = index + num;
      if (next < ARRAY_SIZE(&priv->state.entry))
        menu_set_index(priv->menu, next);
    }

    menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
    nntp_newsrc_update(adata);
    nntp_clear_cache(adata);
    nntp_newsrc_close(adata);
  }
  else
  {
    browser_apply_subscribe_imap(&ffpa, subscribe);
  }

  ARRAY_FREE(&ffpa);
  return FR_SUCCESS;
}

/**
 * op_show_full_path - Display the currently selected file's name - Implements ::browser_function_t - @ingroup browser_function_api
 */
static int op_show_full_path(struct BrowserPrivateData *priv, const struct KeyEvent *event)
{
  int index = menu_get_index(priv->menu);
  if (ARRAY_EMPTY(&priv->state.entry))
    return FR_ERROR;

  struct FolderFile *ff = ARRAY_GET(&priv->state.entry, index);
  struct BrowserModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_BROWSER);
  struct Buffer *path = buf_pool_get();
  if (priv->state.is_mailbox_list)
  {
    buf_strcpy(path, ff->name);
    expand_path(path, false);
  }
  else if (ff->local)
  {
    buf_concat_path(path, buf_string(&mod_data->last_dir), ff->name);
  }
  else
  {
    buf_strcpy(path, ff->name);
  }

  if (!ff->local)
  {
    struct Url *url = url_parse(buf_string(path));
    if (url)
    {
      buf_reset(path);
      url_tobuffer(url, path, U_NONE);
      url_free(&url);
    }
  }

  mutt_message("%s", buf_string(path));
  buf_pool_release(&path);
  return FR_SUCCESS;
}

/**
 * op_browser_toggle_lsub - Toggle view all/subscribed mailboxes (IMAP only) - Implements ::browser_function_t - @ingroup browser_function_api
 */
static int op_browser_toggle_lsub(struct BrowserPrivateData *priv, const struct KeyEvent *event)
{
  bool_str_toggle(NeoMutt->sub, "imap_list_subscribed", NULL);

  const bool c_imap_list_subscribed = cs_subset_bool(NeoMutt->sub, "imap_list_subscribed");
  mutt_message("set imap_list_subscribed = %s", c_imap_list_subscribed ? "yes" : "no");

  mutt_unget_op(OP_GGL_CHECK_STATS);
  return FR_SUCCESS;
}

/**
 * op_display_file - View file - Implements ::browser_function_t - @ingroup browser_function_api
 */
static int op_display_file(struct BrowserPrivateData *priv, const struct KeyEvent *event)
{
  struct BrowserModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_BROWSER);
  if (ARRAY_EMPTY(&priv->state.entry))
  {
    mutt_error(_("No files match the browser limit"));
    return FR_ERROR;
  }

  int index = menu_get_index(priv->menu);
  struct FolderFile *ff = ARRAY_GET(&priv->state.entry, index);
  if (ff->selectable)
  {
    buf_strcpy(priv->file, ff->name);
    priv->done = true;
    return FR_DONE;
  }
  else if (S_ISDIR(ff->mode) ||
           (S_ISLNK(ff->mode) && link_is_dir(buf_string(&mod_data->last_dir), ff->name)))
  {
    mutt_error(_("Can't view a directory"));
    return FR_ERROR;
  }
  else
  {
    struct Buffer *path = buf_pool_get();
    buf_concat_path(path, buf_string(&mod_data->last_dir), ff->name);
    struct Body *b = mutt_make_file_attach(buf_string(path), NeoMutt->sub);
    if (b)
    {
      mutt_view_attachment(NULL, b, MUTT_VA_REGULAR, NULL, NULL, priv->menu->win);
      mutt_body_free(&b);
      menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
    }
    else
    {
      mutt_error(_("Error trying to view file"));
    }
    buf_pool_release(&path);
  }
  return FR_ERROR;
}

/**
 * browser_apply_catchup - (Un)catchup a working set of newsgroups
 * @param ffpa  Working set of FolderFiles
 * @param m     Mailbox
 * @param adata NNTP account
 * @param up    true to catchup, false to uncatchup
 * @retval ptr  Last NntpMboxData touched (NULL if nothing changed)
 */
static struct NntpMboxData *browser_apply_catchup(struct FolderFilePtrArray *ffpa,
                                                  struct Mailbox *m,
                                                  struct NntpAccountData *adata, bool up)
{
  if (!ffpa || !adata)
    return NULL;

  struct NntpMboxData *mdata = NULL;
  struct FolderFile **ffp = NULL;
  ARRAY_FOREACH(ffp, ffpa)
  {
    struct FolderFile *ff = *ffp;
    if (!ff || !ff->name)
      continue;
    if (up)
      mdata = mutt_newsgroup_catchup(m, adata, ff->name);
    else
      mdata = mutt_newsgroup_uncatchup(m, adata, ff->name);
  }
  return mdata;
}

/**
 * op_nntp_mark_newsgroup_read - Mark all articles in newsgroup as read - Implements ::browser_function_t - @ingroup browser_function_api
 *
 * This function handles:
 * - OP_BRO_NNTP_MARK_NEWSGROUP_READ
 * - OP_BRO_NNTP_MARK_NEWSGROUP_UNREAD
 *
 * Supports repeat-count: `5<catchup>` operates on the current entry and the
 * next 4. Overruns are silently capped at the end of the list.
 */
static int op_nntp_mark_newsgroup_read(struct BrowserPrivateData *priv,
                                       const struct KeyEvent *event)
{
  struct NntpModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_NNTP);
  if (!OptNews)
    return FR_NOT_IMPL;

  int rc = nntp_newsrc_parse(mod_data->current_news_srv);
  if (rc < 0)
    return FR_ERROR;

  if (ARRAY_EMPTY(&priv->state.entry))
    return FR_ERROR;

  const bool tagged = priv->menu->tag_prefix && (priv->menu->num_tagged > 0);

  struct FolderFilePtrArray ffpa = ARRAY_HEAD_INITIALIZER;
  browser_add_selection(&ffpa, &priv->state, priv->menu, tagged, event->count);
  if (ARRAY_EMPTY(&ffpa))
  {
    ARRAY_FREE(&ffpa);
    return FR_NO_ACTION;
  }
  const int num = ARRAY_SIZE(&ffpa);

  struct NntpMboxData *mdata = browser_apply_catchup(&ffpa, priv->mailbox,
                                                     mod_data->current_news_srv,
                                                     (event->op == OP_BRO_NNTP_MARK_NEWSGROUP_READ));
  ARRAY_FREE(&ffpa);

  if (mdata)
  {
    nntp_newsrc_update(mod_data->current_news_srv);
    if (!tagged)
    {
      const int next = menu_get_index(priv->menu) + num;
      if (next < priv->menu->max)
        menu_set_index(priv->menu, next);
    }
  }

  menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);

  nntp_newsrc_close(mod_data->current_news_srv);
  return FR_ERROR;
}

/**
 * op_change_directory - Change directories - Implements ::browser_function_t - @ingroup browser_function_api
 *
 * This function handles:
 * - OP_BRO_GOTO_DIRECTORY
 * - OP_BRO_GOTO_HOME
 * - OP_BRO_GOTO_PARENT
 * - OP_BRO_GOTO_ROOT
 */
static int op_change_directory(struct BrowserPrivateData *priv, const struct KeyEvent *event)
{
  struct BrowserModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_BROWSER);
  if (OptNews)
    return FR_NOT_IMPL;

  struct Buffer *buf = buf_pool_get();
  buf_copy(buf, &mod_data->last_dir);
  if (!priv->state.imap_browse)
  {
    /* add '/' at the end of the directory name if not already there */
    size_t len = buf_len(buf);
    if ((len > 0) && (buf_string(&mod_data->last_dir)[len - 1] != '/'))
      buf_addch(buf, '/');
  }

  const int op = event->op;
  if (op == OP_BRO_GOTO_DIRECTORY)
  {
    struct FileCompletionData cdata = { false, priv->mailbox, NULL, NULL, NULL };
    int rc = mw_get_field(_("Chdir to: "), buf, MUTT_COMP_NONE, HC_FILE,
                          &CompleteMailboxOps, &cdata);
    if ((rc != 0) && buf_is_empty(buf))
    {
      buf_pool_release(&buf);
      return FR_NO_ACTION;
    }
  }
  else if (op == OP_BRO_GOTO_PARENT)
  {
    const int count = MAX(event->count, 1);
    for (int i = 0; i < count; i++)
    {
      char prev[PATH_MAX] = { 0 };
      mutt_str_copy(prev, buf_string(buf), sizeof(prev));
      mutt_get_parent_path(buf_string(buf), buf->data, buf->dsize);
      if (mutt_str_equal(buf_string(buf), prev))
        break;
    }
  }
  else if (op == OP_BRO_GOTO_HOME)
  {
    buf_strcpy(buf, NeoMutt->home_dir);
  }
  else if (op == OP_BRO_GOTO_ROOT)
  {
    buf_strcpy(buf, "/");
  }

  if (!buf_is_empty(buf))
  {
    priv->state.is_mailbox_list = false;
    expand_path(buf, false);
    if (imap_path_probe(buf_string(buf), NULL) == MUTT_IMAP)
    {
      buf_copy(&mod_data->last_dir, buf);
      destroy_state(&priv->state);
      init_state(&priv->state);
      priv->state.imap_browse = true;
      imap_browse(buf_string(&mod_data->last_dir), &priv->state);
      browser_sort(&priv->state);
      browser_highlight_default(&priv->state, priv->menu);
      init_menu(&priv->state, priv->menu, priv->mailbox, priv->sbar);
    }
    else
    {
      if (buf_string(buf)[0] != '/')
      {
        /* in case dir is relative, make it relative to LastDir,
         * not current working dir */
        struct Buffer *tmp = buf_pool_get();
        buf_concat_path(tmp, buf_string(&mod_data->last_dir), buf_string(buf));
        buf_copy(buf, tmp);
        buf_pool_release(&tmp);
      }
      /* Resolve path from <chdir>
       * Avoids buildup such as /a/b/../../c
       * Symlinks are always unraveled to keep code simple */
      if (mutt_path_realpath(buf) == 0)
      {
        mutt_perror("%s", buf_string(buf));
        buf_pool_release(&buf);
        return FR_ERROR;
      }

      struct stat st = { 0 };
      if (stat(buf_string(buf), &st) == 0)
      {
        if (S_ISDIR(st.st_mode))
        {
          destroy_state(&priv->state);
          if (examine_directory(priv->mailbox, priv->menu, &priv->state,
                                buf_string(buf), buf_string(priv->prefix)) == 0)
          {
            buf_copy(&mod_data->last_dir, buf);
          }
          else
          {
            mutt_error(_("Error scanning directory"));
            if (examine_directory(priv->mailbox, priv->menu, &priv->state,
                                  buf_string(&mod_data->last_dir),
                                  buf_string(priv->prefix)) == -1)
            {
              priv->done = true;
              return FR_ERROR;
            }
          }
          browser_highlight_default(&priv->state, priv->menu);
          init_menu(&priv->state, priv->menu, priv->mailbox, priv->sbar);
        }
        else
        {
          mutt_error(_("%s is not a directory"), buf_string(buf));
        }
      }
      else
      {
        mutt_perror("%s", buf_string(buf));
      }
    }
  }
  buf_pool_release(&buf);
  return FR_ERROR;
}

/**
 * op_create_mailbox - Create a new mailbox (IMAP only) - Implements ::browser_function_t - @ingroup browser_function_api
 */
static int op_create_mailbox(struct BrowserPrivateData *priv, const struct KeyEvent *event)
{
  struct BrowserModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_BROWSER);
  if (!priv->state.imap_browse)
  {
    mutt_error(_("Create is only supported for IMAP mailboxes"));
    return FR_ERROR;
  }

  if (imap_mailbox_create(buf_string(&mod_data->last_dir)) != 0)
    return FR_ERROR;

  /* TODO: find a way to detect if the new folder would appear in
   *   this window, and insert it without starting over. */
  destroy_state(&priv->state);
  init_state(&priv->state);
  priv->state.imap_browse = true;
  imap_browse(buf_string(&mod_data->last_dir), &priv->state);
  browser_sort(&priv->state);
  browser_highlight_default(&priv->state, priv->menu);
  init_menu(&priv->state, priv->menu, priv->mailbox, priv->sbar);

  return FR_SUCCESS;
}

/**
 * browser_apply_delete_mailbox - Delete a working set of IMAP mailboxes
 * @param[in]  ffpa       Working set of FolderFiles (ascending source order)
 * @param[in]  state      Browser state (source array)
 * @param[in]  m          Current mailbox
 * @param[out] num_failed Number of mailbox deletions that failed
 * @retval num Number of mailboxes successfully deleted (and removed from state)
 *
 * Iterates the working set in reverse so that ARRAY_REMOVE() does not
 * invalidate the pointers we still need.
 */
static int browser_apply_delete_mailbox(struct FolderFilePtrArray *ffpa,
                                        struct BrowserState *state,
                                        struct Mailbox *m, int *num_failed)
{
  int deleted = 0;
  int failed = 0;

  if (ffpa && state)
  {
    struct FolderFile **ffp = NULL;
    ARRAY_FOREACH_REVERSE(ffp, ffpa)
    {
      struct FolderFile *ff = *ffp;
      if (!ff || !ff->name)
        continue;
      if (imap_delete_mailbox(m, ff->name) != 0)
      {
        failed++;
        continue;
      }
      FREE(&ff->name);
      FREE(&ff->desc);
      ARRAY_REMOVE(&state->entry, ff);
      deleted++;
    }
  }

  if (num_failed)
    *num_failed = failed;
  return deleted;
}

/**
 * op_delete_mailbox - Delete the current mailbox (IMAP only) - Implements ::browser_function_t - @ingroup browser_function_api
 *
 * Supports repeat-count: `5<delete-mailbox>` deletes the current entry and
 * the next 4. Overruns are silently capped at the end of the list.
 */
static int op_delete_mailbox(struct BrowserPrivateData *priv, const struct KeyEvent *event)
{
  if (ARRAY_EMPTY(&priv->state.entry))
    return FR_ERROR;

  const bool tagged = priv->menu->tag_prefix && (priv->menu->num_tagged > 0);

  struct FolderFilePtrArray ffpa = ARRAY_HEAD_INITIALIZER;
  browser_add_selection(&ffpa, &priv->state, priv->menu, tagged, event->count);
  if (ARRAY_EMPTY(&ffpa))
  {
    ARRAY_FREE(&ffpa);
    return FR_NO_ACTION;
  }

  // Pre-flight validation
  struct FolderFile **ffp = NULL;
  ARRAY_FOREACH(ffp, &ffpa)
  {
    struct FolderFile *ff = *ffp;
    if (!ff->imap)
    {
      mutt_error(_("Delete is only supported for IMAP mailboxes"));
      ARRAY_FREE(&ffpa);
      return FR_ERROR;
    }
    // TODO(sileht): It could be better to select INBOX instead. But I
    // don't want to manipulate Mailboxes/mailbox->account here for now.
    // Let's just protect neomutt against crash for now. #1417
    if (mutt_str_equal(mailbox_path(priv->mailbox), ff->name))
    {
      mutt_error(_("Can't delete currently selected mailbox"));
      ARRAY_FREE(&ffpa);
      return FR_ERROR;
    }
  }

  const int num = ARRAY_SIZE(&ffpa);
  char msg[128] = { 0 };
  if (num > 1)
  {
    snprintf(msg, sizeof(msg), _("Really delete %d tagged mailboxes?"), num);
  }
  else
  {
    struct FolderFile *ff = *ARRAY_FIRST(&ffpa);
    snprintf(msg, sizeof(msg), _("Really delete mailbox \"%s\"?"), ff->name);
  }
  if (query_yesorno(msg, MUTT_NO) != MUTT_YES)
  {
    mutt_message(_("Mailbox not deleted"));
    ARRAY_FREE(&ffpa);
    return FR_NO_ACTION;
  }

  int failed = 0;
  const int deleted = browser_apply_delete_mailbox(&ffpa, &priv->state,
                                                   priv->mailbox, &failed);
  ARRAY_FREE(&ffpa);

  if (failed > 0)
    mutt_error(_("Mailbox deletion failed"));
  else if (num > 1)
    mutt_message(_("%d mailboxes deleted"), deleted);
  else if (deleted == 1)
    mutt_message(_("Mailbox deleted"));

  init_menu(&priv->state, priv->menu, priv->mailbox, priv->sbar);
  return failed ? FR_ERROR : FR_SUCCESS;
}

/**
 * op_browser_limit - Limit the browser - Implements ::browser_function_t - @ingroup browser_function_api
 */
static int op_browser_limit(struct BrowserPrivateData *priv, const struct KeyEvent *event)
{
  struct BrowserModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_BROWSER);
  const struct Regex *c_browser_limit = cs_subset_regex(NeoMutt->sub, "browser_limit");
  struct Buffer *buf = buf_pool_get();
  buf_strcpy(buf, c_browser_limit ? c_browser_limit->pattern : NULL);
  if (mw_get_field(_("Limit: "), buf, MUTT_COMP_NONE, HC_OTHER, NULL, NULL) != 0)
  {
    buf_pool_release(&buf);
    return FR_NO_ACTION;
  }

  buf_fix_dptr(buf);

  priv->state.is_mailbox_list = false;
  /* assume that the user wants to see everything */
  if (buf_is_empty(buf))
    buf_strcpy(buf, ".");

  struct Buffer *errmsg = buf_pool_get();
  int rc = cs_subset_str_string_set(NeoMutt->sub, "browser_limit", buf_string(buf), errmsg);
  buf_pool_release(&buf);
  if (CSR_RESULT(rc) != CSR_SUCCESS)
  {
    if (!buf_is_empty(errmsg))
    {
      mutt_error("%s", buf_string(errmsg));
      buf_pool_release(&errmsg);
    }
    return FR_ERROR;
  }
  buf_pool_release(&errmsg);

  destroy_state(&priv->state);
  if (priv->state.imap_browse)
  {
    init_state(&priv->state);
    priv->state.imap_browse = true;
    imap_browse(buf_string(&mod_data->last_dir), &priv->state);
    browser_sort(&priv->state);
    init_menu(&priv->state, priv->menu, priv->mailbox, priv->sbar);
  }
  else if (examine_directory(priv->mailbox, priv->menu, &priv->state,
                             buf_string(&mod_data->last_dir), NULL) == 0)
  {
    init_menu(&priv->state, priv->menu, priv->mailbox, priv->sbar);
  }
  else
  {
    mutt_error(_("Error scanning directory"));
    priv->done = true;
    return FR_ERROR;
  }
  priv->kill_prefix = false;
  if (ARRAY_EMPTY(&priv->state.entry))
  {
    mutt_error(_("No files match the browser limit"));
    return FR_ERROR;
  }
  return FR_SUCCESS;
}

/**
 * op_quit - Save changes and exit this dialog - Implements ::browser_function_t - @ingroup browser_function_api
 */
static int op_quit(struct BrowserPrivateData *priv, const struct KeyEvent *event)
{
  struct BrowserModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_BROWSER);
  if (priv->multiple)
  {
    char **tfiles = NULL;

    if (priv->menu->tag_prefix && (priv->menu->num_tagged != 0))
    {
      *priv->numfiles = priv->menu->num_tagged;
      tfiles = mutt_mem_calloc_T(*priv->numfiles, char *);
      size_t j = 0;
      struct FolderFile *ff = NULL;
      ARRAY_FOREACH(ff, &priv->state.entry)
      {
        if (ff->tagged)
        {
          struct Buffer *buf = buf_pool_get();
          buf_concat_path(buf, buf_string(&mod_data->last_dir), ff->name);
          expand_path(buf, false);
          tfiles[j++] = buf_strdup(buf);
          buf_pool_release(&buf);
        }
      }
      *priv->files = tfiles;
    }
    else if (!buf_is_empty(priv->file)) /* no tagged entries. return selected entry */
    {
      *priv->numfiles = 1;
      tfiles = mutt_mem_calloc_T(*priv->numfiles, char *);
      expand_path(priv->file, false);
      tfiles[0] = buf_strdup(priv->file);
      *priv->files = tfiles;
    }
  }

  priv->done = true;
  return FR_DONE;
}

/**
 * op_jump - Jump to an index number - Implements ::browser_function_t - @ingroup browser_function_api
 */
static int op_jump(struct BrowserPrivateData *priv, const struct KeyEvent *event)
{
  int num = event->count;

  if (num == 0)
    return FR_NO_ACTION;

  struct Menu *menu = priv->menu;

  if ((num < 1) || (num > menu->max))
  {
    mutt_warning(_("Invalid message number"));
    return FR_ERROR;
  }

  menu_set_index(menu, num - 1); // Num is 1-based
  return FR_SUCCESS;
}

/**
 * op_generic_select_entry - Select the current entry - Implements ::browser_function_t - @ingroup browser_function_api
 *
 * This function handles:
 * - OP_BRO_GOTO_SELECTED_DIRECTORY
 * - OP_GSL_ACTIVATE_ENTRY
 */
static int op_generic_select_entry(struct BrowserPrivateData *priv, const struct KeyEvent *event)
{
  if (event->count > 0)
    return op_jump(priv, event);

  struct BrowserModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_BROWSER);
  if (ARRAY_EMPTY(&priv->state.entry))
  {
    mutt_warning(_("No files match the browser limit"));
    return FR_ERROR;
  }

  const int op = event->op;
  int index = menu_get_index(priv->menu);
  struct FolderFile *ff = ARRAY_GET(&priv->state.entry, index);
  if ((priv->menu->tag_prefix) && (op == OP_GSL_ACTIVATE_ENTRY))
  {
    // Do nothing
  }
  else if (S_ISDIR(ff->mode) ||
           (S_ISLNK(ff->mode) && link_is_dir(buf_string(&mod_data->last_dir), ff->name)) ||
           ff->inferiors)
  {
    /* make sure this isn't a MH or maildir mailbox */
    struct Buffer *buf = buf_pool_get();
    if (priv->state.is_mailbox_list)
    {
      buf_strcpy(buf, ff->name);
      expand_path(buf, false);
    }
    else if (priv->state.imap_browse)
    {
      buf_strcpy(buf, ff->name);
    }
    else
    {
      buf_concat_path(buf, buf_string(&mod_data->last_dir), ff->name);
    }

    enum MailboxType type = mx_path_probe(buf_string(buf));
    buf_pool_release(&buf);

    if ((op == OP_BRO_GOTO_SELECTED_DIRECTORY) ||
        (type == MUTT_MAILBOX_ERROR) || (type == MUTT_UNKNOWN) || ff->inferiors)
    {
      /* save the old directory */
      buf_copy(priv->old_last_dir, &mod_data->last_dir);

      if (mutt_str_equal(ff->name, ".."))
      {
        size_t lastdirlen = buf_len(&mod_data->last_dir);
        if ((lastdirlen > 1) &&
            mutt_str_equal("..", buf_string(&mod_data->last_dir) + lastdirlen - 2))
        {
          buf_addstr(&mod_data->last_dir, "/..");
        }
        else
        {
          char *p = NULL;
          if (lastdirlen > 1)
            p = strrchr(mod_data->last_dir.data + 1, '/');

          if (p)
          {
            *p = '\0';
            buf_fix_dptr(&mod_data->last_dir);
          }
          else
          {
            if (buf_string(&mod_data->last_dir)[0] == '/')
              buf_strcpy(&mod_data->last_dir, "/");
            else
              buf_addstr(&mod_data->last_dir, "/..");
          }
        }
      }
      else if (priv->state.is_mailbox_list)
      {
        buf_strcpy(&mod_data->last_dir, ff->name);
        expand_path(&mod_data->last_dir, false);
      }
      else if (priv->state.imap_browse)
      {
        buf_strcpy(&mod_data->last_dir, ff->name);
        /* tack on delimiter here */

        /* special case "" needs no delimiter */
        struct Url *url = url_parse(ff->name);
        if (url && url->path && (ff->delim != '\0'))
        {
          buf_addch(&mod_data->last_dir, ff->delim);
        }
        url_free(&url);
      }
      else
      {
        struct Buffer *tmp = buf_pool_get();
        buf_concat_path(tmp, buf_string(&mod_data->last_dir), ff->name);
        buf_copy(&mod_data->last_dir, tmp);
        buf_pool_release(&tmp);
      }

      destroy_state(&priv->state);
      if (priv->kill_prefix)
      {
        buf_reset(priv->prefix);
        priv->kill_prefix = false;
      }
      priv->state.is_mailbox_list = false;
      if (priv->state.imap_browse)
      {
        init_state(&priv->state);
        priv->state.imap_browse = true;
        imap_browse(buf_string(&mod_data->last_dir), &priv->state);
        browser_sort(&priv->state);
      }
      else
      {
        if (examine_directory(priv->mailbox, priv->menu, &priv->state,
                              buf_string(&mod_data->last_dir),
                              buf_string(priv->prefix)) == -1)
        {
          /* try to restore the old values */
          buf_copy(&mod_data->last_dir, priv->old_last_dir);
          if (examine_directory(priv->mailbox, priv->menu, &priv->state,
                                buf_string(&mod_data->last_dir),
                                buf_string(priv->prefix)) == -1)
          {
            buf_strcpy(&mod_data->last_dir, NeoMutt->home_dir);
            priv->done = true;
            return FR_DONE;
          }
        }
        /* resolve paths navigated from GUI */
        if (mutt_path_realpath(&mod_data->last_dir) == 0)
          return FR_ERROR;
      }

      browser_highlight_default(&priv->state, priv->menu);
      init_menu(&priv->state, priv->menu, priv->mailbox, priv->sbar);
      priv->goto_swapper[0] = '\0';
      return FR_SUCCESS;
    }
  }
  else if (op == OP_BRO_GOTO_SELECTED_DIRECTORY)
  {
    mutt_error(_("%s is not a directory"), ARRAY_GET(&priv->state.entry, index)->name);
    return FR_ERROR;
  }

  if (priv->state.is_mailbox_list || OptNews)
  {
    buf_strcpy(priv->file, ff->name);
    expand_path(priv->file, false);
  }
  else if (priv->state.imap_browse)
  {
    buf_strcpy(priv->file, ff->name);
  }
  else
  {
    buf_concat_path(priv->file, buf_string(&mod_data->last_dir), ff->name);
  }

  return op_quit(priv, event);
}

/**
 * op_reload_active - Load list of all newsgroups from NNTP server - Implements ::browser_function_t - @ingroup browser_function_api
 */
static int op_reload_active(struct BrowserPrivateData *priv, const struct KeyEvent *event)
{
  struct NntpModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_NNTP);
  if (!OptNews)
    return FR_NOT_IMPL;

  struct NntpAccountData *adata = mod_data->current_news_srv;

  if (nntp_newsrc_parse(adata) < 0)
    return FR_ERROR;

  for (size_t i = 0; i < adata->groups_num; i++)
  {
    struct NntpMboxData *mdata = adata->groups_list[i];
    if (mdata)
      mdata->deleted = true;
  }
  nntp_active_fetch(adata, true);
  nntp_newsrc_update(adata);
  nntp_newsrc_close(adata);

  destroy_state(&priv->state);
  if (priv->state.is_mailbox_list)
  {
    examine_mailboxes(priv->mailbox, priv->menu, &priv->state);
  }
  else
  {
    if (examine_directory(priv->mailbox, priv->menu, &priv->state, NULL, NULL) == -1)
      return FR_ERROR;
  }
  init_menu(&priv->state, priv->menu, priv->mailbox, priv->sbar);
  return FR_SUCCESS;
}

/**
 * op_show_mailboxes - List mailboxes with new mail - Implements ::browser_function_t - @ingroup browser_function_api
 */
static int op_show_mailboxes(struct BrowserPrivateData *priv, const struct KeyEvent *event)
{
  mutt_mailbox_list();
  return FR_SUCCESS;
}

/**
 * op_rename_mailbox - Rename the current mailbox (IMAP only) - Implements ::browser_function_t - @ingroup browser_function_api
 */
static int op_rename_mailbox(struct BrowserPrivateData *priv, const struct KeyEvent *event)
{
  struct BrowserModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_BROWSER);
  if (ARRAY_EMPTY(&priv->state.entry))
    return FR_ERROR;

  int index = menu_get_index(priv->menu);
  struct FolderFile *ff = ARRAY_GET(&priv->state.entry, index);
  if (!ff->imap)
  {
    mutt_error(_("Rename is only supported for IMAP mailboxes"));
    return FR_ERROR;
  }

  if (imap_mailbox_rename(ff->name) < 0)
    return FR_ERROR;

  destroy_state(&priv->state);
  init_state(&priv->state);
  priv->state.imap_browse = true;
  imap_browse(buf_string(&mod_data->last_dir), &priv->state);
  browser_sort(&priv->state);
  browser_highlight_default(&priv->state, priv->menu);
  init_menu(&priv->state, priv->menu, priv->mailbox, priv->sbar);

  return FR_SUCCESS;
}

/**
 * op_sort_entries - Sort messages - Implements ::browser_function_t - @ingroup browser_function_api
 *
 * This function handles:
 * - OP_GVW_SORT_ENTRIES
 * - OP_GVW_SORT_ENTRIES_REVERSE
 */
static int op_sort_entries(struct BrowserPrivateData *priv, const struct KeyEvent *event)
{
  bool resort = true;
  int sort = -1;
  const int op = event->op;
  int reverse = (op == OP_GVW_SORT_ENTRIES_REVERSE);

  switch (mw_multi_choice((reverse) ?
                              /* L10N: The highlighted letters must match the "Sort" options */
                              _("Reverse sort by (d)ate, (a)lpha, si(z)e, d(e)scription, (c)ount, ne(w) count, or do(n)'t sort?") :
                              /* L10N: The highlighted letters must match the "Reverse Sort" options */
                              _("Sort by (d)ate, (a)lpha, si(z)e, d(e)scription, (c)ount, ne(w) count, or do(n)'t sort?"),
                          /* L10N: These must match the highlighted letters from "Sort" and "Reverse Sort" */
                          _("dazecwn")))
  {
    case -1: /* abort */
      resort = false;
      break;

    case 1: /* (d)ate */
      sort = BROWSER_SORT_DATE;
      break;

    case 2: /* (a)lpha */
      sort = BROWSER_SORT_ALPHA;
      break;

    case 3: /* si(z)e */
      sort = BROWSER_SORT_SIZE;
      break;

    case 4: /* d(e)scription */
      sort = BROWSER_SORT_DESC;
      break;

    case 5: /* (c)ount */
      sort = BROWSER_SORT_COUNT;
      break;

    case 6: /* ne(w) count */
      sort = BROWSER_SORT_NEW;
      break;

    case 7: /* do(n)'t sort */
      sort = BROWSER_SORT_UNSORTED;
      break;

    default:
      resort = false;
      break;
  }

  if (!resort)
    return FR_NO_ACTION;

  sort |= reverse ? SORT_REVERSE : 0;
  cs_subset_str_native_set(NeoMutt->sub, "browser_sort", sort, NULL);
  browser_sort(&priv->state);
  browser_highlight_default(&priv->state, priv->menu);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  return FR_SUCCESS;
}

/**
 * op_subscribe_pattern - Subscribe to newsgroups matching a pattern - Implements ::browser_function_t - @ingroup browser_function_api
 *
 * This function handles:
 * - OP_BRO_SUBSCRIBE_PATTERN
 * - OP_BRO_UNSUBSCRIBE_PATTERN
 */
static int op_subscribe_pattern(struct BrowserPrivateData *priv, const struct KeyEvent *event)
{
  struct NntpModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_NNTP);
  if (!OptNews)
    return FR_NOT_IMPL;

  struct NntpAccountData *adata = mod_data->current_news_srv;
  regex_t rx = { 0 };
  int index = menu_get_index(priv->menu);

  char tmp2[256] = { 0 };

  const int op = event->op;
  struct Buffer *buf = buf_pool_get();
  if (op == OP_BRO_SUBSCRIBE_PATTERN)
    snprintf(tmp2, sizeof(tmp2), _("Subscribe pattern: "));
  else
    snprintf(tmp2, sizeof(tmp2), _("Unsubscribe pattern: "));
  /* buf comes from the buffer pool, so defaults to size 1024 */
  if ((mw_get_field(tmp2, buf, MUTT_COMP_NONE, HC_PATTERN, &CompletePatternOps, NULL) != 0) ||
      buf_is_empty(buf))
  {
    buf_pool_release(&buf);
    return FR_NO_ACTION;
  }

  int err = REG_COMP(&rx, buf->data, REG_NOSUB);
  if (err != 0)
  {
    regerror(err, &rx, buf->data, buf->dsize);
    regfree(&rx);
    mutt_error("%s", buf_string(buf));
    buf_pool_release(&buf);
    return FR_ERROR;
  }
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  index = 0;
  buf_pool_release(&buf);

  int rc = nntp_newsrc_parse(adata);
  if (rc < 0)
    return FR_ERROR;

  struct FolderFile *ff = NULL;
  ARRAY_FOREACH_FROM(ff, &priv->state.entry, index)
  {
    if (regexec(&rx, ff->name, 0, NULL, 0) == 0)
    {
      if (op == OP_BRO_SUBSCRIBE_PATTERN)
        mutt_newsgroup_subscribe(adata, ff->name);
      else
        mutt_newsgroup_unsubscribe(adata, ff->name);
    }
  }

  if (op == OP_BRO_SUBSCRIBE_PATTERN)
  {
    for (size_t j = 0; j < adata->groups_num; j++)
    {
      struct NntpMboxData *mdata = adata->groups_list[j];
      if (mdata && mdata->group && !mdata->subscribed)
      {
        if (regexec(&rx, mdata->group, 0, NULL, 0) == 0)
        {
          mutt_newsgroup_subscribe(adata, mdata->group);
          browser_add_folder(priv->menu, &priv->state, mdata->group, NULL, NULL, NULL, mdata);
        }
      }
    }
    init_menu(&priv->state, priv->menu, priv->mailbox, priv->sbar);
  }
  if (rc > 0)
    menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  nntp_newsrc_update(adata);
  nntp_clear_cache(adata);
  nntp_newsrc_close(adata);
  regfree(&rx);
  return FR_SUCCESS;
}

/**
 * op_toggle_mailboxes - Toggle whether to browse mailboxes or all files - Implements ::browser_function_t - @ingroup browser_function_api
 *
 * This function handles:
 * - OP_BRO_GOTO_FOLDER
 * - OP_BRO_TOGGLE_MAILBOXES
 * - OP_GGL_CHECK_STATS
 */
static int op_toggle_mailboxes(struct BrowserPrivateData *priv, const struct KeyEvent *event)
{
  struct BrowserModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_BROWSER);
  if (priv->state.is_mailbox_list)
  {
    priv->last_selected_mailbox = menu_get_index(priv->menu);
  }

  const int op = event->op;
  if (op == OP_BRO_TOGGLE_MAILBOXES)
  {
    priv->state.is_mailbox_list = !priv->state.is_mailbox_list;
  }

  if (op == OP_BRO_GOTO_FOLDER)
  {
    /* When in mailboxes or news mode, disable this feature */
    if (priv->state.is_mailbox_list || OptNews)
      return FR_NO_ACTION;

    const char *const c_folder = cs_subset_string(NeoMutt->sub, "folder");
    if (c_folder)
    {
      mutt_debug(LL_DEBUG3, "= hit! Folder: %s, LastDir: %s\n", c_folder,
                 buf_string(&mod_data->last_dir));
      if (priv->goto_swapper[0] == '\0')
      {
        if (!mutt_str_equal(buf_string(&mod_data->last_dir), c_folder))
        {
          if (imap_path_probe(c_folder, NULL) != MUTT_IMAP)
          {
            struct stat st = { 0 };

            if ((stat(c_folder, &st) != 0) || !S_ISDIR(st.st_mode))
            {
              mutt_warning(_("$folder directory does not exist: %s"), c_folder);
              return FR_ERROR;
            }
          }

          /* Stores into goto_swapper LastDir, and swaps to `$folder` */
          mutt_str_copy(priv->goto_swapper, buf_string(&mod_data->last_dir),
                        sizeof(priv->goto_swapper));
          buf_copy(&mod_data->last_dir_backup, &mod_data->last_dir);
          buf_strcpy(&mod_data->last_dir, c_folder);
        }
      }
      else
      {
        buf_copy(&mod_data->last_dir_backup, &mod_data->last_dir);
        buf_strcpy(&mod_data->last_dir, priv->goto_swapper);
        priv->goto_swapper[0] = '\0';
      }
    }
  }
  destroy_state(&priv->state);
  buf_reset(priv->prefix);
  priv->kill_prefix = false;

  if (priv->state.is_mailbox_list)
  {
    examine_mailboxes(priv->mailbox, priv->menu, &priv->state);
  }
  else if (imap_path_probe(buf_string(&mod_data->last_dir), NULL) == MUTT_IMAP)
  {
    init_state(&priv->state);
    priv->state.imap_browse = true;
    imap_browse(buf_string(&mod_data->last_dir), &priv->state);
    browser_sort(&priv->state);
  }
  else if (examine_directory(priv->mailbox, priv->menu, &priv->state,
                             buf_string(&mod_data->last_dir),
                             buf_string(priv->prefix)) == -1)
  {
    priv->done = true;
    return FR_ERROR;
  }
  init_menu(&priv->state, priv->menu, priv->mailbox, priv->sbar);
  if (priv->state.is_mailbox_list)
    menu_set_index(priv->menu, priv->last_selected_mailbox);
  return FR_ERROR;
}

// -----------------------------------------------------------------------------

/**
 * BrowserFunctions - All the NeoMutt functions that the Browser supports
 */
static const struct BrowserFunction BrowserFunctions[] = {
  // clang-format off
  { OP_BRO_CREATE_MAILBOX,             op_create_mailbox },
  { OP_BRO_DELETE_MAILBOX,             op_delete_mailbox },
  { OP_BRO_DISPLAY_FILE,               op_display_file },
  { OP_BRO_ENTER_NEW_FILENAME,         op_enter_new_filename },
  { OP_BRO_GOTO_DIRECTORY,             op_change_directory },
  { OP_BRO_GOTO_FOLDER,                op_toggle_mailboxes },
  { OP_BRO_GOTO_HOME,                  op_change_directory },
  { OP_BRO_GOTO_PARENT,                op_change_directory },
  { OP_BRO_GOTO_ROOT,                  op_change_directory },
  { OP_BRO_GOTO_SELECTED_DIRECTORY,    op_generic_select_entry },
  { OP_BRO_NNTP_MARK_NEWSGROUP_READ,   op_nntp_mark_newsgroup_read },
  { OP_BRO_NNTP_MARK_NEWSGROUP_UNREAD, op_nntp_mark_newsgroup_read },
  { OP_BRO_RELOAD_ACTIVE,              op_reload_active },
  { OP_BRO_RENAME_MAILBOX,             op_rename_mailbox },
  { OP_BRO_SHOW_FULL_PATH,             op_show_full_path },
  { OP_BRO_SUBSCRIBE,                  op_browser_subscribe },
  { OP_BRO_SUBSCRIBE_PATTERN,          op_subscribe_pattern },
  { OP_BRO_TOGGLE_MAILBOXES,           op_toggle_mailboxes },
  { OP_BRO_TOGGLE_SUBSCRIBED,          op_browser_toggle_lsub },
  { OP_BRO_UNSUBSCRIBE,                op_browser_subscribe },
  { OP_BRO_UNSUBSCRIBE_PATTERN,        op_subscribe_pattern },
  { OP_GDL_EXIT,                       op_quit },
  { OP_GDL_QUIT,                       op_quit },
  { OP_GGL_CHECK_STATS,                op_toggle_mailboxes },
  { OP_GSL_ACTIVATE_ENTRY,             op_generic_select_entry },
  { OP_GVW_LIMIT_ENTRIES,              op_browser_limit },
  { OP_GVW_SORT_ENTRIES,               op_sort_entries },
  { OP_GVW_SORT_ENTRIES_REVERSE,       op_sort_entries },
  { OP_IND_SHOW_MAILBOXES,             op_show_mailboxes },
  { 0, NULL },
  // clang-format on
};

/**
 * browser_function_dispatcher - Perform a Browser function - Implements ::function_dispatcher_t - @ingroup dispatcher_api
 */
int browser_function_dispatcher(struct MuttWindow *win, const struct KeyEvent *event)
{
  // The Dispatcher may be called on any Window in the Dialog
  struct MuttWindow *dlg = dialog_find(win);
  if (!dlg || !dlg->wdata)
    return FR_ERROR;

  struct Menu *menu = dlg->wdata;
  struct BrowserPrivateData *priv = menu->mdata;
  if (!priv)
    return FR_ERROR;

  int rc = FR_UNKNOWN;
  for (size_t i = 0; BrowserFunctions[i].op != OP_NULL; i++)
  {
    const struct BrowserFunction *fn = &BrowserFunctions[i];
    if (fn->op == event->op)
    {
      rc = fn->function(priv, event);
      break;
    }
  }

  return rc;
}
