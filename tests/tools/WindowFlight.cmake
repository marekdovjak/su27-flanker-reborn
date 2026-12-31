# A flight in reborn's window checked against the same flight headless (verification.md "The independence of the
# simulation", "Record and replay"):
#   MODE keys   the window's flight given a key script (--keys) and a step limit, then the same command line
#               headless: the two traces the same
#   MODE press  the window's flight given keys as the window's own (--press, by picture: the keys a pilot presses),
#               its trace written; then headless from that trace's controls (--controls-from): the same trace
#               (keys, press and report: the window's debrf.tmp in its user's folder the headless --debriefing's too)
#   MODE headless  not a window: the flight headless with ARGS (its --irregular-pictures among them), then without
#               --irregular-pictures: the two traces the same (the independence tests' headless way)
#   MODE report  as press, the report key among the keys (--press prtscn@picture): each report's three files in the
#               user's folder's Screenshots\ read back (reborn_capture_check --report: the modern picture's PNG of the
#               window's size, classic flat's PNG its frame's picture) and the frame drawn again by frame-replay
#               (REPLAY) the same; REPORTS of them; the trace as press's (the key reached no game)
#   MODE record  as press, the window's flight written as a track by the setting record (SETTINGS record=on: the
#               user's folder's tracks\<mission>-1.TRK) and the headless replay by --record: the two files the same;
#               the track played headless (--play): the window's trace up to the track's last record's step, the heads
#               and the keyboard's pitch step left out (mission.md "Writing a track"); and played in the window (at
#               a display clock of 60 Hz): the same trace as headless
#   MODE capture  the window's last picture read back through the frame presenter (--capture): every pixel the
#               8-bit picture it was given through its palette (reborn_capture_check --frame, CHECK); then compared
#               with the same flight's picture of that step written headless (--pictures), only reported: the
#               palette's fade follows the g picture by picture, so a picture depends on the pictures before it
# With GRAPHICS (the lines of a --graphics-script, "|" between them, @OUT@ the test's files' beginning) the pages over the
# flight are used in the window (menu.md "The settings in a flight"; opened by --press u@picture or escape@picture, or by
# a finger, --mouse touch@picture=graphics); the flight then runs once more in the window without it (WITHOUT: its arguments):
# the trace, and with MODE record the track, the same; the settings KEPT (name=value,...) stand in the user's folder's
# reborn.ini after it, the pictures SAME (two of the script's shots, "|" between two pairs) are the same from the column
# BESIDE on, those of OTHER are not (reborn_capture_check --beside, CHECK).
# The window's own options (--press, --renderer, --display-clock, --irregular-refreshes, --size, --frame-times, --smooth,
# --frame-pacing, --mouse, --touch, --gamepad, --gamepad-script, --device-script, --graphics-script, --outside-*, --video, --video-*, --classic-size, --fullscreen, --hidden-window) are left out of the headless run; with --mouse
# the window's flight must say it took some of the gestures (the outside view's, the map's clicks). SETTINGS
# (name=value,...) are written into the user's folder's reborn.ini before the window's run, and a setting that does not
# read fails the test; NOTE is printed first
# (what a test waits for: the independence tests' table, tests/app/IndependenceTests.cmake). With TIMES the window's flight writes its --frame-times, then
# reborn_frame_times_check (TIMES_CHECK) reads them back with TIMES as its options. The window's run has a user's
# folder of its own (--user: the settings' defaults) and is never shown (--hidden-window: drawn and swapped off the
# desktop). Without the game, or where no window can be opened (no display), the test says so in a line ctest reports
# as skipped. Every run has a time limit; the window closes itself after FRAMES pictures at most (--frames; also
# --steps, Ctrl+Q).
#   cmake -DREBORN=<reborn> -DDIFF=<trace-diff> -DCHECK=<reborn_capture_check> -DTIMES_CHECK=<reborn_frame_times_check>
#         [-DREPLAY=<frame-replay>] -DGAME=<folder> -DMODE=keys|press|report|record|capture -DMISSION=<file>
#         "-DARGS=<the flight's arguments>" -DFRAMES=<n> [-DREPORTS=<n>]
#         -DOUT=<folder> -DNAME=<test> ["-DTIMES=<the check's options>"] ["-DSETTINGS=<name=value,...>"]
#         ["-DCONTROLS=<controls.ini's lines, | between them>"]
#         ["-DNOTE=<text>"] -P WindowFlight.cmake
cmake_minimum_required(VERSION 3.28)

