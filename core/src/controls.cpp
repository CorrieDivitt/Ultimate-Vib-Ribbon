#include "vib/controls.h"

#include <algorithm>
#include <sstream>

namespace vib {

namespace {

using K = Control;

const char* const kControlIds[kControlCount] = {
    "block", "pit", "loop", "wave", "pause", "quit_song", "scroll_up", "scroll_down", "overlay", "recenter", "wobble_down",
    "wobble_up", "line_thinner", "line_thicker", "sound_earlier", "sound_later", "up", "down", "left", "right", "confirm",
    "back", "options"};
const char* const kDeviceIds[kDeviceCount] = {"pad", "key", "vr"};
const char* const kContextIds[kContextCount] = {"play", "menus"};

// What the game's code already understood before Controls existed (main.cpp's event
// handling): play's buttons and keys, and the menus' (the pause's list uses these too).
Canonical canonical_play(Control k) {
  switch (k) {
    case K::Block: return {int(pad::kLeftShoulder), key::kLeft};
    case K::Pit: return {int(pad::kDpadDown), key::kDown};
    case K::Loop: return {int(pad::kRightShoulder), key::kRight};
    case K::Wave: return {int(pad::kSouth), key::kSpace};
    case K::Pause: return {int(pad::kStart), key::kP};
    case K::QuitSong: return {int(pad::kBack), key::kEscape};
    case K::ScrollUp: return {int(pad::kRightTrigger), key::kPageUp};
    case K::ScrollDown: return {int(pad::kLeftTrigger), key::kPageDown};
    case K::Overlay: return {int(pad::kLeftStick), key::kF3};
    case K::Recenter: return {int(pad::kRightStick), key::kHome};
    case K::WobbleDown: return {int(pad::kDpadLeft), 0};
    case K::WobbleUp: return {int(pad::kDpadRight), 0};
    case K::LineThinner: return {-1, key::kMinus};
    case K::LineThicker: return {-1, key::kEquals};
    case K::SoundEarlier: return {-1, key::kLeftBracket};
    case K::SoundLater: return {-1, key::kRightBracket};
    default: return {};
  }
}

Canonical canonical_menus(Control k) {
  switch (k) {
    case K::Up: return {int(pad::kDpadUp), key::kUp};
    case K::Down: return {int(pad::kDpadDown), key::kDown};
    case K::Left: return {int(pad::kDpadLeft), key::kLeft};
    case K::Right: return {int(pad::kDpadRight), key::kRight};
    case K::Confirm: return {int(pad::kSouth), key::kReturn};
    case K::Back: return {int(pad::kEast), key::kEscape};
    case K::Options: return {int(pad::kStart), key::kP};
    case K::ScrollUp: return {int(pad::kRightTrigger), key::kPageUp};
    case K::ScrollDown: return {int(pad::kLeftTrigger), key::kPageDown};
    case K::Overlay: return {int(pad::kLeftStick), key::kF3};
    case K::Recenter: return {int(pad::kRightStick), key::kHome};
    case K::LineThinner: return {-1, key::kMinus};
    case K::LineThicker: return {-1, key::kEquals};
    default: return {};
  }
}

}  // namespace

const std::vector<Control>& controls_in(Context c) {
  static const std::vector<Control> play = {K::Block,    K::Pit,        K::Loop,     K::Wave,        K::Pause,
                                            K::QuitSong, K::ScrollUp,   K::ScrollDown, K::Overlay,   K::Recenter,
                                            K::WobbleDown, K::WobbleUp, K::LineThinner, K::LineThicker, K::SoundEarlier,
                                            K::SoundLater};
  static const std::vector<Control> menus = {K::Up,       K::Down,       K::Left,       K::Right,       K::Confirm,
                                             K::Back,     K::Options,    K::ScrollUp,   K::ScrollDown,  K::Overlay,
                                             K::Recenter, K::LineThinner, K::LineThicker};
  return c == Context::Play ? play : menus;
}

Canonical canonical(Context c, Control k) { return c == Context::Play ? canonical_play(k) : canonical_menus(k); }

ControlBindings::ControlBindings() {
  auto set = [&](Device d, Context c, Control k, std::vector<std::uint32_t> buttons) { at(d, c, k) = std::move(buttons); };
  constexpr Device P = Device::Gamepad, Kb = Device::Keyboard, V = Device::VrControllers;
  constexpr Context Pl = Context::Play, M = Context::Menus;
  namespace p = pad;
  namespace kk = key;
  namespace v = vr_button;
  // Gamepad (an Xbox layout): LB block, d-pad up or down pit, RB loop, Y or A wave
  // (the original's L1/L2, Up/Down, R1/R2, Triangle/Cross); triggers the scroll speed.
  set(P, Pl, K::Block, {p::kLeftShoulder});
  set(P, Pl, K::Pit, {p::kDpadUp, p::kDpadDown});
  set(P, Pl, K::Loop, {p::kRightShoulder});
  set(P, Pl, K::Wave, {p::kNorth, p::kSouth});
  set(P, Pl, K::Pause, {p::kStart});
  set(P, Pl, K::QuitSong, {p::kBack});
  set(P, Pl, K::ScrollUp, {p::kRightTrigger});
  set(P, Pl, K::ScrollDown, {p::kLeftTrigger});
  set(P, Pl, K::Overlay, {p::kLeftStick});
  set(P, Pl, K::Recenter, {p::kRightStick});
  set(P, Pl, K::WobbleDown, {p::kDpadLeft});
  set(P, Pl, K::WobbleUp, {p::kDpadRight});
  set(P, M, K::Up, {p::kDpadUp});
  set(P, M, K::Down, {p::kDpadDown});
  set(P, M, K::Left, {p::kDpadLeft});
  set(P, M, K::Right, {p::kDpadRight});
  set(P, M, K::Confirm, {p::kSouth});
  set(P, M, K::Back, {p::kEast, p::kNorth});
  set(P, M, K::Options, {p::kStart});
  set(P, M, K::ScrollUp, {p::kRightTrigger});
  set(P, M, K::ScrollDown, {p::kLeftTrigger});
  set(P, M, K::Overlay, {p::kLeftStick});
  set(P, M, K::Recenter, {p::kRightStick});
  // Keyboard.
  set(Kb, Pl, K::Block, {kk::kLeft, kk::kA});
  set(Kb, Pl, K::Pit, {kk::kUp, kk::kDown, kk::kW, kk::kS});
  set(Kb, Pl, K::Loop, {kk::kRight, kk::kD});
  set(Kb, Pl, K::Wave, {kk::kSpace, kk::kJ, kk::kK});
  set(Kb, Pl, K::Pause, {kk::kP, kk::kTab});
  set(Kb, Pl, K::QuitSong, {kk::kEscape});
  set(Kb, Pl, K::ScrollUp, {kk::kPageUp});
  set(Kb, Pl, K::ScrollDown, {kk::kPageDown});
  set(Kb, Pl, K::Overlay, {kk::kF3});
  set(Kb, Pl, K::Recenter, {kk::kHome});
  set(Kb, Pl, K::LineThinner, {kk::kMinus});
  set(Kb, Pl, K::LineThicker, {kk::kEquals});
  set(Kb, Pl, K::SoundEarlier, {kk::kLeftBracket});
  set(Kb, Pl, K::SoundLater, {kk::kRightBracket});
  set(Kb, M, K::Up, {kk::kUp, kk::kW});
  set(Kb, M, K::Down, {kk::kDown, kk::kS});
  set(Kb, M, K::Left, {kk::kLeft, kk::kA});
  set(Kb, M, K::Right, {kk::kRight, kk::kD});
  set(Kb, M, K::Confirm, {kk::kReturn, kk::kSpace, kk::kZ});
  set(Kb, M, K::Back, {kk::kEscape, kk::kBackspace, kk::kX});
  set(Kb, M, K::Options, {kk::kP, kk::kTab});
  set(Kb, M, K::ScrollUp, {kk::kPageUp});
  set(Kb, M, K::ScrollDown, {kk::kPageDown});
  set(Kb, M, K::Overlay, {kk::kF3});
  set(Kb, M, K::Recenter, {kk::kHome});
  set(Kb, M, K::LineThinner, {kk::kMinus});
  set(Kb, M, K::LineThicker, {kk::kEquals});
  // Touch controllers (owner's layout, session 5): triggers block and loop, X / Y / left
  // grip pit, A / B / right grip wave; in the menus right trigger or A confirm, left
  // trigger or B back. The left stick moves the menus' cursor (not a button).
  // The Steam Frame's controllers (S.3) add a gamepad's: bumpers block and loop, d-pad up
  // or down pit, left or right the wobble, View the original's Start; in the menus the
  // d-pad moves and the bumpers change the scroll speed.
  set(V, Pl, K::Block, {v::kLeftTrigger, v::kLeftBumper});
  set(V, Pl, K::Pit, {v::kLeftGrip, v::kX, v::kY, v::kDpadUp, v::kDpadDown});
  set(V, Pl, K::Loop, {v::kRightTrigger, v::kRightBumper});
  set(V, Pl, K::Wave, {v::kRightGrip, v::kA, v::kB});
  set(V, Pl, K::Pause, {v::kMenu});
  set(V, Pl, K::QuitSong, {v::kView});
  set(V, Pl, K::Overlay, {v::kLeftStick});
  set(V, Pl, K::Recenter, {v::kRightStick});
  set(V, Pl, K::WobbleDown, {v::kDpadLeft});
  set(V, Pl, K::WobbleUp, {v::kDpadRight});
  set(V, M, K::Up, {v::kStickUp, v::kDpadUp});
  set(V, M, K::Down, {v::kStickDown, v::kDpadDown});
  set(V, M, K::Left, {v::kStickLeft, v::kDpadLeft});
  set(V, M, K::Right, {v::kStickRight, v::kDpadRight});
  set(V, M, K::Confirm, {v::kRightTrigger, v::kA});
  set(V, M, K::Back, {v::kLeftTrigger, v::kB});
  set(V, M, K::Options, {v::kMenu});
  set(V, M, K::ScrollUp, {v::kRightBumper});
  set(V, M, K::ScrollDown, {v::kLeftBumper});
  set(V, M, K::Overlay, {v::kLeftStick});
  set(V, M, K::Recenter, {v::kRightStick});
}

const ControlBindings& ControlBindings::defaults() {
  static const ControlBindings d;
  return d;
}

std::optional<Control> ControlBindings::find(Device d, Context c, std::uint32_t button) const {
  for (const Control k : controls_in(c)) {
    const auto& list = at(d, c, k);
    if (std::find(list.begin(), list.end(), button) != list.end()) return k;
  }
  return std::nullopt;
}

bool ControlBindings::is_canonical(Device d, Context c, std::uint32_t button) {
  for (const Control k : controls_in(c)) {
    const Canonical x = canonical(c, k);
    if (d == Device::Keyboard ? (x.key != 0 && x.key == button) : (x.pad >= 0 && std::uint32_t(x.pad) == button)) return true;
  }
  return false;
}

ControlBindings::Result ControlBindings::replace(Device d, Context c, Control k, std::uint32_t button) {
  Result r;
  auto& mine = at(d, c, k);
  if (mine.size() == 1 && mine[0] == button) return r;  // (already just that)
  const std::optional<Control> owner = find(d, c, button);
  if (owner && *owner == k) {  // one of several: it becomes the only one
    mine = {button};
    r.outcome = Outcome::Done;
    r.other = k;
    return r;
  }
  if (owner) {
    auto& theirs = at(d, c, *owner);
    const bool leaves_none = theirs.size() == 1 && mine.empty();
    if (leaves_none) {
      r.outcome = Outcome::Refused;
      r.other = *owner;
      return r;
    }
    theirs.erase(std::find(theirs.begin(), theirs.end(), button));
    if (theirs.empty()) {  // swapped: it takes this control's old buttons
      theirs = mine;
      r.swapped = true;
    }
    r.other = *owner;
  } else {
    r.other = k;
  }
  mine = {button};
  r.outcome = Outcome::Done;
  return r;
}

ControlBindings::Result ControlBindings::add(Device d, Context c, Control k, std::uint32_t button) {
  Result r;
  auto& mine = at(d, c, k);
  if (std::find(mine.begin(), mine.end(), button) != mine.end()) return r;
  if (mine.size() >= kMaxButtons) {
    r.outcome = Outcome::Full;
    return r;
  }
  const std::optional<Control> owner = find(d, c, button);
  if (owner) {
    auto& theirs = at(d, c, *owner);
    if (theirs.size() == 1) {
      r.outcome = Outcome::Refused;
      r.other = *owner;
      return r;
    }
    theirs.erase(std::find(theirs.begin(), theirs.end(), button));
    r.other = *owner;
  } else {
    r.other = k;
  }
  mine.push_back(button);
  r.outcome = Outcome::Done;
  return r;
}

ControlBindings::Result ControlBindings::remove_last(Device d, Context c, Control k) {
  Result r;
  auto& mine = at(d, c, k);
  if (mine.empty()) return r;
  if (mine.size() == 1) {
    r.outcome = Outcome::Refused;
    r.other = k;
    return r;
  }
  mine.pop_back();
  r.outcome = Outcome::Done;
  r.other = k;
  return r;
}

void ControlBindings::reset(Device d) { lists_[std::size_t(d)] = defaults().lists_[std::size_t(d)]; }

std::vector<std::string> ControlBindings::to_lines() const {
  std::vector<std::string> out;
  for (int d = 0; d < kDeviceCount; ++d)
    for (int c = 0; c < kContextCount; ++c)
      for (const Control k : controls_in(Context(c))) {
        if (is_default(Device(d), Context(c), k)) continue;
        std::ostringstream line;
        line << "controls " << kDeviceIds[d] << ' ' << kContextIds[c] << ' ' << kControlIds[int(k)];
        for (const std::uint32_t b : get(Device(d), Context(c), k)) line << ' ' << b;
        out.push_back(line.str());
      }
  return out;
}

bool ControlBindings::from_line(const std::string& fields) {
  std::istringstream in(fields);
  std::string dev, ctx, ctl;
  if (!(in >> dev >> ctx >> ctl)) return false;
  int d = -1, c = -1, k = -1;
  for (int i = 0; i < kDeviceCount; ++i)
    if (dev == kDeviceIds[i]) d = i;
  for (int i = 0; i < kContextCount; ++i)
    if (ctx == kContextIds[i]) c = i;
  for (int i = 0; i < kControlCount; ++i)
    if (ctl == kControlIds[i]) k = i;
  if (d < 0 || c < 0 || k < 0) return false;
  const auto& listed = controls_in(Context(c));
  if (std::find(listed.begin(), listed.end(), Control(k)) == listed.end()) return false;
  std::vector<std::uint32_t> buttons;
  long long v = 0;
  while (buttons.size() < kMaxButtons && in >> v)
    if (v >= 0 && v <= 0xFFFFFFFFll) buttons.push_back(std::uint32_t(v));
  // A button can do only one thing per context: take it from whoever else has it (the
  // lines come one by one, each control's whole list).
  for (const std::uint32_t b : buttons) {
    const std::optional<Control> owner = find(Device(d), Context(c), b);
    if (owner && int(*owner) != k) {
      auto& theirs = at(Device(d), Context(c), *owner);
      theirs.erase(std::find(theirs.begin(), theirs.end(), b));
    }
  }
  at(Device(d), Context(c), Control(k)) = std::move(buttons);
  return true;
}

const char* device_id(Device d) { return kDeviceIds[int(d)]; }
const char* context_id(Context c) { return kContextIds[int(c)]; }
const char* control_id(Control k) { return kControlIds[int(k)]; }

void assign_touch(TouchAssignment& t, int place, int action) {
  if (place < 0 || place > 3 || action < 0 || action > 3) return;
  for (int p = 0; p < 4; ++p)
    if (t[std::size_t(p)] == action) t[std::size_t(p)] = t[std::size_t(place)];
  t[std::size_t(place)] = std::uint8_t(action);
}

}  // namespace vib
