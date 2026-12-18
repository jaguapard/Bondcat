# Traductus Chess
A simple UCI-capable chess engine with built-in GUI, written in C++. Currently, only Windows is supported.

## Run instructions for the users
If you want to run GUI version, you must put SDL3 dll files (download at https://github.com/libsdl-org/SDL/releases) to the same folder where engine's exe is located. UCI only version doesn't need any external libraries except Microsoft Visual C++ redistributables.

## Compilation instructions
- Open project file in Microsoft Visual Studio 2026 (unchecked, but 2022 may work too).
- Select a configuration you want
- If you want to compile with GUI support: download SDL3 development version, go into Traductus Chess Engine project settings, set C++ "Additional Include Directories" and Linker "Additional Library Directories". UCI only version should be able to work as-is without needing this
- Compile

# Features
- Basic UCI support, allowing it to be used in any external GUIs, tools or tournament runners that support UCI
- Basic GUI (if compiled or using binary with GUI support) and ability to play against the engine
- Engine is rated ~1500-1600 elo and manages it's time automatically (if time limit is provided) or uses predefined fallback search limitations if it's not
- Syzygy endgame tablebases support (provide path by either defining `TRADUCTUS_ENDGAME_TABLES_PATH` environment variable or set it via UCI `SyzygyPath` option)
- Currently, engine has no own opening books