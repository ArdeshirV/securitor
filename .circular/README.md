# Circular records — Securitor

Existing authoritative records (do not duplicate):
- `OBJECTIVE.md` — mission and boundaries
- `STATE.md` — current verified state
- `PLAN.md` — task plan with statuses
- `JOURNAL.md` — chronological engineering log
- `CHANGES.md` — change summary
- `TESTS.md` — verification evidence
- `BLOCKERS.md` — dependency blockers (B-001 resolved, B-002 resolved, B-003 open)
- `NEXT_AGENT.md` — interruption-resilient handoff
- `ROADMAP.md`, `BACKLOG.md`, `ISSUES.md`, `PRIORITIES.md`, `IMPLEMENTATION_LOG.md`, `VERIFICATION.md`, `RELEASE_READINESS.md` — derived views pointing to the authoritative files above.

Repository isolation: only `ArdeshirV/securitor` is writable. BENC and libsecnet are read-only dependencies.
