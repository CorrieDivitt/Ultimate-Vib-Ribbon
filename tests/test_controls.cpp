// The player's own controls (Settings > Controls, session 7).
#include <algorithm>

#include "test.h"
#include "vib/controls.h"
#include "vib/controls_screen.h"
#include "vib/save.h"
#include "vib/touch_controls.h"

using namespace vib;

namespace {
bool has(const std::vector<std::uint32_t>& v, std::uint32_t b) { return std::find(v.begin(), v.end(), b) != v.end(); }

// Every button at most once per device and context.
bool exclusive(const ControlBindings& b) {
  for (int d = 0; d < kDeviceCount; ++d)
    for (int c = 0; c < kContextCount; ++c) {
      std::vector<std::uint32_t> all;
      for (const Control k : controls_in(Context(c)))
        for (const std::uint32_t x : b.get(Device(d), Context(c), k)) {
          if (has(all, x)) return false;
          all.push_back(x);
        }
    }
  return true;
}
}  // namespace

TEST(default_controls_are_the_games_own) {
  const ControlBindings& b = ControlBindings::defaults();
  CHECK(exclusive(b));
  // Gamepad: LB block, d-pad pit, RB loop, Y or A wave; in the menus A confirms, B or Y back.
  CHECK(b.find(Device::Gamepad, Context::Play, pad::kLeftShoulder) == Control::Block);
  CHECK(b.find(Device::Gamepad, Context::Play, pad::kDpadUp) == Control::Pit);
  CHECK(b.find(Device::Gamepad, Context::Play, pad::kSouth) == Control::Wave);
  CHECK(b.find(Device::Gamepad, Context::Menus, pad::kSouth) == Control::Confirm);
  CHECK(b.find(Device::Gamepad, Context::Menus, pad::kNorth) == Control::Back);
  CHECK(b.find(Device::Gamepad, Context::Play, pad::kRightTrigger) == Control::ScrollUp);
  CHECK(!b.find(Device::Gamepad, Context::Menus, pad::kBack));  // (Select: nothing in the menus; the pause's resume)
  // Keyboard and Touch.
  CHECK(b.find(Device::Keyboard, Context::Play, key::kSpace) == Control::Wave);
  CHECK(b.find(Device::Keyboard, Context::Menus, key::kSpace) == Control::Confirm);
  CHECK(b.find(Device::VrControllers, Context::Play, vr_button::kX) == Control::Pit);
  CHECK(b.find(Device::VrControllers, Context::Menus, vr_button::kLeftTrigger) == Control::Back);
  CHECK(b.find(Device::VrControllers, Context::Menus, vr_button::kStickDown) == Control::Down);  // (the left stick)
  // The Steam Frame's controllers (S.3): its d-pad moves the menus' cursor, its bumpers
  // block and loop, View is the original's Start.
  CHECK(b.find(Device::VrControllers, Context::Menus, vr_button::kDpadDown) == Control::Down);
  CHECK(b.find(Device::VrControllers, Context::Menus, vr_button::kDpadRight) == Control::Right);
  CHECK(b.find(Device::VrControllers, Context::Play, vr_button::kDpadUp) == Control::Pit);
  CHECK(b.find(Device::VrControllers, Context::Play, vr_button::kLeftBumper) == Control::Block);
  CHECK(b.find(Device::VrControllers, Context::Play, vr_button::kRightBumper) == Control::Loop);
  CHECK(b.find(Device::VrControllers, Context::Play, vr_button::kView) == Control::QuitSong);
  CHECK(b.find(Device::VrControllers, Context::Menus, vr_button::kRightBumper) == Control::ScrollUp);
  // Each control's own canonical form is what the defaults send (so nothing changes for
  // a player who never opens Controls).
  CHECK(canonical(Context::Play, Control::Block).pad == int(pad::kLeftShoulder));
  CHECK(canonical(Context::Menus, Control::Back).key == key::kEscape);
  CHECK(ControlBindings::is_canonical(Device::Gamepad, Context::Play, pad::kLeftShoulder));
  CHECK(!ControlBindings::is_canonical(Device::Gamepad, Context::Play, pad::kEast));
  CHECK(ControlBindings().to_lines().empty());
}

