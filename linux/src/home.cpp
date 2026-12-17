// SPDX-License-Identifier: GPL-3.0-or-later
#include "home.h"
#include <SDL3_ttf/SDL_ttf.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
namespace {
struct Language { const char* word; const char* name; };
constexpr Language Languages[] = {{"american", "English"}, {"french", "Français"}, {"german", "Deutsch"}, {"italian", "Italiano"}, {"spanish", "Español"}, {"mexican", "Español (México)"},
    {"portuguese", "Português"}, {"polish", "Polski"}, {"russian", "Русский"}, {"korean", "Korean"}, {"chinese", "Chinese"}}; // (the last two: the font has no such letters)
// The settings FivePocket's launcher had, with its values and its files (RuntimeMapping.java). The first entry is the preset.
enum { Preset, Cap, Render, Scaler, Sharpness, Generation, Counter, Traffic, People, Parked, Spots, Distance, Lang, Count };
constexpr const char* Keys[Count] = {"preset", "cap", "render", "scaler", "sharpness", "generation", "counter", "vehicles", "peds", "parked", "scenario", "lod", "language"};
constexpr int Defaults[Count] = {1, 3, 3, 0, 2, 0, 0, 100, 100, 100, 100, 100, 0};
constexpr const char* Caps[] = {"off", "60 fps", "40 fps", "30 fps", "24 fps", "auto"}; constexpr const char* CapFiles[] = {nullptr, nullptr, "diag-pace-40", "diag-pace-30", "diag-pace-24", "diag-pace-auto"};
constexpr int Percents[] = {50, 75, 88, 100, 115, 125, 150}; constexpr const char* Sizes[] = {"50 %  640x360", "75 %  960x540", "88 %  1120x630", "100 %  1280x720", "115 %  1440x810", "125 %  1600x900", "150 %  1920x1080"};
constexpr const char* Scalers[] = {"FSR 1", "Snapdragon GSR 1", "Bicubic", "Nearest"}; constexpr const char* ScalerWords[] = {"fsr1", "gsr1", "cubic", "nearest"};
constexpr int PresetCaps[] = {-1, 3, 5, 1}; // battery, adaptive, max: that cap with 100 %, FSR 1 and no made frames
constexpr SDL_Color White{255, 255, 255, 255}, Black{0, 0, 0, 255}, Plate{0, 0, 0, 176}, Grey{134, 130, 146, 255}, Level{70, 70, 76, 255};
constexpr int Pages[4][6] = {{Preset, Cap, Generation, Counter, -1, -1}, {Render, Scaler, Sharpness, -1, -1, -1}, {Traffic, People, Parked, Spots, Distance, -1}, {Lang, -1, -1, -1, -1, -1}};
int length(int page) { int n = 0; while (Pages[page][n] >= 0) ++n; return n; }
constexpr float Left = 96, Wide = 1120, Tabs = 168, Rows = 262, RowHigh = 80, Step = 86, First = 150, Line = 148; // the settings' frame, the home's lines
struct Entry { const char *it, *en, *noteIt, *noteEn; SDL_Color paint; float night, day; }; // the home's rows, each with its hour of the day
constexpr Entry Entries[] = {{"STORIA", "STORY", "Tre criminali, una città e un ultimo grande colpo.", "Three criminals, one city, one last big score.", {236, 44, 118, 255}, 0, 0},
    {"ONLINE LOCALE", "LOCAL ONLINE", "Il mondo Online tutto per te, solo su questa console.", "The Online world all to yourself, on this console only.", {22, 138, 214, 255}, 1, 0},
    {"MODALITÀ LIBERA", "FREE MODE", "Nessuna missione, nessuna regola. Salvataggi separati dalla Storia.", "No missions, no rules. Its saves stay apart from the Story.", {20, 160, 96, 255}, 0, 1},
    {"IMPOSTAZIONI", "SETTINGS", "Fotogrammi, grafica, traffico e lingua del gioco.", "Frame rate, picture, traffic and the game's language.", {122, 62, 214, 255}, .55f, 0}, {"ESCI", "EXIT", "Torna alla console.", "Back to the console.", {206, 34, 40, 255}, .85f, 0}};
void box(SDL_Surface* s, SDL_FRect r, float radius, SDL_Color c) { // rounded, smooth edges, premultiplied over
    const float cx = r.x + r.w / 2, cy = r.y + r.h / 2, hx = r.w / 2 - radius, hy = r.h / 2 - radius;
    for (int y = int(r.y) - 1; y <= int(r.y + r.h) + 1; ++y) for (int x = int(r.x) - 1; x <= int(r.x + r.w) + 1; ++x) {
        if (x < 0 || y < 0 || x >= s->w || y >= s->h) continue;
        const float dx = std::max(std::fabs(x + .5f - cx) - hx, 0.f), dy = std::max(std::fabs(y + .5f - cy) - hy, 0.f), in = std::min(std::max(std::fabs(x + .5f - cx) - hx, std::fabs(y + .5f - cy) - hy), 0.f), a = std::clamp(radius - std::hypot(dx, dy) - in + .5f, 0.f, 1.f) * c.a / 255.f;
        auto* p = static_cast<Uint8*>(s->pixels) + y * s->pitch + x * 4; const Uint8 v[4] = {c.r, c.g, c.b, 255};
        for (int i = 0; i < 4; ++i) p[i] = Uint8(std::lround(v[i] * a + p[i] * (1 - a)));
    }
}
void blit(SDL_Surface* s, SDL_Surface* drawn, int left, int top) {
    SDL_Surface* m = drawn ? SDL_ConvertSurface(drawn, SDL_PIXELFORMAT_RGBA32) : nullptr; if (!m) return;
    for (int j = 0; j < m->h; ++j) for (int i = 0; i < m->w; ++i) { const int px = left + i, py = top + j; if (px < 0 || py < 0 || px >= s->w || py >= s->h) continue;
        const auto* f = static_cast<Uint8*>(m->pixels) + j * m->pitch + i * 4; auto* p = static_cast<Uint8*>(s->pixels) + py * s->pitch + px * 4; const int a = f[3]; if (!a) continue;
        for (int k = 0; k < 3; ++k) p[k] = Uint8((f[k] * a + p[k] * (255 - a)) / 255); p[3] = Uint8(a + p[3] * (255 - a) / 255); }
    SDL_DestroySurface(m);
}
// align: -1 left of x, 0 right of x, 1 centred. edge: a black outline that wide. Returns the width.
float text(SDL_Surface* s, TTF_Font* font, const std::string& t, float x, float y, SDL_Color c, float size, int align = 0, int edge = 0, int wrap = 0) {
    TTF_SetFontSize(font, size); TTF_SetFontOutline(font, 0);
    SDL_Surface* drawn = wrap ? TTF_RenderText_Blended_Wrapped(font, t.c_str(), 0, c, wrap) : TTF_RenderText_Blended(font, t.c_str(), 0, c); if (!drawn) return 0;
    const float w = float(drawn->w); const int left = int(align < 0 ? x - w : align ? x - w / 2 : x), top = int(wrap ? y : y - drawn->h / 2.f);
    if (edge) { TTF_SetFontOutline(font, edge); SDL_Surface* dark = TTF_RenderText_Blended(font, t.c_str(), 0, Black); TTF_SetFontOutline(font, 0); blit(s, dark, left - edge, top - edge); SDL_DestroySurface(dark); }
    blit(s, drawn, left, top); SDL_DestroySurface(drawn); return w;
}
TTF_Font *loud = nullptr, *font = nullptr;
}
bool hasStorySave(const std::string& files) { // as FivePocket's launcher looks: the profile, and saves/c/<xuid>/<device>/00000001/<content>/meta.bin
    namespace fs = std::filesystem; std::error_code e; if (!fs::is_regular_file(files + "/profile/identity.txt", e)) return false;
    int budget = 4096; for (fs::recursive_directory_iterator at(files + "/saves/c", e), end; !e && at != end && budget-- > 0; at.increment(e))
        if (at.depth() == 4 && at->path().filename() == "meta.bin" && at->path().parent_path().parent_path().filename() == "00000001" && at->is_regular_file(e)) return true;
    return false;
}
Home::Home(std::string files, std::string assets, Overlay& overlay) : files_(std::move(files)), assets_(std::move(assets)), overlay_(overlay) {
    if (!TTF_Init() || !(loud = TTF_OpenFont((assets_ + "/NotoSans-ExtraCondensedBlackItalic.ttf").c_str(), 40)) || !(font = TTF_OpenFont((assets_ + "/NotoSans-CondensedSemiBold.ttf").c_str(), 40))) { SDL_Log("font: %s", SDL_GetError()); return; }
    surface_ = SDL_CreateSurface(Overlay::Width, Overlay::Height, SDL_PIXELFORMAT_RGBA32);
    load(); saved_ = hasStorySave(files_); if (!std::filesystem::exists(files_ + "/settings/fivedeck.txt")) apply(); // the first start: the defaults, 30 fps
    if (surface_) draw();
}
Home::~Home() { SDL_DestroySurface(surface_); if (loud) TTF_CloseFont(loud); if (font) TTF_CloseFont(font); TTF_Quit(); }
void Home::load() {
    std::copy(std::begin(Defaults), std::end(Defaults), value_);
    std::ifstream in(files_ + "/settings/fivedeck.txt"); std::string line;
    while (std::getline(in, line)) for (int i = 0; i < Lang; ++i) if (line.starts_with(std::string(Keys[i]) + "=")) value_[i] = std::atoi(line.c_str() + line.find('=') + 1);
    const int top[Lang] = {3, 5, 6, 3, 40, 2, 1, 100, 100, 100, 100, 100};
    for (int i = 0; i < Lang; ++i) value_[i] = std::clamp(value_[i], i == Distance ? 70 : i >= Traffic ? 25 : 0, top[i]);
    std::ifstream word(files_ + "/settings/language.txt"); word >> line; for (int i = 0; i < int(std::size(Languages)); ++i) if (line == Languages[i].word) value_[Lang] = i;
}
void Home::apply() {
    const auto write = [&](const std::string& name, const std::string& text) { const std::string p = files_ + "/" + name; { std::ofstream out(p + ".new"); out << text; } SDL_RenamePath((p + ".new").c_str(), p.c_str()); };
    const auto put = [&](const std::string& name, bool there, const std::string& text = "") { if (there) write(name, text); else SDL_RemovePath((files_ + "/" + name).c_str()); };
    std::string all; for (int i = 0; i < Lang; ++i) all += std::string(Keys[i]) + "=" + std::to_string(value_[i]) + "\n"; write("settings/fivedeck.txt", all);
    put("private-trace/diag-v280-limit60", value_[Cap] == 1);
    for (int i = 2; i < 6; ++i) put(std::string("private-trace/") + CapFiles[i], value_[Cap] == i);
    put("private-trace/diag-pace-auto-low", value_[Cap] == 5 && value_[Generation] == 1);
    put("settings/render-scale.txt", value_[Render] != 3, std::to_string(Percents[value_[Render]]) + "\n");
    put("settings/scaler.txt", value_[Scaler] != 0, std::string(ScalerWords[value_[Scaler]]) + "\n");
    put("settings/fsr-sharpness.txt", value_[Sharpness] != 2, std::to_string(value_[Sharpness] / 10) + "." + std::to_string(value_[Sharpness] % 10) + "\n");
    put("private-trace/diag-fg-between", value_[Generation] == 1); put("private-trace/diag-fg-ahead", value_[Generation] == 2); put("private-trace/diag-fps-overlay", value_[Counter]);
    std::string world; bool full = true; for (int i = Traffic; i <= Distance; ++i) { world += std::string(Keys[i]) + "=" + std::to_string(value_[i]) + "\n"; full &= value_[i] == 100; } put("settings/world-load.txt", !full, world);
    write("settings/language.txt", std::string(Languages[value_[Lang]].word) + "\n");
}
bool Home::italian() const { return !std::string(Languages[value_[Lang]].word).compare("italian"); }
int Home::chosen() const { return Pages[page_][at_]; }
Home::Row Home::row(int i) const {
    const auto T = [it = italian()](const char* a, const char* b) { return std::string(it ? a : b); };
    const int v = value_[i]; const auto share = [&](const char* a, const char* b, const char* c, const char* d, int low) { return Row{T(a, b), std::to_string(v) + " %", T(c, d), float(v - low) / float(100 - low)}; };
    const std::string presets[] = {T("Personalizzate", "Custom"), T("Batteria", "Battery"), T("Adattive", "Adaptive"), T("Massime", "Max")}, made[] = {T("No", "Off"), T("Tra i fotogrammi", "In between"), T("Previsti", "Predicted")};
    switch (i) {
    case Preset: return {T("Prestazioni", "Performance"), presets[v], T("Batteria: 30 fps. Adattive: il limite segue la scena. Massime: fino a 60 fps, più calore.", "Battery: 30 fps. Adaptive: the cap follows the scene. Max: up to 60 fps, more heat.")};
    case Cap: return {T("Limite fotogrammi", "Frame rate cap"), v == 0 ? T("Nessuno", "None") : v == 5 ? T("Automatico", "Automatic") : Caps[v], T("30 o 40 fps danno un ritmo più costante nelle scene pesanti, con meno calore.", "30 or 40 fps keep a steadier pace in heavy scenes, with less heat.")};
    case Generation: return {T("Fotogrammi generati", "Frame generation"), made[v], T("Sperimentale: immagini aggiunte tra quelle vere. Può mostrare difetti.", "Experimental: pictures added to the real ones. It can show flaws.")};
    case Counter: return {T("Contatore fps", "Frame rate counter"), v ? T("Sì", "On") : T("No", "Off"), T("Mostra i fotogrammi al secondo durante il gioco.", "Shows the frames per second while you play.")};
    case Render: return {T("Risoluzione", "Render resolution"), Sizes[v], T("100 % è l'originale. Più bassa: più fotogrammi. Più alta: più dettagli.", "100 % is the original. Lower: more frames. Higher: more detail."), v / 6.f};
    case Scaler: return {T("Ingrandimento", "Scaler"), Scalers[v], T("Come l'immagine del gioco viene portata alla grandezza dello schermo.", "How the game's picture is brought to the size of the screen.")};
    case Sharpness: return {T("Nitidezza FSR", "FSR sharpness"), std::to_string(v / 10) + "." + std::to_string(v % 10), value_[Scaler] ? T("Usata solo da FSR 1.", "Only used by FSR 1.") : T("Quanto FSR 1 rende nitida l'immagine. 0 è la più nitida.", "How strongly FSR 1 sharpens the picture. 0 is the sharpest."), v / 40.f};
    case Traffic: return share("Traffico", "Traffic", "Quante auto circolano. Meno auto: gioco più leggero.", "How many cars drive around. Fewer cars: a lighter game.", 25);
    case People: return share("Pedoni", "Pedestrians", "Quante persone camminano per strada.", "How many people walk the streets.", 25);
    case Parked: return share("Auto parcheggiate", "Parked cars", "Quante auto sono ferme ai bordi delle strade.", "How many cars stand along the roads.", 25);
    case Spots: return share("Persone in luoghi fissi", "Scenario pedestrians", "Chi lavora, aspetta o si riposa in un punto della città.", "Those who work, wait or rest somewhere in the city.", 25);
    case Distance: return share("Distanza visiva", "Draw distance", "Fin dove si vedono i dettagli.", "How far details are visible.", 70);
    default: return {T("Lingua del gioco", "Game language"), Languages[v].name, T("Testi e sottotitoli, del gioco e di questo menu. Le voci restano in inglese.", "Text and subtitles. The voices stay English.")};
    }
}
void Home::drawHome(Look& look) {
    const bool it = italian(); SDL_Surface* s = surface_;
    for (int i = 0; i < int(std::size(Entries)); ++i) {
        const Entry& e = Entries[i]; const bool on = i == at_; const bool shut = locked(i); const float y = First + i * Line; const float w = text(s, loud, it ? e.it : e.en, Left + (on ? 44 : 0), y + Line / 2, shut ? Grey : on ? White : SDL_Color{226, 222, 234, 255}, on ? 112 : 84, 0, on ? 7 : 5);
        if (shut) { const float x = Left + (on ? 44 : 0) + w + 34, m = y + Line / 2 + 4; box(s, {x - 6, m - 12, 46, 40}, 8, Black); box(s, {x + 1, m - 32, 32, 40}, 15, Black); box(s, {x + 5, m - 28, 24, 40}, 11, Grey); box(s, {x + 11, m - 22, 12, 30}, 6, Black); box(s, {x - 2, m - 8, 38, 32}, 6, Grey); } // a padlock
        if (on) { look.bar[0] = Left; look.bar[1] = y + 10; look.bar[2] = w + (shut ? 150 : 88); look.bar[3] = Line - 20; look.tint[0] = e.paint.r / 255.f; look.tint[1] = e.paint.g / 255.f; look.tint[2] = e.paint.b / 255.f; look.tint[3] = 1; look.night = e.night; look.day = e.day; }
    }
    const char* locks = it ? "Bloccata: gioca la Storia fino al primo salvataggio, dopo il prologo." : "Locked: play the Story until its first save, after the prologue.";
    text(s, font, locked(at_) ? locks : it ? Entries[at_].noteIt : Entries[at_].noteEn, Left, First + 5 * Line + 44, White, 34, 0, 3);
}
void Home::drawSettings(Look& look) {
    const bool it = italian(); SDL_Surface* s = surface_; const char* names[2][4] = {{"FRAME RATE", "PICTURE", "WORLD", "LANGUAGE"}, {"FOTOGRAMMI", "GRAFICA", "MONDO", "LINGUA"}}; const SDL_Color mark[] = {{236, 44, 118, 255}, {22, 138, 214, 255}, {20, 176, 104, 255}, {255, 158, 60, 255}};
    text(s, loud, it ? "IMPOSTAZIONI" : "SETTINGS", Left, 96, White, 92, 0, 6);
    for (int i = 0; i < 4; ++i) { const float w = (Wide - 18) / 4, x = Left + i * (w + 6); const bool on = i == page_; box(s, {x, Tabs, w, 72}, 0, on ? White : Plate); if (on) box(s, {x, Tabs - 10, w, 10}, 0, mark[i]); text(s, font, names[it][i], x + w / 2, Tabs + 36, on ? Black : White, 34, 1); }
    const int n = length(page_);
    for (int k = 0; k < n; ++k) {
        const Row r = row(Pages[page_][k]); const float y = Rows + k * Step; const bool on = k == at_; const SDL_Color ink = on ? Black : White; if (!on) box(s, {Left, y, Wide, RowHigh}, 0, Plate);
        text(s, font, r.title, Left + 28, y + RowHigh / 2, ink, 36); float end = Left + Wide - 28;
        if (r.part >= 0) { const SDL_FRect all{end - 250, y + RowHigh / 2 - 9, 250, 18}; box(s, all, 0, on ? Black : Level); box(s, {all.x + 3, all.y + 3, std::max(6.f, 244 * r.part), 12}, 0, mark[page_]); end -= 282; }
        if (on) end -= text(s, font, "›", end, y + RowHigh / 2 - 3, ink, 46, -1) + 12; const float w = text(s, font, r.value, end, y + RowHigh / 2, ink, 34, -1); if (on) text(s, font, "‹", end - w - 12, y + RowHigh / 2 - 3, ink, 46, -1);
    }
    const float y = Rows + n * Step + 8; box(s, {Left, y, Wide, 72}, 0, {0, 0, 0, 214}); box(s, {Left, y, Wide, 4}, 0, mark[page_]); text(s, font, row(chosen()).help, Left + 28, y + 38, White, 29);
    look.bar[0] = Left; look.bar[1] = Rows + at_ * Step; look.bar[2] = Wide; look.bar[3] = RowHigh; look.tint[0] = look.tint[1] = look.tint[2] = .95f; look.tint[3] = 0; look.night = Entries[3].night; look.day = 0;
}
void Home::draw() {
    const bool it = italian(); SDL_Surface* s = surface_; SDL_ClearSurface(s, 0, 0, 0, 0); Look look; if (settings_) drawSettings(look); else drawHome(look);
    struct Hint { const char *key, *it, *en; SDL_Color c; }; const Hint home[] = {{"A", "Scegli", "Select", {74, 150, 44, 255}}, {"B", "Esci", "Exit", {178, 24, 28, 255}}}, settings[] = {{"‹ ›", "Cambia", "Change", {70, 70, 78, 255}}, {"L1 R1", "Sezione", "Section", {70, 70, 78, 255}}, {"Y", "Originali", "Defaults", {206, 150, 10, 255}}, {"B", "Indietro", "Back", {178, 24, 28, 255}}};
    float x = Left; for (int i = 0; i < (settings_ ? 4 : 2); ++i) { const Hint& h = settings_ ? settings[i] : home[i]; const float w = h.key[1] ? 92 : 46; box(s, {x, 984, w, 46}, 22, h.c); text(s, font, h.key, x + w / 2, 1007, White, 27, 1); x += w + 14; x += text(s, font, it ? h.it : h.en, x, 1007, White, 30, 0, 2) + 44; }
    text(s, loud, "FIVEDECK " FIVEDECK_VERSION, 1824, 1010, White, 40, -1, 3);
    overlay_.set(s->pixels, s->pitch, look, entrance_); entrance_ = false;
}
void Home::move(int by) { const int n = settings_ ? length(page_) : int(std::size(Entries)); at_ = (at_ + by + n) % n; draw(); }
void Home::page(int by) { if (!settings_) return; page_ = (page_ + by + 4) % 4; at_ = 0; draw(); }
void Home::restore() { if (!settings_) return; const int language = value_[Lang]; std::copy(std::begin(Defaults), std::end(Defaults), value_); value_[Lang] = language; apply(); draw(); }
void Home::side(int by) {
    if (!settings_) return; const int i = chosen(); int& v = value_[i];
    const int sizes[] = {4, 6, 7, 4, 41, 3, 2};
    if (i == Lang) v = (v + by + int(std::size(Languages))) % int(std::size(Languages)); else if (i >= Traffic) v = std::clamp(v + by * 5, i == Distance ? 70 : 25, 100); else if (i == Sharpness) v = std::clamp(v + by, 0, 40); else v = (v + by + sizes[i]) % sizes[i];
    if (i == Preset) { if (!v) v = by > 0 ? 1 : 3; value_[Cap] = PresetCaps[v]; value_[Render] = 3; value_[Scaler] = value_[Generation] = 0; }
    else { value_[Preset] = 0; if (value_[Render] == 3 && !value_[Scaler] && !value_[Generation]) for (int k = 1; k < 4; ++k) if (PresetCaps[k] == value_[Cap]) value_[Preset] = k; }
    apply(); draw();
}
void Home::press() {
    if (settings_) { side(1); return; }
    if (at_ == 3) { settings_ = entrance_ = true; at_ = page_ = 0; draw(); return; }
    if (locked(at_)) return;
    choice_ = at_ == 0 ? "story" : at_ == 1 ? "online" : at_ == 2 ? "sandbox" : "exit"; overlay_.finish();
}
void Home::back() { if (settings_) { settings_ = false; entrance_ = true; at_ = 3; draw(); } else { choice_ = "exit"; overlay_.finish(); } }
void Home::event(const SDL_Event& e) {
    if (!choice_.empty()) return;
    if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) switch (e.gbutton.button) { case SDL_GAMEPAD_BUTTON_DPAD_UP: move(-1); break; case SDL_GAMEPAD_BUTTON_DPAD_DOWN: move(1); break; case SDL_GAMEPAD_BUTTON_DPAD_LEFT: side(-1); break;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: side(1); break; case SDL_GAMEPAD_BUTTON_SOUTH: case SDL_GAMEPAD_BUTTON_START: press(); break; case SDL_GAMEPAD_BUTTON_EAST: back(); break; case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: page(-1); break; case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: page(1); break; case SDL_GAMEPAD_BUTTON_NORTH: restore(); break; default: break; }
    else if (e.type == SDL_EVENT_KEY_DOWN) switch (e.key.key) { case SDLK_UP: move(-1); break; case SDLK_DOWN: move(1); break; case SDLK_LEFT: side(-1); break; case SDLK_RIGHT: side(1); break; case SDLK_RETURN: press(); break; case SDLK_ESCAPE: back(); break; case SDLK_Q: page(-1); break; case SDLK_E: page(1); break; case SDLK_Y: restore(); break; default: break; }
    else if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY)) { const int v = e.gaxis.value; if (std::abs(v) < 12000) stickIdle_ = true; else if (stickIdle_ && std::abs(v) > 20000) { stickIdle_ = false; move(v > 0 ? 1 : -1); } }
    else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN || e.type == SDL_EVENT_FINGER_DOWN) { // (a touch also arrives as a mouse press)
        if (e.type == SDL_EVENT_FINGER_DOWN) return; int w = 1, h = 1; SDL_GetWindowSize(SDL_GetWindowFromID(e.button.windowID), &w, &h); const float x = e.button.x * 1920 / w, y = e.button.y * 1080 / h;
        if (!settings_) { const int i = int(std::floor((y - First) / Line)); if (x < Left || x > 1000 || i < 0 || i >= int(std::size(Entries))) return; if (i == at_) press(); else { at_ = i; draw(); } return; } // the first tap chooses, the second starts
        if (x < Left || x > Left + Wide) return;
        if (y >= Tabs && y < Tabs + 72) { page(int((x - Left) / (Wide / 4)) - page_); return; }
        const int i = int(std::floor((y - Rows) / Step)); if (i < 0 || i >= length(page_)) return; if (i != at_) { at_ = i; draw(); } else side(x < Left + Wide * .62f ? -1 : 1);
    }
}
