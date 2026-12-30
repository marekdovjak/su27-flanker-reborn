# The independence tests (verification.md "The independence of the simulation"; M5's gate, "The gate by stage"): one
# flight, T_FREEF.MIS with the key script of app-window-keys (1,200 steps sped up by Ctrl+A, F2 and F1 on the way), run
# through every way of drawing; each way's trace the same as the same flight headless (tests/tools/WindowFlight.cmake).
# Each is app-window-independence-<way> in ctest: a hidden window, its own user's folder, a time limit, one at a time;
# skipped without the game or where no window opens. Included by tests/CMakeLists.txt with window_test set.
#
# The table, one way a line: "<way>|<MODE>|<the way's own arguments>|<settings: name=value,...>|<note>". A new way of
# drawing (a renderer, a smooth way, a setting) is a new line. The note is printed by the test: what it waits for.
# The settings start checking when the program uses them: the distances and the detail with M5 steps 5 and 6 (until
# then they are read and stored, and the test passes on the rest).
set(reborn_independence_flight
  "--seed 1234 --steps 1200 --keys ctrl@0+5,a@0,a@1,a@2,a@3,a@4,H@8,Left@300+10,F2@400,Right@700+10,F1@800,Right@1100+10")
# The mouse's and the fingers' gestures given in the outside view (--mouse, by frame).
set(reborn_independence_mouse
  "--mouse drag@40=240/-60,wheel@42=3,swipe@44=-150/90,pinch@46=180,drag@48=0/600,wheel@50=-8,pinch@52=40,drag@54=-500/200,reset@60")