# How long a run of a program may take, and a track played in the window, in seconds; the processor draws a window slower.
set(limit 60)
set(limit_track 120)
if("$ENV{REBORN_BY_PROCESSOR}")
  set(limit 240)
  set(limit_track 480)
endif()

if(NOT GAME OR NOT IS_DIRECTORY "${GAME}")
  message("Window flight skipped: no game folder (REBORN_GAME_DIR '${GAME}')")
  return()
endif()

if(NOTE)
  message("${NOTE}")
endif()
separate_arguments(arguments UNIX_COMMAND "${ARGS}")
file(MAKE_DIRECTORY "${OUT}")

# The arguments without the window's own options (with their values; --fullscreen alone).
set(flight_arguments "")
set(skip FALSE)
foreach(argument IN LISTS arguments)
  if(skip)
    set(skip FALSE)
  elseif(argument MATCHES "^--(press|renderer|display-clock|irregular-refreshes|size|frame-times|smooth|frame-pacing|mouse|touch|gamepad|gamepad-script|device-script|graphics-script|classic-size|outside-.*|video|video-.*)$")
    set(skip TRUE)
  elseif(NOT argument MATCHES "^--(fullscreen|hidden-window)$")
    list(APPEND flight_arguments "${argument}")
  endif()
endforeach()
set(window_trace "${OUT}/${NAME}-window.trace")
set(headless_trace "${OUT}/${NAME}-headless.trace")
file(REMOVE "${window_trace}" "${headless_trace}")

