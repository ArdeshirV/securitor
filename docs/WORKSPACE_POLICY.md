# Workspace size policy (decision, 2026-12-22)

## Current architecture
- The vault is an in-memory SQLite database (`:memory:`) whose full serialized image is sealed as one BENC container and written atomically with owner-only permissions.
- Workspace metadata (`workspace_nodes`) and sealed file contents (`workspace_content`) live inside that single snapshot; every persist re-seals the entire snapshot.
- Therefore the workspace import cap (16 MiB per file) and the vault's overall size are bounded by the whole-snapshot design, not by BENC's file API. BENC v2.1.11 streaming (container v8) is used for File Encryption (`.bcb`/`.bct`), not for the vault snapshot.

## Decision
- **Retain** the 16 MiB workspace file cap for v1.0.x.
- Rationale: a per-object encrypted store would require redesigning the vault (external encrypted blobs + two-phase atomic commit + recovery + migration), while the stated 16 MiB limit keeps memory bounded and every persist atomic. Removing only the cap without that redesign would make each save re-seal an arbitrarily large SQLite image in memory.
- User-facing error: "File too large for vault import (max 16 MiB)" is shown before reading the file.

## Upgrade path (future)
1. Move workspace file contents to per-object BENC v8 streaming containers stored outside the SQLite snapshot (or as external blobs with a content-addressed manifest).
2. Keep SQLite for metadata/manifest and reference counts; commit order: write new container (atomic temp+rename), then commit manifest row, then persist vault snapshot; roll back/delete orphaned containers on failure.
3. Migrate existing `workspace_content` rows into per-object containers on first open (transactional, idempotent, preserves existing workspaces).
4. Resume/streaming progress/cancel for workspace import/export via `secnet`-style progress callback.

## Security invariants preserved by the decision
- All encryption through BENC public API only; no custom container format.
- Vault snapshot owner-only permissions, atomic write, fail-closed.
- No plaintext temp files; workspace failure rollback preserved (`workspaceFailureInjection*` tests).
