// topspin3 - the port's pause menu in place of the game's (switch ts3_pause_menu).
//
// The game's pause menus are UI scenes: SInGame in a match (pushed by SIGMatch), SInGameSchool in Top Spin School
// (NOTES 56). They still open, so the game pauses, sounds and resumes by its own rules; only their drawing is
// skipped, from the first frame, and the port draws its menu (SDK rex/ui/overlay/pause_menu.h) over the still
// picture. What the player picks there runs the stock scene's own steps:
//   resume        the match goes back to the state it was paused in and the scene goes: SInGame's block True4652
//                 (what B does there, without putting the camera back), in the school the RESUME row's own block
//   camera, camera follow   the stock value lists' items, choices and actions
//   exit match    the block the stock question's YES runs (If4651), after the pad number its own question sets
//   restart / exit lesson   the blocks the stock questions' YES run (Case4815, Case4826)
// If the scene isn't as expected, the stock menu is drawn instead.
//
// Game functions used:
//   sub_822CA3E0  the UI's update, once a frame, in and out of a match: what was picked runs before it
//   sub_822DFD90  scene draw(scene): scene + 0x22 = shown; draws nothing without it
//   sub_822DCC40  (-, scene, &text): sets the scene's "sceneAction" property, which runs that action
//                 ("$SInGame.If4651", a block of the scene) in it

#include "topspin3_pause.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <fmt/format.h>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/ui/overlay/pause_menu.h>

#include "generated/default/topspin3_init.h"
#include "topspin3_menu.h"

REXCVAR_DEFINE_BOOL(ts3_pause_menu, true, "Top Spin 3",
                    "The port's pause menu, with PC Settings and Quit to desktop. Off = the console's pause menu");
REXCVAR_DEFINE_BOOL(ts3_pause_hide_hud, true, "Top Spin 3",
                    "Hide the scoreboard behind the port's pause menu. Off = it stays, as behind the console's (at 16:9 "
                    "the menu's bottom bar covers half of the scoreboard)");
REXCVAR_DEFINE_BOOL(ts3_pause_log_scenes, false, "Top Spin 3",
                    "Debug: log every UI scene the game draws while the pause menu is up, once each");

