/**
 * @file
 * Attachment functions
 *
 * @authors
 * Copyright (C) 2022-2026 Richard Russon <rich@flatcap.org>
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
 * @page attach_functions Attachment functions
 *
 * Attachment functions
 */

#include "config.h"
#include <stdbool.h>
#include <stdio.h>
#include "mutt/lib.h"
#include "config/lib.h"
#include "email/lib.h"
#include "core/lib.h"
#include "gui/lib.h"
#include "functions.h"
#include "key/lib.h"
#include "menu/lib.h"
#include "ncrypt/lib.h"
#include "question/lib.h"
#include "send/lib.h"
#include "attach.h"
#include "module_data.h"
#include "mutt_attach.h"
#include "private_data.h"
#include "recvattach.h"
#include "recvcmd.h"

/// Error message for unavailable functions in attach mode
static const char *Function_not_permitted_in_attach_message_mode = N_(
    "Function not permitted in attach-message mode");

// clang-format off
/**
 * OpAttach - Functions for the Attach Menu
 */
static const struct MenuFuncOp OpAttach[] = { /* map: attach */
  { "delete-attachment",             OP_ATT_DELETE_ATTACHMENT },
  { "display-attachment-default",    OP_ATS_DISPLAY_ATTACHMENT_DEFAULT },
  { "display-attachment-mailcap",    OP_ATS_DISPLAY_ATTACHMENT_MAILCAP },
  { "display-attachment-pager",      OP_ATS_DISPLAY_ATTACHMENT_PAGER },
  { "display-attachment-text",       OP_ATS_DISPLAY_ATTACHMENT_TEXT },
  { "edit-content-type",             OP_ATS_EDIT_CONTENT_TYPE },
  { "save-attachment",               OP_ATS_SAVE_ATTACHMENT },
  { "undelete-attachment",           OP_ATT_UNDELETE_ATTACHMENT },

  { "display-message-headers",       OP_IND_DISPLAY_MESSAGE_HEADERS },

  { "bounce-message",                OP_INM_BOUNCE_MESSAGE },
  { "check-traditional-pgp",         OP_INM_TEST_FOR_INLINE_PGP },
  { "compose-to-sender",             OP_INM_COMPOSE_TO_SENDER },
  { "extract-keys",                  OP_INM_EXTRACT_KEYS },
  { "forward-message",               OP_INM_FORWARD_MESSAGE },
  { "list-reply",                    OP_INM_REPLY_TO_LIST },
  { "nntp-followup-message",         OP_INM_NNTP_FOLLOWUP_MESSAGE },
  { "nntp-forward-to-group",         OP_INM_NNTP_FORWARD_TO_GROUP },
  { "reply-to-all",                  OP_INM_REPLY_TO_ALL },
  { "reply-to-group-chat",           OP_INM_REPLY_TO_GROUP_CHAT },
  { "reply-to-sender",               OP_INM_REPLY_TO_SENDER },
  { "resend-message",                OP_INM_RESEND_MESSAGE },

  { "list-subscribe",                OP_LIS_LIST_SUBSCRIBE },
  { "list-unsubscribe",              OP_LIS_LIST_UNSUBSCRIBE },

  // Deprecated
  { "collapse-parts",                OP_GTR_TOGGLE_TREE,                MFF_DEPRECATED },
  { "delete-entry",                  OP_ATT_DELETE_ATTACHMENT,          MFF_DEPRECATED },
  { "display-toggle-weed",           OP_IND_DISPLAY_MESSAGE_HEADERS,    MFF_DEPRECATED },
  { "edit-type",                     OP_ATS_EDIT_CONTENT_TYPE,          MFF_DEPRECATED },
  { "followup-message",              OP_INM_NNTP_FOLLOWUP_MESSAGE,      MFF_DEPRECATED },
  { "forward-to-group",              OP_INM_NNTP_FORWARD_TO_GROUP,      MFF_DEPRECATED },
  { "group-chat-reply",              OP_INM_REPLY_TO_GROUP_CHAT,        MFF_DEPRECATED },
  { "group-reply",                   OP_INM_REPLY_TO_ALL,               MFF_DEPRECATED },
  { "pipe-message",                  OP_GEN_PIPE_ENTRY,                 MFF_DEPRECATED },
  { "reply",                         OP_INM_REPLY_TO_SENDER,            MFF_DEPRECATED },
  { "save-entry",                    OP_ATS_SAVE_ATTACHMENT,            MFF_DEPRECATED },
  { "undelete-entry",                OP_ATT_UNDELETE_ATTACHMENT,        MFF_DEPRECATED },
  { "view-attach",                   OP_ATS_DISPLAY_ATTACHMENT_DEFAULT, MFF_DEPRECATED },
  { "view-mailcap",                  OP_ATS_DISPLAY_ATTACHMENT_MAILCAP, MFF_DEPRECATED },
  { "view-pager",                    OP_ATS_DISPLAY_ATTACHMENT_PAGER,   MFF_DEPRECATED },
  { "view-text",                     OP_ATS_DISPLAY_ATTACHMENT_TEXT,    MFF_DEPRECATED },
  { NULL, 0 },
};

