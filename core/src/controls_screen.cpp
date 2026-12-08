#include "vib/controls_screen.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace vib {

namespace {

constexpr int kLanguages = 5;  // German, English, Spanish, French, Italian (the PAL menus)
int table_language(int l) { return l >= 0 && l < kLanguages ? l : 1; }  // (Japanese: English)

// Our own words. Order as vib::Control.
const char* const kControlNames[kLanguages][kControlCount] = {
    {"Block", "Grube", "Schleife", "Welle", "Pause und Optionen", "Lied beenden", "Scrolltempo +", "Scrolltempo -",
     "Leistungsanzeige", "Ansicht zentrieren", "Wackelgröße -", "Wackelgröße +", "Linienstärke -", "Linienstärke +",
     "Tonversatz -", "Tonversatz +", "Hoch", "Runter", "Links", "Rechts", "Bestätigen", "Zurück", "Optionen"},
    {"Block", "Pit", "Loop", "Wave", "Pause and options", "Quit song", "Scroll speed +", "Scroll speed -",
     "Performance overlay", "Recenter view", "Wobble size -", "Wobble size +", "Line width -", "Line width +",
     "Sound timing -", "Sound timing +", "Up", "Down", "Left", "Right", "Confirm", "Back", "Options"},
    {"Bloque", "Foso", "Rizo", "Onda", "Pausa y opciones", "Salir de la canción", "Velocidad de avance +",
     "Velocidad de avance -", "Rendimiento", "Centrar vista", "Temblor -", "Temblor +", "Grosor de línea -",
     "Grosor de línea +", "Desfase de sonido -", "Desfase de sonido +", "Arriba", "Abajo", "Izquierda", "Derecha",
     "Confirmar", "Volver", "Opciones"},
    {"Bloc", "Fosse", "Boucle", "Vague", "Pause et options", "Quitter la chanson", "Vitesse de défilement +",
     "Vitesse de défilement -", "Performances", "Recentrer la vue", "Tremblement -", "Tremblement +", "Épaisseur -",
     "Épaisseur +", "Décalage du son -", "Décalage du son +", "Haut", "Bas", "Gauche", "Droite", "Valider", "Retour",
     "Options"},
    {"Blocco", "Fossa", "Giro", "Onda", "Pausa e opzioni", "Esci dalla canzone", "Velocità di scorrimento +",
     "Velocità di scorrimento -", "Prestazioni", "Ricentra la vista", "Tremolio -", "Tremolio +", "Spessore -",
     "Spessore +", "Ritardo audio -", "Ritardo audio +", "Su", "Giù", "Sinistra", "Destra", "Conferma", "Indietro",
     "Opzioni"},
};
const char* const kTitle[kLanguages] = {"Steuerung", "Controls", "Controles", "Commandes", "Comandi"};
const char* const kDevices[kLanguages][kDeviceCount] = {
    {"Gamepad", "Tastatur", "VR-Controller"},
    {"Gamepad", "Keyboard", "VR controllers"},
    {"Mando", "Teclado", "Mandos de RV"},
    {"Manette", "Clavier", "Manettes VR"},
    {"Gamepad", "Tastiera", "Controller VR"},
};
const char* const kTouchScreen[kLanguages] = {"Touchscreen", "Touch screen", "Pantalla táctil", "Écran tactile", "Touch screen"};
const char* const kContexts[kLanguages][kContextCount] = {
    {"Im Spiel", "Menüs"}, {"Playing", "Menus"}, {"Jugando", "Menús"}, {"En jeu", "Menus"}, {"In gioco", "Menu"}};
const char* const kReset[kLanguages] = {"Standard wiederherstellen", "Reset to defaults", "Restablecer", "Réinitialiser",
                                        "Ripristina predefiniti"};
const char* const kAskReset[kLanguages] = {"Steuerung zurücksetzen?", "Reset controls to default?",
                                           "¿Restablecer los controles?", "Réinitialiser les commandes?",
                                           "Ripristinare i comandi predefiniti?"};
const char* const kCancel[kLanguages] = {"Abbrechen", "Cancel", "Cancelar", "Annuler", "Annulla"};
const char* const kBack[kLanguages] = {"Zurück", "Back", "Volver", "Retour", "Indietro"};
const char* const kNone[kLanguages] = {"Keine", "None", "Ninguno", "Aucun", "Nessuno"};
const char* const kPressSet[kLanguages] = {"Taste drücken (%d)", "Press a button (%d)", "Pulsa un botón (%d)",
                                           "Appuie sur un bouton (%d)", "Premi un tasto (%d)"};
const char* const kPressAdd[kLanguages] = {"Weitere Taste drücken (%d)", "Press a button to add (%d)",
                                           "Pulsa otro botón (%d)", "Appuie sur un autre bouton (%d)",
                                           "Premi un altro tasto (%d)"};
const char* const kHintControls[kLanguages] = {
    "Bestätigen: ersetzen   Rechts: hinzufügen   Links: entfernen", "Confirm: set   Right: add   Left: remove",
    "Confirmar: asignar   Derecha: añadir   Izquierda: quitar", "Valider: changer   Droite: ajouter   Gauche: retirer",
    "Conferma: imposta   Destra: aggiungi   Sinistra: togli"};
const char* const kHintTouch[kLanguages] = {"Links / Rechts: Platz tauschen", "Left / Right: swap places",
                                            "Izquierda / Derecha: cambiar sitio", "Gauche / Droite: échanger",
                                            "Sinistra / Destra: scambia"};
const char* const kHintWait[kLanguages] = {"Nichts drücken zum Abbrechen", "Wait to cancel", "Espera para cancelar",
                                           "Attends pour annuler", "Attendi per annullare"};
const char* const kSwapped[kLanguages] = {"Getauscht: %s jetzt %s", "Swapped: %s now %s", "Cambiado: %s ahora %s",
                                          "Échangé: %s maintenant %s", "Scambiato: %s ora %s"};
const char* const kTaken[kLanguages] = {"Von %s genommen", "Taken from %s", "Quitado de %s", "Retiré de %s", "Tolto a %s"};
const char* const kRefused[kLanguages] = {"Einzige Taste für %s", "Only button for %s", "Único botón de %s",
                                          "Seul bouton pour %s", "Unico tasto per %s"};
const char* const kFull[kLanguages] = {"Höchstens 5 Tasten", "Up to 5 buttons", "Máximo 5 botones", "5 boutons au plus",
                                       "Al massimo 5 tasti"};
const char* const kResetDone[kLanguages] = {"Zurückgesetzt", "Reset", "Restablecido", "Réinitialisé", "Ripristinato"};
const char* const kNothing[kLanguages] = {"Nichts gedrückt", "Nothing pressed", "Nada pulsado", "Rien appuyé",
                                          "Niente premuto"};
const char* const kPlaces[kLanguages][4] = {
    {"Oben links", "Unten links", "Oben rechts", "Unten rechts"},
    {"Upper left", "Lower left", "Upper right", "Lower right"},
    {"Arriba izquierda", "Abajo izquierda", "Arriba derecha", "Abajo derecha"},
    {"En haut à gauche", "En bas à gauche", "En haut à droite", "En bas à droite"},
    {"In alto a sinistra", "In basso a sinistra", "In alto a destra", "In basso a destra"},
};
const char* const kDpad[kLanguages] = {"Steuerkreuz", "D-pad", "Cruceta", "Croix", "Croce"};

std::string fill_note(const char* pattern, const std::string& a, const std::string& b = {}) {
  char buf[256];
  std::snprintf(buf, sizeof buf, pattern, a.c_str(), b.c_str());
  return buf;
}

}  // namespace

