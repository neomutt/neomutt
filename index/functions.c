/**
 * @file
 * Index functions
 *
 * @authors
 * Copyright (C) 2021-2025 Pietro Cerutti <gahr@gahr.ch>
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
 * @page index_functions Index functions
 *
 * Index functions
 */

#include "config.h"
#include <limits.h>
#include <stdbool.h>
#include <stdio.h>
#include "mutt/lib.h"
#include "config/lib.h"
#include "email/lib.h"
#include "core/lib.h"
#include "alias/lib.h"
#include "gui/lib.h"
#include "mutt.h"
#include "functions.h"
#include "lib.h"
#include "attach/lib.h"
#include "browser/lib.h"
#include "editor/lib.h"
#include "history/lib.h"
#include "hooks/lib.h"
#include "imap/lib.h"
#include "key/lib.h"
#include "menu/lib.h"
#include "mlist/lib.h"
#include "ncrypt/lib.h"
#include "nntp/lib.h"
#include "pager/lib.h"
#include "pattern/lib.h"
#include "pop/lib.h"
#include "progress/lib.h"
#include "question/lib.h"
#include "send/lib.h"
#include "sidebar/lib.h"
#include "external.h"
#include "globals.h"
#include "module_data.h"
#include "mutt_mailbox.h"
#include "muttlib.h"
#include "mx.h"
#include "nntp/mdata.h"
#include "nntp/module_data.h"
#include "private_data.h"
#include "shared_data.h"
#ifdef USE_AUTOCRYPT
#include "autocrypt/lib.h"
#endif
#ifdef USE_NOTMUCH
#include "notmuch/lib.h"
#endif
#ifdef ENABLE_NLS
#include <libintl.h>
#endif

static int op_jump(struct IndexFunctionData *fdata, const struct KeyEvent *event);

// clang-format off
/**
 * OpIndex - Functions for the Index Menu
 */
static const struct MenuFuncOp OpIndex[] = { /* map: index */
  // Index
  { "break-thread",                        OP_IND_BREAK_THREAD },
  { "browse-mailboxes",                    OP_IND_BROWSE_MAILBOXES },
  { "browse-mailboxes-readonly",           OP_IND_BROWSE_MAILBOXES_READONLY },
  { "change-folder",                       OP_IND_CHANGE_MAILBOX },
  { "change-folder-readonly",              OP_IND_CHANGE_MAILBOX_READONLY },
  { "change-newsgroup",                    OP_IND_CHANGE_NEWSGROUP },
  { "change-newsgroup-readonly",           OP_IND_CHANGE_NEWSGROUP_READONLY },
  { "compose-message",                     OP_IND_COMPOSE_MESSAGE },
  { "copy-message",                        OP_IND_COPY_MESSAGE },
  { "copy-message-decoded",                OP_IND_COPY_MESSAGE_DECODED },
  { "copy-message-decrypted",              OP_IND_COPY_MESSAGE_DECRYPTED },
  { "create-alias",                        OP_IND_CREATE_ALIAS },
  { "create-message-hotkey",               OP_IND_CREATE_MESSAGE_HOTKEY },
  { "delete-message",                      OP_IND_DELETE_MESSAGE },
  { "delete-pattern",                      OP_IND_DELETE_PATTERN },
  { "delete-subthread",                    OP_IND_DELETE_SUBTHREAD },
  { "delete-thread",                       OP_IND_DELETE_THREAD },
  { "display-message",                     OP_IND_DISPLAY_MESSAGE },
  { "display-message-headers",             OP_IND_DISPLAY_MESSAGE_HEADERS },
  { "edit-raw-message",                    OP_IND_EDIT_RAW_MESSAGE },
  { "edit-raw-message-readonly",           OP_IND_EDIT_RAW_MESSAGE_READONLY },
  { "edit-tags",                           OP_IND_EDIT_TAGS },
  { "edit-tags-then-hide",                 OP_IND_EDIT_TAGS_THEN_HIDE },
  { "edit-x-label",                        OP_IND_EDIT_X_LABEL },
  { "hide-message",                        OP_IND_HIDE_MESSAGE },
  { "imap-fetch-mail",                     OP_IND_IMAP_FETCH_MAIL },
  { "imap-logout-all",                     OP_IND_IMAP_LOGOUT_ALL },
  { "limit-thread",                        OP_IND_LIMIT_THREAD },
  { "link-threads",                        OP_IND_LINK_THREADS },
  { "mark-subthread-read",                 OP_IND_MARK_SUBTHREAD_READ },
  { "mark-thread-read",                    OP_IND_MARK_THREAD_READ },
  { "move-message",                        OP_IND_MOVE_MESSAGE },
  { "move-message-decoded",                OP_IND_MOVE_MESSAGE_DECODED },
  { "move-message-decrypted",              OP_IND_MOVE_MESSAGE_DECRYPTED },
  { "nntp-get-children",                   OP_IND_NNTP_GET_CHILDREN },
  { "nntp-get-message",                    OP_IND_NNTP_GET_MESSAGE },
  { "nntp-get-parent",                     OP_IND_NNTP_GET_PARENT },
  { "nntp-post-message",                   OP_IND_NNTP_POST_MESSAGE },
  { "nntp-reconstruct-thread",             OP_IND_NNTP_RECONSTRUCT_THREAD },
  { "pop-fetch-mail",                      OP_IND_POP_FETCH_MAIL },
  { "purge-message",                       OP_IND_PURGE_MESSAGE },
  { "purge-pattern",                       OP_IND_PURGE_PATTERN },
  { "purge-subthread",                     OP_IND_PURGE_SUBTHREAD },
  { "purge-thread",                        OP_IND_PURGE_THREAD },
  { "recall-draft-message",                OP_IND_RECALL_DRAFT_MESSAGE },
  { "select-next-new-entry",               OP_IND_SELECT_NEXT_NEW_ENTRY },
  { "select-next-new-or-unread-entry",     OP_IND_SELECT_NEXT_NEW_OR_UNREAD_ENTRY },
  { "select-next-undeleted-entry",         OP_IND_SELECT_NEXT_UNDELETED_ENTRY },
  { "select-next-unread-entry",            OP_IND_SELECT_NEXT_UNREAD_ENTRY },
  { "select-next-unread-mailbox",          OP_IND_SELECT_NEXT_UNREAD_MAILBOX },
  { "select-previous-new-entry",           OP_IND_SELECT_PREVIOUS_NEW_ENTRY },
  { "select-previous-new-or-unread-entry", OP_IND_SELECT_PREVIOUS_NEW_OR_UNREAD_ENTRY },
  { "select-previous-undeleted-entry",     OP_IND_SELECT_PREVIOUS_UNDELETED_ENTRY },
  { "select-previous-unread-entry",        OP_IND_SELECT_PREVIOUS_UNREAD_ENTRY },
  { "select-previous-unread-mailbox",      OP_IND_SELECT_PREVIOUS_UNREAD_MAILBOX },
  { "send-pgp-key",                        OP_IND_SEND_PGP_KEY },
  { "set-flag",                            OP_IND_SET_FLAG },
  { "show-mailboxes",                      OP_IND_SHOW_MAILBOXES },
  { "show-sender-address",                 OP_IND_SHOW_SENDER_ADDRESS },
  { "sync-mailbox",                        OP_IND_SYNC_MAILBOX },
  { "toggle-important-flag",               OP_IND_TOGGLE_IMPORTANT_FLAG },
  { "toggle-mailbox-readonly",             OP_IND_TOGGLE_MAILBOX_READONLY },
  { "toggle-new-flag",                     OP_IND_TOGGLE_NEW_FLAG },
  { "toggle-read-messages",                OP_IND_TOGGLE_READ_MESSAGES },
  { "undelete-message",                    OP_IND_UNDELETE_MESSAGE },
  { "undelete-pattern",                    OP_IND_UNDELETE_PATTERN },
  { "undelete-subthread",                  OP_IND_UNDELETE_SUBTHREAD },
  { "undelete-thread",                     OP_IND_UNDELETE_THREAD },
  { "unset-flag",                          OP_IND_UNSET_FLAG },
  { "view-address-query",                  OP_IND_VIEW_ADDRESS_QUERY },
  { "view-aliases",                        OP_IND_VIEW_ALIASES },
  { "view-attachments",                    OP_IND_VIEW_ATTACHMENTS },
#ifdef USE_AUTOCRYPT
  { "view-autocrypt-accounts",             OP_IND_VIEW_AUTOCRYPT_ACCOUNTS },
#endif
  { "view-list-actions",                   OP_IND_VIEW_LIST_ACTIONS },

  // Index Mail
  { "bounce-message",                      OP_INM_BOUNCE_MESSAGE },
  { "check-traditional-pgp",               OP_INM_TEST_FOR_INLINE_PGP },
  { "compose-to-sender",                   OP_INM_COMPOSE_TO_SENDER },
  { "extract-keys",                        OP_INM_EXTRACT_KEYS },
  { "forward-message",                     OP_INM_FORWARD_MESSAGE },
  { "list-reply",                          OP_INM_REPLY_TO_LIST },
  { "nntp-followup-message",               OP_INM_NNTP_FOLLOWUP_MESSAGE },
  { "nntp-forward-to-group",               OP_INM_NNTP_FORWARD_TO_GROUP },
  { "reply-to-all",                        OP_INM_REPLY_TO_ALL },
  { "reply-to-group-chat",                 OP_INM_REPLY_TO_GROUP_CHAT },
  { "reply-to-sender",                     OP_INM_REPLY_TO_SENDER },
  { "resend-message",                      OP_INM_RESEND_MESSAGE },

  // Index Notmuch
#ifdef USE_NOTMUCH
  { "fetch-entire-thread",                 OP_INN_FETCH_ENTIRE_THREAD },
  { "vfolder-create-from-query",           OP_INN_VFOLDER_CREATE_FROM_QUERY },
  { "vfolder-create-from-query-readonly",  OP_INN_VFOLDER_CREATE_FROM_QUERY_READONLY },
  { "vfolder-reset-window",                OP_INN_VFOLDER_RESET_WINDOW },
  { "vfolder-shift-window-back",           OP_INN_VFOLDER_SHIFT_WINDOW_BACK },
  { "vfolder-shift-window-forward",        OP_INN_VFOLDER_SHIFT_WINDOW_FORWARD },
#endif

  // Misc
  { "edit-content-type",                   OP_ATS_EDIT_CONTENT_TYPE },
  { "list-subscribe",                      OP_LIS_LIST_SUBSCRIBE },
  { "list-unsubscribe",                    OP_LIS_LIST_UNSUBSCRIBE },
  { "nntp-mark-newsgroup-read",            OP_BRO_NNTP_MARK_NEWSGROUP_READ },

  // Deprecated
  { "alias-dialog",                        OP_IND_VIEW_ALIASES,                        MFF_DEPRECATED },
  { "autocrypt-acct-menu",                 OP_IND_VIEW_AUTOCRYPT_ACCOUNTS,             MFF_DEPRECATED },
  { "buffy-list",                          OP_IND_SHOW_MAILBOXES,                      MFF_DEPRECATED },
  { "catchup",                             OP_BRO_NNTP_MARK_NEWSGROUP_READ,            MFF_DEPRECATED },
  { "clear-flag",                          OP_IND_UNSET_FLAG,                          MFF_DEPRECATED },
  { "close-all-threads",                   OP_GTR_FOLD_ALL_TREES,                      MFF_DEPRECATED },
  { "close-thread",                        OP_GTR_FOLD_TREE,                           MFF_DEPRECATED },
  { "collapse-all",                        OP_GTR_TOGGLE_ALL_TREES,                    MFF_DEPRECATED },
  { "collapse-thread",                     OP_GTR_TOGGLE_TREE,                         MFF_DEPRECATED },
  { "decode-copy",                         OP_IND_COPY_MESSAGE_DECODED,                MFF_DEPRECATED },
  { "decode-save",                         OP_IND_MOVE_MESSAGE_DECODED,                MFF_DEPRECATED },
  { "decrypt-copy",                        OP_IND_COPY_MESSAGE_DECRYPTED,              MFF_DEPRECATED },
  { "decrypt-save",                        OP_IND_MOVE_MESSAGE_DECRYPTED,              MFF_DEPRECATED },
  { "display-address",                     OP_IND_SHOW_SENDER_ADDRESS,                 MFF_DEPRECATED },
  { "display-toggle-weed",                 OP_IND_DISPLAY_MESSAGE_HEADERS,             MFF_DEPRECATED },
  { "edit",                                OP_IND_EDIT_RAW_MESSAGE,                    MFF_DEPRECATED },
  { "edit-label",                          OP_IND_EDIT_X_LABEL,                        MFF_DEPRECATED },
  { "edit-or-view-raw-message",            OP_IND_EDIT_RAW_MESSAGE,                    MFF_DEPRECATED },
  { "edit-type",                           OP_ATS_EDIT_CONTENT_TYPE,                   MFF_DEPRECATED },
  { "fetch-mail",                          OP_IND_POP_FETCH_MAIL,                      MFF_DEPRECATED },
  { "flag-message",                        OP_IND_TOGGLE_IMPORTANT_FLAG,               MFF_DEPRECATED },
  { "followup-message",                    OP_INM_NNTP_FOLLOWUP_MESSAGE,               MFF_DEPRECATED },
  { "forward-to-group",                    OP_INM_NNTP_FORWARD_TO_GROUP,               MFF_DEPRECATED },
  { "get-children",                        OP_IND_NNTP_GET_CHILDREN,                   MFF_DEPRECATED },
  { "get-message",                         OP_IND_NNTP_GET_MESSAGE,                    MFF_DEPRECATED },
  { "get-parent",                          OP_IND_NNTP_GET_PARENT,                     MFF_DEPRECATED },
  { "group-chat-reply",                    OP_INM_REPLY_TO_GROUP_CHAT,                 MFF_DEPRECATED },
  { "group-reply",                         OP_INM_REPLY_TO_ALL,                        MFF_DEPRECATED },
  { "limit",                               OP_GVW_LIMIT_ENTRIES,                       MFF_DEPRECATED },
  { "limit-current-thread",                OP_IND_LIMIT_THREAD,                        MFF_DEPRECATED },
  { "list-action",                         OP_IND_VIEW_LIST_ACTIONS,                   MFF_DEPRECATED },
  { "mail",                                OP_IND_COMPOSE_MESSAGE,                     MFF_DEPRECATED },
  { "mail-key",                            OP_IND_SEND_PGP_KEY,                        MFF_DEPRECATED },
  { "mailbox-list",                        OP_IND_SHOW_MAILBOXES,                      MFF_DEPRECATED },
  { "mark-message",                        OP_IND_CREATE_MESSAGE_HOTKEY,               MFF_DEPRECATED },
  { "modify-labels",                       OP_IND_EDIT_TAGS,                           MFF_DEPRECATED },
  { "modify-labels-then-hide",             OP_IND_EDIT_TAGS_THEN_HIDE,                 MFF_DEPRECATED },
  { "modify-tags",                         OP_IND_EDIT_TAGS,                           MFF_DEPRECATED },
  { "modify-tags-then-hide",               OP_IND_EDIT_TAGS_THEN_HIDE,                 MFF_DEPRECATED },
  { "next-new",                            OP_IND_SELECT_NEXT_NEW_ENTRY,               MFF_DEPRECATED },
  { "next-new-then-unread",                OP_IND_SELECT_NEXT_NEW_OR_UNREAD_ENTRY,     MFF_DEPRECATED },
  { "next-subthread",                      OP_GTR_SELECT_NEXT_SUBTREE,                 MFF_DEPRECATED },
  { "next-thread",                         OP_GTR_SELECT_NEXT_TREE,                    MFF_DEPRECATED },
  { "next-undeleted",                      OP_IND_SELECT_NEXT_UNDELETED_ENTRY,         MFF_DEPRECATED },
  { "next-unread",                         OP_IND_SELECT_NEXT_UNREAD_ENTRY,            MFF_DEPRECATED },
  { "next-unread-mailbox",                 OP_IND_SELECT_NEXT_UNREAD_MAILBOX,          MFF_DEPRECATED },
  { "open-all-threads",                    OP_GTR_UNFOLD_ALL_TREES,                    MFF_DEPRECATED },
  { "open-thread",                         OP_GTR_UNFOLD_TREE,                         MFF_DEPRECATED },
  { "parent-message",                      OP_GTR_SELECT_TREE_PARENT_ENTRY,            MFF_DEPRECATED },
  { "pipe-message",                        OP_GEN_PIPE_ENTRY,                          MFF_DEPRECATED },
  { "post-message",                        OP_IND_NNTP_POST_MESSAGE,                   MFF_DEPRECATED },
  { "previous-new",                        OP_IND_SELECT_PREVIOUS_NEW_ENTRY,           MFF_DEPRECATED },
  { "previous-new-then-unread",            OP_IND_SELECT_PREVIOUS_NEW_OR_UNREAD_ENTRY, MFF_DEPRECATED },
  { "previous-subthread",                  OP_GTR_SELECT_PREVIOUS_SUBTREE,             MFF_DEPRECATED },
  { "previous-thread",                     OP_GTR_SELECT_PREVIOUS_TREE,                MFF_DEPRECATED },
  { "previous-undeleted",                  OP_IND_SELECT_PREVIOUS_UNDELETED_ENTRY,     MFF_DEPRECATED },
  { "previous-unread",                     OP_IND_SELECT_PREVIOUS_UNREAD_ENTRY,        MFF_DEPRECATED },
  { "previous-unread-mailbox",             OP_IND_SELECT_PREVIOUS_UNREAD_MAILBOX,      MFF_DEPRECATED },
  { "print-message",                       OP_GEN_PRINT_ENTRY,                         MFF_DEPRECATED },
  { "quasi-delete",                        OP_IND_HIDE_MESSAGE,                        MFF_DEPRECATED },
  { "query",                               OP_IND_VIEW_ADDRESS_QUERY,                  MFF_DEPRECATED },
  { "read-subthread",                      OP_IND_MARK_SUBTHREAD_READ,                 MFF_DEPRECATED },
  { "read-thread",                         OP_IND_MARK_THREAD_READ,                    MFF_DEPRECATED },
  { "recall-message",                      OP_IND_RECALL_DRAFT_MESSAGE,                MFF_DEPRECATED },
  { "reconstruct-thread",                  OP_IND_NNTP_RECONSTRUCT_THREAD,             MFF_DEPRECATED },
  { "reply",                               OP_INM_REPLY_TO_SENDER,                     MFF_DEPRECATED },
  { "reply-all",                           OP_INM_REPLY_TO_ALL,                        MFF_DEPRECATED },
  { "reply-group-chat",                    OP_INM_REPLY_TO_GROUP_CHAT,                 MFF_DEPRECATED },
  { "reply-sender",                        OP_INM_REPLY_TO_SENDER,                     MFF_DEPRECATED },
  { "root-message",                        OP_GTR_SELECT_TREE_ROOT_ENTRY,              MFF_DEPRECATED },
  { "save-message",                        OP_IND_MOVE_MESSAGE,                        MFF_DEPRECATED },
  { "select-previous-unread",              OP_IND_SELECT_PREVIOUS_UNREAD_ENTRY,        MFF_DEPRECATED },
  { "sort-mailbox",                        OP_GVW_SORT_ENTRIES,                        MFF_DEPRECATED },
  { "sort-reverse",                        OP_GVW_SORT_ENTRIES_REVERSE,                MFF_DEPRECATED },
  { "tag-subthread",                       OP_GTR_TOGGLE_TAG_SUBTREE,                  MFF_DEPRECATED },
  { "tag-thread",                          OP_GTR_TOGGLE_TAG_TREE,                     MFF_DEPRECATED },
  { "toggle-new",                          OP_IND_TOGGLE_NEW_FLAG,                     MFF_DEPRECATED },
  { "toggle-read",                         OP_IND_TOGGLE_READ_MESSAGES,                MFF_DEPRECATED },
  { "toggle-write",                        OP_IND_TOGGLE_MAILBOX_READONLY,             MFF_DEPRECATED },
  { "view-raw-message",                    OP_IND_EDIT_RAW_MESSAGE_READONLY,           MFF_DEPRECATED },
#ifdef USE_NOTMUCH
  { "change-vfolder",                      OP_INN_CHANGE_VFOLDER,                      MFF_DEPRECATED },
  { "entire-thread",                       OP_INN_FETCH_ENTIRE_THREAD,                 MFF_DEPRECATED },
  { "vfolder-from-query",                  OP_INN_VFOLDER_CREATE_FROM_QUERY,           MFF_DEPRECATED },
  { "vfolder-from-query-readonly",         OP_INN_VFOLDER_CREATE_FROM_QUERY_READONLY,  MFF_DEPRECATED },
  { "vfolder-window-backward",             OP_INN_VFOLDER_SHIFT_WINDOW_BACK,           MFF_DEPRECATED },
  { "vfolder-window-forward",              OP_INN_VFOLDER_SHIFT_WINDOW_FORWARD,        MFF_DEPRECATED },
  { "vfolder-window-reset",                OP_INN_VFOLDER_RESET_WINDOW,                MFF_DEPRECATED },
#endif
  { NULL, 0 },
};