# The headless way: irregular pictures against none.
if(MODE STREQUAL "headless")
  execute_process(COMMAND "${REBORN}" --game "${GAME}" --mission "${MISSION}" ${flight_arguments} --headless
      --trace "${window_trace}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT ${limit})
  if(NOT result STREQUAL "0")
    message("${output}${errors}")
    message(FATAL_ERROR "reborn --headless ended with ${result}")
  endif()
  message("Headless with its pictures: ${output}${errors}")
  set(plain_arguments "")
  set(skip FALSE)
  foreach(argument IN LISTS flight_arguments)
    if(skip)
      set(skip FALSE)
    elseif(argument STREQUAL "--irregular-pictures")
      set(skip TRUE)
    else()
      list(APPEND plain_arguments "${argument}")
    endif()
  endforeach()
  execute_process(COMMAND "${REBORN}" --game "${GAME}" --mission "${MISSION}" ${plain_arguments} --headless
      --trace "${headless_trace}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT ${limit})
  if(NOT result STREQUAL "0")
    message("${output}${errors}")
    message(FATAL_ERROR "reborn --headless ended with ${result}")
  endif()
  message("Headless: ${output}${errors}")
  execute_process(COMMAND "${DIFF}" "${window_trace}" "${headless_trace}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT ${limit})
  message("${output}${errors}")
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "The traces with and without irregular pictures differ (trace-diff ${result})")
  endif()
  return()
endif()

# The window's flight: at most FRAMES pictures, and a minute of the wall clock.
set(capture "${OUT}/${NAME}-window.bmp")
set(capture_arguments "")
if(MODE STREQUAL "capture")
  file(REMOVE "${capture}")
  set(capture_arguments --capture "${capture}")
endif()
set(times_arguments "")
set(frame_times "${OUT}/${NAME}.frametimes")
if(TIMES)
  file(REMOVE "${frame_times}")
  set(times_arguments --frame-times "${frame_times}")
endif()
file(REMOVE_RECURSE "${OUT}/${NAME}-user")
if(SETTINGS)
  string(REPLACE "," "\n" settings_lines "${SETTINGS}")
  # The file's version current: its values are taken as they are (an older file's defaults would become comments).
  file(WRITE "${OUT}/${NAME}-user/reborn.ini" "settings-version = 2\n${settings_lines}\n")
endif()
if(CONTROLS)
  string(REPLACE "|" "\n" controls_lines "${CONTROLS}")
  file(WRITE "${OUT}/${NAME}-user/controls.ini" "${controls_lines}\n")
endif()
set(graphics_arguments "")
if(GRAPHICS)
  string(REPLACE "|" "\n" graphics_lines "${GRAPHICS}")
  string(REPLACE "@OUT@" "${OUT}/${NAME}" graphics_lines "${graphics_lines}")
  file(WRITE "${OUT}/${NAME}-graphics.txt" "${graphics_lines}\n")
  set(graphics_arguments --graphics-script "${OUT}/${NAME}-graphics.txt")
endif()
execute_process(COMMAND "${REBORN}" --game "${GAME}" --mission "${MISSION}" ${arguments} --frames ${FRAMES}
    --trace "${window_trace}" --user "${OUT}/${NAME}-user" --hidden-window ${capture_arguments} ${times_arguments}
    ${graphics_arguments}
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT ${limit})
if(NOT result STREQUAL "0")
  if("${output}${errors}" MATCHES "The video cannot be started|No window with OpenGL")
    message("Window flight skipped: no window here (${output}${errors})")
    return()
  endif()
  message("${output}${errors}")
  # A window that never got to its FRAMES pictures within the minute: on Windows a locked session (LogonUI.exe runs)
  # presents nothing, so a flight in real time stalls (build.md "Traps").
  set(hint "")
  if(result MATCHES "timeout" AND CMAKE_HOST_WIN32)
    execute_process(COMMAND tasklist /FI "IMAGENAME eq LogonUI.exe" /NH
      OUTPUT_VARIABLE tasks ERROR_QUIET TIMEOUT 10)
    if(tasks MATCHES "LogonUI.exe")
      set(hint ": the session is locked (LogonUI.exe runs), the window presents nothing; run it again unlocked")
    endif()
  endif()
  message(FATAL_ERROR "reborn's window flight ended with ${result}${hint}")
endif()
message("The window's flight: ${output}${errors}")
if(SETTINGS AND "${output}${errors}" MATCHES "the default kept|lines more do not read|The settings cannot be")
  message(FATAL_ERROR "The settings given (${SETTINGS}) were not all read")
endif()
if(CONTROLS AND "${output}${errors}" MATCHES "controls.ini, line")
  message(FATAL_ERROR "The assignments given were not all read")
endif()
if(GRAPHICS)
  if(NOT "${output}${errors}" MATCHES "The pages over the flight: opened [1-9][0-9]* times, [1-9][0-9]* changes")
    message(FATAL_ERROR "The page of the graphics was not opened, or nothing was changed on it")
  endif()
  file(STRINGS "${OUT}/${NAME}-user/reborn.ini" kept_lines)
  list(TRANSFORM kept_lines REPLACE " = " "=") # a line of the test's own stays as it was given
  string(REPLACE "," ";" kept_wanted "${KEPT}")
  foreach(wanted IN LISTS kept_wanted)
    if(NOT "${wanted}" IN_LIST kept_lines)
      message(FATAL_ERROR "reborn.ini has no line '${wanted}': ${kept_lines}")
    endif()
  endforeach()
  if(CONTROLS_KEPT)
    file(STRINGS "${OUT}/${NAME}-user/controls.ini" kept_lines)
    string(REPLACE "|" ";" kept_wanted "${CONTROLS_KEPT}")
    foreach(wanted IN LISTS kept_wanted)
      if(NOT "${wanted}" IN_LIST kept_lines)
        message(FATAL_ERROR "controls.ini has no line '${wanted}': ${kept_lines}")
      endif()
    endforeach()
  endif()
  foreach(pair IN ITEMS SAME OTHER)
    string(REPLACE "|" ";" pairs "${${pair}}")
    foreach(two IN LISTS pairs)
      separate_arguments(shots UNIX_COMMAND "${two}")
      list(TRANSFORM shots PREPEND "${OUT}/${NAME}-")
      execute_process(COMMAND "${CHECK}" --beside ${BESIDE} ${shots}
        RESULT_VARIABLE result OUTPUT_VARIABLE beside_output ERROR_VARIABLE beside_errors TIMEOUT ${limit})
      if((pair STREQUAL "SAME" AND NOT result STREQUAL "0") OR (pair STREQUAL "OTHER" AND NOT result STREQUAL "3"))
        message(FATAL_ERROR "The pictures ${shots}: compared ${result}, wanted ${pair}: ${beside_output}${beside_errors}")
      endif()
    endforeach()
  endforeach()
  # The same flight without the page.
  separate_arguments(without UNIX_COMMAND "${WITHOUT}")
  set(plain_trace "${OUT}/${NAME}-without.trace")
  file(REMOVE "${plain_trace}")
  file(REMOVE_RECURSE "${OUT}/${NAME}-without-user")
  file(WRITE "${OUT}/${NAME}-without-user/reborn.ini" "settings-version = 2\n${settings_lines}\n")
  execute_process(COMMAND "${REBORN}" --game "${GAME}" --mission "${MISSION}" ${without} --frames ${FRAMES}
      --trace "${plain_trace}" --user "${OUT}/${NAME}-without-user" --hidden-window
    RESULT_VARIABLE result OUTPUT_VARIABLE plain_output ERROR_VARIABLE plain_errors TIMEOUT ${limit})
  message("The same without the page: ${plain_output}${plain_errors}")
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "reborn's window flight without the page ended with ${result}")
  endif()
  execute_process(COMMAND "${DIFF}" "${window_trace}" "${plain_trace}"
    RESULT_VARIABLE result OUTPUT_VARIABLE plain_output ERROR_VARIABLE plain_errors TIMEOUT ${limit})
  message("With the page and without it: ${plain_output}${plain_errors}")
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "The page of the graphics changed the flight (trace-diff ${result})")
  endif()
  if(MODE STREQUAL "record")
    get_filename_component(mission_name "${MISSION}" NAME_WE)
    execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${OUT}/${NAME}-user/tracks/${mission_name}-1.TRK"
        "${OUT}/${NAME}-without-user/tracks/${mission_name}-1.TRK"
      RESULT_VARIABLE result TIMEOUT ${limit})
    if(NOT result STREQUAL "0")
      message(FATAL_ERROR "The page of the graphics changed the track")
    endif()
  endif()
