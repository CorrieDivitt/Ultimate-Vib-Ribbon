add_library(vibcore STATIC
  src/bytes.cpp
  src/sha1.cpp
  src/cue.cpp
  src/disc_image.cpp
  src/iso9660.cpp
  src/pak.cpp
  src/known_discs.cpp
  src/tmd.cpp
  src/motion.cpp
  src/course_script.cpp
  src/pose.cpp
  src/sound_bank.cpp
  src/course_gen.cpp
  src/gameplay.cpp
  src/scene.cpp
  src/save.cpp
  src/title.cpp
  src/game_text.cpp
  src/title_intro.cpp
  src/kiosk_movie.cpp
  src/settings_panel.cpp
  src/touch_controls.cpp
  src/own_cd.cpp
  src/file_picker.cpp
  src/perf_overlay.cpp
  src/controls.cpp
  src/controls_screen.cpp
)
target_include_directories(vibcore PUBLIC include)
target_link_libraries(vibcore PRIVATE vib_warnings)