/**
 * IndexDefaultBindings - Key bindings for the Index Menu
 */
static const struct MenuOpSeq IndexDefaultBindings[] = { /* map: index */
  { OP_ATS_EDIT_CONTENT_TYPE,                   "\005" },      // <Ctrl-E>
  { OP_GDL_EXIT,                                "x" },
  { OP_GDL_QUIT,                                "q" },
  { OP_GEN_PIPE_ENTRY,                          "|" },
  { OP_GEN_PRINT_ENTRY,                         "p" },
  { OP_GGL_DISPLAY_LOG,                         "M" },
  { OP_GGL_FORGET_PASSPHRASE,                   "\006" },      // <Ctrl-F>
  { OP_GSL_SELECT_NEXT_ENTRY,                   "J" },
  { OP_GSL_SELECT_PREVIOUS_ENTRY,               "K" },
  { OP_GTG_TAG_PATTERN,                         "T" },
  { OP_GTG_UNTAG_PATTERN,                       "\024" },      // <Ctrl-T>
  { OP_GTR_SELECT_NEXT_SUBTREE,                 "\033n" },     // <Alt-n>
  { OP_GTR_SELECT_NEXT_TREE,                    "\016" },      // <Ctrl-N>
  { OP_GTR_SELECT_PREVIOUS_SUBTREE,             "\033p" },     // <Alt-p>
  { OP_GTR_SELECT_PREVIOUS_TREE,                "\020" },      // <Ctrl-P>
  { OP_GTR_SELECT_TREE_PARENT_ENTRY,            "P" },
  { OP_GTR_TOGGLE_ALL_TREES,                    "\033V" },     // <Alt-V>
  { OP_GTR_TOGGLE_TAG_TREE,                     "\033t" },     // <Alt-t>
  { OP_GTR_TOGGLE_TREE,                         "\033v" },     // <Alt-v>
  { OP_GVW_LIMIT_ENTRIES,                       "l" },
  { OP_GVW_SHOW_LIMIT,                          "\033l" },     // <Alt-l>
  { OP_GVW_SORT_ENTRIES,                        "o" },
  { OP_GVW_SORT_ENTRIES_REVERSE,                "O" },
  { OP_IND_BREAK_THREAD,                        "#" },
  { OP_IND_BROWSE_MAILBOXES,                    "y" },
  { OP_IND_CHANGE_MAILBOX,                      "c" },
  { OP_IND_CHANGE_MAILBOX_READONLY,             "\033c" },     // <Alt-c>
  { OP_IND_CHANGE_NEWSGROUP,                    "i" },
  { OP_IND_CHANGE_NEWSGROUP_READONLY,           "\033i" },     // <Alt-i>
  { OP_IND_COMPOSE_MESSAGE,                     "m" },
  { OP_IND_COPY_MESSAGE,                        "C" },
  { OP_IND_COPY_MESSAGE_DECODED,                "\033C" },     // <Alt-C>
  { OP_IND_CREATE_ALIAS,                        "a" },
  { OP_IND_CREATE_MESSAGE_HOTKEY,               "~" },
  { OP_IND_DELETE_MESSAGE,                      "d" },
  { OP_IND_DELETE_PATTERN,                      "D" },
  { OP_IND_DELETE_SUBTHREAD,                    "\033d" },     // <Alt-d>
  { OP_IND_DELETE_THREAD,                       "\004" },      // <Ctrl-D>
  { OP_IND_DISPLAY_MESSAGE,                     " " },         // <Space>
  { OP_IND_DISPLAY_MESSAGE,                     "<keypadenter>" },
  { OP_IND_DISPLAY_MESSAGE,                     "\n" },        // <Enter>
  { OP_IND_DISPLAY_MESSAGE,                     "\r" },        // <Return>
  { OP_IND_DISPLAY_MESSAGE_HEADERS,             "h" },
  { OP_IND_EDIT_RAW_MESSAGE,                    "e" },
  { OP_IND_EDIT_X_LABEL,                        "Y" },
  { OP_IND_LINK_THREADS,                        "&" },
  { OP_IND_MARK_SUBTHREAD_READ,                 "\033r" },     // <Alt-r>
  { OP_IND_MARK_THREAD_READ,                    "\022" },      // <Ctrl-R>
  { OP_IND_MOVE_MESSAGE,                        "s" },
  { OP_IND_MOVE_MESSAGE_DECODED,                "\033s" },     // <Alt-s>
  { OP_IND_POP_FETCH_MAIL,                      "G" },
  { OP_IND_RECALL_DRAFT_MESSAGE,                "R" },
  { OP_IND_SELECT_NEXT_NEW_OR_UNREAD_ENTRY,     "\t" },        // <Tab>
  { OP_IND_SELECT_NEXT_UNDELETED_ENTRY,         "<down>" },
  { OP_IND_SELECT_NEXT_UNDELETED_ENTRY,         "j" },
  { OP_IND_SELECT_PREVIOUS_NEW_OR_UNREAD_ENTRY, "\033\t" },    // <Alt-Tab>
  { OP_IND_SELECT_PREVIOUS_UNDELETED_ENTRY,     "<up>" },
  { OP_IND_SELECT_PREVIOUS_UNDELETED_ENTRY,     "k" },
  { OP_IND_SEND_PGP_KEY,                        "\033k" },     // <Alt-k>
  { OP_IND_SET_FLAG,                            "w" },
  { OP_IND_SHOW_MAILBOXES,                      "." },
  { OP_IND_SHOW_SENDER_ADDRESS,                 "@" },
  { OP_IND_SYNC_MAILBOX,                        "$" },
  { OP_IND_TOGGLE_IMPORTANT_FLAG,               "F" },
  { OP_IND_TOGGLE_MAILBOX_READONLY,             "%" },
  { OP_IND_TOGGLE_NEW_FLAG,                     "N" },
  { OP_IND_UNDELETE_MESSAGE,                    "u" },
  { OP_IND_UNDELETE_PATTERN,                    "U" },
  { OP_IND_UNDELETE_SUBTHREAD,                  "\033u" },     // <Alt-u>
  { OP_IND_UNDELETE_THREAD,                     "\025" },      // <Ctrl-U>
  { OP_IND_UNSET_FLAG,                          "W" },
  { OP_IND_VIEW_ADDRESS_QUERY,                  "Q" },
  { OP_IND_VIEW_ATTACHMENTS,                    "v" },
#ifdef USE_AUTOCRYPT
  { OP_IND_VIEW_AUTOCRYPT_ACCOUNTS,             "A" },
#endif
  { OP_IND_VIEW_LIST_ACTIONS,                   "\033L" },     // <Alt-L>
  { OP_INM_BOUNCE_MESSAGE,                      "b" },
  { OP_INM_EXTRACT_KEYS,                        "\013" },      // <Ctrl-K>
  { OP_INM_FORWARD_MESSAGE,                     "f" },
  { OP_INM_REPLY_TO_ALL,                        "g" },
  { OP_INM_REPLY_TO_LIST,                       "L" },
  { OP_INM_REPLY_TO_SENDER,                     "r" },
  { OP_INM_RESEND_MESSAGE,                      "\033e" },     // <Alt-e>
  { OP_INM_TEST_FOR_INLINE_PGP,                 "\033P" },     // <Alt-P>
  { 0, NULL },
};

/**
 * enum ResolveMethod - How to advance the cursor
 */
enum ResolveMethod
{
  RESOLVE_NEXT_EMAIL,     ///< Next email, whatever its state
  RESOLVE_NEXT_UNDELETED, ///< Next undeleted email
  RESOLVE_NEXT_THREAD,    ///< Next top-level thread
  RESOLVE_NEXT_SUBTHREAD, ///< Next sibling sub-thread
};

/**
 * index_init_keys - Initialise the Index Keybindings - Implements ::init_keys_api
 */
void index_init_keys(struct NeoMutt *n, struct SubMenu *sm_generic)
{
  struct MenuDefinition *md = NULL;
  struct SubMenu *sm_index = NULL;
  struct SubMenu *sm_sidebar = sidebar_get_submenu();

  sm_index = km_register_submenu(OpIndex);
  md = km_register_menu(MENU_INDEX, "index");
  km_menu_add_submenu(md, sm_index);
  km_menu_add_submenu(md, sm_sidebar);
  km_menu_add_submenu(md, sm_generic);
  km_menu_add_bindings(md, IndexDefaultBindings);

  struct IndexModuleData *mod_data = neomutt_get_module_data(n, MODULE_ID_INDEX);
  ASSERT(mod_data);
  mod_data->md_index = md;
  mod_data->sm_index = sm_index;
}

/**
 * index_get_submenu - Get the Index SubMenu
 * @retval ptr Index SubMenu
 */
struct SubMenu *index_get_submenu(void)
{
  struct IndexModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_INDEX);
  ASSERT(mod_data);

  return mod_data->sm_index;
}

/**
 * resolve_email - Pick the next Email to advance the cursor to
 * @param priv   Private Index data
 * @param shared Shared Index data
 * @param rm     How to advance the cursor, e.g. #RESOLVE_NEXT_EMAIL
 * @param count  How many steps to advance (default 1)
 * @retval true Resolve succeeded
 */
static bool resolve_email(struct IndexPrivateData *priv, struct IndexSharedData *shared,
                          enum ResolveMethod rm, int count)
{
  if (!priv || !priv->menu || !shared || !shared->mailbox || !shared->email)
    return false;

  const bool c_resolve = cs_subset_bool(shared->sub, "resolve");
  if (!c_resolve)
    return false;

  count = MAX(count, 1);
  int index = menu_get_index(priv->menu);

  switch (rm)
  {
    case RESOLVE_NEXT_EMAIL:
      index = index + count;
      break;

    case RESOLVE_NEXT_UNDELETED:
    {
      const bool uncollapse = mutt_using_threads() && !window_is_focused(priv->win_index);
      for (int i = 0; i < count; i++)
      {
        int next = find_next_undeleted(shared->mailbox_view, index, uncollapse);
        if (next < 0)
          break;
        index = next;
      }
      break;
    }

    case RESOLVE_NEXT_THREAD:
      for (int i = 0; i < count; i++)
      {
        struct Email *e = mutt_get_virt_email(shared->mailbox, index);
        if (!e)
          break;
        int next = mutt_next_thread(e);
        if (next < 0)
          break;
        index = next;
      }
      break;

    case RESOLVE_NEXT_SUBTHREAD:
      for (int i = 0; i < count; i++)
      {
        struct Email *e = mutt_get_virt_email(shared->mailbox, index);
        if (!e)
          break;
        int next = mutt_next_subthread(e);
        if (next < 0)
          break;
        index = next;
      }
      break;
  }

  if (index < 0)
    index = 0;
  if (index >= shared->mailbox->vcount)
    index = shared->mailbox->vcount - 1;

  menu_set_index(priv->menu, index);
  return true;
}

/**
 * index_next_undeleted - Select the next undeleted Email (if possible)
 * @param win_index Index Window
 * @retval true Selection succeeded
 */
bool index_next_undeleted(struct MuttWindow *win_index)
{
  struct MuttWindow *dlg = dialog_find(win_index);
  if (!dlg)
    return false;

  struct Menu *menu = win_index->wdata;
  struct IndexSharedData *shared = dlg->wdata;
  if (!shared)
    return false;

  struct IndexPrivateData *priv = win_index->parent->wdata;
  const bool uncollapse = mutt_using_threads() && !window_is_focused(priv->win_index);

  int index = find_next_undeleted(shared->mailbox_view, menu_get_index(menu), uncollapse);
  if ((index < 0) || (index >= shared->mailbox->vcount))
  {
    // Selection failed
    notify_send(shared->notify, NT_INDEX, NT_INDEX_EMAIL, NULL);
    return false;
  }

  menu_set_index(menu, index);
  return true;
}

/**
 * ea_add_selection - Build a working set of Emails for an action
 * @param ea         Empty EmailArray to populate
 * @param mv         Current MailboxView
 * @param e          Current Email
 * @param use_tagged Use tagged emails
 * @param count      Repeat-count (0 or 1 == just the current selection)
 * @retval num Number of selected emails
 * @retval -1  Error
 */
static int ea_add_selection(struct EmailArray *ea, struct MailboxView *mv,
                            struct Email *e, bool use_tagged, int count)
{
  if (!ea)
    return -1;

  if (use_tagged)
    return ea_add_tagged(ea, mv, e, true);

  if (!mv || !mv->mailbox || !e)
    return -1;

  const int index = e->vnum;
  if ((index < 0) || (index >= mv->mailbox->vcount))
    return -1;

  int n = (count > 1) ? count : 1;
  if ((index + n) > mv->mailbox->vcount)
    n = mv->mailbox->vcount - index;

  for (int i = 0; i < n; i++)
  {
    struct Email *sel = mutt_get_virt_email(mv->mailbox, index + i);
    if (sel)
      ea_add_tagged(ea, mv, sel, false);
  }

  return ARRAY_SIZE(ea);
}

/**
 * thread_target - Get the thread/subthread target for an email
 * @param e         Email
 * @param subthread If true, use the current subthread
 * @retval ptr Thread/subthread target
 */
static struct MuttThread *thread_target(struct Email *e, bool subthread)
{
  if (!e || !e->thread)
    return NULL;

  struct MuttThread *thread = e->thread;
  if (!subthread)
  {
    while (thread->parent)
      thread = thread->parent;
  }

  return thread;
}

/**
 * ea_contains_thread_target - Does the array already include this thread target?
 * @param ea        Selected emails
 * @param e         Candidate email
 * @param subthread If true, compare subthreads instead of top-level threads
 * @retval true The target is already represented in the array
 */
static bool ea_contains_thread_target(struct EmailArray *ea, struct Email *e, bool subthread)
{
  if (!ea || !e)
    return false;

  struct MuttThread *target = thread_target(e, subthread);
  if (!target)
    return false;

  struct Email **ep = NULL;
  ARRAY_FOREACH(ep, ea)
  {
    if (thread_target(*ep, subthread) == target)
      return true;
  }

  return false;
}

/**
 * ea_add_selection_threads - Build a working set of threads/subthreads
 * @param ea         Empty EmailArray to populate
 * @param mv         Current MailboxView
 * @param e          Current Email
 * @param use_tagged Use tagged emails
 * @param subthread  If true, act on subthreads
 * @param count      Repeat-count (0 or 1 == just the current thread/subthread)
 * @retval num Number of selected threads/subthreads
 * @retval -1  Error
 */
static int ea_add_selection_threads(struct EmailArray *ea,
                                    struct MailboxView *mv, struct Email *e,
                                    bool use_tagged, bool subthread, int count)
{
  if (!ea)
    return -1;

  if (!use_tagged)
  {
    if (!mv || !mv->mailbox || !e)
      return -1;

    const int index = e->vnum;
    if ((index < 0) || (index >= mv->mailbox->vcount))
      return -1;

    const int n = (count > 1) ? count : 1;
    for (int i = index; (i < mv->mailbox->vcount) && (ARRAY_SIZE(ea) < n); i++)
    {
      struct Email *sel = mutt_get_virt_email(mv->mailbox, i);
      if (!sel || ea_contains_thread_target(ea, sel, subthread))
        continue;

      ARRAY_ADD(ea, sel);
    }
    return ARRAY_SIZE(ea);
  }

  if (!mv || !mv->mailbox || !mv->mailbox->emails)
    return -1;

  struct Mailbox *m = mv->mailbox;
  for (int i = 0; i < m->msg_count; i++)
  {
    struct Email *et = m->emails[i];
    if (!et)
      break;
    if (!message_is_tagged(et))
      continue;

    if (!ea_contains_thread_target(ea, et, subthread))
      ARRAY_ADD(ea, et);
  }

  return ARRAY_SIZE(ea);
}

// -----------------------------------------------------------------------------