/**
 * AttachDefaultBindings - Key bindings for the Attachment Menu
 */
static const struct MenuOpSeq AttachDefaultBindings[] = { /* map: attach */
  { OP_ATT_DELETE_ATTACHMENT,              "d" },
  { OP_ATS_DISPLAY_ATTACHMENT_DEFAULT,     "<KeypadEnter>" },
  { OP_ATS_DISPLAY_ATTACHMENT_DEFAULT,     "\n" },             // <Enter>
  { OP_ATS_DISPLAY_ATTACHMENT_DEFAULT,     "\r" },             // <Return>
  { OP_ATS_DISPLAY_ATTACHMENT_MAILCAP,     "m" },
  { OP_ATS_DISPLAY_ATTACHMENT_TEXT,        "T" },
  { OP_ATS_EDIT_CONTENT_TYPE,              "\005" },           // <Ctrl-E>
  { OP_ATS_SAVE_ATTACHMENT,                "s" },
  { OP_ATT_UNDELETE_ATTACHMENT,            "u" },
  { OP_GEN_PIPE_ENTRY,                     "|" },
  { OP_GEN_PRINT_ENTRY,                    "p" },
  { OP_GGL_FORGET_PASSPHRASE,              "\006" },           // <Ctrl-F>
  { OP_GTR_TOGGLE_TREE,                    "v" },
  { OP_IND_DISPLAY_MESSAGE_HEADERS,        "h" },
  { OP_INM_BOUNCE_MESSAGE,                 "b" },
  { OP_INM_EXTRACT_KEYS,                   "\013" },           // <Ctrl-K>
  { OP_INM_FORWARD_MESSAGE,                "f" },
  { OP_INM_REPLY_TO_ALL,                   "g" },
  { OP_INM_REPLY_TO_LIST,                  "L" },
  { OP_INM_REPLY_TO_SENDER,                "r" },
  { OP_INM_RESEND_MESSAGE,                 "\033e" },          // <Alt-e>
  { OP_INM_TEST_FOR_INLINE_PGP,            "\033P" },          // <Alt-P>
  { 0, NULL },
};
// clang-format on

/**
 * attach_init_keys - Initialise the Attach Keybindings - Implements ::init_keys_api
 */
void attach_init_keys(struct NeoMutt *n, struct SubMenu *sm_generic)
{
  struct AttachModuleData *mod_data = neomutt_get_module_data(n, MODULE_ID_ATTACH);
  ASSERT(mod_data);

  struct MenuDefinition *md = NULL;
  struct SubMenu *sm = NULL;

  sm = km_register_submenu(OpAttach);
  md = km_register_menu(MENU_ATTACH, "attach");
  km_menu_add_submenu(md, sm);
  km_menu_add_submenu(md, sm_generic);
  km_menu_add_bindings(md, AttachDefaultBindings);

  mod_data->menu_attach = md;
}

/**
 * attach_collapse - Close the tree of the current attachment
 * @param actx Attachment context
 * @param menu Menu listing Attachments
 * @param sub  Config subset
 */
static void attach_collapse(struct AttachCtx *actx, struct Menu *menu, struct ConfigSubset *sub)
{
  int rindex;
  int curlevel;

  struct AttachPtr *cur_att = current_attachment(actx, menu);
  cur_att->collapsed = !cur_att->collapsed;
  /* When expanding, expand all the children too */
  if (cur_att->collapsed)
    return;

  curlevel = cur_att->level;
  const int index = menu_get_index(menu);
  rindex = actx->v2r[index] + 1;

  const bool c_digest_collapse = cs_subset_bool(sub, "digest_collapse");
  while ((rindex < actx->idxlen) && (actx->idx[rindex]->level > curlevel))
  {
    if (c_digest_collapse && (actx->idx[rindex]->body->type == TYPE_MULTIPART) &&
        mutt_istr_equal(actx->idx[rindex]->body->subtype, "digest"))
    {
      actx->idx[rindex]->collapsed = true;
    }
    else
    {
      actx->idx[rindex]->collapsed = false;
    }
    rindex++;
  }
}

