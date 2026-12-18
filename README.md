# Traductus Chess
A simple UCI-capable chess engine with built-in GUI, written in C++. Currently, only Windows is supported.

## Run instructions for the users
Releases page has version archive attached to every release. The archive has all versions of specific release (i.e. SSE2, AVX2, AVX512, UCI only variants).

You can use full version with no special instuction set requirements as general one-size-fits-all. Instruction set specific versions currently have very similar perfomance, but this may change in the future.

Versions compiled with GUI require SDL3 dlls and chess piece textures, which are all bundled in with the releases. UCI only version exe's are standalone and don't need any external libraries or files.

You may need to install Microsoft Visual C++ redistributables for both GUI and UCI only versions.

## Compilation instructions
- Open project file in Microsoft Visual Studio 2026 (2022 may work too, but it is unchecked).
- Select a configuration you want
- If you want to compile with GUI support: download SDL3 development version, go into Traductus Chess Engine project settings, set C++ "Additional Include Directories" and Linker "Additional Library Directories". UCI only version should be able to work as-is without needing this
- Compile

# Features
- Basic UCI support, allowing it to be used in any external GUIs, tools or tournament runners that support UCI
- Basic GUI (if compiled or using binary with GUI support) and ability to play against the engine
- Engine is rated ~1500-1600 elo and manages it's time automatically (if time limit is provided) or uses predefined fallback search limitations if it's not
- Syzygy endgame tablebases support (provide path by either defining `TRADUCTUS_ENDGAME_TABLES_PATH` environment variable or set it via UCI `SyzygyPath` option)
- Currently, engine has no own opening books