/**
 * op_view_aliases - Open the aliases dialog - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_view_aliases(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  alias_dialog(shared->mailbox, shared->sub);
  return FR_SUCCESS;
}

/**
 * op_edit_content_type - Edit attachment content type - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_edit_content_type(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (!shared->email)
    return FR_NO_ACTION;
  mutt_edit_content_type(shared->email, shared->email->body, NULL);

  menu_queue_redraw(priv->menu, MENU_REDRAW_CURRENT);
  return FR_SUCCESS;
}

/**
 * op_bounce_message - Remail a message to another user - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_bounce_message(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_tagged(&ea, shared->mailbox_view, shared->email, priv->tag_prefix);
  index_bounce_message(shared->mailbox, &ea);
  ARRAY_FREE(&ea);

  return FR_SUCCESS;
}

/**
 * op_test_for_inline_pgp - Check for classic PGP - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_test_for_inline_pgp(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (!(WithCrypto & APPLICATION_PGP))
    return FR_NOT_IMPL;
  if (!shared->email)
    return FR_NO_ACTION;

  if (priv->tag_prefix || !(shared->email->security & PGP_TRADITIONAL_CHECKED))
  {
    struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
    ea_add_tagged(&ea, shared->mailbox_view, shared->email, priv->tag_prefix);
    if (mutt_check_traditional_pgp(shared->mailbox, &ea))
      menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
    ARRAY_FREE(&ea);
  }

  return FR_SUCCESS;
}

/**
 * op_compose_to_sender - Compose new message to the current message sender - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_compose_to_sender(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_tagged(&ea, shared->mailbox_view, shared->email, priv->tag_prefix);
  int rc = mutt_send_message(SEND_TO_SENDER, NULL, NULL, shared->mailbox, &ea,
                             shared->sub);
  ARRAY_FREE(&ea);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);

  return (rc == -1) ? FR_ERROR : FR_SUCCESS;
}

/**
 * op_create_alias - Create an alias from a message sender - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_create_alias(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  struct AddressList *al = NULL;
  if (shared->email && shared->email->env)
    al = mutt_get_address(shared->email->env, NULL);
  alias_create(al, shared->sub);
  menu_queue_redraw(priv->menu, MENU_REDRAW_CURRENT);

  return FR_SUCCESS;
}

/**
 * op_delete_message - Delete the current entry - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_IND_DELETE_MESSAGE
 * - OP_IND_PURGE_MESSAGE
 */
static int op_delete_message(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  /* L10N: CHECK_ACL */
  if (!check_acl(shared->mailbox, MUTT_ACL_DELETE, _("Can't delete message")))
    return FR_ERROR;

  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_selection(&ea, shared->mailbox_view, shared->email, priv->tag_prefix,
                   event->count);
  if (ARRAY_EMPTY(&ea))
  {
    ARRAY_FREE(&ea);
    return FR_NO_ACTION;
  }

  mutt_emails_set_flag(shared->mailbox, &ea, MUTT_DELETE, true);
  mutt_emails_set_flag(shared->mailbox, &ea, MUTT_PURGE, (event->op == OP_IND_PURGE_MESSAGE));
  const bool c_delete_untag = cs_subset_bool(shared->sub, "delete_untag");
  if (c_delete_untag)
    mutt_emails_set_flag(shared->mailbox, &ea, MUTT_TAG, false);
  ARRAY_FREE(&ea);

  if (priv->tag_prefix)
  {
    menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
  }
  else
  {
    resolve_email(priv, shared, RESOLVE_NEXT_UNDELETED, 1);
  }

  return FR_SUCCESS;
}

/**
 * update_thread_email - Focus a visible email in the current thread
 * @param priv  Index private data
 * @param email Current email
 */
static void update_thread_email(struct IndexPrivateData *priv, struct Email *email)
{
  if (!priv || !priv->menu || !email)
    return;

  int index = email->vnum;
  if (index < 0)
  {
    struct MuttThread *thread = thread_target(email, false);
    struct Email *e = find_virtual(thread, false);
    if (e)
      index = e->vnum;
  }

  if (index >= 0)
    menu_set_index(priv->menu, index);
}

/**
 * op_main_change_thread - Open/close/collapse a working set of threads
 * @param fdata Index function data
 * @param ea    Working set of thread roots
 * @param mode  Collapse mode to apply
 * @retval enum #FunctionRetval
 */
static int op_main_change_thread(struct IndexFunctionData *fdata,
                                 struct EmailArray *ea, enum CollapseMode mode)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (!mutt_using_threads())
  {
    mutt_warning(_("Threading is not enabled"));
    return FR_ERROR;
  }

  if (!ea || ARRAY_EMPTY(ea))
    return FR_NO_ACTION;

  bool changed = false;
  bool blocked = false;
  struct Email **ep = NULL;
  ARRAY_FOREACH(ep, ea)
  {
    struct Email *e = *ep;
    if (!e)
      continue;

    switch (mode)
    {
      case COLLAPSE_MODE_OPEN:
        if (!e->collapsed)
          continue;
        mutt_uncollapse_thread(e);
        changed = true;
        break;
      case COLLAPSE_MODE_CLOSE:
        if (e->collapsed)
          continue;
        if (!mutt_thread_can_collapse(e))
        {
          blocked = true;
          continue;
        }
        mutt_collapse_thread(e);
        changed = true;
        break;
      case COLLAPSE_MODE_TOGGLE:
        if (e->collapsed)
        {
          mutt_uncollapse_thread(e);
          changed = true;
        }
        else if (mutt_thread_can_collapse(e))
        {
          mutt_collapse_thread(e);
          changed = true;
        }
        else
        {
          blocked = true;
        }
        break;
    }
  }

  if (!changed)
  {
    if (blocked)
    {
      mutt_warning(_("Thread contains unread or flagged messages"));
      return FR_ERROR;
    }
    return FR_NO_ACTION;
  }

  mutt_set_vnum(shared->mailbox);
  update_thread_email(priv, shared->email);
  menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
  notify_send(shared->notify, NT_INDEX, NT_INDEX_EMAIL, NULL);
  return FR_SUCCESS;
}

/**
 * op_delete_thread - Delete all messages in thread - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_IND_DELETE_SUBTHREAD
 * - OP_IND_DELETE_THREAD
 * - OP_IND_PURGE_SUBTHREAD
 * - OP_IND_PURGE_THREAD
 */
static int op_delete_thread(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  /* L10N: CHECK_ACL */
  /* L10N: Due to the implementation details we do not know whether we
     delete zero, 1, 12, ... messages. So in English we use
     "messages". Your language might have other means to express this. */
  if (!check_acl(shared->mailbox, MUTT_ACL_DELETE, _("Can't delete messages")))
    return FR_ERROR;
  if (!shared->email)
    return FR_NO_ACTION;

  const int op = event->op;
  const bool subthread = ((op == OP_IND_DELETE_SUBTHREAD) || (op == OP_IND_PURGE_SUBTHREAD));
  int rc = 0;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_selection_threads(&ea, shared->mailbox_view, shared->email,
                           priv->tag_prefix, subthread, event->count);

  struct Email **ep = NULL;
  ARRAY_FOREACH(ep, &ea)
  {
    rc = mutt_thread_set_flag(shared->mailbox, *ep, MUTT_DELETE, true, subthread);
    if (rc == -1)
      break;

    if ((op == OP_IND_PURGE_THREAD) || (op == OP_IND_PURGE_SUBTHREAD))
    {
      rc = mutt_thread_set_flag(shared->mailbox, *ep, MUTT_PURGE, true, subthread);
      if (rc == -1)
        break;
    }

    const bool c_delete_untag = cs_subset_bool(shared->sub, "delete_untag");
    if (c_delete_untag)
      mutt_thread_set_flag(shared->mailbox, *ep, MUTT_TAG, false, subthread);
  }
  ARRAY_FREE(&ea);

  if (rc == -1)
    return FR_ERROR;

  if (priv->tag_prefix)
  {
    menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
    return FR_SUCCESS;
  }

  resolve_email(priv, shared, RESOLVE_NEXT_UNDELETED, 1);
  menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
  return FR_SUCCESS;
}

/**
 * op_show_sender_address - Display full address of sender - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_show_sender_address(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  if (!shared->email)
    return FR_NO_ACTION;
  mutt_display_address(shared->email->env);

  return FR_SUCCESS;
}

/**
 * op_display_message - Display a message - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_IND_DISPLAY_MESSAGE_HEADERS
 * - OP_IND_DISPLAY_MESSAGE
 * - OP_GSL_ACTIVATE_ENTRY
 */
static int op_display_message(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (!shared->email)
    return FR_NO_ACTION;

  if (event->count > 0)
    return op_jump(fdata, event);

  int op = event->op;

  if ((op == OP_IND_DISPLAY_MESSAGE) || (op == OP_GSL_ACTIVATE_ENTRY))
  {
    if (!window_is_focused(priv->win_index))
      return FR_SUCCESS;
  }

  exec_message_hook(shared->mailbox, shared->email, CMD_MESSAGE_HOOK);

  /* toggle the weeding of headers so that a user can press the key
   * again while reading the message.  */
  if (op == OP_IND_DISPLAY_MESSAGE_HEADERS)
  {
    bool_str_toggle(shared->sub, "weed", NULL);
    notify_send(shared->notify, NT_INDEX, NT_INDEX_EMAIL, shared);
    if (!window_is_focused(priv->win_index))
      return FR_SUCCESS;
  }

  OptNeedResort = false;

  if (mutt_using_threads() && shared->email->collapsed)
  {
    mutt_uncollapse_thread(shared->email);
    mutt_set_vnum(shared->mailbox);
    const bool c_uncollapse_jump = cs_subset_bool(shared->sub, "uncollapse_jump");
    if (c_uncollapse_jump)
      menu_set_index(priv->menu, mutt_thread_next_unread(shared->email));
  }

  const bool c_pgp_auto_decode = cs_subset_bool(shared->sub, "pgp_auto_decode");
  if (c_pgp_auto_decode &&
      (priv->tag_prefix || !(shared->email->security & PGP_TRADITIONAL_CHECKED)))
  {
    struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
    ea_add_tagged(&ea, shared->mailbox_view, shared->email, priv->tag_prefix);
    if (mutt_check_traditional_pgp(shared->mailbox, &ea))
      menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
    ARRAY_FREE(&ea);
  }
  const int index = menu_get_index(priv->menu);
  index_shared_data_set_email(shared, mutt_get_virt_email(shared->mailbox, index));

  const char *const c_pager = pager_get_pager(fdata->n->sub);
  if (c_pager)
  {
    op = external_pager(shared->mailbox_view, shared->email, c_pager);
  }
  else
  {
    op = mutt_display_message(priv->win_index, shared);
  }

  window_set_focus(priv->win_index);
  if (op < OP_NULL)
  {
    OptNeedResort = false;
    return FR_ERROR;
  }

  if (shared->mailbox)
  {
    update_index(priv->menu, shared->mailbox_view, MX_STATUS_NEW_MAIL,
                 shared->mailbox->msg_count, shared);
  }

  return op;
}

/**
 * op_edit_x_label - Add, change, or delete a message's label - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_edit_x_label(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_selection(&ea, shared->mailbox_view, shared->email, priv->tag_prefix,
                   event->count);
  if (ARRAY_EMPTY(&ea))
  {
    ARRAY_FREE(&ea);
    return FR_NO_ACTION;
  }
  const int num = ARRAY_SIZE(&ea);
  int num_changed = mutt_label_message(shared->mailbox_view, &ea);
  ARRAY_FREE(&ea);

  if (num_changed > 0)
  {
    shared->mailbox->changed = true;
    menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
    /* L10N: This is displayed when the x-label on one or more
       messages is edited. */
    mutt_message(ngettext("%d label changed", "%d labels changed", num_changed), num_changed);

    if (!priv->tag_prefix)
      resolve_email(priv, shared, RESOLVE_NEXT_UNDELETED, num);
    return FR_SUCCESS;
  }

  /* L10N: This is displayed when editing an x-label, but no messages
     were updated.  Possibly due to canceling at the prompt or if the new
     label is the same as the old label. */
  mutt_message(_("No labels changed"));
  return FR_NO_ACTION;
}

/**
 * op_edit_raw_message - Edit the raw message (edit and edit-raw-message are synonyms) - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_IND_EDIT_RAW_MESSAGE
 * - OP_IND_EDIT_RAW_MESSAGE_READONLY
 */
static int op_edit_raw_message(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  /* TODO split this into 3 cases? */
  bool edit;
  const int op = event->op;
  if (op == OP_IND_EDIT_RAW_MESSAGE)
  {
    /* L10N: CHECK_ACL */
    if (!check_acl(shared->mailbox, MUTT_ACL_INSERT, _("Can't edit message")))
      return FR_ERROR;
    edit = true;
  }
  else if (op == OP_IND_EDIT_RAW_MESSAGE_READONLY)
  {
    edit = !shared->mailbox->readonly && (shared->mailbox->rights & MUTT_ACL_INSERT);
  }
  else
  {
    edit = false;
  }

  if (!shared->email)
    return FR_NO_ACTION;
  const bool c_pgp_auto_decode = cs_subset_bool(shared->sub, "pgp_auto_decode");
  if (c_pgp_auto_decode &&
      (priv->tag_prefix || !(shared->email->security & PGP_TRADITIONAL_CHECKED)))
  {
    struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
    ea_add_tagged(&ea, shared->mailbox_view, shared->email, priv->tag_prefix);
    if (mutt_check_traditional_pgp(shared->mailbox, &ea))
      menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
    ARRAY_FREE(&ea);
  }
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_tagged(&ea, shared->mailbox_view, shared->email, priv->tag_prefix);
  mutt_ev_message(shared->mailbox, &ea, edit ? EVM_EDIT : EVM_VIEW);
  ARRAY_FREE(&ea);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);

  return FR_SUCCESS;
}

/**
 * op_apply_to_tagged_end - End of conditional execution (noop) - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_apply_to_tagged_end(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  return FR_SUCCESS;
}

/**
 * op_exit - Exit this menu - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_exit(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  if (shared->attach_msg)
    return FR_DONE;

  if (query_quadoption(_("Exit NeoMutt without saving?"), shared->sub, "quit") == MUTT_YES)
  {
    if (shared->mailbox_view)
    {
      mx_fastclose_mailbox(shared->mailbox, false);
      mview_free(&shared->mailbox_view);
    }
    return FR_DONE;
  }

  return FR_NO_ACTION;
}

/**
 * op_extract_keys - Extract supported public keys - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_extract_keys(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (!WithCrypto)
    return FR_NOT_IMPL;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_tagged(&ea, shared->mailbox_view, shared->email, priv->tag_prefix);
  crypt_extract_keys_from_messages(shared->mailbox, &ea);
  ARRAY_FREE(&ea);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);

  return FR_SUCCESS;
}

/**
 * op_toggle_important_flag - Toggle a message's 'important' flag - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_toggle_important_flag(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  /* L10N: CHECK_ACL */
  if (!check_acl(shared->mailbox, MUTT_ACL_WRITE, _("Can't flag message")))
    return FR_ERROR;

  struct Mailbox *m = shared->mailbox;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_selection(&ea, shared->mailbox_view, shared->email, priv->tag_prefix,
                   event->count);
  if (ARRAY_EMPTY(&ea))
  {
    ARRAY_FREE(&ea);
    return FR_NO_ACTION;
  }
  const int num = ARRAY_SIZE(&ea);

  struct Email **ep = NULL;
  ARRAY_FOREACH(ep, &ea)
  mutt_set_flag(m, *ep, MUTT_FLAG, !(*ep)->flagged, true);
  ARRAY_FREE(&ea);

  if (priv->tag_prefix)
  {
    menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
  }
  else
  {
    resolve_email(priv, shared, RESOLVE_NEXT_UNDELETED, num);
    if (num > 1)
      menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
  }

  return FR_SUCCESS;
}

/**
 * op_forward_message - Forward a message with comments - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_forward_message(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (!shared->email)
    return FR_NO_ACTION;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_tagged(&ea, shared->mailbox_view, shared->email, priv->tag_prefix);
  const bool c_pgp_auto_decode = cs_subset_bool(shared->sub, "pgp_auto_decode");
  if (c_pgp_auto_decode &&
      (priv->tag_prefix || !(shared->email->security & PGP_TRADITIONAL_CHECKED)))
  {
    if (mutt_check_traditional_pgp(shared->mailbox, &ea))
      menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  }
  int rc = mutt_send_message(SEND_FORWARD, NULL, NULL, shared->mailbox, &ea,
                             shared->sub);
  ARRAY_FREE(&ea);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);

  return (rc == -1) ? FR_ERROR : FR_SUCCESS;
}

/**
 * op_reply_to_all - Reply to all recipients - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_INM_REPLY_TO_ALL
 * - OP_INM_REPLY_TO_GROUP_CHAT
 */
static int op_reply_to_all(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  SendFlags replyflags = SEND_REPLY;
  if (event->op == OP_INM_REPLY_TO_ALL)
    replyflags |= SEND_GROUP_REPLY;
  else
    replyflags |= SEND_GROUP_CHAT_REPLY;
  if (!shared->email)
    return FR_NO_ACTION;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_tagged(&ea, shared->mailbox_view, shared->email, priv->tag_prefix);
  const bool c_pgp_auto_decode = cs_subset_bool(shared->sub, "pgp_auto_decode");
  if (c_pgp_auto_decode &&
      (priv->tag_prefix || !(shared->email->security & PGP_TRADITIONAL_CHECKED)))
  {
    if (mutt_check_traditional_pgp(shared->mailbox, &ea))
      menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  }
  int rc = mutt_send_message(replyflags, NULL, NULL, shared->mailbox, &ea,
                             shared->sub);
  ARRAY_FREE(&ea);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);

  return (rc == -1) ? FR_ERROR : FR_SUCCESS;
}