/**
 * check_attach - Check if in attach-message mode
 * @param priv Private Attach data
 * @retval true Mailbox is readonly
 */
static bool check_attach(struct AttachPrivateData *priv)
{
  if (priv->attach_msg)
  {
    mutt_flushinp();
    mutt_error("%s", _(Function_not_permitted_in_attach_message_mode));
    return true;
  }

  return false;
}

/**
 * check_readonly - Check if the Mailbox is readonly
 * @param m Mailbox
 * @retval true Mailbox is readonly
 */
static bool check_readonly(struct Mailbox *m)
{
  if (!m || m->readonly)
  {
    mutt_flushinp();
    mutt_error(_("Mailbox is read-only"));
    return true;
  }

  return false;
}

/**
 * recvattach_extract_pgp_keys - Extract PGP keys from attachments
 * @param aa Selected attachments
 */
static void recvattach_extract_pgp_keys(struct AttachPtrArray *aa)
{
  struct AttachPtr **app = NULL;
  ARRAY_FOREACH(app, aa)
  {
    crypt_pgp_extract_key_from_attachment((*app)->fp, (*app)->body);
  }
}

/**
 * recvattach_pgp_check_traditional - Is the Attachment inline PGP?
 * @param aa Selected attachments
 * @retval 1 Any selected Attachment is inline PGP
 */
static int recvattach_pgp_check_traditional(struct AttachPtrArray *aa)
{
  int rc = 0;

  struct AttachPtr **app = NULL;
  ARRAY_FOREACH(app, aa)
  {
    rc = rc || crypt_pgp_check_traditional((*app)->fp, (*app)->body, true);
  }

  return rc;
}

// -----------------------------------------------------------------------------

/**
 * op_toggle_attachment_tree - toggle display of subparts - Implements ::attach_function_t - @ingroup attach_function_api
 */
static int op_toggle_attachment_tree(struct AttachFunctionData *fdata,
                                     const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  struct AttachPtr *cur_att = current_attachment(priv->actx, priv->menu);
  if (!cur_att->body->parts)
  {
    mutt_error(_("There are no subparts to show"));
    return FR_ERROR;
  }
  attach_collapse(priv->actx, priv->menu, fdata->n->sub);
  mutt_update_recvattach_menu(priv->actx, priv->menu, false);
  return FR_SUCCESS;
}

/**
 * attach_apply_set_deleted - Apply the deleted flag to a working set of attachments
 * @param[in]  actx        Attachment context
 * @param[in]  apa         Working set of AttachPtr pointers
 * @param[in]  deleted     true to mark as deleted, false to undelete
 * @param[out] num_changed Number of attachments actually changed
 * @param[out] num_blocked Number of attachments rejected (non-multipart)
 *
 * Only attachments with a multipart parent may be deleted directly.
 * Other selected attachments are skipped and counted in @a num_blocked,
 * unless a selected ancestor covers them.
 */
void attach_apply_set_deleted(struct AttachCtx *actx, struct AttachPtrArray *apa,
                              bool deleted, int *num_changed, int *num_blocked)
{
  int changed = 0;
  int blocked = 0;

  if (apa)
  {
    struct AttachPtr **app = NULL;
    ARRAY_FOREACH(app, apa)
    {
      struct AttachPtr *ap = *app;
      if (!ap || !ap->body)
        continue;

      if (deleted && (ap->parent_type != TYPE_MULTIPART))
      {
        bool covered = false;
        const struct AttachPtr *parent = ap->parent;
        for (; parent && !covered; parent = parent->parent)
        {
          struct AttachPtr **selected = NULL;
          ARRAY_FOREACH(selected, apa)
          {
            if ((*selected == parent) && (parent->parent_type == TYPE_MULTIPART))
            {
              covered = true;
              break;
            }
          }
        }
        if (!covered)
          blocked++;
        continue;
      }

      ap->body->deleted = deleted;
      for (int i = 0; actx && (i < actx->idxlen); i++)
      {
        struct AttachPtr *child = actx->idx[i];
        for (const struct AttachPtr *parent = child->parent; parent;
             parent = parent->parent)
        {
          if (parent == ap)
          {
            child->body->deleted = deleted;
            break;
          }
        }
      }
      changed++;
    }
  }

  if (num_changed)
    *num_changed = changed;
  if (num_blocked)
    *num_blocked = blocked;
}

