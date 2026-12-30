# Guidance for Codex and other agents

`CLAUDE.md` and `.claude/` are this repository's shared knowledge for every agent, Claude or Codex. Use them without
being told to, and keep them where they are: never copy them into agent-specific files.

## Read first

- `CLAUDE.md` at the start of the work.
- Every file in `.claude/rules/`, **including the local ones git ignores** (`.claude/rules/local-*.md`): list them
  with `rg --files --hidden --no-ignore .claude/rules`. A rule without `paths` frontmatter applies everywhere; one
  with `paths` applies to the matching files. `original.md` always.
- `.claude/rules/docs-index.md`, then the matching `.claude/docs/<doc>.md` before you implement, review or debug an
  area. A doc names its files in `## Key Files`; search `.claude/docs` for the file or its folder.
- `.claude/plans/` for what is to do, `.claude/docs/decisions.md` for what Marek decided and what waits for him.
- `.claude/local/` (ignored by git, when present): this machine's own material.
- `.claude/skills/*/SKILL.md`, once there are any: use a matching skill's workflow, reading it in full first.

## Keep the docs current

Before finishing any change, check whether it alters what a doc under `.claude/` describes (behaviour, names, files,
defaults, build and test steps) and update those docs in the same task. A new area gets its doc and its line in
`.claude/rules/docs-index.md`. In the hand-off say which docs you updated, or that none needed it.

## Claude-specific files

`.claude/settings.json` and `.claude/hooks/` configure Claude Code; Codex does not run them, but their intent applies
to you too: `docs-for-file.sh` (read the docs that cover a file before changing it) and `docs-after-edit.sh` (update
the docs after changing sources).

## Rules

- Repository files in English; the conversation with Marek in Slovak.
- No code of the original program and none of the game's files in the repository (`.claude/rules/original.md`).
- Nothing from the local notes goes into a tracked file or a commit message.
- Commit locally after each finished step; a push to `origin` is allowed; never change remotes.
