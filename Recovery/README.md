# Rebuild from GitHub

Start in a fresh checkout of main with x64 Visual Studio Developer PowerShell, Windows SDK, CMake 3.25+, Ninja, Python 3 and GitHub CLI. No game or original build directory is needed for this procedure. Download both [original archives](https://github.com/jhs31742-glitch/PathOfTULLBUNG/releases/tag/v1.0.5-dev-archive) into originals if not using gh.

```powershell
cmake -S . -B build/msvc -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/msvc --parallel 4
ctest --test-dir build/msvc --no-tests=error --output-on-failure
gh release download v1.0.5-dev-archive --repo jhs31742-glitch/PathOfTULLBUNG --dir originals
py -3 Recovery/repack.py originals --dll build/msvc/pathoftullbung.dll --out rebuilt
```

Use a new output directory. To verify the archives alone, omit both --dll and --out. The script checks the original ZIPs and each member, replaces only the DLL and rechecks both packages. Keep the original release files for byte-exact recovery. Build paths, compiler and debug metadata can change DLL bytes. No install or deployment is performed.

The SHA-256 checked SDK source bundle uses CommonLibSSE-NG 8c4025b01fac2bea1bbe73a3a9da7b4fde338343 with fmt and spdlog. The source bundle is shared with the TTTD recovery build and includes upstream notices. Retain licenses. SDK.cmake replaces machine-specific dependency paths for this build. These tests exercise isolated code, not the game. Historical drafts, private logs, the game and external runtime prerequisites are outside this snapshot.
