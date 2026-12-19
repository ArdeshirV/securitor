# AGENTS.md — Permanent Agent Instructions

Read this before modifying any file.

## Repository isolation (non-negotiable)
- Securitor agents may read/write **only** this repository (`ArdeshirV/securitor`).
- `ArdeshirV/benc` and `ArdeshirV/secnet` are independent external dependencies.
- NEVER modify, commit, build into, or clean files in dependency repositories.
- Never create files, branches, commits, worktrees, build outputs, or changes in dependency repos.
- Need a dependency change? Record it in `.circular/BLOCKERS.md` with evidence and stop that dependent task.

## Product rules
- Shared C++17 core (Qt-independent where practical) + Qt 6 Qt Quick/QML UI.
- All content encryption/decryption must go through BENC's verified public API. Never implement duplicate crypto inside Securitor.
- Networking uses libsecnet's verified public API. No competing network stack.
- Never fake functionality. Unimplemented controls must report unavailability honestly.
- No plaintext temp files without explicit user consent. No secrets/plaintext in logs or history.
- Never claim IMPLEMENTED/VERIFIED without evidence. See `.circular/STATE.md` and `.circular/TESTS.md`.

## Workflow (Circular + UREP)
- Read `.circular/OBJECTIVE.md`, `STATE.md`, `PLAN.md`, `BLOCKERS.md` first.
- Update `PLAN.md` whenever tasks/status change. Keep records synchronized with reality.
- Inspect git status before editing; preserve user work; never force-push or rewrite history.
- Commit only coherent, verified work in this repository.

## Build
Use Qt at `/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64`:
```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH=/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64
cmake --build build -j
ctest --test-dir build --output-on-failure
```