TEST(setting_a_control_swaps_and_never_leaves_one_without_a_button) {
  ControlBindings b;
  constexpr Device P = Device::Gamepad;
  constexpr Context Pl = Context::Play, M = Context::Menus;
  // Block to A: A was one of Wave's two, so Wave keeps Y; LB is free.
  auto r = b.replace(P, Pl, Control::Block, pad::kSouth);
  CHECK(r.outcome == ControlBindings::Outcome::Done && r.other == Control::Wave && !r.swapped);
  CHECK(b.get(P, Pl, Control::Block) == std::vector<std::uint32_t>{pad::kSouth});
  CHECK(b.get(P, Pl, Control::Wave) == std::vector<std::uint32_t>{pad::kNorth});
  CHECK(!b.find(P, Pl, pad::kLeftShoulder));
  // Loop to Y, Wave's only one: they swap (Wave takes RB).
  r = b.replace(P, Pl, Control::Loop, pad::kNorth);
  CHECK(r.outcome == ControlBindings::Outcome::Done && r.swapped && r.other == Control::Wave);
  CHECK(b.get(P, Pl, Control::Wave) == std::vector<std::uint32_t>{pad::kRightShoulder});
  CHECK(exclusive(b));
  // The menus are their own: A still confirms there.
  CHECK(b.find(P, M, pad::kSouth) == Control::Confirm);
  // A control with no buttons cannot take another's only one.
  CHECK(b.get(P, Pl, Control::LineThicker).empty());
  r = b.replace(P, Pl, Control::LineThicker, pad::kStart);
  CHECK(r.outcome == ControlBindings::Outcome::Refused && r.other == Control::Pause);
  CHECK(b.find(P, Pl, pad::kStart) == Control::Pause);
  // ... but can have a free button, or one of several.
  CHECK(b.replace(P, Pl, Control::LineThicker, pad::kLeftShoulder).outcome == ControlBindings::Outcome::Done);
  CHECK(b.replace(P, Pl, Control::LineThinner, pad::kDpadUp).outcome == ControlBindings::Outcome::Done);
  CHECK(b.get(P, Pl, Control::Pit) == std::vector<std::uint32_t>{pad::kDpadDown});
  // Add: taken from a control with several, refused from one with one; at most five.
  CHECK(b.add(P, Pl, Control::Pit, pad::kDpadUp).outcome == ControlBindings::Outcome::Refused);  // (Line width -'s only one)
  CHECK(b.add(P, Pl, Control::Pit, pad::kStart).outcome == ControlBindings::Outcome::Refused);
  CHECK(b.add(P, Pl, Control::Pit, pad::kWest).outcome == ControlBindings::Outcome::Done);
  CHECK(b.add(P, Pl, Control::Pit, pad::kEast).outcome == ControlBindings::Outcome::Done);
  CHECK(b.add(P, Pl, Control::Pit, pad::kGuide).outcome == ControlBindings::Outcome::Done);
  CHECK(b.add(P, Pl, Control::Pit, pad::kMisc1).outcome == ControlBindings::Outcome::Done);
  CHECK(b.add(P, Pl, Control::Pit, 16).outcome == ControlBindings::Outcome::Full);  // (a paddle)
  // Remove: the last one goes, never the only one.
  CHECK(b.remove_last(P, Pl, Control::Pit).outcome == ControlBindings::Outcome::Done);
  CHECK(!has(b.get(P, Pl, Control::Pit), pad::kMisc1));
  CHECK(b.remove_last(P, Pl, Control::Pause).outcome == ControlBindings::Outcome::Refused);
  CHECK(exclusive(b));
  // Reset: one device only.
  b.replace(Device::Keyboard, Pl, Control::Block, key::kZ);
  b.reset(P);
  CHECK(b.get(P, Pl, Control::Block) == ControlBindings::defaults().get(P, Pl, Control::Block));
  CHECK(b.get(Device::Keyboard, Pl, Control::Block) == std::vector<std::uint32_t>{key::kZ});
}

