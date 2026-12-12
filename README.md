# market-data-aggregator

Current status: C++17 project scaffold with an empty constructible class, a demo,
and one construction smoke test. No business functionality is implemented.

## Build
From the project directory in an x64 Native Tools Command Prompt for VS 2026:

```bat
cmake -S . -B build -G Ninja -DCMAKE_CXX_COMPILER=cl -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

Uses the MSVC x64 compiler from Visual Studio Build Tools 2026, CMake 3.20+,
and Ninja. Tests are a plain C++ executable run by CTest; no testing library is needed.
No dependencies are downloaded during configuration or build.

In Visual Studio, open this folder with CMake support and select an x64
configuration. The C++ tools must be installed.

## Run
```bat
.\build\market_data_demo.exe
```

## Test
```bat
ctest --test-dir build --output-on-failure
```

Tests are enabled by default; configure with `-DBUILD_TESTING=OFF` to omit them.
For a Visual Studio multi-configuration build, add `-C Debug` to the CTest
command and use its build directory.

## Design
See [design placeholders](docs/design.md).

## Assumptions
TODO

## Limitations
TODO

## AI usage
See [AI disclosure](ai-usage/README.md). The transcript is incomplete.

## Time spent
TODO: Record actual time spent.