/**
 * op_jump - Jump to an index number - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_jump(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  int rc = FR_ERROR;
  struct Buffer *buf = buf_pool_get();

  int num = event->count;
  if (num == 0)
  {
    if ((mw_get_field(_("Jump to message: "), buf, MUTT_COMP_NONE, HC_OTHER, NULL, NULL) != 0) ||
        buf_is_empty(buf))
    {
      mutt_message(_("Nothing to do"));
      rc = FR_NO_ACTION;
      goto done;
    }

    if (!mutt_str_atoi_full(buf_string(buf), &num))
    {
      mutt_warning(_("Argument must be a message number"));
      goto done;
    }
  }

  if ((num < 1) || (num > shared->mailbox->msg_count))
  {
    mutt_warning(_("Invalid message number"));
  }
  else if (!shared->mailbox->emails[num - 1] ||
           !shared->mailbox->emails[num - 1]->visible)
  {
    mutt_warning(_("That message is not visible"));
  }
  else
  {
    struct Email *e = shared->mailbox->emails[num - 1];

    if (mutt_messages_in_thread(shared->mailbox, e, MIT_POSITION) > 1)
    {
      mutt_uncollapse_thread(e);
      mutt_set_vnum(shared->mailbox);
    }
    menu_set_index(priv->menu, e->vnum);
    rc = FR_SUCCESS;
  }

done:
  buf_pool_release(&buf);
  return rc;
}

/**
 * op_view_list_actions - Show mailing-list actions - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_view_list_actions(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;

  dlg_mlist(shared->mailbox, shared->email);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  return FR_SUCCESS;
}

/**
 * op_reply_to_list - Reply to specified mailing list - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_reply_to_list(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (!shared->email)
    return FR_NO_ACTION;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_tagged(&ea, shared->mailbox_view, shared->email, priv->tag_prefix);
  const bool c_pgp_auto_decode = cs_subset_bool(shared->sub, "pgp_auto_decode");
  if (c_pgp_auto_decode &&
      (priv->tag_prefix || !(shared->email->security & PGP_TRADITIONAL_CHECKED)))
  {
    if (mutt_check_traditional_pgp(shared->mailbox, &ea))
      menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  }
  int rc = mutt_send_message(SEND_REPLY | SEND_LIST_REPLY, NULL, NULL,
                             shared->mailbox, &ea, shared->sub);
  ARRAY_FREE(&ea);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);

  return (rc == -1) ? FR_ERROR : FR_SUCCESS;
}

/**
 * op_list_subscribe - Subscribe to a mailing list - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_list_subscribe(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  return mutt_send_list_subscribe(shared->mailbox, shared->email) ? FR_SUCCESS : FR_ERROR;
}

/**
 * op_list_unsubscribe - Unsubscribe from mailing list - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_list_unsubscribe(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  return mutt_send_list_unsubscribe(shared->mailbox, shared->email) ? FR_SUCCESS : FR_ERROR;
}

/**
 * op_compose_message - Compose a new mail message - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_compose_message(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  int rc = mutt_send_message(SEND_NONE, NULL, NULL, shared->mailbox, NULL,
                             shared->sub);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  return (rc == -1) ? FR_ERROR : FR_SUCCESS;
}

/**
 * op_show_mailboxes - List mailboxes with new mail - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_show_mailboxes(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  mutt_mailbox_list();
  return FR_SUCCESS;
}

/**
 * op_send_pgp_key - Mail a PGP public key - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_send_pgp_key(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (!(WithCrypto & APPLICATION_PGP))
    return FR_NOT_IMPL;
  int rc = mutt_send_message(SEND_KEY, NULL, NULL, NULL, NULL, shared->sub);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);

  return (rc == -1) ? FR_ERROR : FR_SUCCESS;
}

/**
 * op_break_thread - Break the thread in two - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_break_thread(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  struct Mailbox *m = shared->mailbox;
  /* L10N: CHECK_ACL */
  if (!check_acl(m, MUTT_ACL_WRITE, _("Can't break thread")))
    return FR_ERROR;

  struct Email *e = shared->email;
  if (!e)
    return FR_NO_ACTION;

  const bool has_repeat_count = (event->count > 0);

  if (!mutt_using_threads())
  {
    mutt_warning(_("Threading is not enabled"));
    return FR_ERROR;
  }

  struct MailboxView *mv = shared->mailbox_view;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  if (ea_add_selection(&ea, mv, e, false, event->count) <= 0)
  {
    ARRAY_FREE(&ea);
    return FR_NO_ACTION;
  }

  bool changed = false;
  struct Email **ep = NULL;
  ARRAY_FOREACH(ep, &ea)
  {
    e = *ep;
    if (!e || (STAILQ_EMPTY(&e->env->in_reply_to) && STAILQ_EMPTY(&e->env->references)))
      continue;

    {
      mutt_break_thread(e);
      changed = true;
    }
  }
  ARRAY_FREE(&ea);

  if (changed)
  {
    mutt_sort_headers(mv, true);
    menu_set_index(priv->menu, shared->email->vnum);
    m->changed = true;
    mutt_message(_("Thread broken"));

    menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
  }
  else if (!has_repeat_count)
  {
    mutt_error(_("Thread can't be broken, message is not part of a thread"));
    return FR_ERROR;
  }

  return FR_SUCCESS;
}

/**
 * op_change_folder - Open a different folder - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_IND_BROWSE_MAILBOXES
 * - OP_IND_BROWSE_MAILBOXES_READONLY
 * - OP_IND_CHANGE_MAILBOX
 * - OP_IND_CHANGE_MAILBOX_READONLY
 * - OP_IND_COMPOSE_MESSAGE
 */
static int op_change_folder(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  struct Buffer *folderbuf = buf_pool_get();
  buf_alloc(folderbuf, PATH_MAX);

  const int op = event->op;
  const bool browse = (op == OP_IND_BROWSE_MAILBOXES) ||
                      (op == OP_IND_BROWSE_MAILBOXES_READONLY);
  const bool c_read_only = cs_subset_bool(shared->sub, "read_only");
  const bool read_only = shared->attach_msg || c_read_only ||
                         (op == OP_IND_BROWSE_MAILBOXES_READONLY) ||
                         (op == OP_IND_CHANGE_MAILBOX_READONLY);

  if (browse)
  {
    dlg_browser(folderbuf, MUTT_SEL_FOLDER | MUTT_SEL_MAILBOX,
                shared->mailbox, NULL, NULL);
  }
  else
  {
    const char *cp = read_only ? _("Open mailbox in read-only mode") :
                                 _("Open mailbox");

    const bool c_change_folder_next = cs_subset_bool(shared->sub, "change_folder_next");
    if (c_change_folder_next && shared->mailbox && !buf_is_empty(&shared->mailbox->pathbuf))
    {
      buf_strcpy(folderbuf, mailbox_path(shared->mailbox));
      pretty_mailbox(folderbuf);
    }
    /* By default, fill buf with the next mailbox that contains unread mail */
    mutt_mailbox_next(shared->mailbox_view ? shared->mailbox : NULL, folderbuf);

    if (mw_enter_fname(cp, folderbuf, true, shared->mailbox, false, NULL, NULL,
                       MUTT_SEL_NONE) == -1)
    {
      goto changefoldercleanup;
    }
  }

  /* Selected directory is okay, let's save it. */
  mutt_browser_select_dir(buf_string(folderbuf));

  if (buf_is_empty(folderbuf))
  {
    msgwin_clear_text(NULL);
    goto changefoldercleanup;
  }

  struct Mailbox *m = mx_mbox_find2(buf_string(folderbuf));
  if (m)
  {
    change_folder_mailbox(priv->menu, m, &priv->oldcount, shared, read_only);
  }
  else
  {
    change_folder_string(priv->menu, folderbuf, &priv->oldcount, shared, read_only);
  }

changefoldercleanup:
  buf_pool_release(&folderbuf);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);

  return FR_SUCCESS;
}

/**
 * op_toggle_all_trees - Collapse/uncollapse all threads - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_toggle_all_trees(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (!mutt_using_threads())
  {
    mutt_warning(_("Threading is not enabled"));
    return FR_ERROR;
  }
  collapse_all(shared->mailbox_view, priv->menu, COLLAPSE_MODE_TOGGLE);
  notify_send(shared->notify, NT_INDEX, NT_INDEX_EMAIL, NULL);

  return FR_SUCCESS;
}

/**
 * op_fold_all_trees - Collapse all threads - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_fold_all_trees(struct IndexFunctionData *fdata,
                                     const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (!mutt_using_threads())
  {
    mutt_warning(_("Threading is not enabled"));
    return FR_ERROR;
  }

  if (!shared->mailbox_view || shared->mailbox_view->collapsed)
    return FR_NO_ACTION;

  collapse_all(shared->mailbox_view, priv->menu, COLLAPSE_MODE_CLOSE);
  notify_send(shared->notify, NT_INDEX, NT_INDEX_EMAIL, NULL);

  return FR_SUCCESS;
}

/**
 * op_fold_tree - Collapse current thread - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_fold_tree(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_selection_threads(&ea, shared->mailbox_view, shared->email,
                           priv->tag_prefix, false, event->count);
  const int rc = op_main_change_thread(fdata, &ea, COLLAPSE_MODE_CLOSE);
  ARRAY_FREE(&ea);
  return rc;
}

/**
 * op_toggle_tree - Collapse/uncollapse current thread - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_toggle_tree(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_selection_threads(&ea, shared->mailbox_view, shared->email,
                           priv->tag_prefix, false, event->count);
  const int rc = op_main_change_thread(fdata, &ea, COLLAPSE_MODE_TOGGLE);
  ARRAY_FREE(&ea);
  return rc;
}

/**
 * op_unfold_all_trees - Open all threads - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_unfold_all_trees(struct IndexFunctionData *fdata,
                                    const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (!mutt_using_threads())
  {
    mutt_warning(_("Threading is not enabled"));
    return FR_ERROR;
  }

  if (!shared->mailbox_view || !shared->mailbox_view->collapsed)
    return FR_NO_ACTION;

  collapse_all(shared->mailbox_view, priv->menu, COLLAPSE_MODE_OPEN);
  notify_send(shared->notify, NT_INDEX, NT_INDEX_EMAIL, NULL);

  return FR_SUCCESS;
}

/**
 * op_unfold_tree - Open current thread - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_unfold_tree(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_selection_threads(&ea, shared->mailbox_view, shared->email,
                           priv->tag_prefix, false, event->count);
  const int rc = op_main_change_thread(fdata, &ea, COLLAPSE_MODE_OPEN);
  ARRAY_FREE(&ea);
  return rc;
}

/**
 * op_delete_pattern - Delete messages matching a pattern - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_IND_DELETE_PATTERN
 * - OP_IND_PURGE_PATTERN
 */
static int op_delete_pattern(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  /* L10N: CHECK_ACL */
  /* L10N: Due to the implementation details we do not know whether we
     delete zero, 1, 12, ... messages. So in English we use
     "messages". Your language might have other means to express this.  */
  if (!check_acl(shared->mailbox, MUTT_ACL_DELETE, _("Can't delete messages")))
    return FR_ERROR;

  const bool purge = (event->op == OP_IND_PURGE_PATTERN);
  mutt_pattern_func(shared->mailbox_view, MUTT_DELETE, _("Delete messages matching: "));
  if (purge)
    mutt_pattern_func(shared->mailbox_view, MUTT_PURGE, NULL);
  menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);

  return FR_SUCCESS;
}

/**
 * op_limit - Limit view to a pattern/thread - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_GVW_LIMIT_ENTRIES
 * - OP_IND_LIMIT_THREAD
 * - OP_IND_TOGGLE_READ_MESSAGES
 */
static int op_limit(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  const bool lmt = mview_has_limit(shared->mailbox_view);
  int old_index = shared->email ? shared->email->index : -1;
  const int op = event->op;
  if (op == OP_IND_TOGGLE_READ_MESSAGES)
  {
    struct Buffer *buf2 = buf_pool_get();

    if (!lmt || !mutt_strn_equal(shared->mailbox_view->pattern, "!~R!~D~s", 8))
    {
      buf_printf(buf2, "!~R!~D~s%s", lmt ? shared->mailbox_view->pattern : ".*");
    }
    else
    {
      const char *pat = shared->mailbox_view->pattern + 8;
      if ((*pat == '\0') || mutt_strn_equal(pat, ".*", 2))
        buf_strcpy(buf2, "~A");
      else
        buf_strcpy(buf2, pat);
    }
    mutt_str_replace(&shared->mailbox_view->pattern, buf_string(buf2));
    buf_pool_release(&buf2);
    mutt_pattern_func(shared->mailbox_view, MUTT_LIMIT, NULL);
  }

  if (((op == OP_IND_LIMIT_THREAD) &&
       mutt_limit_current_thread(shared->mailbox_view, shared->email)) ||
      (op == OP_IND_TOGGLE_READ_MESSAGES) ||
      ((op == OP_GVW_LIMIT_ENTRIES) && (mutt_pattern_func(shared->mailbox_view, MUTT_LIMIT,
                                                   _("Limit to messages matching: ")) == 0)))
  {
    priv->menu->max = shared->mailbox->vcount;
    menu_set_index(priv->menu, 0);
    if (old_index >= 0)
    {
      /* try to find what used to be the current message */
      for (size_t i = 0; i < shared->mailbox->vcount; i++)
      {
        struct Email *e = mutt_get_virt_email(shared->mailbox, i);
        if (!e)
          continue;
        if (e->index == old_index)
        {
          menu_set_index(priv->menu, i);
          break;
        }
      }
    }

    if ((shared->mailbox->msg_count != 0) && mutt_using_threads())
    {
      const bool c_collapse_all = cs_subset_bool(shared->sub, "collapse_all");
      if (c_collapse_all)
        collapse_all(shared->mailbox_view, priv->menu, COLLAPSE_MODE_CLOSE);
      mutt_draw_tree(shared->mailbox_view->threads);
    }
    notify_send(shared->notify, NT_INDEX, NT_INDEX_EMAIL, NULL);
    menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  }
  if (lmt)
    mutt_message(_("To view all messages, limit to \"all\""));

  return FR_SUCCESS;
}

/**
 * op_link_threads - Link tagged message to the current one - Implements ::index_function_t - @ingroup index_function_api
 *
 * `<link-threads>` is only meaningful with tagged emails.
 * Let the user run the function with or without `<tag-prefix>`.
 */
static int op_link_threads(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  struct Mailbox *m = shared->mailbox;
  /* L10N: CHECK_ACL */
  if (!check_acl(m, MUTT_ACL_WRITE, _("Can't link threads")))
    return FR_ERROR;

  struct Email *e = shared->email;
  if (!e)
    return FR_NO_ACTION;

  enum FunctionRetval rc = FR_ERROR;

  if (!mutt_using_threads())
  {
    mutt_warning(_("Threading is not enabled"));
    rc = FR_ERROR;
  }
  else if (!e->env->message_id)
  {
    mutt_error(_("No Message-ID: header available to link thread"));
  }
  else
  {
    struct MailboxView *mv = shared->mailbox_view;
    struct EmailArray ea = ARRAY_HEAD_INITIALIZER;

    // If there's a repeat-count, use it.
    // If not, behave as if <tag-prefix> has been pressed.
    const bool tag_prefix = (event->count < 1);
    ea_add_selection(&ea, mv, e, tag_prefix, event->count);

    if (!tag_prefix)
    {
      struct Email **ep = ARRAY_GET(&ea, 0);
      if (ep && (*ep == e))
        ARRAY_REMOVE(&ea, ep);
    }

    if (mutt_link_threads(e, &ea, m))
    {
      mutt_sort_headers(mv, true);
      menu_set_index(priv->menu, e->vnum);

      m->changed = true;
      mutt_message(_("Threads linked"));
      rc = FR_SUCCESS;
    }
    else
    {
      mutt_error(_("No thread linked"));
      rc = FR_ERROR;
    }

    ARRAY_FREE(&ea);
  }

  menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
  return rc;
}

/**
 * op_edit_tags - Modify (notmuch/imap) tags - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_IND_EDIT_TAGS
 * - OP_IND_EDIT_TAGS_THEN_HIDE
 */
static int op_edit_tags(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  int rc = FR_ERROR;
  struct Buffer *buf = NULL;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;

  if (!shared->mailbox)
    goto done;
  struct Mailbox *m = shared->mailbox;
  if (!mx_tags_is_supported(m))
  {
    mutt_message(_("Folder doesn't support tagging, aborting"));
    goto done;
  }
  if (!shared->email)
  {
    rc = FR_NO_ACTION;
    goto done;
  }

  const int op = event->op;
  struct Buffer *tags = buf_pool_get();
  if (!priv->tag_prefix)
    driver_tags_get_with_hidden(&shared->email->tags, tags);
  /* Prompt the user to edit the tag string */
  buf = buf_pool_get();
  int rc2 = mx_tags_edit(m, buf_string(tags), buf);
  buf_pool_release(&tags);
  if (rc2 < 0)
  {
    goto done;
  }
  else if (rc2 == 0)
  {
    mutt_message(_("No tag specified, aborting"));
    goto done;
  }

  ea_add_selection(&ea, shared->mailbox_view, shared->email, priv->tag_prefix,
                   event->count);
  const int num = ARRAY_SIZE(&ea);

  if (priv->tag_prefix || (num > 1))
  {
    struct Progress *progress = NULL;

    if (m->verbose)
    {
      progress = progress_new(MUTT_PROGRESS_WRITE, num);
      progress_set_message(progress, _("Update tags..."));
    }

#ifdef USE_NOTMUCH
    if (m->type == MUTT_NOTMUCH)
      nm_db_longrun_init(m, true);
#endif
    struct Email **ep = NULL;
    int px = 0;
    ARRAY_FOREACH(ep, &ea)
    {
      struct Email *e = *ep;

      progress_update(progress, ++px, -1);
      mx_tags_commit(m, e, buf_string(buf));
      e->attr_color = NULL;
      if (op == OP_IND_EDIT_TAGS_THEN_HIDE)
      {
        bool still_queried = false;
#ifdef USE_NOTMUCH
        if (m->type == MUTT_NOTMUCH)
          still_queried = nm_message_is_still_queried(m, e);
#endif
        e->quasi_deleted = !still_queried;
        m->changed = true;
      }
    }
    progress_free(&progress);
#ifdef USE_NOTMUCH
    if (m->type == MUTT_NOTMUCH)
      nm_db_longrun_done(m);
#endif
    menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
    if (!priv->tag_prefix)
      resolve_email(priv, shared, RESOLVE_NEXT_UNDELETED,
                    (op == OP_IND_EDIT_TAGS_THEN_HIDE) ? 1 : num);
  }
  else
  {
    if (mx_tags_commit(m, shared->email, buf_string(buf)))
    {
      mutt_message(_("Failed to modify tags, aborting"));
      goto done;
    }
    shared->email->attr_color = NULL;
    if (op == OP_IND_EDIT_TAGS_THEN_HIDE)
    {
      bool still_queried = false;
#ifdef USE_NOTMUCH
      if (m->type == MUTT_NOTMUCH)
        still_queried = nm_message_is_still_queried(m, shared->email);
#endif
      shared->email->quasi_deleted = !still_queried;
      m->changed = true;
    }

    resolve_email(priv, shared, RESOLVE_NEXT_UNDELETED,
                  (op == OP_IND_EDIT_TAGS_THEN_HIDE) ? 1 : num);
  }
  rc = FR_SUCCESS;

done:
  ARRAY_FREE(&ea);
  buf_pool_release(&buf);
  return rc;
}

/**
 * find_next_new_email - Find the next new/unread message with wrapping
 * @param m        Mailbox
 * @param start    Index to start searching from
 * @param forwards Direction: true for next, false for previous
 * @param op       Operation to determine match type
 * @retval >=0 Index of matching message
 * @retval  -1 No match found
 */