endif()
# The mouse's gestures given (--mouse): some taken by the outside view (it was shown, the mouse on in its mode) or
# clicks by the map.
if("${ARGS}" MATCHES "--mouse" AND NOT "${output}${errors}" MATCHES "The outside view's look: [1-9][0-9]* gestures taken"
   AND NOT "${output}${errors}" MATCHES "The map: [1-9][0-9]* clicks"
   AND NOT "${output}${errors}" MATCHES "The touch controls: [1-9][0-9]* fingers taken")
  message(FATAL_ERROR "Neither the outside view, the map nor the touch controls took the gestures given")
endif()
if("${ARGS}" MATCHES "--gamepad-script" AND NOT "${output}${errors}" MATCHES "The gamepad: [1-9][0-9]* keys given")
  message(FATAL_ERROR "The gamepad of the script gave no key")
endif()
# A finger of the script (--mouse touch@...) at a control that was not shown.
if("${output}${errors}" MATCHES "is not shown: no finger put there")
  message(FATAL_ERROR "A touch control of the script was not shown")
endif()

# The same flight headless.
if(MODE STREQUAL "capture")
  # The picture of the step the window showed last, written headless (a picture after each step: one step more).
  if(NOT "${output}${errors}" MATCHES "the picture of step ([0-9]+),")
    message(FATAL_ERROR "The window's flight wrote no capture")
  endif()
  set(step "${CMAKE_MATCH_1}")
  string(REGEX REPLACE "\\.bmp$" "-frame.bmp" shown "${capture}")
  execute_process(COMMAND "${CHECK}" --frame "${shown}" "${capture}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT ${limit})
  message("The presenter's picture against the picture it was given: ${output}${errors}")
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "The window shows another picture than the classic renderer drew")
  endif()
  math(EXPR steps "${step} + 2")
  set(folder "${OUT}/${NAME}-headless")
  file(REMOVE_RECURSE "${folder}")
  file(MAKE_DIRECTORY "${folder}")
  file(WRITE "${OUT}/${NAME}-manifest.txt" "step ${step}\n")
  set(headless_arguments "")
  set(skip FALSE)
  foreach(argument IN LISTS flight_arguments)
    if(skip)
      set(skip FALSE)
    elseif(argument STREQUAL "--steps")
      set(skip TRUE)
    else()
      list(APPEND headless_arguments "${argument}")
    endif()
  endforeach()
  execute_process(COMMAND "${REBORN}" --game "${GAME}" --mission "${MISSION}" ${headless_arguments} --headless
      --steps ${steps} --pictures "${folder}" --picture-steps "${OUT}/${NAME}-manifest.txt"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT ${limit})
  if(NOT result STREQUAL "0")
    message("${output}${errors}")
    message(FATAL_ERROR "reborn --headless ended with ${result}")
  endif()
  file(GLOB frames "${folder}/0*.bmp")
  if(NOT frames)
    message(FATAL_ERROR "reborn --headless wrote no picture of step ${step}")
  endif()
  execute_process(COMMAND "${CHECK}" --frame ${frames} "${capture}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT ${limit})
  message("Against the headless picture of step ${step} (reported only): ${output}${errors}")
  return()
elseif(MODE STREQUAL "keys")
  set(headless_arguments ${flight_arguments})
elseif(MODE STREQUAL "press" OR MODE STREQUAL "report" OR MODE STREQUAL "record")
  # The window's keys replayed from its trace; the seed and the split as the window's. A key script of the flight's own
  # (--keys) is in that trace too, and the program takes one script at a time.
  set(headless_arguments "")
  set(skip FALSE)
  foreach(argument IN LISTS flight_arguments)
    if(skip)
      set(skip FALSE)
    elseif(argument STREQUAL "--keys")
      set(skip TRUE)
    else()
      list(APPEND headless_arguments "${argument}")
    endif()
  endforeach()
  list(APPEND headless_arguments --controls-from "${window_trace}")
else()
  message(FATAL_ERROR "MODE must be keys, press, report, record or capture: '${MODE}'")
endif()
set(headless_track "${OUT}/${NAME}-headless.TRK")
if(MODE STREQUAL "record")
  file(REMOVE "${headless_track}")
  list(APPEND headless_arguments --record "${headless_track}")
endif()
if(MODE STREQUAL "report")
  if(NOT "${output}${errors}" MATCHES "([0-9]+) x ([0-9]+) pixels")
    message(FATAL_ERROR "The window's size is not in the log")
  endif()
  set(width "${CMAKE_MATCH_1}")
  set(height "${CMAKE_MATCH_2}")
  file(GLOB modern_pictures "${OUT}/${NAME}-user/Screenshots/*-modern.png")
  list(LENGTH modern_pictures count)
  if(NOT count EQUAL REPORTS)
    message(FATAL_ERROR "${count} reports in ${OUT}/${NAME}-user/Screenshots, ${REPORTS} wanted")
  endif()
  foreach(modern IN LISTS modern_pictures)
    string(REGEX REPLACE "-modern\\.png$" "" base "${modern}")
    execute_process(COMMAND "${CHECK}" --report "${modern}" ${width} ${height} "${base}-classic.png" "${base}-frame.bmp"
      RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT ${limit})
    message("${base}: ${output}${errors}")
    if(NOT result STREQUAL "0")
      message(FATAL_ERROR "The report's files do not read back (reborn_capture_check ${result})")
    endif()
    if(REPLAY)
      execute_process(COMMAND "${REPLAY}" --game "${GAME}" "${base}-frame.bmp"
        RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT ${limit})
      message("${output}${errors}")
      if(NOT result STREQUAL "0")
        message(FATAL_ERROR "The report's frame is not drawn again the same (frame-replay ${result})")
      endif()
    endif()
  endforeach()
endif()
set(headless_debriefing "${OUT}/${NAME}-headless-debrf.tmp")
file(REMOVE "${headless_debriefing}")
execute_process(COMMAND "${REBORN}" --game "${GAME}" --mission "${MISSION}" ${headless_arguments} --headless
    --trace "${headless_trace}" --debriefing "${headless_debriefing}"
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT ${limit})
if(NOT result STREQUAL "0")
  message("${output}${errors}")
  message(FATAL_ERROR "reborn --headless ended with ${result}")
endif()
message("Headless: ${output}${errors}")

execute_process(COMMAND "${DIFF}" "${window_trace}" "${headless_trace}"
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT ${limit})
message("${output}${errors}")
if(NOT result STREQUAL "0")
  message(FATAL_ERROR "The window's trace and the headless one differ (trace-diff ${result})")
endif()
execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${OUT}/${NAME}-user/debrf.tmp" "${headless_debriefing}"
  RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT ${limit})