/**
 * attach_resolve_index - Find the next visible attachment after a selection
 * @param actx     Attachment context
 * @param apa      Selected attachments
 * @param index    Current visible index
 * @param count    Number of visible entries selected
 * @param deleting True when deleting, false when undeleting
 * @retval num Next index, or the current index if there is no next entry
 */
int attach_resolve_index(struct AttachCtx *actx, struct AttachPtrArray *apa,
                         int index, int count, bool deleting)
{
  int n = (count > 1) ? count : 1;
  if (n > (actx->vcount - index))
    n = actx->vcount - index;

  int next = index + n;
  while (next < actx->vcount)
  {
    bool covered = false;
    const struct AttachPtr *ap = actx->idx[actx->v2r[next]];
    for (const struct AttachPtr *parent = ap->parent; parent && !covered;
         parent = parent->parent)
    {
      struct AttachPtr **selected = NULL;
      ARRAY_FOREACH(selected, apa)
      {
        if ((*selected == parent) && (!deleting || (parent->parent_type == TYPE_MULTIPART)))
        {
          covered = true;
          break;
        }
      }
    }
    if (!covered)
      break;
    next++;
  }

  return (next < actx->vcount) ? next : index;
}

/**
 * op_delete_attachment - delete the current entry - Implements ::attach_function_t - @ingroup attach_function_api
 *
 * Supports repeat-count: `5<delete-entry>` deletes the current entry and the
 * next 4 (only multipart attachments can be deleted; non-multipart entries in
 * the working set are silently skipped). Overruns are silently capped at the
 * end of the list.
 */
static int op_delete_attachment(struct AttachFunctionData *fdata, const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  if (check_readonly(priv->mailbox))
    return FR_ERROR;

  if (priv->mailbox->type == MUTT_POP)
  {
    mutt_flushinp();
    mutt_error(_("Can't delete attachment from POP server"));
    return FR_ERROR;
  }

  if (priv->mailbox->type == MUTT_NNTP)
  {
    mutt_flushinp();
    mutt_error(_("Can't delete attachment from news server"));
    return FR_ERROR;
  }

  if ((WithCrypto != 0) && (priv->actx->email->security & SEC_ENCRYPT))
  {
    mutt_message(_("Deletion of attachments from encrypted messages is unsupported"));
    return FR_ERROR;
  }
  if ((WithCrypto != 0) && (priv->actx->email->security & (SEC_SIGN | SEC_PARTSIGN)))
  {
    mutt_message(_("Deletion of attachments from signed messages may invalidate the signature"));
  }

  struct AttachPtrArray aa = ARRAY_HEAD_INITIALIZER;
  if (aa_add_selection(&aa, priv->actx, priv->menu, priv->menu->tag_prefix,
                       event->count) < 0)
  {
    ARRAY_FREE(&aa);
    return FR_ERROR;
  }

  if (ARRAY_EMPTY(&aa))
  {
    ARRAY_FREE(&aa);
    return FR_NO_ACTION;
  }

  int changed = 0;
  int blocked = 0;
  attach_apply_set_deleted(priv->actx, &aa, true, &changed, &blocked);

  if (blocked > 0)
    mutt_message(_("Only deletion of multipart attachments is supported"));

  if (changed == 0)
  {
    ARRAY_FREE(&aa);
    return blocked ? FR_ERROR : FR_NO_ACTION;
  }

  if (!priv->menu->tag_prefix)
  {
    const bool c_resolve = cs_subset_bool(fdata->n->sub, "resolve");
    if (c_resolve)
    {
      const int index = menu_get_index(priv->menu);
      const int next = attach_resolve_index(priv->actx, &aa, index, event->count, true);
      if (next != index)
        menu_set_index(priv->menu, next);
    }
  }
  ARRAY_FREE(&aa);
  // Descendants may also gain a deletion marker.
  menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);

  return FR_SUCCESS;
}

/**
 * op_edit_content_type - edit attachment content type - Implements ::attach_function_t - @ingroup attach_function_api
 */
static int op_edit_content_type(struct AttachFunctionData *fdata, const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  recvattach_edit_content_type(priv->actx, priv->menu, priv->actx->email);
  menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
  return FR_SUCCESS;
}

/**
 * op_pipe_attachment - pipe message/attachment to a shell command - Implements ::attach_function_t - @ingroup attach_function_api
 */