TEST(controls_are_saved_and_loaded) {
  SaveData d;
  d.options.controls.replace(Device::Gamepad, Context::Play, Control::Block, pad::kSouth);
  d.options.controls.replace(Device::Keyboard, Context::Menus, Control::Confirm, key::kK);
  d.options.controls.add(Device::VrControllers, Context::Play, Control::QuitSong, vr_button::kRightStick);
  assign_touch(d.options.touch_buttons, 0, 3);  // the upper left does wave, the lower right block
  const std::string text = d.to_text();
  const SaveData back = SaveData::from_text(text);
  CHECK(back.options.controls == d.options.controls);
  CHECK(back.options.touch_buttons == d.options.touch_buttons);
  CHECK(back.options.touch_buttons[0] == 3 && back.options.touch_buttons[3] == 0);
  CHECK(exclusive(back.options.controls));
  // Ours are not written; a broken touch line is ignored; a hand-edited duplicate moves.
  CHECK(SaveData().to_text().find("controls ") == std::string::npos);
  const SaveData odd = SaveData::from_text("touch_buttons 0 0 1 2\ncontrols pad play pit 9\ncontrols bogus play pit 1\n");
  CHECK(odd.options.touch_buttons == kTouchDefault);
  CHECK(odd.options.controls.find(Device::Gamepad, Context::Play, pad::kLeftShoulder) == Control::Pit);
  CHECK(odd.options.controls.get(Device::Gamepad, Context::Play, Control::Block).empty());
}

TEST(touch_buttons_follow_the_players_layout) {
  TouchAssignment t = kTouchDefault;
  assign_touch(t, 2, 0);  // block to the upper right: loop goes to the upper left
  CHECK(t[2] == 0 && t[0] == 2 && t[1] == 1 && t[3] == 3);
  TouchControls c;
  c.layout(16.0f / 9.0f);
  c.set_mode(TouchControls::Mode::Play);
  c.set_assignment(t);
  const auto& upper_right = c.place(TouchControls::kLoop);
  CHECK(c.down(1, upper_right.x, upper_right.y, 0.0).presses == kPressBlock);
  CHECK(c.action_at(TouchControls::kBlock) == TouchControls::kLoop);
  c.set_assignment({0, 0, 1, 2});  // (not each once: ignored)
  CHECK(c.action_at(TouchControls::kBlock) == TouchControls::kLoop);
}

