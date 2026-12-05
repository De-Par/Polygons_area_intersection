<div align="center">

# Polygons

**Draw polygons. Watch the overlap.**

A Qt desktop app and standalone C++ library for convex hull intersections.

[![Build and test](https://github.com/De-Par/Polygons_area_intersection/actions/workflows/ci.yml/badge.svg)](https://github.com/De-Par/Polygons_area_intersection/actions/workflows/ci.yml)
[![C++17](https://img.shields.io/badge/C%2B%2B-17-5366d8?logo=cplusplus&logoColor=white)](core/)
[![Qt 6.2+](https://img.shields.io/badge/Qt-6.2%2B-087b61?logo=qt&logoColor=white)](app/)
[![CMake 3.21+](https://img.shields.io/badge/CMake-3.21%2B-56657e?logo=cmake&logoColor=white)](CMakePresets.json)

[Quick start](#quick-start) · [Controls](#controls) · [JSON input](#json-input) · [Library](#library) · [CI](#ci)

![Polygons application](docs/images/application.png)

Draw on the canvas, drag vertices and see the shared area update live.

</div>

## Quick start

Requires **CMake 3.21+**, **Ninja**, a **C++17 compiler** and **Qt 6.2+ Widgets / Test**.

```sh
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

Qt not found? Configure with `cmake --preset debug -DCMAKE_PREFIX_PATH=/path/to/Qt/kit`.

| Platform | Launch |
| --- | --- |
| macOS | `open build/debug/Polygons.app` |
| Linux | `./build/debug/Polygons` |
| Windows | `.\build\debug\Polygons.exe` |

Use `release` for an optimized app without tests, `core` for the library without Qt,
or `sanitizers` for the full app and tests with ASan (+ UBSan on GCC/Clang).
Replace `debug` in the commands above; `release` has no test preset.

## Controls

| Action | How |
| --- | --- |
| Create | **Add polygon** → **Draw on canvas** or **Enter coordinates…** |
| Finish drawing | **Finish**, Enter, double-click or click the first point after adding three noncollinear points |
| Undo a point | Backspace or right-click |
| Reshape / move | Drag a vertex / drag inside a shape; area updates live |
| Cancel | Escape cancels drawing or restores an active drag |
| Focus | Click a list entry; click again to show all; Ctrl/⌘ or Shift selects a group |
| Edit / delete | **Coordinates…** / **Remove** for selected entries |
| Recenter | **Fit view** |
| Import | **Import JSON…** or Ctrl+O / ⌘O; appends shapes and shows the full scene |

The interface is in English. Data lasts for the current session.

> **Try the demo:** import [sample.json](sample.json) to see four triangles share an area of **128/3**.

## JSON input

```json
{
  "format": "polygons",
  "version": 1,
  "polygons": [
    { "name": "Triangle", "points": [[0, 0], [4, 0], [0, 4]] }
  ]
}
```

- UTF-8; at most **4 MiB**, **256 polygons** and **10,000 points** in total
- Each polygon needs three distinct, noncollinear points; source order and interior points are kept
- Coordinates are numeric `[x, y]` pairs within **[−1e9, 1e9]**; decimal points and scientific notation are supported
- `name` is optional; supplied names are trimmed and must have **1–80 characters** without control characters
- Unknown fields and unsupported versions are rejected; a failed import keeps the session unchanged and identifies the invalid field

Pass a file at startup with `Polygons shapes.json`. On macOS, use
`build/debug/Polygons.app/Contents/MacOS/Polygons shapes.json`.

## Library

[`core/`](core/) provides `Polygons::Core` with no Qt dependency.
[`app/`](app/) contains JSON input, the Qt model/view, canvas and coordinate editor.
Each module keeps tests in `tests/` and build helpers in `cmake/`.

Andrew’s monotone chain builds hulls; Sutherland–Hodgman clips their intersection.
Inputs are treated as convex hulls: concave boundaries and holes are not preserved.
Point or edge contact has zero area. Floating-point calculations use a **1e-9** boundary
tolerance; very thin regions may disappear, so normalize extreme coordinate scales.
See [geometry.hpp](core/include/polygons/geometry.hpp) and [polygon.hpp](core/include/polygons/polygon.hpp) for API contracts.

<details>
<summary>Standalone build and installation</summary>

```sh
cmake -S core -B build/core-standalone -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/core-standalone
ctest --test-dir build/core-standalone --output-on-failure
cmake --install build/core-standalone --prefix /your/install/path
```

Consumers set `CMAKE_PREFIX_PATH` to the installation prefix and link the exported target:

```cmake
find_package(PolygonsCore 1.0 CONFIG REQUIRED)
target_link_libraries(my_target PRIVATE Polygons::Core)
```

Build the frontend against the installed core:

```sh
cmake -S app -B build/app-standalone -DCMAKE_PREFIX_PATH=/your/install/path
cmake --build build/app-standalone
```

Install both modules with `cmake --install build/release --prefix /your/install/path`;
add `-DPOLYGONS_DEPLOY_QT=ON` when configuring to bundle Qt runtime libraries (Qt 6.5+).

</details>

Tests cover analytical and randomized geometry, JSON limits and atomic imports,
model signals, mouse editing, cancellation, rendering and layout. Qt tests run offscreen.

## CI

Three independent pipelines run in parallel on **Linux x64**, **macOS ARM64** and **Windows x64**:

```mermaid
flowchart LR
    subgraph linux[Linux x64]
        lc[core] --> ld[desktop] --> lt[utests] --> ls[san] --> la[artifacts]
    end
    subgraph macos[macOS ARM64]
        mc[core] --> md[desktop] --> mt[utests] --> ms[san] --> ma[artifacts]
    end
    subgraph windows[Windows x64]
        wc[core] --> wd[desktop] --> wt[utests] --> ws[san] --> wa[artifacts]
    end
```

Each OS has its own chain of top-level jobs in [`ci.yml`](.github/workflows/ci.yml),
so the Actions graph exposes stage dependencies.
Core and desktop build in **Debug / Release**. Desktop consumes the installed core package;
tests run from the resulting artifacts. Qt is pinned to **6.8.3** and cached.
After both configurations' tests pass, sanitizers rebuild the core, desktop and all tests
in **RelWithDebInfo**: **ASan + UBSan** on Linux/macOS, **ASan** on Windows.
All six test suites and an app startup check run under sanitizers before final packaging.
Each test job publishes a CTest report in **Summary** with status, duration and expandable
logs, including individual Qt Test cases. JUnit output keeps up to 32 KiB per suite;
the complete output is available in `ctest.log`.

Download outputs from a [workflow run](https://github.com/De-Par/Polygons_area_intersection/actions/workflows/ci.yml) → **Artifacts**:

| Artifact | Contents | Kept for |
| --- | --- | --- |
| `Polygons-{platform}-attempt-{n}` | All outputs grouped under the platform directory | 30 days |
| `ci-{platform}-core-*`, `ci-{platform}-desktop-*`, `ci-{platform}-package` | Intermediate packages | 7 days |
| `ci-{platform}-tests-*`, `ci-{platform}-sanitizers` | JUnit reports and CTest logs, including failures | 14 days |

After successful packaging, intermediate artifacts are merged and removed, leaving one artifact
per OS and run attempt. Failed runs keep intermediates for diagnosis and retries.

```text
linux-x64/
├── package/               # Release app + SDK archive and SHA256SUMS
├── core/{Debug,Release}/  # Core packages and tests
├── desktop/{Debug,Release}/
├── tests/{Debug,Release}/ # JUnit and CTest logs
└── sanitizers/
```

Platforms: `linux-x64`, `macos-arm64`, `windows-x64`.
macOS bundles are ad-hoc signed and verified after deployment, transfer and final archive extraction.
They are not notarized; the first launch of a downloaded app may require **System Settings →
Privacy & Security → Open Anyway**.
Windows release packages use ZIP; Linux/macOS use tar.gz. Inside the release package,
the core SDK is in `core/`; the app is in `bin/` or `Polygons.app` on macOS.