static int op_pipe_attachment(struct AttachFunctionData *fdata, const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  struct AttachPtrArray aa = ARRAY_HEAD_INITIALIZER;
  aa_add_selection(&aa, priv->actx, priv->menu, priv->menu->tag_prefix, event->count);
  mutt_pipe_attachment_list(&aa, false);
  ARRAY_FREE(&aa);
  return FR_SUCCESS;
}

/**
 * op_print_attachment - print the current entry - Implements ::attach_function_t - @ingroup attach_function_api
 */
static int op_print_attachment(struct AttachFunctionData *fdata, const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  struct AttachPtrArray aa = ARRAY_HEAD_INITIALIZER;
  aa_add_selection(&aa, priv->actx, priv->menu, priv->menu->tag_prefix, event->count);
  mutt_print_attachment_list(&aa);
  ARRAY_FREE(&aa);
  return FR_SUCCESS;
}

/**
 * op_save_attachment - save message/attachment to a mailbox/file - Implements ::attach_function_t - @ingroup attach_function_api
 */
static int op_save_attachment(struct AttachFunctionData *fdata, const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  struct AttachPtrArray aa = ARRAY_HEAD_INITIALIZER;
  aa_add_selection(&aa, priv->actx, priv->menu, priv->menu->tag_prefix, event->count);
  mutt_save_attachment_list(&aa, priv->actx->email, priv->menu);

  const bool c_resolve = cs_subset_bool(fdata->n->sub, "resolve");
  const int index = menu_get_index(priv->menu) + 1;
  if ((ARRAY_SIZE(&aa) == 1) && c_resolve && (index < priv->menu->max))
    menu_set_index(priv->menu, index);
  ARRAY_FREE(&aa);
  return FR_SUCCESS;
}

/**
 * op_undelete_attachment - undelete the current entry - Implements ::attach_function_t - @ingroup attach_function_api
 *
 * Supports repeat-count: `5<undelete-entry>` undeletes the current entry and
 * the next 4. Overruns are silently capped at the end of the list.
 */
static int op_undelete_attachment(struct AttachFunctionData *fdata, const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  if (check_readonly(priv->mailbox))
    return FR_ERROR;

  struct AttachPtrArray aa = ARRAY_HEAD_INITIALIZER;
  if (aa_add_selection(&aa, priv->actx, priv->menu, priv->menu->tag_prefix,
                       event->count) < 0)
  {
    ARRAY_FREE(&aa);
    return FR_ERROR;
  }

  if (ARRAY_EMPTY(&aa))
  {
    ARRAY_FREE(&aa);
    return FR_NO_ACTION;
  }

  attach_apply_set_deleted(priv->actx, &aa, false, NULL, NULL);

  if (!priv->menu->tag_prefix)
  {
    const bool c_resolve = cs_subset_bool(fdata->n->sub, "resolve");
    if (c_resolve)
    {
      const int index = menu_get_index(priv->menu);
      const int next = attach_resolve_index(priv->actx, &aa, index, event->count, false);
      if (next != index)
        menu_set_index(priv->menu, next);
    }
  }
  ARRAY_FREE(&aa);
  // Descendants may also lose a deletion marker.
  menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);

  return FR_SUCCESS;
}

/**
 * op_display_attachment_default - view attachment using mailcap entry if necessary - Implements ::attach_function_t - @ingroup attach_function_api
 *
 * This function handles:
 * - OP_ATS_DISPLAY_ATTACHMENT_DEFAULT
 * - OP_IND_DISPLAY_MESSAGE_HEADERS
 */
static int op_display_attachment_default(struct AttachFunctionData *fdata,
                                         const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  priv->op = mutt_attach_display_loop(priv->sub, priv->menu, event->op,
                                      priv->actx->email, priv->actx, true);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);

  return FR_CONTINUE;
}

/**
 * op_display_attachment_mailcap - force viewing of attachment using mailcap - Implements ::attach_function_t - @ingroup attach_function_api
 */
static int op_display_attachment_mailcap(struct AttachFunctionData *fdata,
                                         const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  struct AttachPtr *cur_att = current_attachment(priv->actx, priv->menu);
  mutt_view_attachment(cur_att->fp, cur_att->body, MUTT_VA_MAILCAP,
                       priv->actx->email, priv->actx, priv->menu->win);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  return FR_SUCCESS;
}

/**
 * op_display_attachment_pager - view attachment in pager using copiousoutput mailcap - Implements ::attach_function_t - @ingroup attach_function_api
 */