ControlsScreen::ControlsScreen(int language, std::vector<Device> devices, bool touch_screen)
    : language_(table_language(language)), devices_(std::move(devices)), touch_screen_(touch_screen) {}

std::string ControlsScreen::label(Control k) const { return kControlNames[language_][int(k)]; }

std::string ControlsScreen::button_name(Device d, std::uint32_t b) const {
  const int l = language_;
  if (d == Device::Gamepad) {
    switch (b) {
      case pad::kSouth: return "A";
      case pad::kEast: return "B";
      case pad::kWest: return "X";
      case pad::kNorth: return "Y";
      case pad::kBack: return "Select";
      case pad::kGuide: return "Guide";
      case pad::kStart: return "Start";
      case pad::kLeftStick: return "L3";
      case pad::kRightStick: return "R3";
      case pad::kLeftShoulder: return "LB";
      case pad::kRightShoulder: return "RB";
      case pad::kDpadUp: return std::string(kDpad[l]) + " " + kControlNames[l][int(Control::Up)];
      case pad::kDpadDown: return std::string(kDpad[l]) + " " + kControlNames[l][int(Control::Down)];
      case pad::kDpadLeft: return std::string(kDpad[l]) + " " + kControlNames[l][int(Control::Left)];
      case pad::kDpadRight: return std::string(kDpad[l]) + " " + kControlNames[l][int(Control::Right)];
      case pad::kMisc1: return "Share";
      case 16: return "P1";
      case 17: return "P3";
      case 18: return "P2";
      case 19: return "P4";
      case 20: return "Touchpad";
      case pad::kLeftTrigger: return "LT";
      case pad::kRightTrigger: return "RT";
      default: return "Misc " + std::to_string(b >= 21 ? b - 19 : b);
    }
  }
  if (d == Device::VrControllers) {
    switch (b) {
      case vr_button::kLeftTrigger: return "LT";
      case vr_button::kRightTrigger: return "RT";
      case vr_button::kLeftGrip: return "L grip";
      case vr_button::kRightGrip: return "R grip";
      case vr_button::kX: return "X";
      case vr_button::kY: return "Y";
      case vr_button::kA: return "A";
      case vr_button::kB: return "B";
      case vr_button::kMenu: return "Menu";
      case vr_button::kLeftStick: return "L stick";
      case vr_button::kRightStick: return "R stick";
      case vr_button::kStickUp: return "L stick " + std::string(kControlNames[l][int(Control::Up)]);
      case vr_button::kStickDown: return "L stick " + std::string(kControlNames[l][int(Control::Down)]);
      case vr_button::kStickLeft: return "L stick " + std::string(kControlNames[l][int(Control::Left)]);
      case vr_button::kStickRight: return "L stick " + std::string(kControlNames[l][int(Control::Right)]);
      case vr_button::kLeftBumper: return "LB";
      case vr_button::kRightBumper: return "RB";
      case vr_button::kDpadUp: return "D-pad " + std::string(kControlNames[l][int(Control::Up)]);
      case vr_button::kDpadDown: return "D-pad " + std::string(kControlNames[l][int(Control::Down)]);
      case vr_button::kDpadLeft: return "D-pad " + std::string(kControlNames[l][int(Control::Left)]);
      case vr_button::kDpadRight: return "D-pad " + std::string(kControlNames[l][int(Control::Right)]);
      case vr_button::kView: return "View";
      default: return "?";
    }
  }
  if (key_name_) {
    const std::string n = key_name_(b);
    if (!n.empty()) return n;
  }
  if (b >= 'a' && b <= 'z') return std::string(1, char(b - 'a' + 'A'));
  if (b >= '0' && b <= '9') return std::string(1, char(b));
  switch (b) {
    case key::kLeft: return "Left";
    case key::kRight: return "Right";
    case key::kUp: return "Up";
    case key::kDown: return "Down";
    case key::kSpace: return "Space";
    case key::kReturn: return "Enter";
    case key::kEscape: return "Esc";
    case key::kTab: return "Tab";
    case key::kBackspace: return "Backspace";
    default: return "Key " + std::to_string(b);
  }
}