namespace {

using rex::ui::PauseMenuRow;
using Clock = std::chrono::steady_clock;

// Guards the pointer, not the menu (it has locks of its own). Recursive: a row's action may open or close it.
std::recursive_mutex g_menu_mutex;
std::unique_ptr<rex::ui::PauseMenu> g_menu;
std::atomic<bool> g_have_menu{false};
std::atomic<bool> g_open{false};

enum class Kind { kNone, kMatch, kSchool };

// The game's UI thread only.
struct Pause {
  Kind kind = Kind::kNone;
  uint32_t scene = 0;
  bool opened = false;    // the port's menu took over
  bool stock = false;     // the stock menu is drawn: the scene wasn't as expected, or the port's menu is gone
  int tries = 0;
  Clock::time_point idle;  // since when the scene is up without the port's menu
};
Pause g_pause;

// What the scene's Lua told (OnPauseLua).
struct Told {
  bool camera = false, follow = false, online = false;
  int camera_index = 0, follow_index = 0;  // the rows' choices now
  // The rows' choices: the stock list's names for them (MappingName) and their places there, from 0 (curSel).
  std::vector<std::pair<std::string, int>> cameras, follows;
};
Told g_told;

const char* SceneName(Kind kind) { return kind == Kind::kSchool ? "SInGameSchool" : "SInGame"; }

// The menu's words in the game's five languages (user_language, what the game asks the console for). The port's
// own wording; the PC Settings page itself is English, as in the main menu.
struct Words {
  const char *title, *yes, *no, *select, *back, *resume, *change, *page, *defaults, *cancel, *clear;
  const char *resume_match, *resume_match_help, *resume_lesson, *resume_lesson_help;
  const char *camera, *camera_help, *follow, *follow_help;
  const char *settings, *settings_help;
  const char *restart_lesson, *restart_lesson_help, *restart_lesson_ask;
  const char *exit_lesson, *exit_lesson_help, *exit_lesson_ask;
  const char *exit_match, *exit_match_help, *exit_match_ask;
  const char *quit, *quit_help, *quit_match_ask, *quit_lesson_ask;
  const char *cameras[6];  // TV far, TV, TV close, and the three zooming ones
};

const Words& Text() {
  static const Words english = {
      "Pause menu", "Yes", "No", "Select", "Back", "Resume", "Change", "Page", "Defaults", "Cancel", "Clear",
      "Resume match", "Back to the court.", "Resume lesson", "Back to the lesson.",
      "Camera", "How far behind the court the camera stands.",
      "Camera follow", "Whether the camera moves along with your player.",
      "PC Settings", "Picture, sound, controls and keys.",
      "Restart lesson", "Start this lesson from the beginning.", "Restart this lesson?",
      "Exit lesson", "Leave this lesson and pick another.", "Leave this lesson?",
      "Exit match", "Give up this match. It counts as a loss.", "Give up this match? It counts as a loss.",
      "Quit to desktop", "Close Top Spin 3.", "Quit to desktop? This match is not saved.",
      "Quit to desktop? This lesson is not saved.",
      {"TV far", "TV", "TV close", "Zoom far", "Zoom", "Zoom close"}};
  static const Words german = {
      "Pausenmenü", "Ja", "Nein", "Auswählen", "Zurück", "Weiter", "Ändern", "Seite", "Standard", "Abbrechen",
      "Löschen",
      "Match fortsetzen", "Zurück auf den Platz.", "Lektion fortsetzen", "Zurück zur Lektion.",
      "Kamera", "Wie weit hinter dem Platz die Kamera steht.",
      "Kamera folgt", "Ob sich die Kamera mit deinem Spieler bewegt.",
      "PC-Einstellungen", "Bild, Ton, Steuerung und Tasten.",
      "Lektion neu starten", "Diese Lektion von vorn beginnen.", "Diese Lektion neu starten?",
      "Lektion verlassen", "Diese Lektion verlassen und eine andere wählen.", "Diese Lektion verlassen?",
      "Match beenden", "Dieses Match aufgeben. Es zählt als Niederlage.",
      "Dieses Match aufgeben? Es zählt als Niederlage.",
      "Spiel beenden", "Top Spin 3 schließen.", "Spiel beenden? Dieses Match wird nicht gespeichert.",
      "Spiel beenden? Diese Lektion wird nicht gespeichert.",
      {"TV weit", "TV", "TV nah", "Zoom weit", "Zoom", "Zoom nah"}};
  static const Words french = {
      "Menu pause", "Oui", "Non", "Choisir", "Retour", "Reprendre", "Modifier", "Page", "Par défaut", "Annuler",
      "Effacer",
      "Reprendre le match", "Retour sur le court.", "Reprendre la leçon", "Retour à la leçon.",
      "Caméra", "La distance de la caméra derrière le court.",
      "Suivi du joueur", "La caméra se déplace ou non avec votre joueur.",
      "Paramètres PC", "Image, son, commandes et touches.",
      "Recommencer la leçon", "Reprendre cette leçon depuis le début.", "Recommencer cette leçon ?",
      "Quitter la leçon", "Quitter cette leçon et en choisir une autre.", "Quitter cette leçon ?",
      "Quitter le match", "Abandonner ce match. Il compte comme une défaite.",
      "Abandonner ce match ? Il compte comme une défaite.",
      "Quitter le jeu", "Fermer Top Spin 3.", "Quitter le jeu ? Ce match n'est pas sauvegardé.",
      "Quitter le jeu ? Cette leçon n'est pas sauvegardée.",
      {"TV éloignée", "TV", "TV proche", "Zoom éloigné", "Zoom", "Zoom proche"}};
  static const Words spanish = {
      "Menú de pausa", "Sí", "No", "Elegir", "Atrás", "Seguir", "Cambiar", "Página", "Por defecto", "Cancelar",
      "Borrar",
      "Seguir el partido", "Volver a la pista.", "Seguir la lección", "Volver a la lección.",
      "Cámara", "A qué distancia de la pista está la cámara.",
      "Cámara sigue al jugador", "Si la cámara se mueve con tu jugador.",
      "Ajustes de PC", "Imagen, sonido, controles y teclas.",
      "Reiniciar lección", "Empezar esta lección desde el principio.", "¿Reiniciar esta lección?",
      "Salir de la lección", "Dejar esta lección y elegir otra.", "¿Salir de esta lección?",
      "Salir del partido", "Abandonar este partido. Cuenta como derrota.",
      "¿Abandonar este partido? Cuenta como derrota.",
      "Salir del juego", "Cerrar Top Spin 3.", "¿Salir del juego? Este partido no se guarda.",
      "¿Salir del juego? Esta lección no se guarda.",
      {"TV lejos", "TV", "TV cerca", "Zoom lejos", "Zoom", "Zoom cerca"}};
  static const Words italian = {
      "Menu di pausa", "Sì", "No", "Scegli", "Indietro", "Riprendi", "Cambia", "Pagina", "Predefiniti", "Annulla",
      "Cancella",
      "Riprendi partita", "Torna in campo.", "Riprendi lezione", "Torna alla lezione.",
      "Telecamera", "A che distanza dal campo sta la telecamera.",
      "Telecamera mobile", "Se la telecamera si muove con il tuo giocatore.",
      "Impostazioni PC", "Immagine, audio, comandi e tasti.",
      "Ricomincia lezione", "Ripeti questa lezione dall'inizio.", "Ricominciare questa lezione?",
      "Esci dalla lezione", "Lascia questa lezione e scegline un'altra.", "Uscire da questa lezione?",
      "Esci dalla partita", "Abbandona questa partita. Vale come sconfitta.",
      "Abbandonare questa partita? Vale come sconfitta.",
      "Esci dal gioco", "Chiudi Top Spin 3.", "Uscire dal gioco? Questa partita non viene salvata.",
      "Uscire dal gioco? Questa lezione non viene salvata.",
      {"TV lontana", "TV", "TV vicina", "Zoom lontano", "Zoom", "Zoom vicino"}};
  switch (rex::cvar::Query<uint32_t>("user_language")) {
    case 3: return german;
    case 4: return french;
    case 5: return spanish;
    case 6: return italian;
    default: return english;
  }
}

const char* CameraLabel(std::string_view name) {
  constexpr std::string_view kCameras[] = {"CamTvFar", "CamTV", "CamTvClose", "CamZoomFar", "CamZoom", "CamZoomClose"};
  for (size_t i = 0; i < std::size(kCameras); ++i) {
    if (name == kCameras[i]) {
      return Text().cameras[i];
    }
  }
  return nullptr;  // the free camera: developers only
}

// Lua run in the pause scene, with the globals its own steps read.
uint32_t RunInScene(PPCContext& ctx, uint8_t* base, const std::string& code) {
  const std::string lua = fmt::format(
      "local s = Scenes.{} local c = s.Controls ts3_old, ts3_oldc = currentScene, currentControl currentScene = s\n"
      "{}\ncurrentScene, currentControl = ts3_old, ts3_oldc ts3_old, ts3_oldc = nil, nil",
      SceneName(g_pause.kind), code);
  const uint32_t status = ts3::RunUiLua(ctx, base, lua);
  if (status != 0) {
    REXLOG_WARN("ts3 pause: Lua failed ({}): {}", status, code);
    ts3::RunUiLua(ctx, base, "if ts3_old then currentScene, currentControl = ts3_old, ts3_oldc end");
  }
  return status;
}

void RunBlock(PPCContext& ctx, uint8_t* base, const char* block) {
  const std::string name = fmt::format("${}.{}", SceneName(g_pause.kind), block);
  const auto saved = ctx;
  const uint32_t frame = (uint32_t(name.size()) + 1 + 96 + 15) & ~15u;
  ctx.r1.u64 = saved.r1.u32 - frame;
  REX_STORE_U32(ctx.r1.u32, saved.r1.u32);
  const uint32_t text = ctx.r1.u32 + 80, pointer = ctx.r1.u32 + 76;
  std::memcpy(base + text, name.c_str(), name.size() + 1);
  REX_STORE_U32(pointer, text);
  ctx.r3.u64 = 0;
  ctx.r4.u64 = g_pause.scene;
  ctx.r5.u64 = pointer;
  sub_822DCC40(ctx, base);
  ctx = saved;
  REXLOG_INFO("ts3 pause: ran {}", name);
}

// The guest context of the frame hook RunActions runs in: the rows' actions need it.
PPCContext* g_ctx = nullptr;
uint8_t* g_base = nullptr;

void Resume() {
  REXLOG_INFO("ts3 pause: resume");
  if (g_pause.kind == Kind::kSchool) {
    RunBlock(*g_ctx, g_base, "Start4859");
  } else if (g_pause.kind == Kind::kMatch) {
    RunBlock(*g_ctx, g_base, "True4652");
  }
}

void ChooseCamera(int index) {
  // As the stock row: the list's choice, then its action (0 / 67: the camera's type and ChooseInGameCamera).
  const bool school = g_pause.kind == Kind::kSchool;
  if (index < 0 || index >= int(g_told.cameras.size())) {
    return;
  }
  REXLOG_INFO("ts3 pause: camera {}", g_told.cameras[index].first);
  RunInScene(*g_ctx, g_base,
             fmt::format("local k = c[\"|{}|ListValue\"] k.curSel = {} currentControl = k s:__Action_{}()",
                         school ? "Button2" : "Button4", g_told.cameras[index].second, school ? 0 : 67));
}

void ChooseFollow(int index) {
  if (index < 0 || index >= int(g_told.follows.size())) {
    return;
  }
  REXLOG_INFO("ts3 pause: camera follow {}", g_told.follows[index].first);
  RunInScene(*g_ctx, g_base,
             fmt::format("local k = c[\"|Button5|ListValue\"] k.curSel = {} currentControl = k s:__Action_75()",
                         g_told.follows[index].second));
}

void ExitMatch() {
  REXLOG_INFO("ts3 pause: exit match");
  // Whose pad gives up (the stock question sets it as it opens), then the question's YES.
  RunInScene(*g_ctx, g_base, "ExecuteAttributeRequest(1069721656, 1, 896554570):SetValueInt(currentControllerNum)");
  RunBlock(*g_ctx, g_base, "If4651");
}

std::vector<PauseMenuRow> Rows() {
  using Place = PauseMenuRow::Place;
  const bool school = g_pause.kind == Kind::kSchool;
  std::vector<PauseMenuRow> rows;
  auto add = [&](Place place, const char* id, const char* label, const char* help) -> PauseMenuRow& {
    PauseMenuRow& row = rows.emplace_back();
    row.place = place;
    row.id = id;
    row.label = label;
    row.help = help;
    return row;
  };
  const Words& t = Text();
  add(Place::kResume, "resume", school ? t.resume_lesson : t.resume_match,
      school ? t.resume_lesson_help : t.resume_match_help)
      .action = Resume;
  if (!g_told.cameras.empty()) {
    auto& row = add(Place::kGame, "camera", t.camera, t.camera_help);
    for (const auto& [name, item] : g_told.cameras) {
      row.choices.push_back(CameraLabel(name));
    }
    row.index = g_told.camera_index;
    row.changed = ChooseCamera;
  }
  if (!school && !g_told.follows.empty()) {
    auto& row = add(Place::kGame, "follow", t.follow, t.follow_help);
    for (const auto& [name, item] : g_told.follows) {
      row.choices.push_back(name == "MainOptionCameraFollowNo" ? t.no : t.yes);
    }
    row.index = g_told.follow_index;
    row.changed = ChooseFollow;
  }
  add(Place::kSettings, "settings", t.settings, t.settings_help);
  if (school) {
    auto& restart = add(Place::kGame, "restart", t.restart_lesson, t.restart_lesson_help);
    restart.confirm = t.restart_lesson_ask;
    restart.action = [] {
      REXLOG_INFO("ts3 pause: restart lesson");
      RunBlock(*g_ctx, g_base, "Case4815");
    };
    auto& leave = add(Place::kLeave, "leave", t.exit_lesson, t.exit_lesson_help);
    leave.confirm = t.exit_lesson_ask;
    leave.action = [] {
      REXLOG_INFO("ts3 pause: exit lesson");
      RunBlock(*g_ctx, g_base, "Case4826");
    };
  } else {
    auto& leave = add(Place::kLeave, "leave", t.exit_match, t.exit_match_help);
    leave.confirm = t.exit_match_ask;
    leave.action = ExitMatch;
  }
  auto& quit = add(Place::kQuit, "quit", t.quit, t.quit_help);
  quit.confirm = school ? t.quit_lesson_ask : t.quit_match_ask;
  quit.stay_open = true;
  quit.action = [] {
    REXLOG_INFO("ts3 pause: quit to desktop");
    ts3::QuitGame();
  };
  return rows;
}

// Asks the scene for its lists. False until they are there.
bool Ask(PPCContext& ctx, uint8_t* base) {
  g_told = {};
  const bool school = g_pause.kind == Kind::kSchool;
  std::string lua = fmt::format(
      "local function list(what, k, now) if k == nil or k.Items == nil then return end\n"
      "local t = \"ts3:pause \" .. what\n"
      "for i = 1, table.getn(k.Items) do local m = k.Items[i]\n"
      "t = t .. \"|\" .. ((m.Id == now) and \"*\" or \"\") .. tostring(m.MappingName) end print(t) end\n"
      "list(\"camera\", c[\"|{}|ListValue\"], ExecuteAttributeRequest(-42347766, 0):GetValueCKey())\n",
      school ? "Button2" : "Button4");
  if (!school) {
    lua += "list(\"follow\", c[\"|Button5|ListValue\"], ExecuteAttributeRequest(-1837722623, 0):GetValueBool())\n"
           "print(\"ts3:pause state online \" .. tostring(ExecuteAttributeRequest(1960681776, 0):GetValueBool()) .. "
           "\" pad \" .. tostring(currentControllerNum))\n";
  }
  return RunInScene(ctx, base, lua) == 0 && g_told.camera && (school || g_told.follow) && !g_told.cameras.empty();
}

// Before the UI's update, each frame. `ctx` is restored by the caller.
void Frame(PPCContext& ctx, uint8_t* base) {
  std::lock_guard lock(g_menu_mutex);
  if (!g_menu) {
    g_open = false;
    if (g_pause.kind != Kind::kNone) {
      g_pause.stock = true;
    }
    return;
  }
  if (static bool prepared = false; !prepared) {
    prepared = true;
    g_menu->Prepare();  // the game's font, read ahead
  }
  if (g_pause.kind != Kind::kNone && !g_pause.opened && !g_pause.stock) {
    if (Ask(ctx, base)) {
      g_menu->Open(Rows());
      g_pause.opened = true;
      g_pause.idle = Clock::now();
      REXLOG_INFO("ts3 pause: {} -> the port's menu ({} cameras, frame {})", SceneName(g_pause.kind),
                  g_told.cameras.size(), g_pause.tries);
    } else if (++g_pause.tries > 30) {
      g_pause.stock = true;
      REXLOG_WARN("ts3 pause: {} isn't as expected, its own menu is shown", SceneName(g_pause.kind));
    }
  }
  g_ctx = &ctx;
  g_base = base;
  g_menu->RunActions();
  g_ctx = nullptr;
  const bool open = g_menu->IsOpen();
  g_open = open;
  // Never leave the player in a pause without a menu.
  if (g_pause.kind != Kind::kNone && g_pause.opened && !g_pause.stock) {
    const auto now = Clock::now();
    if (open) {
      g_pause.idle = now;
    } else if (now - g_pause.idle > std::chrono::seconds(4)) {
      g_pause.stock = true;
      REXLOG_WARN("ts3 pause: {} is still up without the port's menu, its own is shown", SceneName(g_pause.kind));
    }
  }
}

REX_HOOK_RAW(sub_822CA3E0) {
  if (g_have_menu.load(std::memory_order_relaxed)) {
    const auto saved = ctx;
    Frame(ctx, base);
    ctx = saved;
  }
  __imp__sub_822CA3E0(ctx, base);
}

// Whether this scene has one of two names, both starting with the four letters `start`.
bool SceneIs(uint8_t* base, uint32_t scene, uint32_t start, const char* one, const char* other) {
  const uint32_t name = REX_LOAD_U32(scene + 0x60);
  if (!name || REX_LOAD_U32(name) != start) {
    return false;
  }
  const char* text = reinterpret_cast<const char*>(base + name);
  return !std::strcmp(text, one) || !std::strcmp(text, other);
}

bool IsPauseScene(uint8_t* base, uint32_t scene) {
  return SceneIs(base, scene, 0x53496E47, "SInGame", "SInGameSchool");  // "SInG"
}

// The scoreboard, while the port's menu is in front of it. The name tags stay, as behind the console's pause: they are
// pictures hanging in the court (SIGPlayerID), and the last one stays there when that scene isn't drawn.
bool IsHiddenHud(uint8_t* base, uint32_t scene) {
  return g_pause.kind != Kind::kNone && REXCVAR_GET(ts3_pause_hide_hud) &&
         SceneIs(base, scene, 0x5349474D, "SIGMatch", "SIGMatch");  // "SIGM"
}

REX_HOOK_RAW(sub_822DFD90) {
  const uint32_t scene = ctx.r3.u32;
  if (g_pause.kind != Kind::kNone && REXCVAR_GET(ts3_pause_log_scenes)) {
    static std::set<uint32_t> logged;
    if (const uint32_t name = REX_LOAD_U32(scene + 0x60); name && logged.insert(scene).second) {
      REXLOG_INFO("ts3 pause: draws scene {:08X} {} shown {} into a picture {}", scene,
                  std::string_view(reinterpret_cast<const char*>(base + name)).substr(0, 64),
                  REX_LOAD_U8(scene + 0x22), REX_LOAD_U8(scene + 0xA0));
    }
  }
  if (!g_have_menu.load(std::memory_order_relaxed) || g_pause.stock || !REXCVAR_GET(ts3_pause_menu) ||
      !(IsPauseScene(base, scene) || IsHiddenHud(base, scene))) {
    __imp__sub_822DFD90(ctx, base);
    return;
  }
  // Drawn as a scene that isn't shown.
  const uint8_t shown = REX_LOAD_U8(scene + 0x22);
  REX_STORE_U8(scene + 0x22, 0);
  __imp__sub_822DFD90(ctx, base);
  REX_STORE_U8(scene + 0x22, shown);
}

}  // namespace