if(NOT result STREQUAL "0")
  message(FATAL_ERROR "The window's debriefing in its user's folder and the headless one differ: ${output}${errors}")
endif()

# The track: the window's and the headless replay's the same file; played headless, the window's flight to its last
# record's step; played in the window, the same as headless.
if(MODE STREQUAL "record")
  get_filename_component(mission_name "${MISSION}" NAME_WE)
  set(window_track "${OUT}/${NAME}-user/tracks/${mission_name}-1.TRK")
  if(NOT EXISTS "${window_track}")
    message(FATAL_ERROR "The window's flight wrote no track ${window_track}")
  endif()
  execute_process(COMMAND "${CMAKE_COMMAND}" -E compare_files "${window_track}" "${headless_track}"
    RESULT_VARIABLE result TIMEOUT ${limit})
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "The window's track and the headless replay's differ: ${window_track}, ${headless_track}")
  endif()
  set(played_trace "${OUT}/${NAME}-played.trace")
  execute_process(COMMAND "${REBORN}" --game "${GAME}" --play "${window_track}" --headless --trace "${played_trace}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT ${limit})
  message("The track played: ${output}${errors}")
  if(NOT result STREQUAL "0" OR NOT "${output}${errors}" MATCHES "Played [^:]*: FM15, ([0-9]+) steps, ended by the track's end")
    message(FATAL_ERROR "reborn --play of the window's track ended with ${result}")
  endif()
  set(played_steps "${CMAKE_MATCH_1}")
  # What a track does not carry: the keyboard's pitch step (the pilot's controls are not read while it plays).
  file(WRITE "${OUT}/${NAME}-played.noise.txt" "field player.input.pitch_step\n")
  execute_process(COMMAND "${DIFF}" --no-heads --noise "${OUT}/${NAME}-played.noise.txt" --until ${played_steps}
      "${window_trace}" "${played_trace}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT ${limit})
  message("${output}${errors}")
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "The window's flight and its track played differ (trace-diff ${result})")
  endif()
  set(window_played "${OUT}/${NAME}-played-window.trace")
  file(REMOVE "${window_played}")
  execute_process(COMMAND "${REBORN}" --game "${GAME}" --play "${window_track}" --frames 20000 --display-clock 60
      --trace "${window_played}" --user "${OUT}/${NAME}-user" --hidden-window
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT ${limit_track})
  message("The track played in the window: ${output}${errors}")
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "reborn's window played the track with ${result}")
  endif()
  execute_process(COMMAND "${DIFF}" "${played_trace}" "${window_played}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT ${limit})
  message("${output}${errors}")
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "The track played in the window and headless differ (trace-diff ${result})")
  endif()
endif()

# The frame times read back.
if(TIMES)
  separate_arguments(times_options UNIX_COMMAND "${TIMES}")
  execute_process(COMMAND "${TIMES_CHECK}" "${frame_times}" ${times_options}
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors TIMEOUT ${limit})
  message("${output}${errors}")
  if(NOT result STREQUAL "0")
    message(FATAL_ERROR "The window's frame times do not hold (reborn_frame_times_check ${result})")
  endif()
endif()