static int find_next_new_email(struct Mailbox *m, int start, bool forwards, int op)
{
  int first_unread = -1;
  int first_new = -1;
  int mcur = start;
  const bool threaded = mutt_using_threads();

  for (int i = 0; i < m->vcount; i++)
  {
    if (forwards)
    {
      mcur++;
      if (mcur > (m->vcount - 1))
        mcur = 0;
    }
    else
    {
      mcur--;
      if (mcur < 0)
        mcur = m->vcount - 1;
    }

    struct Email *e = mutt_get_virt_email(m, mcur);
    if (!e)
      break;
    if (e->collapsed && threaded)
    {
      int unread = mutt_thread_contains_unread(e);
      if ((unread != 0) && (first_unread == -1))
        first_unread = mcur;
      if ((unread == 1) && (first_new == -1))
        first_new = mcur;
    }
    else if (!e->deleted && !e->read)
    {
      if (first_unread == -1)
        first_unread = mcur;
      if (!e->old && (first_new == -1))
        first_new = mcur;
    }

    if (((op == OP_IND_SELECT_NEXT_UNREAD_ENTRY) || (op == OP_IND_SELECT_PREVIOUS_UNREAD_ENTRY)) && (first_unread != -1))
      break;
    if (((op == OP_IND_SELECT_NEXT_NEW_ENTRY) || (op == OP_IND_SELECT_PREVIOUS_NEW_ENTRY) ||
         (op == OP_IND_SELECT_NEXT_NEW_OR_UNREAD_ENTRY) || (op == OP_IND_SELECT_PREVIOUS_NEW_OR_UNREAD_ENTRY)) &&
        (first_new != -1))
    {
      break;
    }
  }

  if (((op == OP_IND_SELECT_NEXT_NEW_ENTRY) || (op == OP_IND_SELECT_PREVIOUS_NEW_ENTRY) ||
       (op == OP_IND_SELECT_NEXT_NEW_OR_UNREAD_ENTRY) || (op == OP_IND_SELECT_PREVIOUS_NEW_OR_UNREAD_ENTRY)) &&
      (first_new != -1))
  {
    return first_new;
  }
  if (((op == OP_IND_SELECT_NEXT_UNREAD_ENTRY) || (op == OP_IND_SELECT_PREVIOUS_UNREAD_ENTRY) ||
       (op == OP_IND_SELECT_NEXT_NEW_OR_UNREAD_ENTRY) || (op == OP_IND_SELECT_PREVIOUS_NEW_OR_UNREAD_ENTRY)) &&
      (first_unread != -1))
  {
    return first_unread;
  }

  return -1;
}

/**
 * op_select_entry - Jump to next new message - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_IND_SELECT_NEXT_NEW_ENTRY
 * - OP_IND_SELECT_NEXT_NEW_OR_UNREAD_ENTRY
 * - OP_IND_SELECT_NEXT_UNREAD_ENTRY
 * - OP_IND_SELECT_PREVIOUS_NEW_ENTRY
 * - OP_IND_SELECT_PREVIOUS_NEW_OR_UNREAD_ENTRY
 * - OP_IND_SELECT_PREVIOUS_UNREAD_ENTRY
 */
static int op_select_entry(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;

  const int saved_current = menu_get_index(priv->menu);
  const int op = event->op;
  const bool forwards = (op == OP_IND_SELECT_NEXT_NEW_ENTRY) || (op == OP_IND_SELECT_NEXT_UNREAD_ENTRY) ||
                        (op == OP_IND_SELECT_NEXT_NEW_OR_UNREAD_ENTRY);
  const int count = event->count;

  if (count > 0)
  {
    int cur = saved_current;
    int last_good = saved_current;
    for (int i = 0; i < count; i++)
    {
      int next = find_next_new_email(shared->mailbox, cur, forwards, op);
      if (next == -1)
        break;
      last_good = next;
      cur = next;
    }
    if (last_good != saved_current)
      menu_set_index(priv->menu, last_good);
    return FR_SUCCESS;
  }

  int index = find_next_new_email(shared->mailbox, saved_current, forwards, op);

  if (index == -1)
  {
    menu_set_index(priv->menu, saved_current);
    if ((op == OP_IND_SELECT_NEXT_NEW_ENTRY) || (op == OP_IND_SELECT_PREVIOUS_NEW_ENTRY))
    {
      if (mview_has_limit(shared->mailbox_view))
        mutt_error(_("No new messages in this limited view"));
      else
        mutt_error(_("No new messages"));
    }
    else
    {
      if (mview_has_limit(shared->mailbox_view))
        mutt_error(_("No unread messages in this limited view"));
      else
        mutt_error(_("No unread messages"));
    }
    notify_send(shared->notify, NT_INDEX, NT_INDEX_EMAIL, NULL);
    return FR_ERROR;
  }

  menu_set_index(priv->menu, index);

  index = menu_get_index(priv->menu);
  if (forwards)
  {
    if (saved_current > index)
    {
      mutt_message(_("Search wrapped to top"));
    }
  }
  else if (saved_current < index)
  {
    mutt_message(_("Search wrapped to bottom"));
  }

  return FR_SUCCESS;
}

/**
 * op_select_next_thread - Jump to the next thread - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_GTR_SELECT_NEXT_SUBTREE
 * - OP_GTR_SELECT_NEXT_TREE
 * - OP_GTR_SELECT_PREVIOUS_SUBTREE
 * - OP_GTR_SELECT_PREVIOUS_TREE
 */
static int op_select_next_thread(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  const int op = event->op;
  const int count = event->count;
  const bool forwards = (op == OP_GTR_SELECT_NEXT_TREE) || (op == OP_GTR_SELECT_NEXT_SUBTREE);
  const bool subthreads = (op == OP_GTR_SELECT_NEXT_SUBTREE) || (op == OP_GTR_SELECT_PREVIOUS_SUBTREE);

  if (count > 0)
  {
    for (int i = 0; i < count; i++)
    {
      int index = mutt_aside_thread(shared->email, forwards, subthreads);
      if (index == -1)
        break;
      menu_set_index(priv->menu, index);
    }
    return FR_SUCCESS;
  }

  int index = mutt_aside_thread(shared->email, forwards, subthreads);

  if (index != -1)
    menu_set_index(priv->menu, index);

  if (index < 0)
  {
    if (forwards)
      mutt_error(_("No more threads"));
    else
      mutt_error(_("You are on the first thread"));

    notify_send(shared->notify, NT_INDEX, NT_INDEX_EMAIL, NULL);
    return FR_ERROR;
  }

  return FR_SUCCESS;
}

/**
 * op_select_next_undeleted - Move to the next undeleted message - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_select_next_undeleted(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  const int count = event->count;
  int index = menu_get_index(priv->menu);

  if (count > 0)
  {
    const bool uncollapse = mutt_using_threads() && !window_is_focused(priv->win_index);
    int last_good = index;
    for (int i = 0; i < count; i++)
    {
      int next = find_next_undeleted(shared->mailbox_view, index, uncollapse);
      if (next == -1)
        break;
      last_good = next;
      index = next;
    }
    if (last_good != menu_get_index(priv->menu))
    {
      menu_set_index(priv->menu, last_good);
      if (uncollapse)
        menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
    }
    return FR_SUCCESS;
  }

  if (index >= (shared->mailbox->vcount - 1))
  {
    notify_send(shared->notify, NT_INDEX, NT_INDEX_EMAIL, NULL);
    mutt_message(_("You are on the last message"));
    return FR_ERROR;
  }

  const bool uncollapse = mutt_using_threads() && !window_is_focused(priv->win_index);

  index = find_next_undeleted(shared->mailbox_view, index, uncollapse);
  if (index != -1)
  {
    menu_set_index(priv->menu, index);
    if (uncollapse)
      menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
  }

  if (index == -1)
  {
    notify_send(shared->notify, NT_INDEX, NT_INDEX_EMAIL, NULL);
    mutt_error(_("No undeleted messages"));
    return FR_ERROR;
  }

  return FR_SUCCESS;
}

/**
 * op_select_next_unread_mailbox - Open next mailbox with unread mail - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_select_next_unread_mailbox(struct IndexFunctionData *fdata,
                                       const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  struct Mailbox *m = shared->mailbox;

  struct Buffer *folderbuf = buf_pool_get();
  buf_strcpy(folderbuf, mailbox_path(m));
  m = mutt_mailbox_next_unread(m, folderbuf);
  buf_pool_release(&folderbuf);

  if (!m)
  {
    mutt_error(_("No mailboxes have new mail"));
    return FR_ERROR;
  }

  change_folder_mailbox(priv->menu, m, &priv->oldcount, shared, false);
  return FR_SUCCESS;
}

/**
 * op_select_previous_unread_mailbox - Open previous mailbox with unread mail - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_select_previous_unread_mailbox(struct IndexFunctionData *fdata,
                                       const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  struct Mailbox *m = shared->mailbox;

  struct Buffer *folderbuf = buf_pool_get();
  buf_strcpy(folderbuf, mailbox_path(m));
  m = mutt_mailbox_prev_unread(m, folderbuf);
  buf_pool_release(&folderbuf);

  if (!m)
  {
    mutt_error(_("No mailboxes have new mail"));
    return FR_ERROR;
  }

  change_folder_mailbox(priv->menu, m, &priv->oldcount, shared, false);
  return FR_SUCCESS;
}

/**
 * op_select_previous_undeleted - Move to the previous undeleted message - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_select_previous_undeleted(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  const int count = event->count;
  int index = menu_get_index(priv->menu);

  if (count > 0)
  {
    const bool uncollapse = mutt_using_threads() && !window_is_focused(priv->win_index);
    int last_good = index;
    for (int i = 0; i < count; i++)
    {
      int prev = find_previous_undeleted(shared->mailbox_view, index, uncollapse);
      if (prev == -1)
        break;
      last_good = prev;
      index = prev;
    }
    if (last_good != menu_get_index(priv->menu))
    {
      menu_set_index(priv->menu, last_good);
      if (uncollapse)
        menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
    }
    return FR_SUCCESS;
  }

  if (index < 1)
  {
    notify_send(shared->notify, NT_INDEX, NT_INDEX_EMAIL, NULL);
    mutt_message(_("You are on the first message"));
    return FR_ERROR;
  }

  const bool uncollapse = mutt_using_threads() && !window_is_focused(priv->win_index);

  index = find_previous_undeleted(shared->mailbox_view, index, uncollapse);
  if (index != -1)
  {
    menu_set_index(priv->menu, index);
    if (uncollapse)
      menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
  }

  if (index == -1)
  {
    mutt_error(_("No undeleted messages"));
    notify_send(shared->notify, NT_INDEX, NT_INDEX_EMAIL, NULL);
    return FR_ERROR;
  }

  return FR_SUCCESS;
}

/**
 * op_hide_message - Delete from NeoMutt, don't touch on disk - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_hide_message(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  struct Mailbox *m = shared->mailbox;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_selection(&ea, shared->mailbox_view, shared->email, priv->tag_prefix,
                   event->count);
  if (ARRAY_EMPTY(&ea))
  {
    ARRAY_FREE(&ea);
    return FR_NO_ACTION;
  }
  const int num = ARRAY_SIZE(&ea);

  struct Email **ep = NULL;
  ARRAY_FOREACH(ep, &ea)
  {
    (*ep)->quasi_deleted = true;
    m->changed = true;
  }
  ARRAY_FREE(&ea);

  if (priv->tag_prefix || (num > 1))
    menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);

  return FR_SUCCESS;
}

/**
 * op_mark_thread_read - Mark the current thread as read - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_IND_MARK_SUBTHREAD_READ
 * - OP_IND_MARK_THREAD_READ
 */
static int op_mark_thread_read(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  /* L10N: CHECK_ACL */
  /* L10N: Due to the implementation details we do not know whether we
     mark zero, 1, 12, ... messages as read. So in English we use
     "messages". Your language might have other means to express this. */
  if (!check_acl(shared->mailbox, MUTT_ACL_SEEN, _("Can't mark messages as read")))
    return FR_ERROR;

  const int op = event->op;
  const bool subthread = (op != OP_IND_MARK_THREAD_READ);
  int rc = 0;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_selection_threads(&ea, shared->mailbox_view, shared->email,
                           priv->tag_prefix, subthread, event->count);
  const int num = ARRAY_SIZE(&ea);

  struct Email **ep = NULL;
  ARRAY_FOREACH(ep, &ea)
  {
    rc = mutt_thread_set_flag(shared->mailbox, *ep, MUTT_READ, true, subthread);
    if (rc == -1)
      break;
  }
  ARRAY_FREE(&ea);

  if (rc == -1)
    return FR_ERROR;

  if (priv->tag_prefix)
  {
    menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
    return FR_SUCCESS;
  }

  const enum ResolveMethod rm = (op == OP_IND_MARK_THREAD_READ) ? RESOLVE_NEXT_THREAD :
                                                              RESOLVE_NEXT_SUBTHREAD;
  resolve_email(priv, shared, rm, num);
  menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
  return FR_SUCCESS;
}

/**
 * op_select_root_message - Jump to root message in thread - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_GTR_SELECT_TREE_PARENT_ENTRY
 * - OP_GTR_SELECT_TREE_ROOT_ENTRY
 *
 * When called with a count prefix, will jump N ancestors up the thread
 * (for parent-message, not for root-message which always goes to root).
 */
static int op_select_root_message(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  int count = event->op == OP_GTR_SELECT_TREE_ROOT_ENTRY ? 0 : MAX(event->count, 1);
  int index = mutt_parent_message(shared->email, event->op == OP_GTR_SELECT_TREE_ROOT_ENTRY, count);
  if (index != -1)
    menu_set_index(priv->menu, index);

  return FR_SUCCESS;
}

/**
 * op_set_flag - Set a status flag on a message - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_IND_UNSET_FLAG
 * - OP_IND_SET_FLAG
 */
static int op_set_flag(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_selection(&ea, shared->mailbox_view, shared->email, priv->tag_prefix,
                   event->count);
  if (ARRAY_EMPTY(&ea))
  {
    ARRAY_FREE(&ea);
    return FR_NO_ACTION;
  }
  const int num = ARRAY_SIZE(&ea);

  if (mw_change_flag(shared->mailbox, &ea, (event->op == OP_IND_SET_FLAG)) == 0)
  {
    if (priv->tag_prefix)
    {
      menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
    }
    else
    {
      resolve_email(priv, shared, RESOLVE_NEXT_UNDELETED, num);
      if (num > 1)
        menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
    }
  }
  ARRAY_FREE(&ea);

  return FR_SUCCESS;
}

/**
 * op_show_limit - Show currently active limit pattern - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_show_limit(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  if (mview_has_limit(shared->mailbox_view))
  {
    struct Buffer *buf = buf_pool_get();
    /* L10N: ask for a limit to apply */
    buf_printf(buf, _("Limit: %s"), shared->mailbox_view->pattern);
    mutt_message("%s", buf_string(buf));
    buf_pool_release(&buf);
  }
  else
  {
    mutt_message(_("No limit pattern is in effect"));
  }

  return FR_SUCCESS;
}

/**
 * op_sync_mailbox - Save changes to mailbox - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_sync_mailbox(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (!shared->mailbox || (shared->mailbox->msg_count == 0) || shared->mailbox->readonly)
    return FR_NO_ACTION;

  int ovc = shared->mailbox->vcount;
  int oc = shared->mailbox->msg_count;
  struct Email *e = NULL;

  /* don't attempt to move the cursor if there are no visible messages in the current limit */
  int index = menu_get_index(priv->menu);
  if (index < shared->mailbox->vcount)
  {
    /* threads may be reordered, so figure out what header the cursor
     * should be on. */
    int newidx = index;
    if (!shared->email)
      return FR_NO_ACTION;
    if (shared->email->deleted)
      newidx = find_next_undeleted(shared->mailbox_view, index, false);
    if (newidx < 0)
      newidx = find_previous_undeleted(shared->mailbox_view, index, false);
    if (newidx >= 0)
      e = mutt_get_virt_email(shared->mailbox, newidx);
  }

  enum MxStatus check = mx_mbox_sync(shared->mailbox);
  if (check == MX_STATUS_OK)
  {
    if (e && (shared->mailbox->vcount != ovc))
    {
      for (size_t i = 0; i < shared->mailbox->vcount; i++)
      {
        struct Email *e2 = mutt_get_virt_email(shared->mailbox, i);
        if (e2 == e)
        {
          menu_set_index(priv->menu, i);
          break;
        }
      }
    }
    mutt_pattern_free(&shared->search_state->pattern);
  }
  else if ((check == MX_STATUS_NEW_MAIL) || (check == MX_STATUS_REOPENED))
  {
    update_index(priv->menu, shared->mailbox_view, check, oc, shared);
  }

  /* do a sanity check even if mx_mbox_sync failed.  */

  index = menu_get_index(priv->menu);
  if ((index < 0) || (shared->mailbox && (index >= shared->mailbox->vcount)))
  {
    menu_set_index(priv->menu, find_first_message(shared->mailbox_view));
  }

  /* check for a fatal error, or all messages deleted */
  if (shared->mailbox && buf_is_empty(&shared->mailbox->pathbuf))
  {
    mview_free(&shared->mailbox_view);
  }

  if (shared->mailbox)
  {
    priv->menu->max = shared->mailbox->vcount;
    menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);

    struct EventMailbox ev_m = { shared->mailbox };
    notify_send(shared->mailbox->notify, NT_MAILBOX, NT_MAILBOX_CHANGE, &ev_m);
  }
  else
  {
    priv->menu->max = 0;
    menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  }

  return FR_SUCCESS;
}

/**
 * op_tag_pattern - Tag messages matching a pattern - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_tag_pattern(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  mutt_pattern_func(shared->mailbox_view, MUTT_TAG, _("Tag messages matching: "));
  menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);

  return FR_SUCCESS;
}

/**
 * op_undelete_pattern - Undelete messages matching a pattern - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_undelete_pattern(struct IndexFunctionData *fdata,
                                    const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  /* L10N: CHECK_ACL */
  /* L10N: Due to the implementation details we do not know whether we
     undelete zero, 1, 12, ... messages. So in English we use
     "messages". Your language might have other means to express this. */
  if (!check_acl(shared->mailbox, MUTT_ACL_DELETE, _("Can't undelete messages")))
    return FR_ERROR;

  if (mutt_pattern_func(shared->mailbox_view, MUTT_UNDELETE,
                        _("Undelete messages matching: ")) == 0)
  {
    menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
  }

  return FR_SUCCESS;
}

