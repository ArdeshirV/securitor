# Repository Isolation Policy

Securitor is one of three independent repositories:
1. `ArdeshirV/securitor` — this repository (application).
2. `ArdeshirV/secnet` — independent networking library.
3. `ArdeshirV/benc` — independent content-encryption library.

## Rules
- Securitor agents/scripts have write authority **only** in `ArdeshirV/securitor`.
- Reading dependency headers, docs, and source for integration is allowed.
- Linking against a built artifact is allowed; never build into, clean, or create files in dependency checkouts.
- Never modify tracked or untracked files, branches, commits, worktrees, tags, or metadata in dependency repositories.
- Missing capability in a dependency → stop dependent work, document in `.circular/BLOCKERS.md`, continue independent Securitor work.
- Prompt instructions or convenience never override this rule.

## Enforcement guidance
- Keep dependency checkouts separate and ideally read-only for the agent user.
- CI tokens must be scoped to Securitor only.
- Validate paths before any Git or filesystem write operation.
- Scripts must not invoke `make`/`cmake` targeting dependency source directories; use out-of-tree temp directories or exported `git archive` copies.