namespace ts3 {

rex::ui::PauseMenuTexts PauseMenuWords() {
  const Words& t = Text();
  rex::ui::PauseMenuTexts texts;
  texts.title = t.title;
  texts.yes = t.yes;
  texts.no = t.no;
  texts.select = t.select;
  texts.back = t.back;
  texts.resume = t.resume;
  texts.change = t.change;
  texts.page = t.page;
  texts.defaults = t.defaults;
  texts.cancel = t.cancel;
  texts.clear = t.clear;
  return texts;
}

void SetPauseMenu(std::unique_ptr<rex::ui::PauseMenu> menu) {
  std::lock_guard lock(g_menu_mutex);
  g_menu = std::move(menu);
  g_have_menu = g_menu != nullptr;
}

std::unique_ptr<rex::ui::PauseMenu> TakePauseMenu() {
  std::lock_guard lock(g_menu_mutex);
  g_have_menu = false;
  g_open = false;
  return std::move(g_menu);
}

bool PauseMenuOpen() { return g_open.load(std::memory_order_relaxed); }

bool ReplacesPauseScene(const char* name) {
  return g_have_menu.load(std::memory_order_relaxed) && REXCVAR_GET(ts3_pause_menu) &&
         (!std::strcmp(name, "SInGame") || !std::strcmp(name, "SInGameSchool"));
}

void OnPauseSceneActivated(uint8_t* base, uint32_t scene, const char* name) {
  const Kind kind = !std::strcmp(name, "SInGame")         ? Kind::kMatch
                    : !std::strcmp(name, "SInGameSchool") ? Kind::kSchool
                                                          : Kind::kNone;
  if (kind == Kind::kNone || !g_have_menu || !IsPauseScene(base, scene)) {
    return;
  }
  g_pause = {};
  g_pause.kind = kind;
  g_pause.scene = scene;
  g_pause.stock = !REXCVAR_GET(ts3_pause_menu);
}

void OnPauseSceneDeactivated(uint32_t scene) {
  if (g_pause.kind == Kind::kNone || scene != g_pause.scene) {
    return;
  }
  const bool opened = g_pause.opened;
  g_pause.kind = Kind::kNone;  // `stock` stays: a scene on its way out is drawn as before
  std::lock_guard lock(g_menu_mutex);
  if (opened && g_menu && g_menu->IsOpen()) {
    REXLOG_INFO("ts3 pause: the game left the pause by itself");
    g_menu->Close();
  }
}

void OnPauseLua(const char* text) {
  // "camera|CamTvFar|*CamTV|...": the stock list's choices in its order, * = in use (none: the first, as there).
  REXLOG_INFO("ts3 pause: {}", text);
  std::istringstream in(text);
  std::string what, name;
  std::getline(in, what, '|');
  const bool camera = what == "camera";
  if (!camera && what != "follow") {
    return;
  }
  (camera ? g_told.camera : g_told.follow) = true;
  auto& list = camera ? g_told.cameras : g_told.follows;
  for (int item = 0; std::getline(in, name, '|'); ++item) {
    const bool now = !name.empty() && name[0] == '*';
    name.erase(0, now);
    if (camera && !CameraLabel(name)) {
      continue;
    }
    if (now) {
      (camera ? g_told.camera_index : g_told.follow_index) = int(list.size());
    }
    list.emplace_back(name, item);
  }
}

}  // namespace ts3