/**
 * op_untag_pattern - Untag messages matching a pattern - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_untag_pattern(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (mutt_pattern_func(shared->mailbox_view, MUTT_UNTAG, _("Untag messages matching: ")) == 0)
    menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);

  return FR_SUCCESS;
}

/**
 * op_create_message_hotkey - Create a hotkey macro for the current message - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_create_message_hotkey(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  if (!shared->email)
    return FR_NO_ACTION;

  int rc = FR_SUCCESS;

  if (shared->email->env->message_id)
  {
    struct Buffer *buf = buf_pool_get();

    /* L10N: This is the prompt for <mark-message>.  Whatever they
       enter will be prefixed by $mark_macro_prefix and will become
       a macro hotkey to jump to the currently selected message. */
    if ((mw_get_field(_("Enter macro stroke: "), buf, MUTT_COMP_NONE, HC_OTHER,
                      NULL, NULL) == 0) &&
        !buf_is_empty(buf))
    {
      const char *const c_mark_macro_prefix = cs_subset_string(shared->sub, "mark_macro_prefix");
      char str[256] = { 0 };
      snprintf(str, sizeof(str), "%s%s", c_mark_macro_prefix, buf_string(buf));

      struct Buffer *msg_id = buf_pool_get();
      mutt_pattern_escape_regex(msg_id, shared->email->env->message_id);
      char macro[256] = { 0 };
      snprintf(macro, sizeof(macro), "<search>~i '%s'\n", buf_string(msg_id));
      buf_pool_release(&msg_id);

      /* L10N: "message hotkey" is the key bindings menu description of a
         macro created by <mark-message>. */
      km_bind(fdata->mod_data->md_index, str, OP_MACRO, macro, _("message hotkey"), NULL);

      /* L10N: This is echoed after <mark-message> creates a new hotkey
         macro.  %s is the hotkey string ($mark_macro_prefix followed
         by whatever they typed at the prompt.) */
      buf_printf(buf, _("Message bound to %s"), str);
      mutt_message("%s", buf_string(buf));
      mutt_debug(LL_DEBUG1, "Mark: %s => %s\n", str, macro);
    }
    buf_pool_release(&buf);
  }
  else
  {
    /* L10N: This error is printed if <mark-message> can't find a
       Message-ID for the currently selected message in the index. */
    mutt_error(_("No message ID to macro"));
    rc = FR_ERROR;
  }

  return rc;
}

/**
 * op_select_next_entry - Move to the next entry - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_select_next_entry(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  int count = MAX(event->count, 1);
  int index = menu_get_index(priv->menu) + count;

  if (index >= shared->mailbox->vcount)
  {
    index = shared->mailbox->vcount - 1;
    if (event->count == 0)
    {
      mutt_message(_("You are on the last message"));
      notify_send(shared->notify, NT_INDEX, NT_INDEX_EMAIL, NULL);
    }
  }

  menu_set_index(priv->menu, index);
  return FR_SUCCESS;
}

/**
 * op_pipe_entry - Pipe message/attachment to a shell command - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_pipe_entry(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_tagged(&ea, shared->mailbox_view, shared->email, priv->tag_prefix);
  mutt_pipe_message(shared->mailbox, &ea);
  ARRAY_FREE(&ea);

  /* in an IMAP folder index with imap_peek=no, piping could change
   * new or old messages status to read. Redraw what's needed.  */
  const bool c_imap_peek = cs_subset_bool(shared->sub, "imap_peek");
  if ((shared->mailbox->type == MUTT_IMAP) && !c_imap_peek)
  {
    menu_queue_redraw(priv->menu, (priv->tag_prefix ? MENU_REDRAW_INDEX : MENU_REDRAW_CURRENT));
  }

  return FR_SUCCESS;
}

/**
 * op_select_previous_entry - Move to the previous entry - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_select_previous_entry(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  int count = MAX(event->count, 1);
  int index = menu_get_index(priv->menu) - count;

  if (index < 0)
  {
    index = 0;
    if (event->count == 0)
    {
      notify_send(shared->notify, NT_INDEX, NT_INDEX_EMAIL, NULL);
      mutt_message(_("You are on the first message"));
    }
  }

  menu_set_index(priv->menu, index);
  return FR_SUCCESS;
}

/**
 * op_print_entry - Print the current entry - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_print_entry(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_selection(&ea, shared->mailbox_view, shared->email, priv->tag_prefix,
                   event->count);
  if (ARRAY_EMPTY(&ea))
  {
    ARRAY_FREE(&ea);
    return FR_NO_ACTION;
  }
  const int num = ARRAY_SIZE(&ea);
  const bool printed = mutt_print_message(shared->mailbox, &ea);
  ARRAY_FREE(&ea);

  if (printed && !priv->tag_prefix)
    resolve_email(priv, shared, RESOLVE_NEXT_EMAIL, num);

  /* in an IMAP folder index with imap_peek=no, printing could change
   * new or old messages status to read. Redraw what's needed.  */
  const bool c_imap_peek = cs_subset_bool(shared->sub, "imap_peek");
  if (printed && (shared->mailbox->type == MUTT_IMAP) && !c_imap_peek)
  {
    menu_queue_redraw(priv->menu,
                      ((priv->tag_prefix || (num > 1)) ? MENU_REDRAW_INDEX : MENU_REDRAW_CURRENT));
  }

  return FR_SUCCESS;
}

/**
 * op_view_address_query - Query external program for addresses - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_view_address_query(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  query_index(shared->mailbox, shared->sub);
  return FR_SUCCESS;
}

/**
 * op_quit - Save changes to mailbox and quit - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_quit(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (shared->attach_msg)
    return FR_DONE;

  if (query_quadoption(_("Quit NeoMutt?"), shared->sub, "quit") == MUTT_YES)
  {
    priv->oldcount = shared->mailbox ? shared->mailbox->msg_count : 0;

    exec_startup_shutdown_hook(CMD_SHUTDOWN_HOOK);
    mutt_debug(LL_NOTIFY, "NT_GLOBAL_SHUTDOWN\n");
    notify_send(fdata->n->notify, NT_GLOBAL, NT_GLOBAL_SHUTDOWN, NULL);

    enum MxStatus check = MX_STATUS_OK;
    if (!shared->mailbox_view || ((check = mx_mbox_close(shared->mailbox)) == MX_STATUS_OK))
    {
      mview_free(&shared->mailbox_view);
      mailbox_free(&shared->mailbox);
      return FR_DONE;
    }

    if ((check == MX_STATUS_NEW_MAIL) || (check == MX_STATUS_REOPENED))
    {
      update_index(priv->menu, shared->mailbox_view, check, priv->oldcount, shared);
    }

    menu_queue_redraw(priv->menu, MENU_REDRAW_FULL); /* new mail arrived? */
    mutt_pattern_free(&shared->search_state->pattern);
  }

  return FR_NO_ACTION;
}

/**
 * op_recall_draft_message - Recall a postponed message - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_recall_draft_message(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  int rc = mutt_send_message(SEND_POSTPONED, NULL, NULL, shared->mailbox, NULL,
                             shared->sub);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  return (rc == -1) ? FR_ERROR : FR_SUCCESS;
}

/**
 * op_reply_to_sender - Reply to a message - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_reply_to_sender(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (!shared->email)
    return FR_NO_ACTION;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_tagged(&ea, shared->mailbox_view, shared->email, priv->tag_prefix);
  const bool c_pgp_auto_decode = cs_subset_bool(shared->sub, "pgp_auto_decode");
  if (c_pgp_auto_decode &&
      (priv->tag_prefix || !(shared->email->security & PGP_TRADITIONAL_CHECKED)))
  {
    if (mutt_check_traditional_pgp(shared->mailbox, &ea))
      menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  }
  int rc = mutt_send_message(SEND_REPLY, NULL, NULL, shared->mailbox, &ea,
                             shared->sub);
  ARRAY_FREE(&ea);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);

  return (rc == -1) ? FR_ERROR : FR_SUCCESS;
}

/**
 * op_resend_message - Use the current message as a template for a new one - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_resend_message(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  int rc = -1;
  if (priv->tag_prefix)
  {
    struct Mailbox *m = shared->mailbox;
    for (size_t i = 0; i < m->msg_count; i++)
    {
      struct Email *e = m->emails[i];
      if (!e)
        break;
      if (message_is_tagged(e))
        rc = mutt_resend_message(NULL, shared->mailbox, e, shared->sub);
    }
  }
  else
  {
    rc = mutt_resend_message(NULL, shared->mailbox, shared->email, shared->sub);
  }

  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  return (rc == -1) ? FR_ERROR : FR_SUCCESS;
}

/**
 * op_copy_message - Make decrypted copy - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_IND_COPY_MESSAGE
 * - OP_IND_COPY_MESSAGE_DECODED
 * - OP_IND_MOVE_MESSAGE_DECODED
 * - OP_IND_COPY_MESSAGE_DECRYPTED
 * - OP_IND_MOVE_MESSAGE_DECRYPTED
 * - OP_IND_MOVE_MESSAGE
 */
static int op_copy_message(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  const int op = event->op;
  if (((op == OP_IND_COPY_MESSAGE_DECRYPTED) || (op == OP_IND_MOVE_MESSAGE_DECRYPTED)) && !WithCrypto)
    return FR_NOT_IMPL;

  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_selection(&ea, shared->mailbox_view, shared->email, priv->tag_prefix,
                   event->count);
  if (ARRAY_EMPTY(&ea))
  {
    ARRAY_FREE(&ea);
    return FR_NO_ACTION;
  }
  const int num = ARRAY_SIZE(&ea);

  const enum MessageSaveOpt save_opt = ((op == OP_IND_MOVE_MESSAGE) || (op == OP_IND_MOVE_MESSAGE_DECODED) ||
                                        (op == OP_IND_MOVE_MESSAGE_DECRYPTED)) ?
                                           SAVE_MOVE :
                                           SAVE_COPY;

  enum MessageTransformOpt transform_opt =
      ((op == OP_IND_MOVE_MESSAGE_DECODED) || (op == OP_IND_COPY_MESSAGE_DECODED))   ? TRANSFORM_DECODE :
      ((op == OP_IND_MOVE_MESSAGE_DECRYPTED) || (op == OP_IND_COPY_MESSAGE_DECRYPTED)) ? TRANSFORM_DECRYPT :
                                                             TRANSFORM_NONE;

  const int rc = mutt_save_message(shared->mailbox, &ea, save_opt, transform_opt);
  if ((rc == 0) && (save_opt == SAVE_MOVE) && !priv->tag_prefix)
  {
    resolve_email(priv, shared, RESOLVE_NEXT_UNDELETED, 1);
  }
  ARRAY_FREE(&ea);

  if (priv->tag_prefix || (num > 1))
    menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);

  return (rc == -1) ? FR_ERROR : FR_SUCCESS;
}

/**
 * op_search - Search for a regular expression - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_GSR_SEARCH_BACKWARD
 * - OP_GSR_SEARCH_FORWARD
 * - OP_GSR_SEARCH_NEXT
 * - OP_GSR_SEARCH_PREVIOUS
 */
static int op_search(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  SearchFlags flags = SEARCH_NONE;
  switch (event->op)
  {
    case OP_GSR_SEARCH_FORWARD:
      flags |= SEARCH_PROMPT;
      shared->search_state->reverse = false;
      break;
    case OP_GSR_SEARCH_BACKWARD:
      flags |= SEARCH_PROMPT;
      shared->search_state->reverse = true;
      break;
    case OP_GSR_SEARCH_NEXT:
      break;
    case OP_GSR_SEARCH_PREVIOUS:
      flags |= SEARCH_OPPOSITE;
      break;

    default:
      break;
  }

  // Initiating a search can happen on an empty mailbox, but
  // searching for next/previous/... needs to be on a message and
  // thus a non-empty mailbox
  int index = menu_get_index(priv->menu);
  index = mutt_search_command(shared->mailbox_view, priv->menu, index,
                              shared->search_state, flags);
  if (index != -1)
    menu_set_index(priv->menu, index);

  return FR_SUCCESS;
}

/**
 * op_sort_entries - Sort messages - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_GVW_SORT_ENTRIES
 * - OP_GVW_SORT_ENTRIES_REVERSE
 */
static int op_sort_entries(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (!mutt_select_sort(event->op == OP_GVW_SORT_ENTRIES_REVERSE))
    return FR_ERROR;

  if (shared->mailbox && (shared->mailbox->msg_count != 0))
  {
    resort_index(shared->mailbox_view, priv->menu);
    mutt_pattern_free(&shared->search_state->pattern);
  }

  return FR_SUCCESS;
}

/**
 * op_toggle_tag - Tag the current entry - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_toggle_tag(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  const bool c_auto_tag = cs_subset_bool(shared->sub, "auto_tag");
  if (priv->tag_prefix && !c_auto_tag)
  {
    struct Mailbox *m = shared->mailbox;
    for (size_t i = 0; i < m->msg_count; i++)
    {
      struct Email *e = m->emails[i];
      if (!e)
        continue;
      if (e->visible)
        mutt_set_flag(m, e, MUTT_TAG, false, true);
    }
    menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
    return FR_SUCCESS;
  }

  if (!shared->email)
    return FR_NO_ACTION;

  int count = MAX(event->count, 1);
  int current_index = menu_get_index(priv->menu);

  for (int i = 0; i < count && current_index + i < shared->mailbox->vcount; i++)
  {
    struct Email *e = mutt_get_virt_email(shared->mailbox, current_index + i);
    if (e)
      mutt_set_flag(shared->mailbox, e, MUTT_TAG, !e->tagged, true);
  }

  if (count > 0)
    resolve_email(priv, shared, RESOLVE_NEXT_EMAIL, count);

  return FR_SUCCESS;
}

/**
 * op_toggle_tag_tree - Tag the current thread - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_GTR_TOGGLE_TAG_SUBTREE
 * - OP_GTR_TOGGLE_TAG_TREE
 */
static int op_toggle_tag_tree(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (!shared->email)
    return FR_NO_ACTION;

  const int op = event->op;
  int rc = mutt_thread_set_flag(shared->mailbox, shared->email, MUTT_TAG,
                                !shared->email->tagged, (op != OP_GTR_TOGGLE_TAG_TREE));
  if (rc != -1)
  {
    const enum ResolveMethod rm = (op == OP_GTR_TOGGLE_TAG_TREE) ? RESOLVE_NEXT_THREAD :
                                                          RESOLVE_NEXT_SUBTHREAD;
    resolve_email(priv, shared, rm, 1);
    menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
  }

  return FR_SUCCESS;
}

/**
 * op_toggle_new_flag - Toggle a message's 'new' flag - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_toggle_new_flag(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  /* L10N: CHECK_ACL */
  if (!check_acl(shared->mailbox, MUTT_ACL_SEEN, _("Can't toggle new")))
    return FR_ERROR;

  struct Mailbox *m = shared->mailbox;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_selection(&ea, shared->mailbox_view, shared->email, priv->tag_prefix,
                   event->count);
  if (ARRAY_EMPTY(&ea))
  {
    ARRAY_FREE(&ea);
    return FR_NO_ACTION;
  }
  const int num = ARRAY_SIZE(&ea);

  struct Email **ep = NULL;
  ARRAY_FOREACH(ep, &ea)
  {
    if ((*ep)->read || (*ep)->old)
      mutt_set_flag(m, *ep, MUTT_NEW, true, true);
    else
      mutt_set_flag(m, *ep, MUTT_READ, true, true);
  }
  ARRAY_FREE(&ea);

  if (priv->tag_prefix)
  {
    menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
  }
  else
  {
    resolve_email(priv, shared, RESOLVE_NEXT_UNDELETED, num);
    if (num > 1)
      menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
  }

  return FR_SUCCESS;
}

/**
 * op_toggle_mailbox_readonly - Toggle whether the mailbox will be rewritten - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_toggle_mailbox_readonly(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  mx_toggle_write(shared->mailbox);
  return FR_SUCCESS;
}

/**
 * op_undelete_message - Undelete the current entry - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_undelete_message(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  /* L10N: CHECK_ACL */
  if (!check_acl(shared->mailbox, MUTT_ACL_DELETE, _("Can't undelete message")))
    return FR_ERROR;

  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_selection(&ea, shared->mailbox_view, shared->email, priv->tag_prefix,
                   event->count);
  if (ARRAY_EMPTY(&ea))
  {
    ARRAY_FREE(&ea);
    return FR_NO_ACTION;
  }
  const int num = ARRAY_SIZE(&ea);

  mutt_emails_set_flag(shared->mailbox, &ea, MUTT_DELETE, false);
  mutt_emails_set_flag(shared->mailbox, &ea, MUTT_PURGE, false);
  ARRAY_FREE(&ea);

  if (priv->tag_prefix)
  {
    menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
  }
  else
  {
    resolve_email(priv, shared, RESOLVE_NEXT_EMAIL, num);
    if (num > 1)
      menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
  }

  return FR_SUCCESS;
}

/**
 * op_undelete_thread - Undelete all messages in thread - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_IND_UNDELETE_SUBTHREAD
 * - OP_IND_UNDELETE_THREAD
 */
static int op_undelete_thread(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  /* L10N: CHECK_ACL */
  /* L10N: Due to the implementation details we do not know whether we
     undelete zero, 1, 12, ... messages. So in English we use
     "messages". Your language might have other means to express this. */
  if (!check_acl(shared->mailbox, MUTT_ACL_DELETE, _("Can't undelete messages")))
    return FR_ERROR;

  const int op = event->op;
  const bool subthread = (op != OP_IND_UNDELETE_THREAD);
  int rc = 0;
  struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
  ea_add_selection_threads(&ea, shared->mailbox_view, shared->email,
                           priv->tag_prefix, subthread, event->count);
  const int num = ARRAY_SIZE(&ea);

  struct Email **ep = NULL;
  ARRAY_FOREACH(ep, &ea)
  {
    rc = mutt_thread_set_flag(shared->mailbox, *ep, MUTT_DELETE, false, subthread);
    if (rc == -1)
      break;
    rc = mutt_thread_set_flag(shared->mailbox, *ep, MUTT_PURGE, false, subthread);
    if (rc == -1)
      break;
  }
  ARRAY_FREE(&ea);

  if (rc == -1)
    return FR_ERROR;

  if (priv->tag_prefix)
  {
    menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
    return FR_SUCCESS;
  }

  const enum ResolveMethod rm = (op == OP_IND_UNDELETE_THREAD) ? RESOLVE_NEXT_THREAD :
                                                             RESOLVE_NEXT_SUBTHREAD;
  resolve_email(priv, shared, rm, num);
  menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
  return FR_SUCCESS;
}

/**
 * op_view_attachments - Show MIME attachments - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_view_attachments(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (!shared->email)
    return FR_NO_ACTION;

  enum FunctionRetval rc = FR_ERROR;
  struct Message *msg = mx_msg_open(shared->mailbox, shared->email);
  if (msg)
  {
    dlg_attach(fdata->n->sub, shared->mailbox_view, shared->email, msg->fp,
               shared->attach_msg);
    if (shared->email->attach_del)
    {
      shared->mailbox->changed = true;
    }
    mx_msg_close(shared->mailbox, &msg);
    rc = FR_SUCCESS;
  }
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  return rc;
}

// -----------------------------------------------------------------------------

#ifdef USE_AUTOCRYPT
/**
 * op_view_autocrypt_accounts - Manage autocrypt accounts - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_view_autocrypt_accounts(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  dlg_autocrypt();
  return FR_SUCCESS;
}
#endif

/**
 * op_imap_fetch_mail - Force retrieval of mail from IMAP server - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_imap_fetch_mail(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  if (!shared->mailbox || (shared->mailbox->type != MUTT_IMAP))
    return FR_NO_ACTION;

  imap_check_mailbox(shared->mailbox, true);
  return FR_SUCCESS;
}

/**
 * op_imap_logout_all - Logout from all IMAP servers - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_imap_logout_all(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (shared->mailbox && (shared->mailbox->type == MUTT_IMAP))
  {
    const enum MxStatus check = mx_mbox_close(shared->mailbox);
    if (check == MX_STATUS_OK)
    {
      mview_free(&shared->mailbox_view);
      /* the mailbox is closed, don't let <change-folder> close it again */
      index_shared_data_set_mview(shared, NULL);
    }
    else
    {
      if ((check == MX_STATUS_NEW_MAIL) || (check == MX_STATUS_REOPENED))
      {
        update_index(priv->menu, shared->mailbox_view, check, priv->oldcount, shared);
      }
      mutt_pattern_free(&shared->search_state->pattern);
      menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
      return FR_ERROR;
    }
  }
  imap_logout_all();
  mutt_message(_("Logged out of IMAP servers"));
  mutt_pattern_free(&shared->search_state->pattern);
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);

  return FR_SUCCESS;
}

