# The libraries, the rules between them and the compiler's settings (.claude/docs/build.md).
# Included by the top CMakeLists.txt and by CheckIncludes.cmake (script mode): the part above the functions must not
# need a project.

# Each library: its folder under src/ and the libraries it may use directly (architecture.md "The libraries": a
# library depends only on those below it; platform knows nothing of the game).
set(REBORN_LIBRARIES core data sim net scene audio menu ui editor render_gl render_classic render_modern
    render_touch render_ui render_map render_model platform)

set(REBORN_FOLDER_core core)
set(REBORN_FOLDER_data data)
set(REBORN_FOLDER_sim sim)
set(REBORN_FOLDER_net net)
set(REBORN_FOLDER_scene scene)
set(REBORN_FOLDER_audio audio)
set(REBORN_FOLDER_menu menu)
set(REBORN_FOLDER_ui ui)
set(REBORN_FOLDER_editor editor)
set(REBORN_FOLDER_render_gl render/gl)
set(REBORN_FOLDER_render_classic render/classic)
set(REBORN_FOLDER_render_modern render/modern)
set(REBORN_FOLDER_render_touch render/touch)
set(REBORN_FOLDER_render_ui render/ui)
set(REBORN_FOLDER_render_map render/map)
set(REBORN_FOLDER_render_model render/model)
set(REBORN_FOLDER_platform platform)

set(REBORN_ALLOWED_core "")
set(REBORN_ALLOWED_data core)
set(REBORN_ALLOWED_sim core data)
set(REBORN_ALLOWED_net core data sim)
set(REBORN_ALLOWED_scene core data sim)
set(REBORN_ALLOWED_audio core data sim)
set(REBORN_ALLOWED_menu core data ui)
set(REBORN_ALLOWED_ui core)
set(REBORN_ALLOWED_editor core data ui)
set(REBORN_ALLOWED_render_gl core platform)
set(REBORN_ALLOWED_render_classic core data sim scene render_gl)
set(REBORN_ALLOWED_render_modern core data sim scene render_gl)
set(REBORN_ALLOWED_render_touch core scene render_gl)
set(REBORN_ALLOWED_render_ui core ui render_gl)
set(REBORN_ALLOWED_render_map core data sim scene render_gl render_modern)
set(REBORN_ALLOWED_render_model core data sim scene render_gl render_modern)
set(REBORN_ALLOWED_platform "")

# The portable libraries build for every platform, Symbian included: no exceptions, no RTTI, and of the standard
# library only the headers both Symbian compilers have (architecture.md "The language and the rules of the code").
# A new header goes here first, with why, in that section.
set(REBORN_PORTABLE_LIBRARIES core data sim net scene audio menu ui render_gl render_classic render_modern
    render_touch render_ui)
set(REBORN_PORTABLE_HEADERS
    cstdint cstddef climits cfloat type_traits limits bit new utility array initializer_list span optional
    string_view concepts compare tuple iterator)

if(CMAKE_SCRIPT_MODE_FILE)
  return()
endif()