TEST(controls_screen_sets_a_button_by_waiting_for_it) {
  Options o;
  ControlsScreen s(1, {Device::Gamepad, Device::Keyboard}, false);
  SettingsPanel::Input confirm, right, left, down, cancel;
  confirm.confirm = true, right.right = true, left.left = true, down.down = true, cancel.cancel = true;
  CHECK(s.rows(o).size() == 3);                                       // Gamepad, Keyboard, Back
  CHECK(s.tick(confirm, 0.1, o) == ControlsScreen::Result::Moved);    // Gamepad
  CHECK(s.rows(o).size() == 4);                                       // Playing, Menus, Reset, Back
  CHECK(s.tick(confirm, 0.1, o) == ControlsScreen::Result::Moved);    // Playing
  CHECK(s.rows(o)[0].value == "LB");
  CHECK(s.tick(confirm, 0.1, o) == ControlsScreen::Result::Waiting);  // Block: waiting
  CHECK(s.waiting() && s.waiting_for() == Device::Gamepad);
  CHECK(s.rows(o)[0].value.find('5') != std::string::npos);  // (counting down)
  CHECK(s.pressed(pad::kSouth, o) == ControlsScreen::Result::Changed);
  CHECK(o.controls.get(Device::Gamepad, Context::Play, Control::Block) == std::vector<std::uint32_t>{pad::kSouth});
  CHECK(!s.note().empty());  // "Taken from Wave"
  // Add, then wait out.
  CHECK(s.tick(right, 0.1, o) == ControlsScreen::Result::Waiting);
  CHECK(s.pressed(pad::kWest, o) == ControlsScreen::Result::Changed);
  CHECK(o.controls.get(Device::Gamepad, Context::Play, Control::Block).size() == 2);
  CHECK(s.tick(left, 0.1, o) == ControlsScreen::Result::Changed);
  CHECK(s.tick(left, 0.1, o) == ControlsScreen::Result::Refused);  // (its only one)
  CHECK(s.tick(confirm, 0.1, o) == ControlsScreen::Result::Waiting);
  for (int i = 0; i < 60 && s.waiting(); ++i) s.tick({}, 0.1, o);
  CHECK(!s.waiting());
  // Resting on the list's Back row (the last), as the game ticks it every frame.
  SettingsPanel::Input up;
  up.up = true;
  s.tick(up, 0.1, o);  // (wraps to Back)
  for (int i = 0; i < 5; ++i) CHECK(s.tick({}, 0.1, o) == ControlsScreen::Result::None);
  SettingsPanel::Input down1;
  down1.down = true;
  s.tick(down1, 0.1, o);  // (back to Block)
  // Back up, reset this controller.
  CHECK(s.tick(cancel, 0.1, o) == ControlsScreen::Result::Moved);
  s.tick(down, 0.1, o), s.tick(down, 0.1, o);
  CHECK(s.tick(confirm, 0.1, o) == ControlsScreen::Result::Moved);  // Reset to defaults: asks first
  CHECK(s.rows(o).size() == 2 && s.title().find('?') != std::string::npos);
  CHECK(s.tick(confirm, 0.1, o) == ControlsScreen::Result::Moved);  // (on Cancel: nothing reset)
  CHECK(!(o.controls == ControlBindings::defaults()));
  s.tick(confirm, 0.1, o);                                           // asks again
  CHECK(s.tick(up, 0.1, o) == ControlsScreen::Result::Moved);        // Confirm
  CHECK(s.tick(confirm, 0.1, o) == ControlsScreen::Result::Changed);
  CHECK(o.controls == ControlBindings::defaults());
  CHECK(s.tick(cancel, 0.1, o) == ControlsScreen::Result::Moved);
  CHECK(s.tick(cancel, 0.1, o) == ControlsScreen::Result::Close);
}

TEST(controls_screen_moves_the_phones_touch_buttons) {
  Options o;
  ControlsScreen s(0, {Device::Gamepad}, true);
  SettingsPanel::Input confirm, right;
  confirm.confirm = true, right.right = true;
  s.tick(confirm, 0.1, o);  // Touch screen
  CHECK(s.rows(o).size() == 6);
  CHECK(s.tick(right, 0.1, o) == ControlsScreen::Result::Changed);  // block one place on: lower left, pit up to upper left
  CHECK(o.touch_buttons[1] == 0 && o.touch_buttons[0] == 1);
  // Every label of every language in the font's characters (to_font_text gives '?' for none).
  for (int l = 0; l < 5; ++l) {
    ControlsScreen t(l, {Device::Gamepad, Device::Keyboard, Device::VrControllers}, true);
    for (const auto& r : t.rows(o)) CHECK(r.label.find('?') == std::string::npos);
    for (int k = 0; k < kControlCount; ++k) CHECK(to_font_text(t.label(Control(k))).find('?') == std::string::npos);
    for (std::uint32_t b = 0; b < 26; ++b) CHECK(to_font_text(t.button_name(Device::Gamepad, b)).find('?') == std::string::npos);
  }
}