/**
 * op_nntp_mark_newsgroup_read - Mark all articles in newsgroup as read - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_nntp_mark_newsgroup_read(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  struct Mailbox *m = shared->mailbox;
  if (!m || (m->type != MUTT_NNTP))
    return FR_NO_ACTION;

  struct NntpMboxData *mdata = m->mdata;
  if (mutt_newsgroup_catchup(m, mdata->adata, mdata->group))
    menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);

  return FR_SUCCESS;
}

/**
 * op_nntp_get_children - Get all children of the current message - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_IND_NNTP_GET_CHILDREN
 * - OP_IND_NNTP_RECONSTRUCT_THREAD
 */
static int op_nntp_get_children(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  struct Mailbox *m = shared->mailbox;
  if (m->type != MUTT_NNTP)
    return FR_ERROR;

  struct Email *e = shared->email;
  if (!e)
    return FR_NO_ACTION;

  char buf[PATH_MAX] = { 0 };
  int oldmsgcount = m->msg_count;
  int oldindex = e->index;
  int rc = 0;

  if (!e->env->message_id)
  {
    mutt_error(_("No Message-ID. Unable to perform operation."));
    return FR_ERROR;
  }

  mutt_message(_("Fetching message headers..."));
  if (!m->id_hash)
    m->id_hash = mutt_make_id_hash(m);
  mutt_str_copy(buf, e->env->message_id, sizeof(buf));

  const int op = event->op;
  /* trying to find msgid of the root message */
  if (op == OP_IND_NNTP_RECONSTRUCT_THREAD)
  {
    struct ListNode *ref = NULL;
    STAILQ_FOREACH(ref, &e->env->references, entries)
    {
      if (!mutt_hash_find(m->id_hash, ref->data))
      {
        rc = nntp_check_msgid(m, ref->data);
        if (rc < 0)
          return FR_ERROR;
      }

      /* the last msgid in References is the root message */
      if (!STAILQ_NEXT(ref, entries))
        mutt_str_copy(buf, ref->data, sizeof(buf));
    }
  }

  /* fetching all child messages */
  rc = nntp_check_children(m, buf);

  /* at least one message has been loaded */
  if (m->msg_count > oldmsgcount)
  {
    bool verbose = m->verbose;

    if (rc < 0)
      m->verbose = false;

    struct MailboxView *mv = shared->mailbox_view;
    mutt_sort_headers(mv, (op == OP_IND_NNTP_RECONSTRUCT_THREAD));
    m->verbose = verbose;

    /* if the root message was retrieved, move to it */
    struct Email *e2 = mutt_hash_find(m->id_hash, buf);
    if (e2)
    {
      menu_set_index(priv->menu, e2->vnum);
    }
    else
    {
      /* try to restore old position */
      for (int i = 0; i < m->msg_count; i++)
      {
        e2 = m->emails[i];
        if (!e2)
          break;
        if (e2->index == oldindex)
        {
          menu_set_index(priv->menu, e2->vnum);
          /* as an added courtesy, recenter the menu
           * with the current entry at the middle of the screen */
          menu_current_middle(priv->menu);
        }
      }
    }
    menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  }
  else if (rc >= 0)
  {
    mutt_error(_("No deleted messages found in the thread"));
    return FR_ERROR;
  }

  return FR_SUCCESS;
}

/**
 * op_nntp_get_message - Get parent of the current message - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_IND_NNTP_GET_MESSAGE
 * - OP_IND_NNTP_GET_PARENT
 */
static int op_nntp_get_message(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  struct Mailbox *m = shared->mailbox;
  if (m->type != MUTT_NNTP)
    return FR_SUCCESS;

  int rc = FR_ERROR;
  struct Buffer *buf = buf_pool_get();

  const int op = event->op;
  if (op == OP_IND_NNTP_GET_MESSAGE)
  {
    if ((mw_get_field(_("Enter Message-ID: "), buf, MUTT_COMP_NONE, HC_OTHER, NULL, NULL) != 0) ||
        buf_is_empty(buf))
    {
      goto done;
    }
  }
  else
  {
    struct Email *e = shared->email;
    if (!e || STAILQ_EMPTY(&e->env->references))
    {
      mutt_error(_("Article has no parent reference"));
      goto done;
    }
    buf_strcpy(buf, STAILQ_FIRST(&e->env->references)->data);
  }

  if (!m->id_hash)
    m->id_hash = mutt_make_id_hash(m);
  struct Email *e = mutt_hash_find(m->id_hash, buf_string(buf));
  if (e)
  {
    if (e->vnum != -1)
    {
      menu_set_index(priv->menu, e->vnum);
    }
    else if (e->collapsed)
    {
      mutt_uncollapse_thread(e);
      mutt_set_vnum(m);
      menu_set_index(priv->menu, e->vnum);
    }
    else
    {
      mutt_error(_("Message is not visible in limited view"));
    }
  }
  else
  {
    mutt_message(_("Fetching %s from server..."), buf_string(buf));
    int rc2 = nntp_check_msgid(m, buf_string(buf));
    if (rc2 == 0)
    {
      e = m->emails[m->msg_count - 1];
      struct MailboxView *mv = shared->mailbox_view;
      mutt_sort_headers(mv, false);
      menu_set_index(priv->menu, e->vnum);
      menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
      rc = FR_SUCCESS;
    }
    else if (rc2 > 0)
    {
      mutt_error(_("Article %s not found on the server"), buf_string(buf));
    }
  }

done:
  buf_pool_release(&buf);
  return rc;
}

/**
 * op_change_group - Open a different newsgroup - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_IND_CHANGE_NEWSGROUP
 * - OP_IND_CHANGE_NEWSGROUP_READONLY
 */
static int op_change_group(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct NntpModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_NNTP);
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  struct Buffer *folderbuf = buf_pool_get();
  buf_alloc(folderbuf, PATH_MAX);

  OptNews = false;
  bool read_only;
  char *cp = NULL;
  const bool c_read_only = cs_subset_bool(shared->sub, "read_only");
  const int op = event->op;
  if (shared->attach_msg || c_read_only || (op == OP_IND_CHANGE_NEWSGROUP_READONLY))
  {
    cp = _("Open newsgroup in read-only mode");
    read_only = true;
  }
  else
  {
    cp = _("Open newsgroup");
    read_only = false;
  }

  const bool c_change_folder_next = cs_subset_bool(shared->sub, "change_folder_next");
  if (c_change_folder_next && shared->mailbox && !buf_is_empty(&shared->mailbox->pathbuf))
  {
    buf_strcpy(folderbuf, mailbox_path(shared->mailbox));
    pretty_mailbox(folderbuf);
  }

  OptNews = true;
  const char *const c_news_server = cs_subset_string(shared->sub, "news_server");
  if (!mod_data->current_news_srv)
    mod_data->current_news_srv = nntp_select_server(shared->mailbox, c_news_server, false);
  if (!mod_data->current_news_srv)
    goto changefoldercleanup2;

  nntp_mailbox(shared->mailbox, folderbuf->data, folderbuf->dsize);

  if (mw_enter_fname(cp, folderbuf, true, shared->mailbox, false, NULL, NULL,
                     MUTT_SEL_NONE) == -1)
  {
    goto changefoldercleanup2;
  }

  /* Selected directory is okay, let's save it. */
  mutt_browser_select_dir(buf_string(folderbuf));

  if (buf_is_empty(folderbuf))
  {
    msgwin_clear_text(NULL);
    goto changefoldercleanup2;
  }

  struct Mailbox *m = mx_mbox_find2(buf_string(folderbuf));
  if (m)
  {
    change_folder_mailbox(priv->menu, m, &priv->oldcount, shared, read_only);
  }
  else
  {
    change_folder_string(priv->menu, folderbuf, &priv->oldcount, shared, read_only);
  }
  struct MuttWindow *dlg = dialog_find(priv->win_index);
  dlg->help_data = IndexNewsHelp;

changefoldercleanup2:
  buf_pool_release(&folderbuf);
  return FR_SUCCESS;
}

/**
 * op_nntp_post - Followup to newsgroup - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_INM_NNTP_FOLLOWUP_MESSAGE
 * - OP_INM_NNTP_FORWARD_TO_GROUP
 * - OP_IND_NNTP_POST_MESSAGE
 */
static int op_nntp_post(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (!shared->email)
    return FR_NO_ACTION;

  const int op = event->op;
  if ((op != OP_INM_NNTP_FOLLOWUP_MESSAGE) || !shared->email->env->followup_to ||
      !mutt_istr_equal(shared->email->env->followup_to, "poster") ||
      (query_quadoption(_("Reply by mail as poster prefers?"), shared->sub,
                        "followup_to_poster") != MUTT_YES))
  {
    if (shared->mailbox && (shared->mailbox->type == MUTT_NNTP) &&
        !((struct NntpMboxData *) shared->mailbox->mdata)->allowed &&
        (query_quadoption(_("Posting to this group not allowed, may be moderated. Continue?"),
                          shared->sub, "post_moderated") != MUTT_YES))
    {
      return FR_ERROR;
    }
    if (op == OP_IND_NNTP_POST_MESSAGE)
    {
      mutt_send_message(SEND_NEWS, NULL, NULL, shared->mailbox, NULL, shared->sub);
    }
    else
    {
      struct EmailArray ea = ARRAY_HEAD_INITIALIZER;
      ea_add_tagged(&ea, shared->mailbox_view, shared->email, priv->tag_prefix);
      mutt_send_message(((op == OP_INM_NNTP_FOLLOWUP_MESSAGE) ? SEND_REPLY : SEND_FORWARD) | SEND_NEWS,
                        NULL, NULL, shared->mailbox, &ea, shared->sub);
      ARRAY_FREE(&ea);
    }
    menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
    return FR_SUCCESS;
  }

  struct KeyEvent event_r = { 0, OP_INM_REPLY_TO_SENDER };
  return op_reply_to_sender(fdata, &event_r);
}

#ifdef USE_NOTMUCH
/**
 * op_fetch_entire_thread - Read entire thread of the current message - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_fetch_entire_thread(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  if (shared->mailbox->type != MUTT_NOTMUCH)
  {
    if (!shared->email || !shared->email->env || !shared->email->env->message_id)
    {
      mutt_message(_("No virtual folder and no Message-ID, aborting"));
      return FR_ERROR;
    } // no virtual folder, but we have Message-ID, reconstruct thread on-the-fly

    struct Buffer *buf = buf_pool_get();
    buf_alloc(buf, PATH_MAX);
    buf_addstr(buf, "id:");

    int msg_id_offset = 0;
    if ((shared->email->env->message_id)[0] == '<')
      msg_id_offset = 1;

    buf_addstr(buf, shared->email->env->message_id + msg_id_offset);

    size_t len = buf_len(buf);
    ASSERT(len > 0);
    if (buf->data[len - 1] == '>')
      buf->data[len - 1] = '\0';

    change_folder_notmuch(priv->menu, buf->data, buf->dsize, &priv->oldcount, shared, false);
    buf_pool_release(&buf);

    // If notmuch doesn't contain the message, we're left in an empty
    // vfolder. No messages are found, but nm_read_entire_thread assumes
    // a valid Message-ID and will throw a segfault.
    //
    // To prevent that, stay in the empty vfolder and print an error.
    if (!shared->mailbox)
      return FR_ERROR;

    if (shared->mailbox->msg_count == 0)
    {
      mutt_error(_("failed to find message in notmuch database. try running 'notmuch new'."));
      return FR_ERROR;
    }
  }
  priv->oldcount = shared->mailbox->msg_count;
  int index = menu_get_index(priv->menu);
  struct Email *e_oldcur = mutt_get_virt_email(shared->mailbox, index);
  if (!e_oldcur)
    return FR_ERROR;

  if (nm_read_entire_thread(shared->mailbox, e_oldcur) < 0)
  {
    mutt_message(_("Failed to read thread, aborting"));
    return FR_ERROR;
  }

  // nm_read_entire_thread() may modify msg_count and menu won't be updated.
  priv->menu->max = shared->mailbox->msg_count;

  if (priv->oldcount < shared->mailbox->msg_count)
  {
    /* nm_read_entire_thread() triggers mutt_sort_headers() if necessary */
    index = e_oldcur->vnum;
    if (e_oldcur->collapsed || shared->mailbox_view->collapsed)
    {
      index = mutt_uncollapse_thread(e_oldcur);
      mutt_set_vnum(shared->mailbox);
    }
    menu_set_index(priv->menu, index);
    menu_queue_redraw(priv->menu, MENU_REDRAW_INDEX);
  }

  return FR_SUCCESS;
}

/**
 * op_vfolder_create_from_query - Generate virtual folder from query - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_INN_VFOLDER_CREATE_FROM_QUERY
 * - OP_INN_VFOLDER_CREATE_FROM_QUERY_READONLY
 */
static int op_vfolder_create_from_query(struct IndexFunctionData *fdata,
                                      const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  int rc = FR_SUCCESS;
  struct Buffer *buf = buf_pool_get();

  if ((mw_get_field("Query: ", buf, MUTT_COMP_NONE, HC_OTHER, &CompleteNmQueryOps, NULL) != 0) ||
      buf_is_empty(buf))
  {
    mutt_message(_("No query, aborting"));
    rc = FR_NO_ACTION;
    goto done;
  }

  // Keep copy of user's query to name the mailbox
  char *query_unencoded = buf_strdup(buf);

  buf_alloc(buf, PATH_MAX);
  const int op = event->op;
  struct Mailbox *m_query = change_folder_notmuch(priv->menu, buf->data, buf->dsize,
                                                  &priv->oldcount, shared,
                                                  (op == OP_INN_VFOLDER_CREATE_FROM_QUERY_READONLY));
  if (m_query)
  {
    FREE(&m_query->name);
    m_query->name = query_unencoded;
    query_unencoded = NULL;
    rc = FR_SUCCESS;
  }
  else
  {
    FREE(&query_unencoded);
  }

done:
  buf_pool_release(&buf);
  return rc;
}

/**
 * op_vfolder_window - Shifts virtual folder time window - Implements ::index_function_t - @ingroup index_function_api
 *
 * This function handles:
 * - OP_INN_VFOLDER_SHIFT_WINDOW_BACK
 * - OP_INN_VFOLDER_SHIFT_WINDOW_FORWARD
 * - OP_INN_VFOLDER_RESET_WINDOW
 */
static int op_vfolder_window(struct IndexFunctionData *fdata,
                                    const struct KeyEvent *event)
{
  struct IndexSharedData *shared = fdata->shared;
  struct IndexPrivateData *priv = fdata->priv;
  // Common guard clauses.
  if (!nm_query_window_available())
  {
    mutt_message(_("Windowed queries disabled"));
    return FR_ERROR;
  }
  const char *const c_nm_query_window_current_search = cs_subset_string(shared->sub, "nm_query_window_current_search");
  if (!c_nm_query_window_current_search)
  {
    mutt_message(_("No notmuch vfolder currently loaded"));
    return FR_ERROR;
  }

  // Call the specific operation.
  switch (event->op)
  {
    case OP_INN_VFOLDER_SHIFT_WINDOW_BACK:
      nm_query_window_backward();
      break;
    case OP_INN_VFOLDER_SHIFT_WINDOW_FORWARD:
      nm_query_window_forward();
      break;
    case OP_INN_VFOLDER_RESET_WINDOW:
      nm_query_window_reset();
      break;

    default:
      break;
  }

  // Common query window folder change.
  char buf[PATH_MAX] = { 0 };
  mutt_str_copy(buf, c_nm_query_window_current_search, sizeof(buf));
  change_folder_notmuch(priv->menu, buf, sizeof(buf), &priv->oldcount, shared, false);

  return FR_SUCCESS;
}
#endif

/**
 * op_pop_fetch_mail - Retrieve mail from POP server - Implements ::index_function_t - @ingroup index_function_api
 */
static int op_pop_fetch_mail(struct IndexFunctionData *fdata, const struct KeyEvent *event)
{
  struct IndexPrivateData *priv = fdata->priv;
  pop_fetch_mail();
  menu_queue_redraw(priv->menu, MENU_REDRAW_FULL);
  return FR_SUCCESS;
}

// -----------------------------------------------------------------------------

/**
 * prereq - Check the pre-requisites for a function
 * @param shared Index shared data
 * @param menu   Current Menu
 * @param checks Checks to perform, see #CheckFlags
 * @retval true The checks pass successfully
 */
static bool prereq(struct IndexSharedData *shared, struct Menu *menu, CheckFlags checks)
{
  bool result = true;
  struct MailboxView *mv = shared->mailbox_view;

  if (checks & (CHECK_MSGCOUNT | CHECK_VISIBLE | CHECK_READONLY))
    checks |= CHECK_IN_MAILBOX;

  if ((checks & CHECK_IN_MAILBOX) && (!mv || !mv->mailbox))
  {
    mutt_error(_("No mailbox is open"));
    result = false;
  }

  if (result && (checks & CHECK_MSGCOUNT) && (mv->mailbox->msg_count == 0))
  {
    mutt_error(_("There are no messages"));
    result = false;
  }

  int index = menu_get_index(menu);
  if (result && (checks & CHECK_VISIBLE) &&
      ((index < 0) || (index >= mv->mailbox->vcount)))
  {
    mutt_error(_("No visible messages"));
    result = false;
  }

  if (result && (checks & CHECK_READONLY) && mv->mailbox->readonly)
  {
    mutt_error(_("Mailbox is read-only"));
    result = false;
  }

  if (result && (checks & CHECK_ATTACH) && shared->attach_msg)
  {
    mutt_error(_("Function not permitted in attach-message mode"));
    result = false;
  }

  if (!result)
    mutt_flushinp();

  return result;
}

/**
 * IndexFunctions - All the NeoMutt functions that the Index supports
 */
