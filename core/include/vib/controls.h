#pragma once
// The player's own controls (ours, session 7): which button does what, for each kind
// of controller, in play and in the menus. Settings > Controls changes them; save.txt
// keeps the ones that differ from ours.
//
// Platform-free. A button is a number per device: a gamepad's SDL gamepad button (its
// triggers 64 and 65), a keyboard's SDL keycode, a headset controller's input (see
// vr_button below). The app turns every press it receives into the press the game's
// code already understands for that control (canonical()), so the rest of the game is
// unchanged; a button that is not bound in the context it is pressed in does nothing.
//
// Rules for changes, so no one is ever left without a way to play or to leave a menu:
// a button belongs to at most one control per device and context; setting a control
// to a button that was another control's only one swaps them (that control takes over
// this one's buttons); a change that would leave a control with no button when it had
// one is refused.

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace vib {

enum class Device : std::uint8_t { Gamepad, Keyboard, VrControllers };
constexpr int kDeviceCount = 3;
enum class Context : std::uint8_t { Play, Menus };
constexpr int kContextCount = 2;

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wshadow"  // (GCC takes Control::Block for a shadow of vib::Block, course_gen.h's audio block)
#endif
enum class Control : std::uint8_t {
  // In play.
  Block, Pit, Loop, Wave,
  Pause,        // our pause and options (Start)
  QuitSong,     // the original's Start: leave the song, "again?" (Select)
  ScrollUp, ScrollDown,  // scroll speed (in the menus: on the course selects)
  Overlay,      // the performance overlay (L3)
  Recenter,     // recentre the headset, or the camera beside Vibri back as it started (R3)
  WobbleDown, WobbleUp,  // wobble size, in play
  LineThinner, LineThicker,
  SoundEarlier, SoundLater,  // sound timing, in play
  // In the menus.
  Up, Down, Left, Right, Confirm, Back,
  Options,      // our settings (Start)
};
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif
constexpr int kControlCount = 23;

// The controls each context has, in the order the Controls screen lists them.
const std::vector<Control>& controls_in(Context c);

// Button numbers (equal to SDL3's; the app checks that they agree).
namespace pad {
constexpr std::uint32_t kSouth = 0, kEast = 1, kWest = 2, kNorth = 3, kBack = 4, kGuide = 5, kStart = 6, kLeftStick = 7,
                        kRightStick = 8, kLeftShoulder = 9, kRightShoulder = 10, kDpadUp = 11, kDpadDown = 12,
                        kDpadLeft = 13, kDpadRight = 14, kMisc1 = 15, kButtonCount = 26;
constexpr std::uint32_t kLeftTrigger = 64, kRightTrigger = 65;  // (axes in SDL: pulled past halfway)
}  // namespace pad
namespace key {
constexpr std::uint32_t kReturn = 0x0d, kEscape = 0x1b, kBackspace = 0x08, kTab = 0x09, kSpace = 0x20, kMinus = 0x2d,
                        kEquals = 0x3d, kLeftBracket = 0x5b, kRightBracket = 0x5d, kA = 0x61, kD = 0x64, kJ = 0x6a,
                        kK = 0x6b, kP = 0x70, kS = 0x73, kW = 0x77, kX = 0x78, kZ = 0x7a, kF3 = 0x4000003c,
                        kHome = 0x4000004a, kPageUp = 0x4000004b, kPageDown = 0x4000004e, kRight = 0x4000004f,
                        kLeft = 0x40000050, kDown = 0x40000051, kUp = 0x40000052;
}  // namespace key
// A headset's controllers (Quest Touch, Steam Frame): the inputs XrDisplay reads, by number.
namespace vr_button {
constexpr std::uint32_t kLeftTrigger = 0, kRightTrigger = 1, kLeftGrip = 2, kRightGrip = 3, kX = 4, kY = 5, kA = 6, kB = 7,
                        kMenu = 8, kLeftStick = 9, kRightStick = 10,
                        // The left stick pushed up, down, left, right (sent in the menus only).
                        kStickUp = 11, kStickDown = 12, kStickLeft = 13, kStickRight = 14,
                        // The Steam Frame's controllers only (S.3): bumpers, the left hand's
                        // d-pad and View. (Its X, Y and Menu are on the right hand; numbers as Touch's.)
                        kLeftBumper = 15, kRightBumper = 16, kDpadUp = 17, kDpadDown = 18, kDpadLeft = 19,
                        kDpadRight = 20, kView = 21, kCount = 22;
}  // namespace vr_button

// What the game's own code reacts to for a control in a context: a gamepad button
// (or trigger), a key, or both (pad -1 / key 0: none). A press from a gamepad or a
// headset controller becomes the gamepad form if there is one, else the key; a key
// press the key form if there is one, else the gamepad's.
struct Canonical {
  int pad = -1;
  std::uint32_t key = 0;
};
Canonical canonical(Context c, Control k);

class ControlBindings {
 public:
  ControlBindings();  // ours, as the game had them before Controls existed
  static const ControlBindings& defaults();

  const std::vector<std::uint32_t>& get(Device d, Context c, Control k) const { return at(d, c, k); }
  // The control a button is bound to, in a context.
  std::optional<Control> find(Device d, Context c, std::uint32_t button) const;
  // Whether a button means something to the game's own code in a context (a control's
  // canonical form): if it is not bound there, its press must not reach the game.
  static bool is_canonical(Device d, Context c, std::uint32_t button);

  enum class Outcome { Done, Unchanged, Refused, Full };
  struct Result {
    Outcome outcome = Outcome::Unchanged;
    Control other = Control::Block;  // the control that lost the button (Done), or would be left with none (Refused)
    bool swapped = false;            // (Done) the other took this control's old buttons
  };
  static constexpr std::size_t kMaxButtons = 5;
  // The button becomes this control's only one; a control that had it takes this one's
  // old buttons (refused if this one had none, and that one would be left with none).
  Result replace(Device d, Context c, Control k, std::uint32_t button);
  // The button added to this control's (up to kMaxButtons); taken from a control that
  // had it, refused if that was its only one.
  Result add(Device d, Context c, Control k, std::uint32_t button);
  // This control's last button taken away; refused if it is its only one.
  Result remove_last(Device d, Context c, Control k);
  void reset(Device d);  // every control of a device back to ours
  bool is_default(Device d, Context c, Control k) const { return get(d, c, k) == defaults().get(d, c, k); }

  // save.txt: "controls <device> <context> <control> <buttons...>" for each control that
  // differs from ours (no buttons: none). from_line() takes such a line's fields after
  // the key and returns false if it is not one; a list breaking the rules is ignored.
  std::vector<std::string> to_lines() const;
  bool from_line(const std::string& fields);

  bool operator==(const ControlBindings& o) const { return lists_ == o.lists_; }

 private:
  std::vector<std::uint32_t>& at(Device d, Context c, Control k) {
    return lists_[std::size_t(d)][std::size_t(c)][std::size_t(k)];
  }
  const std::vector<std::uint32_t>& at(Device d, Context c, Control k) const {
    return lists_[std::size_t(d)][std::size_t(c)][std::size_t(k)];
  }
  std::array<std::array<std::array<std::vector<std::uint32_t>, kControlCount>, kContextCount>, kDeviceCount> lists_;
};

const char* device_id(Device d);    // "pad", "key", "vr"
const char* context_id(Context c);  // "play", "menus"
const char* control_id(Control k);  // "block", "pit", ...

// The phone's touch buttons (task 4.20): which of block, pit, loop and wave each of the
// four places does (upper left, lower left, upper right, lower right; ours: in that
// order). Always each once.
using TouchAssignment = std::array<std::uint8_t, 4>;
constexpr TouchAssignment kTouchDefault = {0, 1, 2, 3};
// The place doing `action` (0-3) takes `place`'s action and `place` does `action`.
void assign_touch(TouchAssignment& t, int place, int action);

}  // namespace vib