static int op_display_attachment_pager(struct AttachFunctionData *fdata,
                                       const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  struct AttachPtr *cur_att = current_attachment(priv->actx, priv->menu);
  mutt_view_attachment(cur_att->fp, cur_att->body, MUTT_VA_PAGER,
                       priv->actx->email, priv->actx, priv->menu->win);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  return FR_SUCCESS;
}

/**
 * op_display_attachment_text - view attachment as text - Implements ::attach_function_t - @ingroup attach_function_api
 */
static int op_display_attachment_text(struct AttachFunctionData *fdata,
                                      const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  struct AttachPtr *cur_att = current_attachment(priv->actx, priv->menu);
  mutt_view_attachment(cur_att->fp, cur_att->body, MUTT_VA_AS_TEXT,
                       priv->actx->email, priv->actx, priv->menu->win);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  return FR_SUCCESS;
}

/**
 * op_bounce_message - remail a message to another user - Implements ::attach_function_t - @ingroup attach_function_api
 */
static int op_bounce_message(struct AttachFunctionData *fdata, const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  if (check_attach(priv))
    return FR_ERROR;
  struct AttachPtrArray aa = ARRAY_HEAD_INITIALIZER;
  aa_add_selection(&aa, priv->actx, priv->menu, priv->menu->tag_prefix, event->count);
  attach_bounce_message(&aa, priv->mailbox);
  ARRAY_FREE(&aa);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  return FR_SUCCESS;
}

/**
 * op_test_for_inline_pgp - check for classic PGP - Implements ::attach_function_t - @ingroup attach_function_api
 */
static int op_test_for_inline_pgp(struct AttachFunctionData *fdata, const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  struct AttachPtrArray aa = ARRAY_HEAD_INITIALIZER;
  aa_add_selection(&aa, priv->actx, priv->menu, priv->menu->tag_prefix, event->count);
  if (((WithCrypto & APPLICATION_PGP) != 0) && recvattach_pgp_check_traditional(&aa))
  {
    priv->actx->email->security = crypt_query(NULL);
    menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  }
  ARRAY_FREE(&aa);
  return FR_SUCCESS;
}

/**
 * op_compose_to_sender - compose new message to the current message sender - Implements ::attach_function_t - @ingroup attach_function_api
 */
static int op_compose_to_sender(struct AttachFunctionData *fdata, const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  if (check_attach(priv))
    return FR_ERROR;
  struct AttachPtrArray aa = ARRAY_HEAD_INITIALIZER;
  aa_add_selection(&aa, priv->actx, priv->menu, priv->menu->tag_prefix, event->count);
  mutt_attach_mail_sender(&aa);
  ARRAY_FREE(&aa);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  return FR_SUCCESS;
}

/**
 * op_quit - Save changes and exit this dialog - Implements ::attach_function_t - @ingroup attach_function_api
 *
 * This function handles:
 * - OP_GDL_EXIT
 * - OP_GDL_QUIT
 */
static int op_quit(struct AttachFunctionData *fdata, const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  priv->actx->email->attach_del = false;
  for (int i = 0; i < priv->actx->idxlen; i++)
  {
    if (priv->actx->idx[i]->body && priv->actx->idx[i]->body->deleted)
    {
      priv->actx->email->attach_del = true;
      break;
    }
  }
  if (priv->actx->email->attach_del)
    priv->actx->email->changed = true;

  mutt_actx_free(&priv->actx);
  return FR_DONE;
}

/**
 * op_extract_keys - extract supported public keys - Implements ::attach_function_t - @ingroup attach_function_api
 */
static int op_extract_keys(struct AttachFunctionData *fdata, const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  if (!(WithCrypto & APPLICATION_PGP))
    return FR_NO_ACTION;

  struct AttachPtrArray aa = ARRAY_HEAD_INITIALIZER;
  aa_add_selection(&aa, priv->actx, priv->menu, priv->menu->tag_prefix, event->count);
  recvattach_extract_pgp_keys(&aa);
  ARRAY_FREE(&aa);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);

  return FR_SUCCESS;
}

/**
 * op_forward_message - forward a message with comments - Implements ::attach_function_t - @ingroup attach_function_api
 */
static int op_forward_message(struct AttachFunctionData *fdata, const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  if (check_attach(priv))
    return FR_ERROR;
  struct AttachPtrArray aa = ARRAY_HEAD_INITIALIZER;
  aa_add_selection(&aa, priv->actx, priv->menu, priv->menu->tag_prefix, event->count);
  mutt_attach_forward(&aa, priv->actx->email, priv->actx, SEND_NONE);
  ARRAY_FREE(&aa);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  return FR_SUCCESS;
}