# The compiler's settings of every target of this project (not of the third-party code), for its C++ sources only
# (the tests have assembly too).
function(reborn_compile_options target)
  cmake_parse_arguments(arg "PORTABLE" "" "" ${ARGN})
  set(options "")
  if(MSVC)
    # /fp:precise does not contract a * b + c (MSVC 2022 and later); the original's results need it so.
    list(APPEND options /W4 /permissive- /utf-8 /Zc:__cplusplus /Zc:preprocessor /fp:precise)
    if(arg_PORTABLE)
      list(APPEND options /EHs-c- /GR-)
    else()
      list(APPEND options /EHsc)
    endif()
    if(REBORN_WARNINGS_AS_ERRORS)
      list(APPEND options /WX)
    endif()
  else()
    # A pointer to a member of a packed file record reads an unaligned word wrong on ARMv5 (Symbian): never allowed.
    list(APPEND options -Wall -Wextra -Wpedantic -ffp-contract=off -Werror=address-of-packed-member)
    if(arg_PORTABLE)
      list(APPEND options -fno-exceptions -fno-rtti)
    endif()
    if(REBORN_WARNINGS_AS_ERRORS)
      list(APPEND options -Werror)
    endif()
  endif()
  target_compile_options(${target} PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:${options}>")
  # A program on Windows: its Debug build reports the C runtime's asserts to stderr and ends, never a dialog.
  get_target_property(type ${target} TYPE)
  if(WIN32 AND type STREQUAL "EXECUTABLE")
    target_sources(${target} PRIVATE ${PROJECT_SOURCE_DIR}/cmake/DebugReports.cpp)
  endif()
  # A 32-bit program on Windows addresses 4 GB on a 64-bit system, not 2: the tools read a trace of up to 1 GB whole,
  # trace-diff two of them (build.md "The compiler's settings").
  if(MSVC AND CMAKE_SIZEOF_VOID_P EQUAL 4 AND type STREQUAL "EXECUTABLE")
    target_link_options(${target} PRIVATE /LARGEADDRESSAWARE)
  endif()
endfunction()

# reborn_add_library(<name> [PICTURE_FLOATS] [DEPENDS <library>...] [LIBRARIES <other target>...] [SOURCES <file>...])
# Makes the target reborn_<name> (alias reborn::<name>) from the sources of src/<folder>, linked to the libraries of
# this project it uses (each must be allowed above) and to other targets (third-party code). A library without
# sources yet is an interface target with the same rules; it becomes a static library with its first source.
# PICTURE_FLOATS: on Symbian its floating-point numbers are counted by the processor's own unit, not by the runtime's
# routines (build.md "The processor's instructions"): for what only the picture or the sound is made of, never the simulation.
function(reborn_add_library name)
  cmake_parse_arguments(arg "PICTURE_FLOATS" "" "DEPENDS;LIBRARIES;SOURCES" ${ARGN})
  if(NOT name IN_LIST REBORN_LIBRARIES)
    message(FATAL_ERROR "reborn_add_library: '${name}' is not in REBORN_LIBRARIES (cmake/RebornLibraries.cmake)")
  endif()
  foreach(dependency IN LISTS arg_DEPENDS)
    if(NOT dependency IN_LIST REBORN_ALLOWED_${name})
      message(FATAL_ERROR "The library '${name}' may not use '${dependency}': it may use only "
                          "'${REBORN_ALLOWED_${name}}' (cmake/RebornLibraries.cmake)")
    endif()
  endforeach()

  set(target reborn_${name})
  list(TRANSFORM arg_DEPENDS PREPEND reborn_ OUTPUT_VARIABLE dependency_targets)
  if(arg_SOURCES)
    add_library(${target} STATIC ${arg_SOURCES})
    target_include_directories(${target} PUBLIC ${PROJECT_SOURCE_DIR}/src)
    target_link_libraries(${target} PUBLIC ${dependency_targets} ${arg_LIBRARIES})
    if(REBORN_SYMBIAN)
      # The SDK's C++ library, its definitions and options (symbian-platform's runtime).
      target_link_libraries(${target} PUBLIC Symbian::Runtime)
      if(arg_PICTURE_FLOATS)
        # Through a file: the SDK's check of a program with OpenGL refuses any such option by its name, for the way a
        # call passes its numbers. `softfp` passes them as the soft way does.
        target_compile_options(${target} PRIVATE "@${PROJECT_SOURCE_DIR}/cmake/symbian-picture-floats.rsp")
      endif()
    endif()
    if(name IN_LIST REBORN_PORTABLE_LIBRARIES)
      reborn_compile_options(${target} PORTABLE)
    else()
      reborn_compile_options(${target})
    endif()
  else()
    add_library(${target} INTERFACE)
    target_include_directories(${target} INTERFACE ${PROJECT_SOURCE_DIR}/src)
    target_link_libraries(${target} INTERFACE ${dependency_targets} ${arg_LIBRARIES})
  endif()
  add_library(reborn::${name} ALIAS ${target})
endfunction()