std::string ControlsScreen::title() const {
  if (asking_) return to_font_text(kAskReset[language_]);
  std::string t = kTitle[language_];
  if (level_ == Level::Touch) return to_font_text(t + ": " + kTouchScreen[language_]);
  if (level_ != Level::Devices) t += std::string(": ") + kDevices[language_][int(device_)];
  if (level_ == Level::Controls) t += std::string(", ") + kContexts[language_][int(context_)];
  return to_font_text(t);
}

int ControlsScreen::row_count() const {
  switch (level_) {
    case Level::Devices: return int(devices_.size()) + (touch_screen_ ? 1 : 0) + 1;
    case Level::Contexts: return kContextCount + 2;
    case Level::Controls: return int(controls_in(context_).size()) + 1;
    case Level::Touch: return 4 + 2;
  }
  return 1;
}

std::vector<ControlsScreen::Row> ControlsScreen::rows(const Options& o) const {
  const int l = language_;
  std::vector<Row> out;
  auto row = [&](const std::string& left, const std::string& right) { out.push_back({to_font_text(left), to_font_text(right)}); };
  if (asking_) {  // Reset to defaults: Confirm or Cancel
    row(kControlNames[l][int(Control::Confirm)], "");
    row(kCancel[l], "");
    return out;
  }
  char wait_text[96] = {};
  if (waiting()) std::snprintf(wait_text, sizeof wait_text, adding_ ? kPressAdd[l] : kPressSet[l], int(std::ceil(wait_)));
  switch (level_) {
    case Level::Devices:
      if (touch_screen_) row(kTouchScreen[l], ">");
      for (const Device d : devices_) row(kDevices[l][int(d)], ">");
      break;
    case Level::Contexts:
      row(kContexts[l][0], ">");
      row(kContexts[l][1], ">");
      row(kReset[l], "");
      break;
    case Level::Controls: {
      const auto& list = controls_in(context_);
      for (std::size_t i = 0; i < list.size(); ++i) {
        if (waiting() && int(i) == cursor_) {
          row(label(list[i]), wait_text);
          continue;
        }
        std::string names;
        for (const std::uint32_t b : o.controls.get(device_, context_, list[i]))
          names += (names.empty() ? "" : ", ") + button_name(device_, b);
        row(label(list[i]), names.empty() ? kNone[l] : names);
      }
      break;
    }
    case Level::Touch:
      for (int a = 0; a < 4; ++a) {
        int place = a;
        for (int p = 0; p < 4; ++p)
          if (o.touch_buttons[std::size_t(p)] == a) place = p;
        row(kControlNames[l][a], kPlaces[l][place]);
      }
      row(kReset[l], "");
      break;
  }
  row(kBack[l], "");
  return out;
}