/**
 * op_list_subscribe - subscribe to a mailing list - Implements ::attach_function_t - @ingroup attach_function_api
 */
static int op_list_subscribe(struct AttachFunctionData *fdata, const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  if (check_attach(priv))
    return FR_ERROR;

  return mutt_send_list_subscribe(priv->mailbox, priv->actx->email) ? FR_SUCCESS : FR_ERROR;
}

/**
 * op_list_unsubscribe - unsubscribe from a mailing list - Implements ::attach_function_t - @ingroup attach_function_api
 */
static int op_list_unsubscribe(struct AttachFunctionData *fdata, const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  if (check_attach(priv))
    return FR_ERROR;

  return mutt_send_list_unsubscribe(priv->mailbox, priv->actx->email) ? FR_SUCCESS : FR_ERROR;
}

/**
 * op_reply_to - reply to a message - Implements ::attach_function_t - @ingroup attach_function_api
 *
 * This function handles:
 * - OP_INM_REPLY_TO_GROUP_CHAT
 * - OP_INM_REPLY_TO_ALL
 * - OP_INM_REPLY_TO_LIST
 * - OP_INM_REPLY_TO_SENDER
 */
static int op_reply_to(struct AttachFunctionData *fdata, const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  if (check_attach(priv))
    return FR_ERROR;

  const int op = event->op;
  SendFlags flags = SEND_REPLY;
  if (op == OP_INM_REPLY_TO_ALL)
    flags |= SEND_GROUP_REPLY;
  else if (op == OP_INM_REPLY_TO_GROUP_CHAT)
    flags |= SEND_GROUP_CHAT_REPLY;
  else if (op == OP_INM_REPLY_TO_LIST)
    flags |= SEND_LIST_REPLY;

  struct AttachPtrArray aa = ARRAY_HEAD_INITIALIZER;
  aa_add_selection(&aa, priv->actx, priv->menu, priv->menu->tag_prefix, event->count);
  mutt_attach_reply(&aa, priv->mailbox, priv->actx->email, priv->actx, flags);
  ARRAY_FREE(&aa);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  return FR_SUCCESS;
}

/**
 * op_resend_message - use the current message as a template for a new one - Implements ::attach_function_t - @ingroup attach_function_api
 */
static int op_resend_message(struct AttachFunctionData *fdata, const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  if (check_attach(priv))
    return FR_ERROR;
  struct AttachPtrArray aa = ARRAY_HEAD_INITIALIZER;
  aa_add_selection(&aa, priv->actx, priv->menu, priv->menu->tag_prefix, event->count);
  mutt_attach_resend(&aa, priv->mailbox);
  ARRAY_FREE(&aa);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  return FR_SUCCESS;
}

// -----------------------------------------------------------------------------

/**
 * op_nntp_followup_message - followup to newsgroup - Implements ::attach_function_t - @ingroup attach_function_api
 */
static int op_nntp_followup_message(struct AttachFunctionData *fdata,
                                    const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  if (check_attach(priv))
    return FR_ERROR;

  struct AttachPtr *cur_att = current_attachment(priv->actx, priv->menu);
  if (!cur_att->body->email || !cur_att->body->email->env)
  {
    mutt_error(_("You may only followup to message/rfc822 parts"));
    return FR_ERROR;
  }
  if (!cur_att->body->email->env->followup_to ||
      !mutt_istr_equal(cur_att->body->email->env->followup_to, "poster") ||
      (query_quadoption(_("Reply by mail as poster prefers?"), fdata->n->sub,
                        "followup_to_poster") != MUTT_YES))
  {
    struct AttachPtrArray aa = ARRAY_HEAD_INITIALIZER;
    aa_add_selection(&aa, priv->actx, priv->menu, priv->menu->tag_prefix, event->count);
    mutt_attach_reply(&aa, priv->mailbox, priv->actx->email, priv->actx, SEND_NEWS | SEND_REPLY);
    ARRAY_FREE(&aa);
    menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
    return FR_SUCCESS;
  }

  return op_reply_to(fdata, event);
}

/**
 * op_nntp_forward_to_group - forward to newsgroup - Implements ::attach_function_t - @ingroup attach_function_api
 */
