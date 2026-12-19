# Contributing

- Read `AGENTS.md`, `PROJECT_CONSTITUTION.md`, `ARCHITECTURE.md`, `SECURITY.md`, and `.circular/STATE.md` before changing code.
- Repository isolation is mandatory: never modify BENC or libsecnet repositories.
- Follow UREP: record evidence (commands, outputs, environment) in `.circular/TESTS.md` and update `PLAN.md` on status changes.
- Build and test with Qt 6.12.1:
```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH=/home/asohishn/Documents/Apps/Qt/6.12/6.12.1/gcc_64
cmake --build build -j
ctest --test-dir build --output-on-failure
```
- Keep core (`include/securitor/core`, `src/core`) Qt-independent where practical; UI logic lives in QML and Qt-facing adapters only.
- No fake functionality; unavailable features must report unavailability.
- Do not commit secrets, plaintext test secrets, or build artifacts.
- Keep `README.md` and `README.md.fa` synchronized.
