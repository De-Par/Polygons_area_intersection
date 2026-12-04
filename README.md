# [![Typing SVG](https://readme-typing-svg.herokuapp.com?font=Fira+Code&pause=1000&random=false&width=650&lines=Polygons+area+intersection)](https://git.io/typing-svg)

A C++17 geometry library and Qt 6 desktop app for computing the shared area of convex polygon hulls.

![Application](docs/images/application.png)

## Build and run

Requires CMake 3.21+, Ninja, a C++17 compiler and Qt 6.2+ Widgets. Tests also use Qt Test.

```sh
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

If Qt is not found, add `-DCMAKE_PREFIX_PATH=/path/to/your/Qt/kit` when configuring.

| Platform | Run |
| --- | --- |
| macOS | `open build/debug/Polygons.app` |
| Linux | `./build/debug/Polygons` |
| Windows | `.\build\debug\Polygons.exe` |

Other presets: `release` builds without tests; `core` builds without Qt;
`sanitizers` checks the core with ASan/UBSan on GCC or Clang. Use the same configure/build commands.

## Usage

- **Add polygon** offers **Draw on canvas** or **Enter coordinates…**.
  When drawing, click at least three noncollinear points, then **Finish**, Enter,
  double-click or click the first point. Backspace undoes a point.
- Drag a vertex to reshape a polygon, or drag its interior to move the whole shape.
  The area updates live. Escape cancels drawing or restores an active drag; **Fit view** recenters shapes.
- Click a polygon to focus it; click it again to show all shapes. Ctrl/⌘ or Shift selects a group.
- **Coordinates…** edits a selected polygon's name and exact points; **Remove** deletes selected polygons.
  Decimal points and scientific notation are supported; coordinates must be within `[-1e9, 1e9]`.
- **Import JSON…** (Ctrl+O / ⌘O) adds polygons from a file. Choose [sample.json](sample.json)
  in the project root to load four triangles with shared area `128/3`.

The interface is in English. Data is stored for the current session only.

## File format

Save a UTF-8 `.json` file using this version 1 format:

```json
{
  "format": "polygons",
  "version": 1,
  "polygons": [
    { "name": "Triangle", "points": [[0, 0], [4, 0], [0, 4]] }
  ]
}
```

Each `points` entry is a numeric `[x, y]` pair within `[-1e9, 1e9]`. Each polygon needs
three distinct, noncollinear points. Source order and interior points are preserved.
`name` is optional; supplied names must contain 1–80 characters without control characters.
Unknown fields and unsupported versions are rejected. Limits: 4 MiB, 256 polygons and
10,000 points per file. Import appends all polygons and shows the complete scene;
an invalid file leaves the session unchanged and reports the field that failed.
CLI: `Polygons shapes.json`. On macOS the binary is
`build/debug/Polygons.app/Contents/MacOS/Polygons`.

## Structure

```text
core/  C++ library: public headers, geometry, tests and CMake package
app/   Qt frontend: JSON input, model/view, interactive canvas, coordinate editor and tests
```

`app` consumes `Polygons::Core`; the core has no Qt dependency.
Test targets live in each module's `tests/CMakeLists.txt`. Compiler options,
installation and deployment are configured in the module's `cmake/` directory.

Build and install the library independently:

```sh
cmake -S core -B build/core-standalone -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/core-standalone
ctest --test-dir build/core-standalone --output-on-failure
cmake --install build/core-standalone --prefix /your/install/path
```

Consumers set `CMAKE_PREFIX_PATH` to that prefix and link the exported target:

```cmake
find_package(PolygonsCore 1.0 CONFIG REQUIRED)
target_link_libraries(my_target PRIVATE Polygons::Core)
```

The frontend can also build independently: configure with `cmake -S app -B build/app-standalone`
and pass the core installation prefix, then build that directory.
`cmake --install build/release --prefix /your/install/path` installs both modules;
Qt runtime libraries must be deployed separately.

## Geometry and tests

Hull construction uses Andrew's monotone chain; intersection uses Sutherland–Hodgman clipping.
Inputs define convex hulls. Point/edge contact has zero area; concave boundaries and holes are not preserved.
Calculations use floating-point arithmetic and a `1e-9` boundary tolerance.
Very thin regions may disappear; normalize extreme coordinate scales. API contracts are documented in
[geometry.hpp](core/include/polygons/geometry.hpp) and [polygon.hpp](core/include/polygons/polygon.hpp).

Tests cover analytical and randomized geometry, JSON validation and atomic imports, model signals,
mouse editing, cancellation, rendering and text layout at different window/font sizes. Qt tests run offscreen.
CI checks Linux Debug/Release and core sanitizers.

[MIT license](LICENSE). Original project by Daniil Parshin.
