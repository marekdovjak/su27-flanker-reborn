# The third-party code, each pinned by version and SHA-256 (third_party/README.md lists them and their licences).
# Downloaded at configure time into the build folder; never copied into the repository.
include(FetchContent)

if(REBORN_BUILD_TESTS AND NOT REBORN_SYMBIAN)
  # Only its header is used: SOURCE_SUBDIR names a folder it does not have, so its own CMakeLists.txt is not run.
  FetchContent_Declare(doctest
    URL https://github.com/doctest/doctest/archive/refs/tags/v2.5.3.tar.gz
    URL_HASH SHA256=174ebc4e769928959614789c5b4e9c3d0a0f81a62bb608756b127bfebfb21331
    SOURCE_SUBDIR reborn-header-only
  )
  FetchContent_MakeAvailable(doctest)
  add_library(reborn_doctest INTERFACE)
  target_include_directories(reborn_doctest SYSTEM INTERFACE "${doctest_SOURCE_DIR}")
  # The standard headers instead of doctest's forward declarations: MSVC's <string_view> needs the whole <ostream>.
  target_compile_definitions(reborn_doctest INTERFACE DOCTEST_CONFIG_USE_STD_HEADERS)
  add_library(reborn::doctest ALIAS reborn_doctest)
endif()

if(REBORN_BUILD_APP)
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
  set(SDL_TESTS OFF CACHE BOOL "" FORCE)
  set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(SDL3
    URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
    URL_HASH SHA256=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
    EXCLUDE_FROM_ALL
  )
  FetchContent_MakeAvailable(SDL3)
  # SDL's checks name their source file by its whole path: this machine's folders and its user's name in reborn.exe.
  target_compile_definitions(SDL3-static PRIVATE "SDL_ASSERT_FILE=\"SDL\"")
endif()