std::string ControlsScreen::note() const { return note_left_ > 0 && note_ != Note::None ? to_font_text(note_text_) : std::string(); }

std::string ControlsScreen::hint() const {
  if (asking_) return {};
  if (waiting()) return to_font_text(kHintWait[language_]);
  if (level_ == Level::Controls && cursor_ < int(controls_in(context_).size())) return to_font_text(kHintControls[language_]);
  if (level_ == Level::Touch && cursor_ < 4) return to_font_text(kHintTouch[language_]);
  return {};
}

void ControlsScreen::set_note(Note n, Control other, const Options* o) {
  const int l = language_;
  note_ = n;
  note_left_ = 3.0;
  switch (n) {
    case Note::Swapped: {
      std::string names;
      if (o)
        for (const std::uint32_t b : o->controls.get(device_, context_, other))
          names += (names.empty() ? "" : ", ") + button_name(device_, b);
      note_text_ = fill_note(kSwapped[l], label(other), names);
      break;
    }
    case Note::Taken: note_text_ = fill_note(kTaken[l], label(other)); break;
    case Note::Refused: note_text_ = fill_note(kRefused[l], label(other)); break;
    case Note::Full: note_text_ = kFull[l]; break;
    case Note::Reset: note_text_ = kResetDone[l]; break;
    case Note::NothingPressed: note_text_ = kNothing[l]; break;
    case Note::None: note_left_ = 0, note_text_.clear(); break;
  }
}

void ControlsScreen::enter(Level level) {
  cursors_.push_back(cursor_);
  level_ = level;
  cursor_ = 0, first_ = 0;
}

void ControlsScreen::back() {
  switch (level_) {
    case Level::Devices: return;
    case Level::Contexts: case Level::Touch: level_ = Level::Devices; break;
    case Level::Controls: level_ = Level::Contexts; break;
  }
  cursor_ = cursors_.empty() ? 0 : cursors_.back();
  if (!cursors_.empty()) cursors_.pop_back();
  first_ = std::clamp(first_, std::max(0, cursor_ - kRowsShown + 1), cursor_);
}

