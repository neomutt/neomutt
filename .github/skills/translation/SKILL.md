---
name: translation
description: Update missing or fuzzy NeoMutt gettext translations in a specified locale, maintain its translator glossary, and prepare changes for human review.
---

# NeoMutt translation

Translate the requested `po/<locale>.po` catalog, not the application source.
If the locale or scope is unclear, ask before editing. Do not commit unless
asked.

## Define and freeze the scope

Confirm both the locale and one explicit entry scope before changing anything:

- `empty` / untranslated: entries in which at least one required `msgstr`
  is empty, regardless of `fuzzy` status.  This includes a fuzzy entry whose
  singular `msgstr` is empty and a partially filled plural entry; do not
  exclude empty-fuzzy entries.
- `fuzzy`: entries marked `fuzzy`, whether or not their `msgstr` is populated.
- `both`: the union of `empty` and `fuzzy`; process each entry once.
- `exact`: a user-provided list or set of message identifiers.

For `empty`, distinguish a completely empty entry (no filled forms) from a
partially filled plural entry (one or more required forms are filled and one
or more are empty).  In an empty scope, fill only missing forms; preserve every
already populated `msgstr` and fuzzy guess.  In a fuzzy scope, selected fuzzy
guesses are expected to be replaced by independently reasoned translations
rather than merely retaining or clearing them.  In `both`, use the fuzzy rule
for fuzzy entries and the empty-rule for non-fuzzy empty entries; preserve
populated forms in a partially filled plural entry unless the human scope
explicitly requests replacing the fuzzy guess.

Do not broaden the scope from linked messages, glossary findings, or a
catalog refresh unless the human explicitly approves that expansion.

```sh
# Empty entries, including empty-fuzzy entries, excluding obsolete entries
msgattrib --untranslated --no-obsolete po/LOCALE.po

# Fuzzy entries, excluding obsolete entries
msgattrib --only-fuzzy --no-obsolete po/LOCALE.po
```

Exclude the PO header and obsolete `#~` entries from counts and edits.  The
header is not an untranslated catalog entry.  A fuzzy `msgstr` may contain an
AI draft or an old translation; treat it as unreviewed data, not as evidence
for the `fuzzy` scope.  Under `empty`, however, do not overwrite any already
populated form.
Before starting, record the exact selected entry set and preserve unrelated
working-tree changes.  Refuse or stop if the locale, scope, or selected set
cannot be made unambiguous.

## Find the messages and their context

1. Read the catalog header, its `Language` and `Plural-Forms`, translator
   comments and any glossary or style notes, including notes on individual
   entries. Respect their uncertainty and alternatives; do not silently
   replace a translator's wording or choices.
2. Identify active missing and `fuzzy` entries. For example:
   ```sh
   msgfmt --statistics -o /dev/null po/LOCALE.po
   msgattrib --only-fuzzy --no-obsolete po/LOCALE.po
   msgattrib --untranslated --no-obsolete po/LOCALE.po
   ```
   Replace `LOCALE` with the requested catalog name. These commands include the
   PO header; do not count it as a message. Ignore obsolete `#~` entries unless
   explicitly asked to work on them. A fuzzy `msgstr`, including a previous
   AI draft, is **not evidence** of the correct translation or terminology.
   Cross-check the selector against actual `msgstr` fields: for plurals,
   classify fully empty entries separately from partially filled entries and
   determine whether each missing form belongs to the confirmed scope.
3. Use the actual English `msgid`, `msgid_plural`, context, `#. L10N:` notes,
   and **all** relevant `#:` source references. Read the surrounding code when
   needed to understand the object, action, placeholders, and other uses of a
   shared message. Source line numbers may have moved. Treat `_()`/`gettext()`,
   `N_()` static markers and plural calls as translatable; a string can be
   shared by several callers. Include feature-gated code, not just features
   enabled in the local build.
4. The catalog is not necessarily current. Compare it with a fresh extraction
   when completeness or source drift matters. Follow `po/Makefile.autosetup`:
   `gui/opcodes.h` plus the eligible `.c` files, with `--keyword=_`,
   `--keyword=N_`, and `--add-comments=L10N` (gettext also recognizes its
   standard plural keywords). Generate the POT in a temporary location. Do
   **not** run `make update-po` just to inspect: it cleans and updates all
   catalogs. Report source-only messages; add or merge them only if within the
   requested scope, without changing unrelated catalogs. Never hard-code a
   message count.

## Batch by dependency and risk

Build the selected set first, then batch work by risk rather than by catalog
order.  Within each priority, keep linked entries together and stop a batch
before any unresolved or semantically uncertain entry is guessed:

1. **Prompt and choice groups.**  Multi-choice prompts, choice-key strings,
   yes/no prompts, and accepted yes/no input expressions that share callers
   or a key string.
2. **Runtime-sensitive formatting.**  Plural forms, format strings, positions,
   expandos, and machine-readable tokens.
3. **Source-dependent meanings.**  Entries with `msgctxt`, `L10N` comments,
   feature-gated callers, or ambiguous source references.
4. **Independent ordinary entries.**  Entries that have no known dependency
   on another translation or key string.

Apply the batches in that order.  If two entries are needed to preserve a
single prompt/key combination or glossary distinction, include both in the
same review unit.  Do not translate one half of a linked pair just because
one half is in scope.  Report the blocked pair when the other half is
reviewed or out of scope.

## Build and maintain the locale glossary

Examine the catalog's **non-fuzzy**, non-empty translations for recurring
terms in the same context. Use them, together with existing translator notes,
to propose a consistent locale-specific glossary. Do not infer a preference
from fuzzy entries or a single ambiguous occurrence. Distinguish translator
decisions from conflicting usages, open questions, and your own proposals.

Keep the glossary in translator `#` comments in the catalog header, alongside
existing notes. Add or update a clearly labelled **AI-assisted proposals;
human review required** subsection when there are useful findings; do not
overwrite existing notes, assert that proposals are approved, or invent
translations when the evidence is insufficient. Reuse an existing proposal
subsection rather than duplicating it. Record the English term, proposed local
term, contextual distinction, and representative non-fuzzy `msgid` evidence.
Leave uncertain or conflicting terms as questions for the human reviewer.
Do not treat a glossary as a mechanical substitution table.

Use these concepts to investigate the relevant entries:

| English                              | Meaning and distinctions                                                                                                                          |
|--------------------------------------|---------------------------------------------------------------------------------------------------------------------------------------------------|
| message, email, article              | A mail message; a news article where NNTP context says so.                                                                                        |
| mailbox, folder, virtual folder      | Storage mailbox; directory or folder as used in context; Notmuch virtual folder.                                                                  |
| alias, contact, address              | A user-defined short name for an address; an address-book contact; the address itself.                                                            |
| entry, selected, activate, highlight | Generic menu item; selection; performing its default action; visual emphasis. Do not narrow a generic entry to a message.                         |
| tag, flag, label                     | Marking items for a batch action; a message status flag; a label such as `X-Label:` or a backend tag. Resolve backend-specific uses from context. |
| delete, undelete, purge, hide        | Mark for deletion; remove that mark; delete bypassing the trash; hide without deletion. Preserve when an operation takes effect.                  |
| thread, subthread, tree, subtree     | Message conversation and its branch; generic hierarchical tree and its branch. Do not assume every tree is a message thread.                      |
| limit, pattern, search, match        | Restrict the displayed items; matching expression; find an item; a result. Distinguish a pattern from a regular expression where the source does. |
| scroll, select, page, line           | Moving the view versus selecting an item; full/half page versus one line; up/down and first/last.                                                 |
| copy, move, save, postpone           | Copy without removing; move; save; keep a draft for later.                                                                                        |
| attachment, MIME, encoding           | Attached part, MIME format and character/content encoding; distinguish encoding from encryption.                                                  |
| sign, encrypt, key, certificate      | Signature versus encryption; cryptographic key versus certificate. Preserve PGP, S/MIME and Autocrypt names.                                      |
| compose, reply, forward, bounce      | Draft a new message; reply; forward with comments; remail/bounce.                                                                                 |
| pipe, shell command, macro, hook     | Pass data to an external command; a shell command; a key macro; a configuration hook.                                                             |

For example, `po/cs.po` has translator notes distinguishing `tag` and `flag`;
`po/fi.po` has a vocabulary list; `po/fr.po` discusses `timestamp` and `aka`;
`po/sk.po` records unresolved alternatives. Read the actual current notes,
rather than assuming they are complete or approved.

## Translate safely

- Translate only missing or fuzzy entries in the requested scope. Preserve
  reviewed non-fuzzy entries, PO headers, source references, extracted and
  translator comments, previous-msgid comments, other flags and obsolete
  entries. Preserve `msgctxt` where present. Do not claim translator authorship
  or alter revision metadata on a human's behalf.
- Under `fuzzy` scope, replace every selected fuzzy guess with an
  independently reasoned translation; do not merely clear its flag or retain
  an unreviewed draft.  Under `empty` scope, preserve populated fuzzy guesses
  and fill only missing forms.  Leave an entry unchanged and report it if its
  meaning or translation is uncertain.
