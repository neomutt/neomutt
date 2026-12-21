/**
 * @file
 * Parse key binding commands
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

#ifndef MUTT_KEY_COMMANDS_H
#define MUTT_KEY_COMMANDS_H

#include "core/lib.h"
#include "keymap.h"

struct Buffer;
struct MenuDefinition;
struct MenuDefinitionArray;
struct ParseContext;
struct ParseError;

enum CommandResult km_bind      (const struct MenuDefinition *md, const char *key_str, int op, char *macro, char *desc, struct Buffer *err);
enum CommandResult km_bind_flags(const struct MenuDefinition *md, const char *key_str, int op, char *macro, char *desc, KeymapFlags flags, struct Buffer *err);
char *             parse_keymap(const struct Command *cmd, struct MenuDefinitionArray *mda, struct Buffer *line, struct Buffer *err);
void               parse_menu  (struct MenuDefinitionArray *menus, const char *s, struct Buffer *err);

enum CommandResult parse_bind  (const struct Command *cmd, struct Buffer *line, const struct ParseContext *pc, struct ParseError *pe);
enum CommandResult parse_exec  (const struct Command *cmd, struct Buffer *line, const struct ParseContext *pc, struct ParseError *pe);
enum CommandResult parse_macro (const struct Command *cmd, struct Buffer *line, const struct ParseContext *pc, struct ParseError *pe);
enum CommandResult parse_push  (const struct Command *cmd, struct Buffer *line, const struct ParseContext *pc, struct ParseError *pe);
enum CommandResult parse_unbind(const struct Command *cmd, struct Buffer *line, const struct ParseContext *pc, struct ParseError *pe);

#endif /* MUTT_KEY_COMMANDS_H */