void ControlsScreen::stop_waiting() { wait_ = 0; }

ControlsScreen::Result ControlsScreen::tick(const SettingsPanel::Input& in, double seconds, Options& o) {
  note_left_ = std::max(0.0, note_left_ - seconds);
  if (waiting()) {
    wait_ = std::max(0.0, wait_ - seconds);
    if (!waiting()) {
      set_note(Note::NothingPressed);
      return Result::Moved;
    }
    return Result::None;
  }
  if (asking_) {  // "Reset controls to default?"
    if (in.up || in.down || in.left || in.right) {
      ask_cursor_ = 1 - ask_cursor_;
      return Result::Moved;
    }
    if (in.cancel || (in.confirm && ask_cursor_ == 1)) {
      asking_ = false;
      return Result::Moved;
    }
    if (!in.confirm) return Result::None;
    asking_ = false;
    if (level_ == Level::Touch) o.touch_buttons = kTouchDefault;
    else o.controls.reset(device_);
    set_note(Note::Reset);
    return Result::Changed;
  }
  const int n = row_count();
  // Up and down, repeating while held.
  int dir = in.up ? -1 : in.down ? 1 : 0;
  if (dir) {
    repeat_dir_ = dir, repeat_timer_ = 0.35;
  } else if (repeat_dir_ && ((repeat_dir_ < 0 && in.held_up) || (repeat_dir_ > 0 && in.held_down))) {
    repeat_timer_ -= seconds;
    if (repeat_timer_ <= 0) repeat_timer_ += 0.08, dir = repeat_dir_;
  } else {
    repeat_dir_ = 0;
  }
  if (dir) {
    cursor_ = in.up || in.down ? (cursor_ + dir + n) % n : std::clamp(cursor_ + dir, 0, n - 1);
    first_ = std::clamp(first_, std::max(0, cursor_ - kRowsShown + 1), cursor_);
    return Result::Moved;
  }
  if (in.cancel) {
    if (level_ == Level::Devices) return Result::Close;
    back();
    return Result::Moved;
  }
  const bool is_back = cursor_ == n - 1;
  if (in.confirm && is_back) {
    if (level_ == Level::Devices) return Result::Close;
    back();
    return Result::Moved;
  }
  switch (level_) {
    case Level::Devices:
      if (!in.confirm) return Result::None;
      if (touch_screen_ && cursor_ == 0) {
        enter(Level::Touch);
      } else {
        device_ = devices_[std::size_t(cursor_ - (touch_screen_ ? 1 : 0))];
        enter(Level::Contexts);
      }
      return Result::Moved;
    case Level::Contexts:
      if (!in.confirm) return Result::None;
      if (cursor_ < kContextCount) {
        context_ = Context(cursor_);
        enter(Level::Controls);
        return Result::Moved;
      }
      asking_ = true, ask_cursor_ = 1;  // Reset to defaults: asks first
      return Result::Moved;
    case Level::Touch: {
      if (cursor_ == 4) {  // Reset to defaults
        if (!in.confirm) return Result::None;
        asking_ = true, ask_cursor_ = 1;  // asks first
        return Result::Moved;
      }
      if (cursor_ > 3) return Result::None;  // (Back)
      const int d = in.right || in.confirm ? 1 : in.left ? -1 : 0;
      if (!d) return Result::None;
      int place = 0;
      for (int p = 0; p < 4; ++p)
        if (o.touch_buttons[std::size_t(p)] == cursor_) place = p;
      assign_touch(o.touch_buttons, (place + d + 4) % 4, cursor_);
      return Result::Changed;
    }
    case Level::Controls: {
      if (cursor_ >= int(controls_in(context_).size())) return Result::None;  // (Back)
      const Control k = controls_in(context_)[std::size_t(cursor_)];
      if (in.confirm || in.right) {
        adding_ = in.right && !in.confirm;
        wait_ = kWaitSeconds;
        set_note(Note::None);
        return Result::Waiting;
      }
      if (in.left) {
        const ControlBindings::Result r = o.controls.remove_last(device_, context_, k);
        if (r.outcome == ControlBindings::Outcome::Refused) {
          set_note(Note::Refused, k);
          return Result::Refused;
        }
        return r.outcome == ControlBindings::Outcome::Done ? Result::Changed : Result::None;
      }
      return Result::None;
    }
  }
  return Result::None;
}