- Mark **every changed or newly filled translation** `fuzzy`, including
  translations equal to English. Keep all existing flags, including
  `c-format`. Fill every plural form required by the catalog's `nplurals` and
  follow its plural rules. Mark the entry fuzzy, not just one plural form.
  For partially filled plural entries, preserve the populated forms and fill
  only the missing forms unless `fuzzy` scope explicitly requires replacing
  the whole selected guess.  Do not duplicate, infer, or rewrite a populated
  form merely to make the set appear complete.
- Preserve format argument types, positions and escaping, including `%s`,
  `%zu`, positional arguments, `%%`, literal newlines, tabs, leading/trailing
  spaces and any layout required by translator notes. Check even entries not
  marked `c-format`. NeoMutt expandos such as `%l` and `%<...>` are not
  necessarily printf directives: preserve their syntax and meaning. Preserve
  commands, option names, `$variables`, `<function-names>`, MIME and header
  identifiers, and other machine-readable tokens. Translate descriptive
  argument labels only when that does not alter executable syntax.
- Prompts and their translated choice-key strings are coupled.  For each
  interactive choice, build an inventory linking the prompt `msgid`/
  `msgctxt`, its translated choice-key `msgid`/`msgstr`, the caller, and every
  variant that reuses the key string.  Trace `mw_multi_choice()` and
  `mw_yesorno()` to their callers and verify all affected entries together.
  Preserve choice order and choose unique, usable single-byte keys; keep the
  matching parenthesized letters in every localized prompt variant.  For
  example, alias sort and reverse-sort share `aneu`, but other shared key
  strings must be traced rather than copied mechanically.
- Yes/no prompts use separate `yes` and `no` matching logic.  Check both
  accepted input expressions and fallback behavior, not only the visible
  prompt.  Check other interactive choice functions according to their own
  caller contracts.  Never edit a reviewed entry merely to make a proposed
  key match; report unresolved pairs for coordinated human review.
- Since fuzzy translations are omitted by normal gettext compilation, a
  translated prompt and key list can fall back independently.  Review both
  the current runtime combination and the proposed human-approved combination.
  Leave key or prompt ambiguity unresolved when the evidence or caller behavior
  is insufficient.
- Preserve the meaning and relevant detail of the English, including
  direction, scope, qualifiers, side effects, and timing. Keep related
  generic menu help and dialog-specific help consistent; use concise,
  idiomatic wording appropriate to the language and available UI space.

## Independent review pass

Use a separate, read-only review when independent agent review is configured
and available.  It is recommended for risky or large batches, but it is not
mandatory in every context.  A separate reviewer must not edit PO files or
rubber-stamp the implementation.  It should independently reconstruct the
selected scope and verify where applicable:

- the diff contains no entries outside the frozen scope, except explicitly
  marked AI-assisted glossary proposals;
- every changed entry is fuzzy and all required plural forms are present;
- format directives, expandos, escaping, whitespace, and machine-readable
  tokens were preserved;
- prompt/key groups use the same runtime-consistent combination and have no
  silent fallback mismatch;
- glossary proposals are derived only from non-fuzzy, non-empty evidence and
  are not described as approved;
- verification errors introduced by the implementation are distinguished from
  pre-existing catalog errors.

When separate agents are available, implementation and review may be assigned
to different agents.  Otherwise, perform a fresh diff inspection and do not
misrepresent that pass as independent agent review.

## Verify and hand off

1. Compare the edited catalog with its original: only requested empty/fuzzy
   translations, their necessary fuzzy flags, and the clearly identified
   glossary proposals should change.  Report exact entry counts by scope
   (`empty`, `fuzzy`, and glossary/header-only), while avoiding made-up
   catalog-wide totals.  Check all changed plural forms and translator notes
   manually.
2. Run `msgfmt --check --statistics -o /dev/null po/LOCALE.po`. Normal
   compilation excludes fuzzy entries, so also run
   `msgfmt --check --use-fuzzy -o /dev/null po/LOCALE.po` to check draft
   format strings. Compare errors against the original catalog: report
   pre-existing fuzzy errors separately and fix every error introduced by the
   changes. These checks do not prove semantic accuracy, expando correctness,
   or prompt/key consistency; review those separately.
3. Report the locale, number of entries changed, unresolved issues and checks
   run. Explain that fuzzy translations are not used in the normal compiled
   catalog until a human reviews them and removes the flag. Ask the human to
   review glossary proposals, ambiguous wording, plural forms and linked
   prompts/keys together.
