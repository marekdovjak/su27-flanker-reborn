# A Visual Studio solution in the repository

Marek's requirement (2026-12-19): the solution and its projects committed, paths relative to the solution, nothing of a
machine in them; Windows for now; regenerated after larger pieces of work or on his request. CMake stays the build of
record (presets, `tools/check.sh`, Linux, Symbian, the Mac).

## Design (settled, not written yet)

1. **`tools/vs/generate.py`**: configures `windows-msvc-x64` and `windows-msvc-x86` into `build/vs-cmake/<arch>` with a
   File API query (codemodel v2), placeholders for `REBORN_GAME_DIR` / `REBORN_TRACES_DIR`, warnings as errors; writes
   `vs/Su27FlankerReborn.slnx` and a `.vcxproj` + `.filters` per target (interface libraries: their folder's headers).
   Paths `$(MSBuildThisFileDirectory)..\..\...`; CMake's flags mapped to MSBuild settings (an unknown flag or an absolute
   path in the output stops it); project references from the link lines; x64 and Win32 (a target not in the x86
   codemodel is not built for Win32); MASM sources per platform (`X86Cpu.asm` x64, `OriginalCall.asm` x86 with
   `/safeseh`). The two defines that carry local folders come from MSBuild properties.
2. **`vs/Reborn.props`**: the toolset (v145 under VS 2026, v143 under VS 2022), outputs in `build/vs/`, an optional
   git-ignored `vs/local.props` (`RebornGameDir`, `RebornTracesDir`; a tracked `local.props.example`); `reborn`'s
   debugger arguments `--game "$(RebornGameDir)"`; `reborn` first in the `.slnx` (check it is the start-up project).
3. **Third-party code**: a first utility project with MSBuild's own tasks (`DownloadFile`, `VerifyFileHash` SHA256,
   `tar.exe -xzf`, a stamp) into `build/vs/third_party/`, the URLs and hashes read from `third_party/CMakeLists.txt`.
   SDL3 as a generated static library (`/MT`) from the sources of SDL's own `VisualC/SDL/SDL.vcxproj` (read it and its
   `Directory.Build.props` first), SDL's stock Windows build config, no `DLL_EXPORT`.
4. **Check**: from a fresh clone, `msbuild` Debug and Release, x64 and Win32, no warnings; the VS-built unit tests, the
   trace-diff and frame-diff cases, `sim-AIR1`, `reborn --help`, `reborn-headless --help`; `git grep` finds no absolute
   path in `vs/`.
5. **Docs**: `build.md` "A Visual Studio solution" and Key Files; `docs-index.md` aliases (VS, solution, sln, slnx);
   `third_party/README.md`; `.gitignore` `vs/local.props`.
