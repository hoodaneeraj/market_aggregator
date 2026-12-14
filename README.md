# Market Data Aggregation Service

This program uses made-up prices from two sources. For each currency pair, it keeps the latest valid quote from each source and shows the **highest bid** (buy price) and **lowest offer** (sell price). The two prices can come from different sources. No market knowledge or live data feed is needed.

## What you need on Windows

- **Visual Studio or Visual Studio Build Tools** with the **Desktop development with C++** workload.
- **CMake 3.20 or newer**, with `cmake` and `ctest` available in the command prompt.

These steps use Visual Studio’s C++ tools from the command line. You don’t need to open the Visual Studio IDE.

Open **x64 Native Tools Command Prompt for Visual Studio** from the Windows Start menu. Go to the project folder (the one containing `CMakeLists.txt`) and run the commands below from there.

## 1. Build the program

```cmd
cmake -S . -B build-nmake -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build-nmake
```

## 2. Run the demo

```cmd
build-nmake\market_data_demo.exe
```

The two sources run independently and can send updates at the same time. Once both finish, the demo prints the final prices. The letters in parentheses show which source supplied each price.

```text
GBPUSD | bid 1.2500 (A) | offer 1.2503 (B)
EURUSD | bid 1.0801 (B) | offer 1.0803 (A)
```

## 3. Run the automated tests

```cmd
ctest --test-dir build-nmake --output-on-failure
```

The seven tests check that the program picks the right prices, finds a new best price when the current one gets worse, and keeps currency pairs separate. They also cover invalid quotes, older or repeated timestamps, tied prices, and reading prices while updates arrive. A successful run ends with `100% tests passed, 0 tests failed out of 7`.

## Where to look next

- [design.md](design.md) explains how the program works and why it was built this way.
- [tests/](tests/) contains the automated tests.

## AI usage

Complete assignment-related prompts and responses will be recorded in [the transcript](ai-usage/transcript.md). The record is currently incomplete; earlier planning and scaffolding interactions still need to be added. [Review notes](ai-usage/review-notes.md) record accepted, modified and rejected AI suggestions and their validation.