ControlsScreen::Result ControlsScreen::pressed(std::uint32_t button, Options& o) {
  if (!waiting() || level_ != Level::Controls) return Result::None;
  wait_ = 0;
  const Control k = controls_in(context_)[std::size_t(cursor_)];
  const ControlBindings::Result r =
      adding_ ? o.controls.add(device_, context_, k, button) : o.controls.replace(device_, context_, k, button);
  using O = ControlBindings::Outcome;
  switch (r.outcome) {
    case O::Refused: set_note(Note::Refused, r.other); return Result::Refused;
    case O::Full: set_note(Note::Full); return Result::Refused;
    case O::Unchanged: return Result::Moved;
    case O::Done:
      if (r.swapped) set_note(Note::Swapped, r.other, &o);
      else if (r.other != k) set_note(Note::Taken, r.other);
      return Result::Changed;
  }
  return Result::None;
}

std::vector<SceneLine> ControlsScreen::lines(SettingsPanel& panel, const Options& o, std::uint32_t seed) const {
  std::vector<SceneLine> out;
  auto put = [&](const std::string& text, float x, float y, float scale, std::uint8_t shade, bool centred, bool right) {
    if (text.empty()) return;
    const float w = panel.text_width(text, scale);
    const float centre = centred ? 0.0f : right ? x - 0.5f * w : x + 0.5f * w;
    for (SceneLine ln : panel.text_lines(text, scale, seed++, 3)) {
      ln.a.x += centre, ln.b.x += centre;
      ln.a.y += y, ln.b.y += y;
      ln.colour = {shade, shade, shade};
      out.push_back(ln);
    }
  };
  constexpr float kLeft = -2800.0f, kRight = 2800.0f, kTop = -1450.0f, kStep = 190.0f, kScale = 0.85f;
  put(title(), 0, -1900.0f, 1.3f, 255, true, false);
  const std::vector<Row> list = rows(o);
  const int at = asking_ ? ask_cursor_ : cursor_;
  const int first = asking_ ? 0 : std::clamp(first_, 0, std::max(0, int(list.size()) - kRowsShown));
  for (int i = first; i < int(list.size()) && i < first + kRowsShown; ++i) {
    const std::uint8_t shade = std::uint8_t(i == at ? 255 : 110);
    const float y = kTop + kStep * float(i - first);
    const Row& row = list[std::size_t(i)];
    put(row.label, kLeft, y, kScale, shade, false, false);
    // A long list of buttons is made smaller to fit beside its label.
    const float room = kRight - kLeft - panel.text_width(row.label, kScale) - 150.0f;
    const float wide = panel.text_width(row.value, kScale);
    put(row.value, kRight, y, wide > room ? std::max(0.4f, kScale * room / wide) : kScale, shade, false, true);
    if (i == at) {  // our chevron, as the settings have it
      SceneLine a, b;
      a.a = {kLeft - 170.0f, y - 50.0f, 0}, a.b = {kLeft - 90.0f, y, 0};
      b.a = a.b, b.b = {kLeft - 170.0f, y + 50.0f, 0};
      a.colour = b.colour = {255, 255, 255};
      out.push_back(a), out.push_back(b);
    }
  }
  if (first > 0) put("...", 0, kTop - kStep, kScale, 110, true, false);
  if (first + kRowsShown < int(list.size())) put("...", 0, kTop + kStep * float(kRowsShown), kScale, 110, true, false);
  put(note(), 0, kTop + kStep * float(kRowsShown) + 220.0f, 0.8f, 255, true, false);
  put(hint(), 0, kTop + kStep * float(kRowsShown) + 450.0f, 0.7f, 90, true, false);
  return out;
}

}  // namespace vib