static int op_nntp_forward_to_group(struct AttachFunctionData *fdata,
                                    const struct KeyEvent *event)
{
  struct AttachPrivateData *priv = fdata->priv;
  if (check_attach(priv))
    return FR_ERROR;
  struct AttachPtrArray aa = ARRAY_HEAD_INITIALIZER;
  aa_add_selection(&aa, priv->actx, priv->menu, priv->menu->tag_prefix, event->count);
  mutt_attach_forward(&aa, priv->actx->email, priv->actx, SEND_NEWS);
  ARRAY_FREE(&aa);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  return FR_SUCCESS;
}

// -----------------------------------------------------------------------------

/**
 * AttachFunctions - All the NeoMutt functions that the Attach supports
 */
static const struct AttachFunction AttachFunctions[] = {
  // clang-format off
  { OP_ATT_DELETE_ATTACHMENT,          op_delete_attachment },
  { OP_ATS_DISPLAY_ATTACHMENT_DEFAULT, op_display_attachment_default },
  { OP_ATS_DISPLAY_ATTACHMENT_MAILCAP, op_display_attachment_mailcap },
  { OP_ATS_DISPLAY_ATTACHMENT_PAGER,   op_display_attachment_pager },
  { OP_ATS_DISPLAY_ATTACHMENT_TEXT,    op_display_attachment_text },
  { OP_ATS_EDIT_CONTENT_TYPE,          op_edit_content_type },
  { OP_ATS_SAVE_ATTACHMENT,            op_save_attachment },
  { OP_ATT_UNDELETE_ATTACHMENT,        op_undelete_attachment },
  { OP_GDL_EXIT,                       op_quit },
  { OP_GDL_QUIT,                       op_quit },
  { OP_GEN_PIPE_ENTRY,                 op_pipe_attachment },
  { OP_GEN_PRINT_ENTRY,                op_print_attachment },
  { OP_GTR_TOGGLE_TREE,                op_toggle_attachment_tree },
  { OP_IND_DISPLAY_MESSAGE_HEADERS,    op_display_attachment_default },
  { OP_INM_BOUNCE_MESSAGE,             op_bounce_message },
  { OP_INM_COMPOSE_TO_SENDER,          op_compose_to_sender },
  { OP_INM_EXTRACT_KEYS,               op_extract_keys },
  { OP_INM_FORWARD_MESSAGE,            op_forward_message },
  { OP_INM_NNTP_FOLLOWUP_MESSAGE,      op_nntp_followup_message },
  { OP_INM_NNTP_FORWARD_TO_GROUP,      op_nntp_forward_to_group },
  { OP_INM_REPLY_TO_ALL,               op_reply_to },
  { OP_INM_REPLY_TO_GROUP_CHAT,        op_reply_to },
  { OP_INM_REPLY_TO_LIST,              op_reply_to },
  { OP_INM_REPLY_TO_SENDER,            op_reply_to },
  { OP_INM_RESEND_MESSAGE,             op_resend_message },
  { OP_INM_TEST_FOR_INLINE_PGP,        op_test_for_inline_pgp },
  { OP_LIS_LIST_SUBSCRIBE,             op_list_subscribe },
  { OP_LIS_LIST_UNSUBSCRIBE,           op_list_unsubscribe },
  { 0, NULL },
  // clang-format on
};

/**
 * attach_function_dispatcher - Perform a Attach function - Implements ::function_dispatcher_t - @ingroup dispatcher_api
 */
int attach_function_dispatcher(struct MuttWindow *win, const struct KeyEvent *event)
{
  // The Dispatcher may be called on any Window in the Dialog
  struct MuttWindow *dlg = dialog_find(win);
  if (!event || !dlg || !dlg->wdata)
  {
    dispatcher_flush_on_error(FR_ERROR);
    return FR_ERROR;
  }

  struct Menu *menu = dlg->wdata;
  struct AttachPrivateData *priv = menu->mdata;
  if (!priv)
  {
    dispatcher_flush_on_error(FR_ERROR);
    return FR_ERROR;
  }

  const int op = event->op;

  struct AttachFunctionData fdata = {
    .n = NeoMutt,
    .priv = priv,
  };

  int rc = FR_UNKNOWN;
  for (size_t i = 0; AttachFunctions[i].op != OP_NULL; i++)
  {
    const struct AttachFunction *fn = &AttachFunctions[i];
    if (fn->op == op)
    {
      rc = fn->function(&fdata, event);
      break;
    }
  }

  dispatcher_flush_on_error(rc);
  return rc;
}
