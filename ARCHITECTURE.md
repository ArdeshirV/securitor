# Architecture

## Layers
```
UI (Qt Quick/QML)  ui/qml/
        │  Qt-facing properties/commands (src/app, src/ui)
Application (src/app)   settings, lifecycle, QML bridge
        │
Core (include/securitor/core, src/core)   Qt-independent C++17: settings model, search, documents, workspace model
        │
Infrastructure (src/infrastructure)   BENC adapter (blocked), libsecnet adapter (optional), storage, config
        │
Platform (src/platform)   native adapters where needed
```

## Current implementation
- `securitor_core` static library: Qt-free C++17.
  - `Settings`: validated, typed application settings with JSON persistence (no secrets stored).
  - `DocumentSearch`: pure find/replace engine (case, whole-word, regex, next/previous).
  - `RecentFiles`: bounded recent-file list without secrets/plaintext content.
  - `TextDocument`: document model with modified / saved / saving / error state, dirty tracking, line-ending detection.
- `securitor_benc` adapter: capability-probe only; encryption methods return `Unavailable` while BENC public API is blocked.
- `securitor` executable: Qt Quick/QML application shell (`ui/qml/Main.qml`) with navigation, workspace, document editor, files, communications, settings, about.
- `securitor_core_tests` (CTest) and Qt `--smoke` mode (offscreen startup/shutdown check).

## Dependency direction
```
Securitor → libbenc
Securitor → libsecnet
libsecnet ✗→ libbenc, libbenc ✗→ libsecnet, neither → Securitor
```

## Build
Root `CMakeLists.txt` is the only build entrypoint. Tests require Qt Test module.