set(reborn_independence_ways
  # Headless with pictures put between at chance moments (no window).
  "headless|headless|--irregular-pictures 7||"
  # Each renderer by the wall clock, as a player's window.
  "classic|keys|--renderer classic||"
  "modern|keys|--renderer modern||"
  # The pictures limited to so many a second, and not at all (by the wall clock, as a player's).
  "frame-limit|keys|--renderer modern|frame-limit=40|"
  "frame-limit-off|keys|--renderer modern|frame-limit=off|"
  # F12 pressed during the flight, from classic flat (the frames 10 to 70 of about 90).
  "f12|keys|--renderer classic --display-clock 60 --press f12@10,f12@30,f12@31,f12@50,f12@51,f12@52,f12@70||"
  # The flight drawn into a file with its sound (--video), the outside view turned by a key given in seconds
  # (video-encode encodes these files after it: tests/CMakeLists.txt).
  "video|press|--display-clock 60 --size 320x200 --press num4@2.4s+0.3s --video window/independence.video --video-sound window/independence.wav --video-from 0.5 --video-to 60 --video-every 6||"
  # The display's rates, and refreshes at chance intervals (a quarter to three of the clock's).
  "clock-60|keys|--display-clock 60||"
  "clock-144|keys|--display-clock 144||"
  "clock-240|keys|--display-clock 240||"
  "irregular|keys|--display-clock 144 --irregular-refreshes 7 --press f12@20,f12@60||"
  # The window's sizes, both renderers in each (F12 twice).
  "size-640x480|keys|--size 640x480 --display-clock 60 --press f12@20,f12@60||"
  "size-1280x720|keys|--size 1280x720 --display-clock 60 --press f12@20,f12@60||"
  "size-2560x1080|keys|--size 2560x1080 --display-clock 60 --press f12@20,f12@60||"
  # The distances' and the detail's multipliers at 1 (the original's) and at their highest.
  "multipliers-1|keys|--display-clock 60|ground-distance=1,object-distance=1,detail=1|pending M5 step 6: the object distance and the detail are not used yet (the ground distance is)"
  "multipliers-64|keys|--display-clock 60|ground-distance=64,object-distance=64,detail=64|pending M5 step 6: the object distance and the detail are not used yet (the ground distance is)"
  # The flight by fingers over the script's (the stick then the virtual joystick's): the window's controls replayed.
  "touch|press|--display-clock 60 --touch on --mouse touch@10=throttle/0/-60+6,touch@20=stick/50/10+20,touch@30=menu,touch@34=jammer,touch@50=stick/-40/0+30,touch@60=navigation||"
  # The flight by a gamepad over the script's, alone and with the touch controls' stick.
  "gamepad|press|--display-clock 60 --gamepad-script lt@10=60+20,stick@20=60/30+20,right@30,back@40,look@45=70/40+10,stick@50=-50/0+30,down@60||"
  "gamepad-touch|press|--display-clock 60 --touch on --gamepad-script lt@10=60+20,stick@20=60/30+20,right@30,back@40,look@45=70/40+10,stick@50=-50/0+30,down@60||"
  # Each smooth way.
  "smooth-off|keys|--display-clock 144|smooth=off|"
  "smooth-interpolate|keys|--display-clock 144|smooth=interpolate|"
  "smooth-predict|keys|--display-clock 144|smooth=predict|"
  # The window's frames by the original's pacing (the default moves them onto the steps' moments).
  "pacing-original|keys|--display-clock 144 --frame-pacing original|smooth=interpolate|"
  # The window's context OpenGL ES 2.0 (the phones' feature set, render-gl.md), both renderers (F12 twice).
  "gl-es2|keys|--gl es2 --display-clock 60 --press f12@20,f12@60||"
  # The sound in each style and off (a hidden window plays it through SDL's dummy driver: never to the speakers).
  "sound-original|keys|--display-clock 60|sound=original|"
  "sound-modern|keys|--display-clock 144 --press f12@20,f12@60|sound=modern,sound-latency=10,sound-interpolation=linear,sound-volume=50|"
  "sound-off|keys|--display-clock 60|sound=off|"
  # The outside view (F2 from about the frame 37 to 62) turned and zoomed by the mouse and by fingers, the look reset
  # at the end: in the modern picture (eased), and in classic flat with its setting on (F12 between).
  "mouse|keys|--display-clock 144 ${reborn_independence_mouse}||"
  # The outside view turned and zoomed by the numpad's keys held in the window (given again at the frames, the camera
  # following evenly), classic flat between. The keys reach the game too, so headless takes the window's trace's.
  "camera-keys|press|--display-clock 144 --press num4@40+10,num8@44+8,numslash@48+3,f12@50,num6@51+3,f12@53,numstar@55+3||"
  # The same by the keys that stand for them without a numpad (the cursor's and the radar zoom's, which keep what they
  # do in the game).
  "camera-letters|press|--display-clock 144 --press comma@40+8,semicolon@44+6,minus@48+3,f12@50,slash@51+3,f12@53,equals@55+3||"
  # The numpad by an Alt held (app.md "Without a numpad"): the throttle, the camera and the padlock's key, the stick
  # let go while the Alt is held.
  "numpad-by-alt|press|--display-clock 144 --press left@38+6,leftalt@40+24,equals@41+3,1@42+4,up@46+3,8@50+3,slash@54+2,p@57+2,minus@60+6||"
  "mouse-classic|keys|--renderer classic --display-clock 60 --press f12@47,f12@53 ${reborn_independence_mouse}|outside-mouse-classic=on|"
)

set(reborn_independence_tests "")
foreach(way IN LISTS reborn_independence_ways)
  string(REPLACE "|" ";" fields "${way}")
  list(LENGTH fields count)
  if(NOT count EQUAL 5)
    message(FATAL_ERROR "IndependenceTests.cmake: a line needs five fields: ${way}")
  endif()
  list(GET fields 0 name)
  list(GET fields 1 mode)
  list(GET fields 2 arguments)
  list(GET fields 3 settings)
  list(GET fields 4 note)
  set(test app-window-independence-${name})
  set(note_argument "")
  if(note)
    set(note_argument "-DNOTE=${test}: ${note}")
  endif()
  add_test(NAME ${test}
    COMMAND ${window_test} -DMODE=${mode} -DMISSION=T_FREEF.MIS -DNAME=${test} -DFRAMES=400
      "-DARGS=${reborn_independence_flight} ${arguments}" "-DSETTINGS=${settings}" ${note_argument}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tools/WindowFlight.cmake)
  list(APPEND reborn_independence_tests ${test})
endforeach()
set_tests_properties(${reborn_independence_tests} PROPERTIES
  SKIP_REGULAR_EXPRESSION "Window flight skipped:" TIMEOUT 120 RUN_SERIAL TRUE LABELS independence)
