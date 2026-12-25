# Third-party code

Each is pinned by version and SHA-256 in `third_party/CMakeLists.txt` and downloaded at configure time into the
build folder; none is copied into this repository. Everything the build downloads is listed.

| Code | Version | What for | Licence | SHA-256 of the archive |
|---|---|---|---|---|
| [SDL3](https://github.com/libsdl-org/SDL) | 3.4.22 | window, GL context, input, time, sound output (the `sdl` platform backend), linked statically | zlib | `60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427` |
| [doctest](https://github.com/doctest/doctest) | 2.5.3 | the unit tests only (not in the program) | MIT | `174ebc4e769928959614789c5b4e9c3d0a0f81a62bb608756b127bfebfb21331` |

The Visual Studio solution (`vs/`, `.claude/docs/build.md` "A Visual Studio solution") downloads the same archives,
the URLs and hashes taken from `third_party/CMakeLists.txt` when it is generated, into `build/vs/third_party/`, checks
their SHA-256 and builds SDL3 from its own Visual Studio project's sources; a new pin needs the solution regenerated.

SDL3's zlib licence asks that its notice stays with its source; naming it in a program's documentation is welcome,
not required. The package for a player holds it all the same, with the licences of the code inside SDL
(`THIRD-PARTY.txt`, `tools/package.sh`). doctest is not part of the program.