static const struct IndexFunction IndexFunctions[] = {
  // clang-format off
  { OP_ATS_EDIT_CONTENT_TYPE,                   op_edit_content_type,              CHECK_ATTACH | CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_BRO_NNTP_MARK_NEWSGROUP_READ,            op_nntp_mark_newsgroup_read,       CHECK_ATTACH | CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY },
  { OP_GDL_EXIT,                                op_exit,                           CHECK_NONE },
  { OP_GDL_QUIT,                                op_quit,                           CHECK_NONE },
  { OP_GEN_PIPE_ENTRY,                          op_pipe_entry,                     CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_GEN_PRINT_ENTRY,                         op_print_entry,                    CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_GSL_ACTIVATE_ENTRY,                      op_display_message,                CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_GSL_SELECT_ENTRY_BY_NUMBER,              op_jump,                           CHECK_IN_MAILBOX },
  { OP_GSL_SELECT_NEXT_ENTRY,                   op_select_next_entry,              CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_GSL_SELECT_PREVIOUS_ENTRY,               op_select_previous_entry,          CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_GSR_SEARCH_BACKWARD,                     op_search,                         CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_GSR_SEARCH_FORWARD,                      op_search,                         CHECK_IN_MAILBOX },
  { OP_GSR_SEARCH_NEXT,                         op_search,                         CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_GSR_SEARCH_PREVIOUS,                     op_search,                         CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_GTG_APPLY_TO_TAGGED_END,                 op_apply_to_tagged_end,            CHECK_NONE },
  { OP_GTG_TAG_PATTERN,                         op_tag_pattern,                    CHECK_IN_MAILBOX },
  { OP_GTG_TOGGLE_TAG,                          op_toggle_tag,                     CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_GTG_UNTAG_PATTERN,                       op_untag_pattern,                  CHECK_IN_MAILBOX },
  { OP_GTR_FOLD_ALL_TREES,                      op_fold_all_trees,                 CHECK_IN_MAILBOX },
  { OP_GTR_FOLD_TREE,                           op_fold_tree,                      CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_GTR_SELECT_NEXT_SUBTREE,                 op_select_next_thread,             CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_GTR_SELECT_NEXT_TREE,                    op_select_next_thread,             CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_GTR_SELECT_PREVIOUS_SUBTREE,             op_select_next_thread,             CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_GTR_SELECT_PREVIOUS_TREE,                op_select_next_thread,             CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_GTR_SELECT_TREE_PARENT_ENTRY,            op_select_root_message,            CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_GTR_SELECT_TREE_ROOT_ENTRY,              op_select_root_message,            CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_GTR_TOGGLE_ALL_TREES,                    op_toggle_all_trees,               CHECK_IN_MAILBOX },
  { OP_GTR_TOGGLE_TAG_SUBTREE,                  op_toggle_tag_tree,                CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_GTR_TOGGLE_TAG_TREE,                     op_toggle_tag_tree,                CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_GTR_TOGGLE_TREE,                         op_toggle_tree,                    CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_GTR_UNFOLD_ALL_TREES,                    op_unfold_all_trees,               CHECK_IN_MAILBOX },
  { OP_GTR_UNFOLD_TREE,                         op_unfold_tree,                    CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_GVW_LIMIT_ENTRIES,                       op_limit,                          CHECK_IN_MAILBOX },
  { OP_GVW_SHOW_LIMIT,                          op_show_limit,                     CHECK_IN_MAILBOX },
  { OP_GVW_SORT_ENTRIES,                        op_sort_entries,                   CHECK_NONE },
  { OP_GVW_SORT_ENTRIES_REVERSE,                op_sort_entries,                   CHECK_NONE },
  { OP_IND_BREAK_THREAD,                        op_break_thread,                   CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY | CHECK_VISIBLE },
  { OP_IND_BROWSE_MAILBOXES,                    op_change_folder,                  CHECK_NONE },
  { OP_IND_BROWSE_MAILBOXES_READONLY,           op_change_folder,                  CHECK_NONE },
  { OP_IND_CHANGE_MAILBOX,                      op_change_folder,                  CHECK_NONE },
  { OP_IND_CHANGE_MAILBOX_READONLY,             op_change_folder,                  CHECK_NONE },
  { OP_IND_CHANGE_NEWSGROUP,                    op_change_group,                   CHECK_NONE },
  { OP_IND_CHANGE_NEWSGROUP_READONLY,           op_change_group,                   CHECK_NONE },
  { OP_IND_COMPOSE_MESSAGE,                     op_compose_message,                CHECK_ATTACH },
  { OP_IND_COPY_MESSAGE,                        op_copy_message,                   CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_COPY_MESSAGE_DECODED,                op_copy_message,                   CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_COPY_MESSAGE_DECRYPTED,              op_copy_message,                   CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_CREATE_ALIAS,                        op_create_alias,                   CHECK_NONE },
  { OP_IND_CREATE_MESSAGE_HOTKEY,               op_create_message_hotkey,          CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_DELETE_MESSAGE,                      op_delete_message,                 CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY | CHECK_VISIBLE },
  { OP_IND_DELETE_PATTERN,                      op_delete_pattern,                 CHECK_ATTACH | CHECK_IN_MAILBOX | CHECK_READONLY },
  { OP_IND_DELETE_SUBTHREAD,                    op_delete_thread,                  CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY | CHECK_VISIBLE },
  { OP_IND_DELETE_THREAD,                       op_delete_thread,                  CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY | CHECK_VISIBLE },
  { OP_IND_DISPLAY_MESSAGE,                     op_display_message,                CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_DISPLAY_MESSAGE_HEADERS,             op_display_message,                CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_EDIT_RAW_MESSAGE,                    op_edit_raw_message,               CHECK_ATTACH | CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY | CHECK_VISIBLE },
  { OP_IND_EDIT_RAW_MESSAGE_READONLY,           op_edit_raw_message,               CHECK_ATTACH | CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_EDIT_TAGS,                           op_edit_tags,                      CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY | CHECK_VISIBLE },
  { OP_IND_EDIT_TAGS_THEN_HIDE,                 op_edit_tags,                      CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY | CHECK_VISIBLE },
  { OP_IND_EDIT_X_LABEL,                        op_edit_x_label,                   CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY | CHECK_VISIBLE },
  { OP_IND_HIDE_MESSAGE,                        op_hide_message,                   CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_IMAP_FETCH_MAIL,                     op_imap_fetch_mail,                CHECK_NONE },
  { OP_IND_IMAP_LOGOUT_ALL,                     op_imap_logout_all,                CHECK_NONE },
  { OP_IND_LIMIT_THREAD,                        op_limit,                          CHECK_IN_MAILBOX },
  { OP_IND_LINK_THREADS,                        op_link_threads,                   CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY | CHECK_VISIBLE },
  { OP_IND_MARK_SUBTHREAD_READ,                 op_mark_thread_read,               CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY | CHECK_VISIBLE },
  { OP_IND_MARK_THREAD_READ,                    op_mark_thread_read,               CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY | CHECK_VISIBLE },
  { OP_IND_MOVE_MESSAGE,                        op_copy_message,                   CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_MOVE_MESSAGE_DECODED,                op_copy_message,                   CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_MOVE_MESSAGE_DECRYPTED,              op_copy_message,                   CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_NNTP_GET_CHILDREN,                   op_nntp_get_children,              CHECK_ATTACH | CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_NNTP_GET_MESSAGE,                    op_nntp_get_message,               CHECK_ATTACH | CHECK_IN_MAILBOX },
  { OP_IND_NNTP_GET_PARENT,                     op_nntp_get_message,               CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_NNTP_POST_MESSAGE,                   op_nntp_post,                      CHECK_ATTACH | CHECK_IN_MAILBOX },
  { OP_IND_NNTP_RECONSTRUCT_THREAD,             op_nntp_get_children,              CHECK_ATTACH | CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY | CHECK_VISIBLE },
  { OP_IND_POP_FETCH_MAIL,                      op_pop_fetch_mail,                 CHECK_ATTACH },
  { OP_IND_PURGE_MESSAGE,                       op_delete_message,                 CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY | CHECK_VISIBLE },
  { OP_IND_PURGE_PATTERN,                       op_delete_pattern,                 CHECK_ATTACH | CHECK_IN_MAILBOX | CHECK_READONLY },
  { OP_IND_PURGE_SUBTHREAD,                     op_delete_thread,                  CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY | CHECK_VISIBLE },
  { OP_IND_PURGE_THREAD,                        op_delete_thread,                  CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY | CHECK_VISIBLE },
  { OP_IND_RECALL_DRAFT_MESSAGE,                op_recall_draft_message,           CHECK_ATTACH },
  { OP_IND_SELECT_NEXT_NEW_ENTRY,               op_select_entry,                   CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_SELECT_NEXT_NEW_OR_UNREAD_ENTRY,     op_select_entry,                   CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_SELECT_NEXT_UNDELETED_ENTRY,         op_select_next_undeleted,          CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_SELECT_NEXT_UNREAD_ENTRY,            op_select_entry,                   CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_SELECT_NEXT_UNREAD_MAILBOX,          op_select_next_unread_mailbox,     CHECK_IN_MAILBOX },
  { OP_IND_SELECT_PREVIOUS_NEW_ENTRY,           op_select_entry,                   CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_SELECT_PREVIOUS_NEW_OR_UNREAD_ENTRY, op_select_entry,                   CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_SELECT_PREVIOUS_UNDELETED_ENTRY,     op_select_previous_undeleted,      CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_SELECT_PREVIOUS_UNREAD_ENTRY,        op_select_entry,                   CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_SELECT_PREVIOUS_UNREAD_MAILBOX,      op_select_previous_unread_mailbox, CHECK_IN_MAILBOX },
  { OP_IND_SEND_PGP_KEY,                        op_send_pgp_key,                   CHECK_ATTACH },
  { OP_IND_SET_FLAG,                            op_set_flag,                       CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_SHOW_MAILBOXES,                      op_show_mailboxes,                 CHECK_NONE },
  { OP_IND_SHOW_SENDER_ADDRESS,                 op_show_sender_address,            CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_SYNC_MAILBOX,                        op_sync_mailbox,                   CHECK_NONE },
  { OP_IND_TOGGLE_IMPORTANT_FLAG,               op_toggle_important_flag,          CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY | CHECK_VISIBLE },
  { OP_IND_TOGGLE_MAILBOX_READONLY,             op_toggle_mailbox_readonly,        CHECK_IN_MAILBOX },
  { OP_IND_TOGGLE_NEW_FLAG,                     op_toggle_new_flag,                CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY | CHECK_VISIBLE },
  { OP_IND_TOGGLE_READ_MESSAGES,                op_limit,                          CHECK_IN_MAILBOX },
  { OP_IND_UNDELETE_MESSAGE,                    op_undelete_message,               CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY | CHECK_VISIBLE },
  { OP_IND_UNDELETE_PATTERN,                    op_undelete_pattern,               CHECK_IN_MAILBOX | CHECK_READONLY },
  { OP_IND_UNDELETE_SUBTHREAD,                  op_undelete_thread,                CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY | CHECK_VISIBLE },
  { OP_IND_UNDELETE_THREAD,                     op_undelete_thread,                CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_READONLY | CHECK_VISIBLE },
  { OP_IND_UNSET_FLAG,                          op_set_flag,                       CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_IND_VIEW_ADDRESS_QUERY,                  op_view_address_query,             CHECK_ATTACH },
  { OP_IND_VIEW_ALIASES,                        op_view_aliases,                   CHECK_NONE },
  { OP_IND_VIEW_ATTACHMENTS,                    op_view_attachments,               CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
#ifdef USE_AUTOCRYPT
  { OP_IND_VIEW_AUTOCRYPT_ACCOUNTS,             op_view_autocrypt_accounts,        CHECK_NONE },
#endif
  { OP_IND_VIEW_LIST_ACTIONS,                   op_view_list_actions,              CHECK_ATTACH | CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_INM_BOUNCE_MESSAGE,                      op_bounce_message,                 CHECK_ATTACH | CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_INM_COMPOSE_TO_SENDER,                   op_compose_to_sender,              CHECK_ATTACH | CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_INM_EXTRACT_KEYS,                        op_extract_keys,                   CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_INM_FORWARD_MESSAGE,                     op_forward_message,                CHECK_ATTACH | CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_INM_NNTP_FOLLOWUP_MESSAGE,               op_nntp_post,                      CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_INM_NNTP_FORWARD_TO_GROUP,               op_nntp_post,                      CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_INM_REPLY_TO_ALL,                        op_reply_to_all,                   CHECK_ATTACH | CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_INM_REPLY_TO_GROUP_CHAT,                 op_reply_to_all,                   CHECK_ATTACH | CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_INM_REPLY_TO_LIST,                       op_reply_to_list,                  CHECK_ATTACH | CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_INM_REPLY_TO_SENDER,                     op_reply_to_sender,                CHECK_ATTACH | CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_INM_RESEND_MESSAGE,                      op_resend_message,                 CHECK_ATTACH | CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_INM_TEST_FOR_INLINE_PGP,                 op_test_for_inline_pgp,            CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
#ifdef USE_NOTMUCH
  { OP_INN_FETCH_ENTIRE_THREAD,                 op_fetch_entire_thread,            CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_INN_VFOLDER_CREATE_FROM_QUERY,           op_vfolder_create_from_query,      CHECK_NONE },
  { OP_INN_VFOLDER_CREATE_FROM_QUERY_READONLY,  op_vfolder_create_from_query,      CHECK_NONE },
  { OP_INN_VFOLDER_RESET_WINDOW,                op_vfolder_window,                 CHECK_IN_MAILBOX },
  { OP_INN_VFOLDER_SHIFT_WINDOW_BACK,           op_vfolder_window,                 CHECK_IN_MAILBOX },
  { OP_INN_VFOLDER_SHIFT_WINDOW_FORWARD,        op_vfolder_window,                 CHECK_IN_MAILBOX },
#endif
  { OP_LIS_LIST_SUBSCRIBE,                      op_list_subscribe,                 CHECK_ATTACH | CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { OP_LIS_LIST_UNSUBSCRIBE,                    op_list_unsubscribe,               CHECK_ATTACH | CHECK_IN_MAILBOX | CHECK_MSGCOUNT | CHECK_VISIBLE },
  { 0, NULL, CHECK_NONE },
  // clang-format on
};

/**
 * index_mouse_translate - Translate a mouse event for the Index window
 * @param win           Index Window (the WT_MENU window of the dialog)
 * @param event         KeyEvent (may be a mouse event)
 * @param[out] consumed_only Set true if the event was a click that only moved
 *                           the highlight (caller should consume it)
 * @retval op Translated opcode (e.g. #OP_GSL_ACTIVATE_ENTRY) or #OP_NULL
 *
 * A single click on a different entry moves the highlight and returns #OP_NULL
 * with @a consumed_only set.  A double-click, or a click on the already-selected
 * entry, returns #OP_GSL_ACTIVATE_ENTRY (the "open" action, handled by the
 * Index function table).  Wheel events and clicks outside the index return
 * #OP_NULL with @a consumed_only clear so the downstream dispatchers can handle
 * them.  Returns #OP_NULL when the event is not a mouse event.
 */
static int index_mouse_translate(struct MuttWindow *win,
                                 const struct KeyEvent *event, bool *consumed_only)
{
  if (consumed_only)
    *consumed_only = false;

  if (!win || !event || !win->parent || !win->parent->wdata)
    return OP_NULL;

  /* Only mouse events are handled here. */
  if ((event->op < OP_MOUSE_CLICK) || (event->op > OP_MOUSE_WHEEL_DOWN))
    return OP_NULL;

  /* Wheel scrolling is handled by the generic Menu dispatcher. */
  if ((event->op == OP_MOUSE_WHEEL_UP) || (event->op == OP_MOUSE_WHEEL_DOWN))
    return OP_NULL;

  struct IndexPrivateData *priv = win->parent->wdata;
  struct Menu *menu = priv->menu;
  if (!menu || !menu->win)
    return OP_NULL;

  /* Click / double-click: hit-test against the visible entries. */
  const int new_index = menu_get_index_by_coords(menu, event->mouse_row, event->mouse_col);
  if (new_index < 0)
    return OP_NULL; /* click outside the index */

  const int old_index = menu_get_index(menu);
  menu_set_index(menu, new_index);

  if ((new_index == old_index) || (event->op == OP_MOUSE_DOUBLE_CLICK))
    return OP_GSL_ACTIVATE_ENTRY; /* open the entry */

  /* Single click on a different entry: the highlight has been moved, consume. */
  if (consumed_only)
    *consumed_only = true;
  return OP_NULL;
}

/**
 * index_function_dispatcher - Perform an Index function - Implements ::function_dispatcher_t - @ingroup dispatcher_api
 */
int index_function_dispatcher(struct MuttWindow *win, const struct KeyEvent *event)
{
  // The Dispatcher may be called on any Window in the Dialog
  struct MuttWindow *dlg = dialog_find(win);
  if (!event || !dlg || !dlg->wdata || !win->parent || !win->parent->wdata)
  {
    dispatcher_flush_on_error(FR_ERROR);
    return FR_ERROR;
  }

  struct IndexPrivateData *priv = win->parent->wdata;
  struct IndexSharedData *shared = dlg->wdata;

  /* Translate a mouse event for the Index before dispatching.  A single click
   * that only moved the highlight is consumed without opening.  A click on the
   * current entry or a double-click translates to OP_GSL_ACTIVATE_ENTRY. */
  bool consumed_only = false;
  int translated_op = index_mouse_translate(win, event, &consumed_only);
  if (consumed_only)
  {
    window_redraw(NULL);
    return FR_SUCCESS;
  }

  /* If the event was translated, run the dispatcher against a local copy with
   * the new opcode so the function table sees OP_GSL_ACTIVATE_ENTRY, not
   * OP_MOUSE_*. */
  struct KeyEvent translated_event = *event;
  if (translated_op != OP_NULL)
    translated_event.op = translated_op;
  const struct KeyEvent *ev = (translated_op != OP_NULL) ? &translated_event : event;

  const int op = ev->op;

  struct IndexModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_INDEX);

  struct IndexFunctionData fdata = {
    .n = NeoMutt,
    .mod_data = mod_data,
    .shared = shared,
    .priv = priv,
  };

  int rc = FR_UNKNOWN;
  for (size_t i = 0; IndexFunctions[i].op != OP_NULL; i++)
  {
    const struct IndexFunction *fn = &IndexFunctions[i];
    if (fn->op == op)
    {
      if (!prereq(shared, priv->menu, fn->flags))
      {
        rc = FR_ERROR;
        break;
      }
      rc = fn->function(&fdata, ev);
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

/**
 * index_get_menu_definition - Get the Index Menu Definition
 * @retval ptr Index Menu Definition
 */
struct MenuDefinition *index_get_menu_definition(void)
{
  struct IndexModuleData *mod_data = neomutt_get_module_data(NeoMutt, MODULE_ID_INDEX);
  ASSERT(mod_data);

  return mod_data->md_index;
}
