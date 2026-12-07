#pragma once
// Settings > Controls (ours, session 7): the player sets which button does each thing,
// for each kind of controller this version has, in play and in the menus; on a phone,
// which of the four touch buttons does block, pit, loop and wave.
//
// Lists, one inside the other: the controllers; for one of them "Playing", "Menus" and
// "Reset to defaults"; then every control with its buttons. On a control: confirm
// waits for a button, which becomes its only one (swapped with a control that had it as
// its only one); right waits for a button to add; left takes its last one away. A wait
// ends after a few seconds with nothing pressed. Back (or a list's Back row) goes up.
// Reset to defaults asks first ("Reset controls to default?": Confirm or Cancel).
//
// Platform-free: the app feeds it the menus' input and, while it waits, the next button
// pressed on the controller being set (with the raw button number, vib/controls.h),
// and draws lines() with the line font.

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "vib/controls.h"
#include "vib/save.h"
#include "vib/scene.h"
#include "vib/settings_panel.h"

namespace vib {

class ControlsScreen {
 public:
  // `devices`: the controllers this version can use, in the order shown; `touch_screen`:
  // the phone's touch buttons as well (listed first).
  ControlsScreen(int language, std::vector<Device> devices, bool touch_screen);

  // A keyboard key's name (UTF-8) for the lists; without it keys show as letters and
  // a few names of our own.
  void set_key_name(std::function<std::string(std::uint32_t)> name) { key_name_ = std::move(name); }

  enum class Result { None, Moved, Changed, Waiting, Refused, Close };
  // One step of the menus' input, `seconds` since the last. Changes `o.controls` and
  // `o.touch_buttons` in place.
  Result tick(const SettingsPanel::Input& in, double seconds, Options& o);
  // Waiting for a button on this controller.
  bool waiting() const { return wait_ > 0; }
  Device waiting_for() const { return device_; }
  // The button pressed while waiting (its raw number on the controller waited for).
  Result pressed(std::uint32_t button, Options& o);
  void stop_waiting();

  // The lines: a title, the list (the cursor's row bright, the others dimmed), a note
  // after a change and what the buttons do here, in the text camera's plane (x right,
  // y down, about +-2,300 high), for the app to place as the settings are placed.
  std::vector<SceneLine> lines(SettingsPanel& panel, const Options& o, std::uint32_t seed) const;

  // What the screen shows (font codes), for tests and lines().
  struct Row {
    std::string label, value;
  };
  std::string title() const;
  std::vector<Row> rows(const Options& o) const;
  int cursor() const { return cursor_; }
  std::string note() const;  // "" when there is none
  std::string hint() const;
  std::string button_name(Device d, std::uint32_t button) const;  // UTF-8
  std::string label(Control k) const;                              // UTF-8

  static constexpr double kWaitSeconds = 5.0;
  static constexpr int kRowsShown = 12;

 private:
  enum class Level { Devices, Contexts, Controls, Touch };
  enum class Note { None, Swapped, Taken, Refused, Full, Reset, NothingPressed };
  int row_count() const;
  void enter(Level level);
  void back();
  void set_note(Note n, Control other = Control::Block, const Options* o = nullptr);

  int language_;
  std::vector<Device> devices_;
  bool touch_screen_;
  std::function<std::string(std::uint32_t)> key_name_;
  Level level_ = Level::Devices;
  Device device_ = Device::Gamepad;
  Context context_ = Context::Play;
  int cursor_ = 0, first_ = 0;
  std::vector<int> cursors_;  // the cursor in each list above
  double wait_ = 0;           // seconds left waiting for a button (0: not waiting)
  bool adding_ = false;       // the wait adds a button (otherwise it sets the only one)
  // "Reset controls to default?" with Confirm and Cancel (owner, session 7), the cursor
  // starting on Cancel.
  bool asking_ = false;
  int ask_cursor_ = 1;
  Note note_ = Note::None;
  std::string note_text_;
  double note_left_ = 0;
  int repeat_dir_ = 0;
  double repeat_timer_ = 0;
};

}  // namespace vib
