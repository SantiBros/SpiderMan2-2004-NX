// The pre-launch menu's pages, drawn with the game's art (switch/launcher.h). The Switch's loop is in
// switch/launcher_run.cpp; this part runs on a computer too, for the previews.
#include "switch/launcher.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <functional>
#include <thread>

#include "core/log.h"
#include "game/achievements.h"
#include "game/button_icons.h"
#include "game/language.h"
#include "switch/art_draw.h"
#include "switch/clocks.h"
#include "switch/icons.h"
#include "switch/launcher_preview.h"
#include "switch/port_text.h"

namespace sw::launcher {

namespace {

using art::Argb;

uint32_t g_console_language = 1;

// the game's colours (its front end's and pause menu's text, from its own screens)
constexpr uint32_t kWhite = Argb(255, 255, 251, 255);
constexpr uint32_t kLight = Argb(255, 207, 203, 207);  // descriptions
constexpr uint32_t kGrey = Argb(255, 142, 145, 156);   // the tabs at the sides
constexpr uint32_t kDim = Argb(255, 120, 124, 140);    // the bottom bar's words, footnotes
constexpr uint32_t kYellow = Argb(255, 230, 205, 63);  // sub-headings
constexpr uint32_t kBright = Argb(255, 255, 236, 55);  // the chosen option's title
constexpr uint32_t kDull = Argb(255, 132, 118, 48);    // the other's
constexpr uint32_t kGreen = Argb(255, 20, 217, 12);    // the pause menu's ticks
constexpr uint32_t kRed = Argb(255, 214, 52, 40);
constexpr uint32_t kEdge = Argb(255, 0, 0, 0);

// the button font's glyphs
constexpr char kGlyphR = '!', kGlyphA = '"', kGlyphX = '#', kGlyphY = '$', kGlyphB = '%', kGlyphL = '&';
// the Xbox's white and black buttons: their icons show the Switch's L and R (sm2::button_icons)
constexpr char kGlyphShoulderL = '\'', kGlyphShoulderR = '(';
constexpr char kGlyphUpDown = '/', kGlyphLeftRight = '.';

constexpr float kScale = 1.5f, kSideX = 160.0f;  // 640x480 to the middle of 1280x720

// Screen & HUD (0.5.0): the picture's shape and sides, the CRT filter and the HUD, beside a preview of them.
// Remaster (0.5.0): each of Remaster Mode's functions on or off
enum Tab { kFiles, kRemaster, kGraphics, kScreen, kPerformance, kAchievements, kOptions, kTabs };

// the menu's text: written here in English and Spanish, the other languages from the port's table
// (switch/port_text); the Menu language setting chooses
bool Spanish() { return text::Current() == text::kEs; }
const char* T(const char* en, const char* es) {
    switch (text::Current()) {
        case text::kEn: return en;
        case text::kEs: return es;
        default: return text::Tr(en);
    }
}

const char* LanguageName(uint32_t code) { return text::NativeName(text::FromCode(code)); }

std::string Mhz(uint32_t hz) {
    char b[24];
    if (hz % 1000000)
        std::snprintf(b, sizeof b, "%.1f MHz", hz / 1e6);
    else
        std::snprintf(b, sizeof b, "%u MHz", hz / 1000000);
    return b;
}

Renderer EffectiveRenderer(const Settings& s) {
    return s.renderer == Renderer::Deko3d && s.deko3d_failed ? Renderer::OpenGl : s.renderer;
}

// a copy's kind ("CCI in 2 parts, whole disc") in the menu's language
std::string KindText(const std::string& kind) {
    if (text::Current() == text::kEn) return kind;
    std::string s = kind;
    auto swap = [&](const char* a, const char* es) {
        const char* to = T(a, es);
        for (size_t at = 0; (at = s.find(a, at)) != std::string::npos; at += std::strlen(to)) s.replace(at, std::strlen(a), to);
    };
    swap("folder", "carpeta");
    swap(" parts", " partes");
    swap(" in ", " en ");
    swap("whole disc", "disco entero");
    swap("game partition", "partición del juego");
    swap("compressed", "comprimido");
    return s;
}

struct Opt {
    uint32_t value;
    std::string text, note;
};

struct Row {
    enum Type { kChoice, kAction, kCopy, kInfo } type = kChoice;
    std::string label, help;
    bool remaster = false;  // Original Mode keeps the Xbox's own
    int func = -1;          // the Remaster function it belongs to (RemasterFunction): turned off, as in Original Mode
    std::vector<Opt> opts;
    std::function<uint32_t(const Settings&)> get;
    std::function<void(Settings&, uint32_t)> set;
    std::function<void()> act;
    std::string value;      // an action's or a copy's
    bool checked = false;   // the copy chosen
    bool enabled = true;
    bool Off() const { return func >= 0 && !FunctionOn(CurrentSettings(), RemasterFunction(func)); }
    int Index() const {
        // a function turned off: what the game uses, Original Mode's
        uint32_t v = get(Off() ? WithFunctions(CurrentSettings()) : CurrentSettings());
        for (size_t i = 0; i < opts.size(); i++)
            if (opts[i].value == v) return int(i);
        return -1;
    }
};

// more of a list above or below: a small arrow over or under its middle, its tip at the top (up) or the bottom
void ListArrow(art::Painter& p, float y, bool up) {
    for (int k = 0; k < 5; k++) {
        const float row = up ? y + k : y + 4 - k;
        p.Fill(320 - k - 0.5f, row, 320 + k + 0.5f, row + 1, art::Argb(220, 255, 255, 255));
    }
}

struct Rect {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // game units
    bool Has(float x, float y) const { return x >= x0 && x < x1 && y >= y0 && y < y1; }
};

}  // namespace

void SetConsoleLanguage(uint32_t code) { g_console_language = code; }

struct Menu::Impl {
    const art::Art* art = nullptr;
    bool fancy = false;
    // the button font with the Switch's buttons for icons, for the Buttons setting it was made for
    art::Font buttons;
    int buttons_for = -1;
    const art::Font& ButtonFont();
    std::vector<Copy> copies;
    std::vector<std::string> skipped;
    std::string version;

    int page = 0;      // 0 the modes, 1 the settings
    int mode_sel = 1;  // 0 Original, 1 Remaster
    int tab = kGraphics;
    int sel[kTabs] = {};
    int ach_top = 0;
    int row_top[kTabs] = {};  // each page's first row shown (the Remaster page's list scrolls)
    size_t copy = 0;
    bool done = false, dirty = true;
    GameMode mode = GameMode::Remaster;
    Renderer start_renderer = Renderer::OpenGl;
    bool confirm_restore = false;
    std::string flash;

    std::vector<uint32_t> base_title, base_settings;
    // where things are, for the touch screen
    std::vector<std::pair<Rect, uint32_t>> hot;  // the bottom bar's prompts and the tabs
    std::vector<Rect> row_rects;
    Rect mode_rects[2];
    Rect value_rect;

    std::vector<Row> Rows(int t);
    void Key(uint32_t k);
    void Step(Row& r, int dir);
    void Activate(Row& r);
    void Start(GameMode m);

    // drawing
    void DrawFancy(Canvas& out, bool loading = false);
    void DrawPlain(Canvas& out);
    void BuildBase(bool settings, std::vector<uint32_t>& out);
    float Prompts(art::Painter& p, const std::vector<std::pair<char, std::string>>& items, float y);
    std::string Up(const std::string& s, const art::Font& f) const { return art::Latin1Upper(s, &f); }
    std::vector<std::string> Wrap(const std::string& s, const art::Font& f, float size, float width) const;
    int RowCount(int t) { return int(Rows(t).size()); }
    std::string Summary();
};

std::vector<std::string> Menu::Impl::Wrap(const std::string& s, const art::Font& f, float size, float width) const {
    std::vector<std::string> lines;
    std::string line, word;
    auto flush_word = [&] {
        if (word.empty()) return;
        std::string trial = line.empty() ? word : line + " " + word;
        if (!line.empty() && art::TextWidth(f, trial, size) > width) {
            lines.push_back(line);
            line = word;
        } else {
            line = trial;
        }
        word.clear();
    };
    for (char c : s) {
        if (c == ' ') flush_word();
        else if (c == '\n') {
            flush_word();
            lines.push_back(line);
            line.clear();
        } else word += c;
    }
    flush_word();
    if (!line.empty()) lines.push_back(line);
    return lines;
}

std::string Menu::Impl::Summary() {
    const Settings& s = CurrentSettings();
    std::string api = EffectiveRenderer(s) == Renderer::Deko3d ? "deko3d" : EffectiveRenderer(s) == Renderer::OpenGl ? "OpenGL" : "CPU";
    std::string oc = s.cpu_hz == 0 && s.gpu_hz == 0 && s.mem_hz == 0 ? T("no overclock", "sin overclock")
                     : s.cpu_hz == kClockAuto && s.gpu_hz == kClockAuto && s.mem_hz == kClockAuto
                         ? T("recommended overclock", "overclock recomendado")
                         : T("custom overclock", "overclock personalizado");
    std::string file = copies.empty() ? std::string("-") : copies[copy].name;
    if (file.size() > 28) file = file.substr(0, 26) + "..";
    return file + "  -  " + api + "  -  " + oc;
}

std::vector<Row> Menu::Impl::Rows(int t) {
    std::vector<Row> rows;
    const bool docked = clocks::Docked();
    if (t == kFiles) {
        for (size_t i = 0; i < copies.size(); i++) {
            Row r;
            r.type = Row::kCopy;
            r.label = copies[i].name;
            r.value = KindText(copies[i].kind);
            r.checked = i == copy;
            r.enabled = copies[i].usable;
            r.help = copies[i].about + (copies[i].usable ? "" : T(". Another release of the game: the port is made from the US one.",
                                                                    ". Otra edición del juego: el port está hecho de la de EE. UU."));
            r.act = [this, i] {
                copy = i;
                CurrentSettings().game_file = copies[i].name;
                SaveSettings();
            };
            rows.push_back(r);
        }
        for (const std::string& why : skipped) {
            Row r;
            r.type = Row::kInfo;
            r.label = why;
            r.enabled = false;
            r.help = T("Found in the game folder, but it can't be played: see the reason.",
                       "Está en la carpeta del juego, pero no se puede jugar: mira el motivo.");
            rows.push_back(r);
        }
        return rows;
    }
    if (t == kRemaster) {
        // each function: on, or off as in Original Mode; its own settings stay on their pages for when it is on
        struct Function {
            RemasterFunction f;
            const char *en, *es, *help_en, *help_es, *off_en, *off_es;
        };
        const Function kFunctions[] = {
            {kFnPhotoMode, "Photo mode", "Modo foto",
             "In the game, - and L3 stop it under a free camera, with zoom and filters.",
             "En el juego, - y L3 lo detienen bajo una cámara libre, con zoom y filtros.",
             "Off: - and L3 do nothing.", "Desactivado: - y L3 no hacen nada."},
            {kFnHudButton, "HUD button", "Botón del HUD", "In the game, - and R3 hide or show the HUD.",
             "En el juego, - y R3 ocultan o muestran el HUD.", "Off: the HUD always shown, as on the Xbox.",
             "Desactivado: el HUD siempre visible, como en Xbox."},
            {kFnAchievements, "Achievements", "Logros", "The 54 achievements unlock as you play, with a notice.",
             "Los 54 logros se desbloquean al jugar, con un aviso.", "Off: none unlock; the ones you have are kept.",
             "Desactivado: no se desbloquea ninguno; los que tienes se guardan."},
            {kFnHudStyles, "HUD styles", "Estilos del HUD", "The HUD style chosen on the Screen & HUD page.",
             "El estilo del HUD elegido en la página Pantalla y HUD.", "Off: the game's own HUD.",
             "Desactivado: el HUD del propio juego."},
            {kFnHigherResolution, "Higher resolution", "Más resolución", "720p or 1080p, chosen on the Graphics page.",
             "720p o 1080p, elegidas en la página Gráficos.", "Off: 480p, as on the Xbox.", "Desactivado: 480p, como en Xbox."},
            {kFnWideAndSides, "16:9 and the 4:3 sides", "16:9 y los lados 4:3",
             "The 16:9 picture or the decorated 4:3 sides, chosen on the Screen & HUD page.",
             "La imagen 16:9 o los lados 4:3 decorados, elegidos en la página Pantalla y HUD.",
             "Off: 4:3 with black sides, as on the Xbox.", "Desactivado: 4:3 con lados negros, como en Xbox."},
            {kFnLetterboxing, "16:9 in 4:3", "16:9 en 4:3", "The 16:9 picture letterboxed in the 4:3 one, chosen on the Screen & HUD page.",
             "La imagen 16:9 con bandas dentro de la 4:3, elegida en la página Pantalla y HUD.", "Off: the 4:3 picture.",
             "Desactivado: la imagen 4:3."},
            {kFnSharpUpscaling, "Sharp upscaling", "Escalado nítido", "The sharp upscaling chosen on the Graphics page.",
             "El escalado nítido elegido en la página Gráficos.", "Off: smooth, as on the Xbox.", "Desactivado: suave, como en Xbox."},
            {kFnCrtFilter, "CRT filter", "Filtro CRT", "The CRT television's look chosen on the Screen & HUD page.",
             "El aspecto de televisor CRT elegido en la página Pantalla y HUD.", "Off: no filter.", "Desactivado: sin filtro."},
            {kFnTextureFiltering, "Texture filtering", "Filtrado de texturas", "The anisotropic filtering chosen on the Graphics page.",
             "El filtrado anisotrópico elegido en la página Gráficos.", "Off: the standard filtering, as on the Xbox.",
             "Desactivado: el filtrado estándar, como en Xbox."},
            {kFnOtherVoices, "Voices in other languages", "Voces en otros idiomas", "The Voices setting on the Options page.",
             "El ajuste Voces de la página Opciones.", "Off: the voices of the game's language, as on the Xbox.",
             "Desactivado: las voces del idioma del juego, como en Xbox."},
            {kFnControlsPage, "Controls page", "Página de controles",
             "On the game's pause screen, - shows the controls and the port's combinations.",
             "En la pantalla de pausa del juego, - muestra los controles y las combinaciones del port.",
             "Off: - is the game's on the pause screen.", "Desactivado: - es del juego en la pantalla de pausa."},
        };
        for (const Function& fn : kFunctions) {
            Row r;
            r.label = T(fn.en, fn.es);
            const RemasterFunction f = fn.f;
            r.get = [f](const Settings& st) { return uint32_t(FunctionOn(st, f)); };
            r.set = [f](Settings& st, uint32_t v) { SetFunction(st, f, v != 0); };
            r.opts = {{1, T("On", "Sí"), ""}, {0, T("Off", "No"), T(fn.off_en, fn.off_es)}};
            r.help = T(fn.help_en, fn.help_es);
            rows.push_back(r);
        }
        return rows;
    }
    if (t == kGraphics) {
        const bool dk_off = CurrentSettings().renderer == Renderer::Deko3d && CurrentSettings().deko3d_failed;
        Row api;
        api.label = T("Graphics API", "API gráfica");
        api.get = [](const Settings& s) { return uint32_t(s.renderer); };
        api.set = [](Settings& s, uint32_t v) {
            s.renderer = Renderer(v);
            if (s.renderer == Renderer::Deko3d) s.deko3d_failed = false;
        };
        api.opts = {{uint32_t(Renderer::Deko3d), dk_off ? T("deko3d (OpenGL now)", "deko3d (ahora OpenGL)") : "deko3d",
                     dk_off ? T("A start on deko3d stopped early, so OpenGL draws the game. Choose deko3d again to retry it.",
                                "Un arranque con deko3d se detuvo pronto, así que OpenGL dibuja el juego. Elige deko3d otra vez para probarlo.")
                            : T("Experimental: it may close the port on some consoles.",
                                "Experimental: puede cerrar el port en algunas consolas.")},
                    {uint32_t(Renderer::OpenGl), "OpenGL",
                     T("Through Mesa: the API of 0.4.1 and before.", "A través de Mesa: la API de la 0.4.1 y anteriores.")},
                    {uint32_t(Renderer::Cpu), "CPU", T("Many times slower: only for tests.", "Muchas veces más lento: solo para pruebas.")}};
        api.help = T("What draws the game, in both modes. OpenGL is the default; deko3d, the Switch's own API, asks less "
                     "of the CPU. Held at start: ZL for OpenGL.",
                     "Lo que dibuja el juego, en los dos modos. OpenGL es la predeterminada; deko3d, la API propia de la "
                     "Switch, pide menos a la CPU. Al arrancar: ZL para OpenGL.");
        rows.push_back(api);

        Row res;
        res.label = T("Resolution", "Resolución");
        res.remaster = true;
        res.func = kFnHigherResolution;
        res.get = [](const Settings& s) { return s.resolution; };
        res.set = [](Settings& s, uint32_t v) { s.resolution = v; };
        res.opts = {{480, T("480p (the Xbox's)", "480p (la de Xbox)"), ""},
                    {720, "720p", T("More work for the graphics chip.", "Más trabajo para el chip gráfico.")},
                    {1080, T("1080p (docked)", "1080p (en el dock)"),
                     T("Docked, for smoother edges on a TV; in handheld mode it draws 720p.",
                       "En el dock, bordes más suaves en la TV; en modo portátil dibuja 720p.")}};
        res.help = T("How many pixels the game is drawn with.", "Con cuántos píxeles se dibuja el juego.");
        rows.push_back(res);

        Row up;
        up.label = T("Upscaling", "Escalado");
        up.remaster = true;
        up.func = kFnSharpUpscaling;
        up.get = [](const Settings& s) { return uint32_t(s.sharp); };
        up.set = [](Settings& s, uint32_t v) { s.sharp = v != 0; };
        up.opts = {{0, T("Smooth", "Suave"), ""}, {1, T("Sharp", "Nítido"), ""}};
        up.help = T("How the picture is enlarged to the screen: Sharp keeps more detail, Smooth is softer, as on a TV.",
                    "Cómo se agranda la imagen a la pantalla: Nítido conserva más detalle, Suave es más blando, como en una TV.");
        rows.push_back(up);

        Row af;
        af.label = T("Texture filtering", "Filtrado de texturas");
        af.remaster = true;
        af.func = kFnTextureFiltering;
        af.get = [](const Settings& s) { return s.anisotropy; };
        af.set = [](Settings& s, uint32_t v) { s.anisotropy = v; };
        af.opts = {{1, T("Standard", "Estándar"), ""},
                   {4, T("Anisotropic 4x", "Anisotrópico 4x"), ""},
                   {8, T("Anisotropic 8x", "Anisotrópico 8x"), T("The frame rate can drop in the city.", "Los FPS pueden bajar en la ciudad.")},
                   {16, T("Anisotropic 16x", "Anisotrópico 16x"), T("The frame rate can drop in the city.", "Los FPS pueden bajar en la ciudad.")}};
        af.help = T("Streets seen at a slant stay sharp in the distance.", "Las calles vistas de lado se ven nítidas a lo lejos.");
        rows.push_back(af);

        Row fps;
        fps.label = T("Frame-rate counter", "Contador de FPS");
        fps.get = [](const Settings& s) { return uint32_t(s.counter); };
        fps.set = [](Settings& s, uint32_t v) { s.counter = Counter(v); };
        fps.opts = {{uint32_t(Counter::Off), T("Off", "No"), ""}, {uint32_t(Counter::Fps), "FPS", ""},
                    {uint32_t(Counter::Full), T("Full", "Completo"), ""}};
        fps.help = T("In the top left corner, beside the picture, in both modes.",
                     "En la esquina superior izquierda, junto a la imagen, en los dos modos.");
        rows.push_back(fps);
        return rows;
    }
    if (t == kScreen) {
        Row scr;
        scr.label = T("Screen", "Pantalla");
        scr.remaster = true;
        scr.func = kFnWideAndSides;
        scr.get = [](const Settings& s) { return uint32_t(s.screen); };
        scr.set = [](Settings& s, uint32_t v) { s.screen = Screen(v); };
        scr.opts = {{uint32_t(Screen::Black), T("4:3, black sides", "4:3, lados negros"), ""},
                    {uint32_t(Screen::Blur), T("4:3, blurred sides", "4:3, lados borrosos"), ""},
                    {uint32_t(Screen::Web), T("4:3, web sides", "4:3, lados de telaraña"), ""},
                    {uint32_t(Screen::Suit), T("4:3, suit sides", "4:3, lados del traje"), ""},
                    {uint32_t(Screen::Tv2000), T("4:3, 2000s TV", "4:3, TV de los 2000"), ""},
                    {uint32_t(Screen::Tv), T("4:3, 70s TV", "4:3, TV de los 70"), ""},
                    {uint32_t(Screen::Comic), T("4:3, comic book", "4:3, cómic"),
                     T("Comic book pages: panels in ink, colours printed in dots, speed lines, an impact burst.",
                       "Páginas de cómic: viñetas en tinta, colores impresos en puntos, líneas de velocidad, un impacto.")},
                    {uint32_t(Screen::Skyline), T("4:3, city at night", "4:3, ciudad de noche"),
                     T("New York at night: the moon, lit windows, searchlights and the river.",
                       "Nueva York de noche: la luna, ventanas encendidas, reflectores y el río.")},
                    {uint32_t(Screen::Newspaper), T("4:3, newspaper", "4:3, periódico"),
                     T("Newspaper pages on a desk: the masthead, headlines, columns and a photo of the rooftops.",
                       "Páginas de periódico en una mesa: la cabecera, titulares, columnas y una foto de las azoteas.")},
                    {uint32_t(Screen::Interface), T("4:3, game interface", "4:3, interfaz del juego"),
                     T("A frame in the game's own menus' navy and steel, with yellow trim.",
                       "Un marco con el azul marino y el acero de los menús del juego, con detalles amarillos.")},
                    {uint32_t(Screen::Wide), T("16:9, wide view", "16:9, vista amplia"),
                     T("The game's own hidden 16:9 camera: more of the city at the sides.",
                       "La cámara 16:9 oculta del propio juego: más ciudad a los lados.")},
                    {uint32_t(Screen::WideClose), T("16:9, close view", "16:9, vista cercana"),
                     T("The game's camera across the width: everything a third bigger.",
                       "La cámara del juego a lo ancho: todo un tercio más grande.")}};
        scr.help = T("The picture's shape and what goes at its sides.", "La forma de la imagen y lo que va a sus lados.");
        rows.push_back(scr);

        Row lb;
        lb.label = T("16:9 in 4:3", "16:9 en 4:3");
        lb.remaster = true;
        lb.func = kFnLetterboxing;
        lb.get = [](const Settings& s) { return uint32_t(s.letterbox); };
        lb.set = [](Settings& s, uint32_t v) { s.letterbox = Letterbox(v); };
        const bool wide = CurrentSettings().screen == Screen::Wide || CurrentSettings().screen == Screen::WideClose;
        const char* lb_note = wide ? T("Screen is 16:9 now: this works with a 4:3 Screen.", "Pantalla está en 16:9: esto va con una Pantalla 4:3.") : "";
        lb.opts = {{uint32_t(Letterbox::Off), T("Off", "No"), ""},
                   {uint32_t(Letterbox::Wide), T("Wide view", "Vista amplia"),
                    wide ? lb_note : T("The game's 16:9 picture inside the 4:3 one: nothing stretched or cut.",
                                       "La imagen 16:9 del juego dentro de la 4:3: nada estirado ni cortado.")},
                   {uint32_t(Letterbox::Close), T("Close view", "Vista cercana"),
                    wide ? lb_note : T("The close 16:9 view, letterboxed the same way.", "La vista 16:9 cercana, con bandas igual.")}};
        lb.help = T("For a 4:3 TV showing the middle of the Switch's picture, as the Xbox's Letterbox setting.",
                    "Para una TV 4:3 que muestra el centro de la imagen de la Switch, como el ajuste Letterbox de Xbox.");
        rows.push_back(lb);

        Row crt;
        crt.label = T("CRT filter", "Filtro CRT");
        crt.remaster = true;
        crt.func = kFnCrtFilter;
        crt.get = [](const Settings& s) { return uint32_t(s.crt); };
        crt.set = [](Settings& s, uint32_t v) { s.crt = Crt(v); };
        crt.opts = {{uint32_t(Crt::Off), T("Off", "No"), ""}, {uint32_t(Crt::Light), T("Light", "Suave"), ""},
                    {uint32_t(Crt::Strong), T("Strong", "Fuerte"), ""}};
        crt.help = T("The picture as on an old CRT television: scanlines and the tube's glow.",
                     "La imagen como en un televisor CRT antiguo: líneas de barrido y el brillo del tubo.");
        rows.push_back(crt);

        Row hud;
        hud.label = "HUD";
        hud.remaster = true;
        hud.func = kFnHudButton;
        hud.get = [](const Settings& s) { return uint32_t(s.hud); };
        hud.set = [](Settings& s, uint32_t v) { s.hud = v != 0; };
        hud.opts = {{1, T("Shown", "Visible"), ""}, {0, T("Hidden", "Oculto"), ""}};
        hud.help = T("In the game, hold - and press R3 to hide or show it; - and L3 open photo mode.",
                     "En el juego, mantén - y pulsa R3 para ocultarlo o mostrarlo; - y L3 abren el modo foto.");
        rows.push_back(hud);

        Row hs;
        hs.label = T("HUD style", "Estilo del HUD");
        hs.remaster = true;
        hs.func = kFnHudStyles;
        hs.get = [](const Settings& s) { return uint32_t(s.hud_style); };
        hs.set = [](Settings& s, uint32_t v) { s.hud_style = HudStyle(v); };
        hs.opts = {{uint32_t(HudStyle::Original), "Original", ""},
                   {uint32_t(HudStyle::Game2002), T("2002 Game", "Juego 2002"),
                    T("The 2002 game's: a portrait with a web-line bar, flat colours.", "El del juego de 2002: un retrato con una barra de telaraña, colores planos.")},
                   {uint32_t(HudStyle::Style2002), T("2002 Style", "Estilo 2002"),
                    T("The ring dark grey with the mask in it, thicker arcs.", "El anillo gris oscuro con la máscara dentro, arcos más gruesos.")},
                   {uint32_t(HudStyle::Psp2004), "2004 PSP",
                    T("The 2004 PSP game's: the mask in a thin ring, health in green.", "El del juego de PSP de 2004: la máscara en un anillo fino, la salud en verde.")},
                   {uint32_t(HudStyle::PspStyle2004), T("2004 PSP Style", "Estilo PSP 2004"),
                    T("The game's ring with the mask in it, health in green.", "El anillo del juego con la máscara dentro, la salud en verde.")},
                   {uint32_t(HudStyle::E3), "E3",
                    T("The E3 build's: a silver ring with the emblem in it, salmon red health.", "El de la versión del E3: un anillo plateado con el emblema dentro, la salud rojo salmón.")},
                   {uint32_t(HudStyle::Hd), "HD", T("The game's own HUD, cleaner and sharper.", "El HUD del propio juego, más limpio y nítido.")},
                   {uint32_t(HudStyle::HdAlt), T("HD, red", "HD, rojo"), T("The HD HUD with its ring in red.", "El HUD HD con el anillo en rojo.")}};
        hs.help = T("The HUD's look, as the HUD packs made for the game, drawn from your copy's own HUD.",
                    "El aspecto del HUD, como los packs de HUD hechos para el juego, dibujado a partir del de tu copia.");
        rows.push_back(hs);
        return rows;
    }
    if (t == kPerformance) {
        const Settings& s = CurrentSettings();
        const bool off = !s.cpu_hz && !s.gpu_hz && !s.mem_hz;
        const bool rec = s.cpu_hz == kClockAuto && s.gpu_hz == kClockAuto && s.mem_hz == kClockAuto;
        Row oc;
        oc.label = "Overclock";
        oc.get = [off, rec](const Settings&) { return off ? 0u : rec ? 1u : 2u; };
        oc.set = [docked](Settings& st, uint32_t v) {
            if (v == 0) {
                st.cpu_hz = st.gpu_hz = st.mem_hz = 0;
            } else if (v == 1) {
                st.cpu_hz = st.gpu_hz = st.mem_hz = kClockAuto;
            } else {
                // the recommended clocks, each its own number now, to change one by one
                Settings auto_ = st;
                auto_.cpu_hz = auto_.gpu_hz = auto_.mem_hz = kClockAuto;
                ClocksFor(auto_, docked, st.cpu_hz, st.gpu_hz, st.mem_hz);
            }
        };
        oc.opts = {{0, T("Off", "Desactivado"), T("The console's own clocks, as any game.", "Los relojes de la propia consola, como cualquier juego.")},
                   {1, T("Recommended", "Recomendado"),
                    T("A medium overclock: 1581 MHz CPU, 614.4 MHz GPU (768 docked), the console's memory clock.",
                      "Un overclock medio: CPU a 1581 MHz, GPU a 614,4 MHz (768 en el dock), la memoria de la consola.")},
                   {2, T("Custom", "Personalizado"), T("Each clock below as you choose it.", "Cada reloj de abajo como lo elijas.")}};
        oc.help = T("Off unless you choose it. Works with deko3d, OpenGL and the CPU renderer alike.",
                    "Desactivado a menos que lo elijas. Funciona igual con deko3d, OpenGL y el renderizador de CPU.");
        rows.push_back(oc);

        const char* above = T("Above the console's own clock: more heat and battery use.",
                              "Por encima del reloj de la consola: más calor y gasto de batería.");
        Row cpu;
        cpu.label = T("CPU clock", "Reloj de la CPU");
        cpu.get = [](const Settings& st) { return st.cpu_hz; };
        cpu.set = [](Settings& st, uint32_t v) { st.cpu_hz = v; };
        cpu.opts = {{0, T("Stock (1020 MHz)", "De serie (1020 MHz)"), ""},
                    {kClockAuto, T("Auto (1581 MHz)", "Auto (1581 MHz)"), above},
                    {1224000000, "1224 MHz", above}, {1428000000, "1428 MHz", above},
                    {1581000000, "1581 MHz", above}, {1785000000, "1785 MHz", above}};
        cpu.help = T("The game's translated code and the graphics driver run on the CPU.",
                     "El código traducido del juego y el controlador gráfico corren en la CPU.");
        rows.push_back(cpu);

        const char* hot = docked ? "" : T("Above Nintendo's handheld limit: more heat.", "Por encima del límite portátil de Nintendo: más calor.");
        Row gpu;
        gpu.label = T("GPU clock", "Reloj de la GPU");
        gpu.get = [](const Settings& st) { return st.gpu_hz; };
        gpu.set = [](Settings& st, uint32_t v) { st.gpu_hz = v; };
        gpu.opts = {{0, docked ? T("Stock (768 MHz)", "De serie (768 MHz)") : T("Stock (307.2 MHz)", "De serie (307,2 MHz)"), ""},
                    {kClockAuto, "Auto", T("614.4 MHz in handheld mode, 768 MHz docked.", "614,4 MHz en portátil, 768 MHz en el dock.")},
                    {307200000, "307.2 MHz", ""}, {384000000, "384 MHz", ""}, {460800000, "460.8 MHz", ""},
                    {614400000, "614.4 MHz", hot}, {768000000, "768 MHz", hot}};
        gpu.help = T("The Switch's graphics chip.", "El chip gráfico de la Switch.");
        rows.push_back(gpu);

        Row mem;
        mem.label = T("Memory clock", "Reloj de la memoria");
        mem.get = [](const Settings& st) { return st.mem_hz; };
        mem.set = [](Settings& st, uint32_t v) { st.mem_hz = v; };
        mem.opts = {{0, docked ? T("Stock (1600 MHz)", "De serie (1600 MHz)") : T("Stock (1331.2 MHz)", "De serie (1331,2 MHz)"), ""},
                    {kClockAuto, T("Auto (stock)", "Auto (de serie)"), ""}, {1331200000, "1331.2 MHz", ""},
                    {1600000000, "1600 MHz", docked ? "" : above}};
        mem.help = T("1600 MHz is the docked memory clock; Nintendo uses it in handheld mode too.",
                     "1600 MHz es el reloj de memoria en el dock; Nintendo también lo usa en portátil.");
        rows.push_back(mem);

        Row rt;
        rt.label = T("Render thread", "Hilo de render");
        rt.get = [](const Settings& st) { return uint32_t(st.render_thread); };
        rt.set = [](Settings& st, uint32_t v) { st.render_thread = v != 0; };
        rt.opts = {{1, T("On", "Sí"), ""}, {0, T("Off", "No"), T("The game then waits for the graphics driver.", "El juego espera entonces al controlador gráfico.")}};
        rt.help = T("The GPU renderer's work on a CPU core of its own.", "El trabajo del renderizador en un núcleo de CPU propio.");
        rows.push_back(rt);
        return rows;
    }
    if (t == kOptions) {
        const uint32_t kCodes[] = {1, 5, 4, 3, 6};
        Row lang;
        lang.label = T("Language", "Idioma");
        lang.get = [](const Settings& s) { return s.language; };
        lang.set = [](Settings& s, uint32_t v) { s.language = v; };
        lang.opts = {{0, std::string("Auto (") + LanguageName(g_console_language) + ")", ""}};
        for (uint32_t code : kCodes) lang.opts.push_back({code, LanguageName(code), ""});
        lang.help = T("The game's menus and subtitles. Auto follows the console's language.",
                      "Los menús y subtítulos del juego. Auto sigue el idioma de la consola.");
        rows.push_back(lang);

        Row ml;
        ml.label = T("Menu language", "Idioma de los menús");
        ml.get = [](const Settings& s) { return s.menu_language; };
        ml.set = [](Settings& s, uint32_t v) { s.menu_language = v; };
        ml.opts = {{0, std::string("Auto (") + LanguageName(text::CodeOf(text::Auto())) + ")", ""}};
        for (uint32_t code : {1u, 5u, 4u, 3u, 6u, 7u}) ml.opts.push_back({code, LanguageName(code), ""});
        ml.help = T("This menu's and the debug menu's language. Auto: the game's language, or the console's.",
                    "El idioma de este menú y del menú de depuración. Auto: el del juego, o el de la consola.");
        rows.push_back(ml);

        Row voices;
        voices.label = T("Voices", "Voces");
        voices.remaster = true;
        voices.func = kFnOtherVoices;
        voices.get = [](const Settings& s) { return s.voices; };
        voices.set = [](Settings& s, uint32_t v) { s.voices = v; };
        voices.opts = {{0, "Auto", ""}};
        for (uint32_t code : kCodes) voices.opts.push_back({code, LanguageName(code), ""});
        voices.help = T("The language the characters speak. Auto: the menus' if your copy has those voices.",
                        "El idioma en que hablan los personajes. Auto: el de los menús si tu copia tiene esas voces.");
        rows.push_back(voices);

        Row rum;
        rum.label = T("Vibration", "Vibración");
        rum.get = [](const Settings& s) { return uint32_t(s.rumble); };
        rum.set = [](Settings& s, uint32_t v) { s.rumble = Rumble(v); };
        rum.opts = {{uint32_t(Rumble::Off), T("Off", "No"), ""}, {uint32_t(Rumble::Low), T("Low", "Baja"), ""},
                    {uint32_t(Rumble::Medium), T("Medium", "Media"), ""}, {uint32_t(Rumble::High), T("High", "Alta"), ""}};
        rum.help = T("The game's rumble on Joy-Con or a Pro Controller.", "La vibración del juego en los Joy-Con o un Pro Controller.");
        rows.push_back(rum);

        Row btn;
        btn.label = T("Buttons", "Botones");
        btn.get = [](const Settings& s) { return uint32_t(s.buttons); };
        btn.set = [](Settings& s, uint32_t v) { s.buttons = Buttons(v); };
        btn.opts = {{uint32_t(Buttons::Xbox), T("Xbox layout", "Distribución Xbox"), ""},
                    {uint32_t(Buttons::Switch), T("Switch layout", "Distribución Switch"), ""}};
        btn.help = T("Xbox layout: by position, so the game's A is the bottom button. Switch layout: by letter. The icons "
                     "always show the Switch's button. This menu too.",
                     "Distribución Xbox: por posición, así la A del juego es el botón de abajo. Switch: por letra. Los iconos "
                     "siempre muestran el botón de la Switch. Este menú también.");
        rows.push_back(btn);


        Row vol;
        vol.label = T("Sound volume", "Volumen");
        vol.get = [](const Settings& s) { return s.volume; };
        vol.set = [](Settings& s, uint32_t v) { s.volume = v; };
        for (uint32_t pct : {100u, 90u, 80u, 70u, 60u, 50u, 25u, 0u})
            vol.opts.push_back({pct, pct ? std::to_string(pct) + "%" : std::string(T("Off", "No")), ""});
        vol.help = T("The game's sound, music and voices.", "El sonido, la música y las voces del juego.");
        rows.push_back(vol);

        Row log;
        log.label = T("Start-up log", "Registro de inicio");
        log.get = [](const Settings& s) { return uint32_t(s.startup_log); };
        log.set = [](Settings& s, uint32_t v) { s.startup_log = v != 0; };
        log.opts = {{0, T("Off", "No"), ""}, {1, T("On", "Sí"), ""}};
        log.help = T("The newest lines of the log on screen while the game loads: for a photo when it doesn't start.",
                     "Las últimas líneas del registro en pantalla mientras carga el juego: para una foto si no arranca.");
        rows.push_back(log);

        Row restore;
        restore.type = Row::kAction;
        restore.label = T("Restore recommended settings", "Restaurar los ajustes recomendados");
        restore.value = confirm_restore ? T("Press again", "Pulsa otra vez") : "";
        restore.help = T("Every setting back to the recommended one: OpenGL, no overclock, 480p, 4:3 with black sides...",
                         "Todos los ajustes como se recomiendan: OpenGL, sin overclock, 480p, 4:3 con lados negros...");
        restore.act = [this] {
            if (!confirm_restore) {
                confirm_restore = true;
                return;
            }
            confirm_restore = false;
            Settings keep = CurrentSettings();
            CurrentSettings() = DefaultSettings();
            CurrentSettings().mode = keep.mode;
            CurrentSettings().game_file = keep.game_file;
            CurrentSettings().menu_language = keep.menu_language;
            CurrentSettings().state_slot = keep.state_slot;
            SaveSettings();
            flash = T("Recommended settings restored", "Ajustes recomendados restaurados");
        };
        rows.push_back(restore);
        return rows;
    }
    return rows;
}

Menu::Menu(const art::Art* art, std::vector<Copy> copies, std::vector<std::string> skipped, std::string version)
    : d_(new Impl) {
    d_->art = art;
    d_->fancy = art && art->Ready();
    d_->copies = std::move(copies);
    d_->skipped = std::move(skipped);
    d_->version = std::move(version);
    const Settings& s = CurrentSettings();
    d_->mode_sel = s.mode == GameMode::Original ? 0 : 1;
    d_->start_renderer = EffectiveRenderer(s);
    // the copy chosen last time, else the first the port can play
    d_->copy = 0;
    bool found = false;
    for (size_t i = 0; i < d_->copies.size(); i++)
        if (d_->copies[i].name == s.game_file && d_->copies[i].usable) {
            d_->copy = i;
            found = true;
        }
    if (!found)
        for (size_t i = 0; i < d_->copies.size(); i++)
            if (d_->copies[i].usable) {
                d_->copy = i;
                break;
            }
}

Menu::~Menu() = default;

bool Menu::Dirty() const { return d_->dirty; }
bool Menu::Done() const { return d_->done; }
GameMode Menu::Mode() const { return d_->mode; }
size_t Menu::CopyIndex() const { return d_->copy; }
bool Menu::RendererChanged() const { return EffectiveRenderer(CurrentSettings()) != d_->start_renderer; }

void Menu::Show(int page, int tab, int row) {
    d_->page = page;
    if (page == 0) d_->mode_sel = row;
    d_->tab = std::clamp(tab, 0, int(kTabs) - 1);
    d_->sel[d_->tab] = row;
    d_->ach_top = tab == kAchievements ? row : 0;
    d_->dirty = true;
}

void Menu::Impl::Start(GameMode m) {
    mode = m;
    done = true;
    CurrentSettings().mode = m;
    if (!copies.empty()) CurrentSettings().game_file = copies[copy].name;
    SaveSettings();
    LOGI("launcher: %s Mode with %s", m == GameMode::Original ? "Original" : "Remaster",
         copies.empty() ? "no copy" : copies[copy].name.c_str());
}

void Menu::Impl::Step(Row& r, int dir) {
    if (r.type != Row::kChoice || r.opts.empty()) return;
    if (r.Off()) {
        flash = T("Turned off on the Remaster page: turn it on there to change this.",
                  "Desactivado en la página Remaster: actívalo allí para cambiar esto.");
        return;
    }
    int n = int(r.opts.size()), i = r.Index();
    if (i < 0) i = dir > 0 ? -1 : n;
    int j = std::clamp(i + dir, 0, n - 1);
    if (j == i) return;
    r.set(CurrentSettings(), r.opts[size_t(j)].value);
    SaveSettings();
    LOGI("launcher: %s %s", r.label.c_str(), r.opts[size_t(j)].text.c_str());
}

void Menu::Impl::Activate(Row& r) {
    if (!r.enabled || !r.act) return;
    r.act();
}

void Menu::Impl::Key(uint32_t k) {
    flash.clear();
    if (page == 0) {
        if (k & (kUp | kDown)) mode_sel ^= 1;
        if (k & (kConfirm | kStart)) Start(mode_sel == 0 ? GameMode::Original : GameMode::Remaster);
        else if (k & kSettings) page = 1;
        return;
    }
    if (k & kBack) {
        page = 0;
        confirm_restore = false;
        return;
    }
    if (k & kStart) {
        Start(mode_sel == 0 ? GameMode::Original : GameMode::Remaster);
        return;
    }
    if (k & (kPrevTab | kNextTab)) {
        tab = (tab + (k & kNextTab ? 1 : kTabs - 1)) % kTabs;
        confirm_restore = false;
        return;
    }
    if (tab == kAchievements) {
        const int n = int(sm2::achievements::Total()), visible = 6;
        if (k & kUp) ach_top = std::max(0, ach_top - 1);
        if (k & kDown) ach_top = std::min(std::max(0, n - visible), ach_top + 1);
        if (k & kLeft) ach_top = std::max(0, ach_top - visible);
        if (k & kRight) ach_top = std::min(std::max(0, n - visible), ach_top + visible);
        return;
    }
    std::vector<Row> rows = Rows(tab);
    if (rows.empty()) return;
    int& s = sel[tab];
    s = std::clamp(s, 0, int(rows.size()) - 1);
    if (k & (kUp | kDown)) {
        confirm_restore = false;
        s = (s + (k & kDown ? 1 : int(rows.size()) - 1)) % int(rows.size());
        return;
    }
    Row& r = rows[size_t(s)];
    if (k & kLeft) Step(r, -1);
    if (k & kRight) Step(r, 1);
    if (k & kConfirm) {
        if (r.type == Row::kChoice) Step(r, 1);
        else Activate(r);
    }
}

void Menu::Input(uint32_t down) {
    if (!down || d_->done) return;
    d_->Key(down);
    d_->dirty = true;
}

void Menu::Tap(int x, int y) {
    if (d_->done) return;
    float gx = (x - kSideX) / kScale, gy = y / kScale;
    Impl& m = *d_;
    m.dirty = true;
    for (auto& [r, key] : m.hot)
        if (r.Has(gx, gy)) {
            m.Key(key);
            return;
        }
    if (m.page == 0) {
        for (int i = 0; i < 2; i++)
            if (m.mode_rects[i].Has(gx, gy)) {
                if (m.mode_sel == i) m.Start(i == 0 ? GameMode::Original : GameMode::Remaster);
                else m.mode_sel = i;
            }
        return;
    }
    if (m.tab == kAchievements) return;
    std::vector<Row> rows = m.Rows(m.tab);
    for (size_t i = 0; i < m.row_rects.size() && i < rows.size(); i++) {
        if (!m.row_rects[i].Has(gx, gy)) continue;
        if (m.sel[m.tab] != int(i)) {
            m.sel[m.tab] = int(i);
            m.confirm_restore = false;
            return;
        }
        Row& r = rows[i];
        if (r.type == Row::kChoice) m.Step(r, gx < m.value_rect.x0 + (m.value_rect.x1 - m.value_rect.x0) / 2 ? -1 : 1);
        else m.Activate(r);
        return;
    }
}

void Menu::Draw(Canvas& out) {
    if (d_->fancy)
        d_->DrawFancy(out);
    else
        d_->DrawPlain(out);
    d_->dirty = false;
}

// ---------------------------------------------------------------- with the game's art

void Menu::Impl::BuildBase(bool settings, std::vector<uint32_t>& out) {
    const int W = 1280, H = 720;
    art::BlurredCover(art->bkg_blue, W, H, 0.5f, out);
    std::vector<std::string> names;
    if (!settings) {
        names = {"loading_bkg_blue", "sl_box_small"};
        char b[32];
        for (int i = 1; i <= 14; i++) {
            std::snprintf(b, sizeof b, "sl_frame_%02d", i);
            names.push_back(b);
        }
        for (int i = 1; i <= 5; i++) names.push_back("bottom0" + std::to_string(i));
        for (int i = 1; i <= 6; i++) names.push_back("frame0" + std::to_string(i));
    } else {
        names = {"bkg_blue"};
        for (int i = 1; i <= 8; i++) {
            names.push_back("top0" + std::to_string(i));
            names.push_back("arrow0" + std::to_string(i));
            names.push_back("reticle0" + std::to_string(i));
        }
        for (int i = 1; i <= 5; i++) names.push_back("bottom0" + std::to_string(i));
        for (int i = 1; i <= 7; i++) names.push_back("frame0" + std::to_string(i));
        for (const char* n : {"line_bright_01", "line_dark_01", "line_bright_02", "line_dark_02"}) names.push_back(n);
    }
    // the 4:3 page drawn at twice its size and halved, for smooth edges; in bands, one a CPU core
    constexpr int kW = 1920, kH = 1440, kBands = 3;
    std::vector<uint32_t> big(size_t(kW) * kH, 0xFF000000u);
    auto band = [&](int i) {
        const int y0 = kH * i / kBands, y1 = kH * (i + 1) / kBands;
        art::Painter p(big.data() + size_t(y0) * kW, kW, y1 - y0, kScale * 2, 0, float(-y0));
        if (!settings) {
            p.DrawElements(art->frontend, names, [&](const std::string& n) -> const art::Image* {
                return n == "loading_bkg_blue" ? &art->bkg_blue : nullptr;
            });
            // the game's box is darker behind its options than its element alone
            p.Fill(81, 101, 559, 379, Argb(90, 12, 16, 28));
        } else {
            // the front end's picture where the game would be, under the pause menu's frame (below its logo)
            p.DrawImage(art->bkg_blue, 0, 0, 640, 480, 0xFFFFFFFFu, 0, 0.3f, 1, 1);
            p.DrawElements(art->pause, names,
                           [&](const std::string& n) -> const art::Image* { return n == "top04" ? &art->bar_fade : nullptr; });
        }
    };
    std::vector<std::thread> threads;
    for (int i = 1; i < kBands; i++) threads.emplace_back(band, i);
    band(0);
    for (std::thread& t : threads) t.join();
    art::Halve(big.data(), kW, kH, out.data() + 160, W);
}

void Menu::Prepare() {
    if (!d_->fancy) return;
    if (d_->base_title.empty()) d_->BuildBase(false, d_->base_title);
    if (d_->base_settings.empty()) d_->BuildBase(true, d_->base_settings);
}

void Menu::DrawLoading(Canvas& out) {
    Impl& m = *d_;
    if (!m.fancy) {
        out.Reset(0, 0, 0);
        return;
    }
    m.page = 0;
    m.mode_sel = m.mode == GameMode::Original ? 0 : 1;
    m.DrawFancy(out, true);
}

const art::Font& Menu::Impl::ButtonFont() {
    const int layout = int(CurrentSettings().buttons);
    if (buttons_for != layout && art) {
        const art::Font& game = art->buttons;
        buttons = game;
        if (game.tex.w == sm2::button_icons::kWidth && game.tex.h == sm2::button_icons::kHeight)
            sm2::button_icons::Make(layout, game.tex.px.data(), buttons.tex.px.data());
        buttons_for = layout;
    }
    return buttons;
}

float Menu::Impl::Prompts(art::Painter& p, const std::vector<std::pair<char, std::string>>& items, float y) {
    const art::Font& f = art->neue;
    const float icon = 0.62f, text = 0.85f, gap = 14;
    std::vector<std::string> words;
    float total = 0;
    for (auto& [g, w] : items) {
        words.push_back(Up(w, f));
        total += art::TextWidth(ButtonFont(), std::string(1, g), icon) + 4 + art::TextWidth(f, words.back(), text) +
                 (w.empty() ? 0 : gap);
    }
    total -= gap;
    float x = 320 - total / 2;
    for (size_t i = 0; i < items.size(); i++) {
        float x0 = x;
        // the bottom bar's middle is at y 425
        x += p.Text(ButtonFont(), x, y - 1, std::string(1, items[i].first), 0xFFFFFFFFu, icon) + 4;
        x += p.Text(f, x, y + 1, words[i], kDim, text) + (words[i].empty() ? 0 : gap);
        // a prompt is a button on the touch screen too
        uint32_t key = items[i].first == kGlyphA ? kConfirm : items[i].first == kGlyphB ? kBack
                       : items[i].first == kGlyphY ? kSettings : items[i].first == kGlyphShoulderR ? kNextTab
                       : items[i].first == kGlyphShoulderL ? kPrevTab : 0;
        if (key) hot.push_back({Rect{x0 - 4, y - 6, x - (words[i].empty() ? 0 : gap) + 4, y + 22}, key});
    }
    return x;
}

void Menu::Impl::DrawFancy(Canvas& out, bool loading) {
    std::vector<uint32_t>& base = page == 0 ? base_title : base_settings;
    if (base.empty()) BuildBase(page == 1, base);
    out.w = 1280;
    out.h = 720;
    out.px = base;
    art::Painter p(out.px.data(), 1280, 720, kScale, kSideX, 0);
    const art::Font &neue = art->neue, &serp = art->serpentine;
    hot.clear();
    row_rects.clear();

    if (page == 0) {
        // the front end's choice of swinging, for the two modes: the icon in its square, the yellow name, the words
        struct Box {
            const art::Image* icon;
            std::string name, desc;
        } boxes[2] = {
            {&art->so_normal, T("Original Mode", "Modo Original"),
             T("The game exactly as it was released on the Xbox: 480p and 4:3, none of the port's additions.",
               "El juego tal como salió en Xbox: 480p y 4:3, sin ninguna de las novedades del port.")},
            {art->upgrade.Empty() ? &art->so_normal : &art->upgrade, T("Remaster Mode", "Modo Remaster"),
             T("Photo mode, 54 achievements, the HUD button, 16:9, higher resolutions and filters.",
               "Modo foto, 54 logros, el botón del HUD, 16:9, más resolución y filtros.")},
        };
        for (int i = 0; i < 2; i++) {
            const float y = 112 + i * 110;  // where the game's two options are
            const bool on = mode_sel == i;
            p.DrawImage(*boxes[i].icon, 112, y, 208, y + 96, on ? 0xFFFFFFFFu : Argb(255, 150, 150, 150));
            if (on) p.DrawElement(art->frontend, "SO_icon_normal_hilite", nullptr, 0, y - 112);
            p.TextOutlined(serp, 222, y + 2, Up(boxes[i].name, serp), on ? kBright : kDull, kEdge, 1.0f);
            float ty = y + 34;
            for (const std::string& l : Wrap(Up(boxes[i].desc, neue), neue, 0.9f, 326)) {
                p.Text(neue, 222, ty, l, on ? kLight : kGrey, 0.9f);
                ty += 16;
            }
            mode_rects[i] = Rect{112, y, 552, y + 96};
        }
        if (loading) {
            // the game's own words for it, where the summary was
            std::string l = Up(T("Loading...", "Cargando..."), serp);
            p.TextOutlined(serp, 320 - art::TextWidth(serp, l) / 2, 336, l, kBright, kEdge);
            std::string v = Up("Spider-Man 2 (Xbox) " + std::string(T("for Switch ", "para Switch ")) + version + "  -  SantiBros", neue);
            p.Text(neue, 320 - art::TextWidth(neue, v, 0.65f) / 2, 452, v, Argb(255, 110, 118, 140), 0.65f);
            return;
        }
        // what the settings are now, and how to change them
        std::string sum = Up(Summary(), neue);
        float sw = art::TextWidth(neue, sum, 0.8f);
        p.Text(neue, 320 - sw / 2, 342, sum, kDim, 0.8f);
        std::string q = Up(T("Hold + and - to quit", "Mantén + y - para salir"), neue);
        p.Text(neue, 320 - art::TextWidth(neue, q, 0.7f) / 2, 358, q, Argb(255, 90, 94, 110), 0.7f);
        Prompts(p, {{kGlyphUpDown, T("Move", "Mover")}, {kGlyphA, T("Start", "Empezar")}, {kGlyphY, T("Settings", "Ajustes")}}, 418);
        std::string v = Up("Spider-Man 2 (Xbox) " + std::string(T("for Switch ", "para Switch ")) + version + "  -  SantiBros", neue);
        p.Text(neue, 320 - art::TextWidth(neue, v, 0.65f) / 2, 452, v, Argb(255, 110, 118, 140), 0.65f);
        return;
    }

    // the settings: the pause menu's tabs at the top, its heading, its list
    static const char* kTabEn[kTabs] = {"Game file", "Remaster", "Graphics", "Screen & HUD", "Performance", "Achievements", "Options"};
    static const char* kTabEs[kTabs] = {"Archivo", "Remaster", "Gráficos", "Pantalla y HUD", "Rendimiento", "Logros", "Opciones"};
    static const char* kHeadEn[kTabs] = {"Game file", "Remaster Mode", "Graphics", "Screen & HUD", "Performance", "Achievements", "Options"};
    static const char* kHeadEs[kTabs] = {"Archivo del juego", "Modo Remaster", "Gráficos", "Pantalla y HUD", "Rendimiento", "Logros", "Opciones"};
    auto tab_name = [&](int t) { return Up(T(kTabEn[t], kTabEs[t]), neue); };
    const int prev = (tab + kTabs - 1) % kTabs, next = (tab + 1) % kTabs;
    auto centred = [&](const art::Font& f, const std::string& s, float cx, float y, uint32_t c, float size) {
        float w = art::TextWidth(f, s, size);
        p.Text(f, cx - w / 2, y, s, c, size);
        return Rect{cx - w / 2 - 6, y - 4, cx + w / 2 + 6, y + 20};
    };
    auto fit = [&](const std::string& s, float width) { return std::min(1.0f, width / std::max(1.0f, art::TextWidth(neue, s))); };
    hot.push_back({centred(neue, tab_name(prev), 162, 46, kGrey, fit(tab_name(prev), 150)), kPrevTab});
    centred(neue, tab_name(tab), 320, 46, kWhite, fit(tab_name(tab), 104));
    hot.push_back({centred(neue, tab_name(next), 478, 46, kGrey, fit(tab_name(next), 150)), kNextTab});

    std::string head = Up(T(kHeadEn[tab], kHeadEs[tab]), serp);
    p.TextOutlined(serp, 320 - art::TextWidth(serp, head) / 2, 74, head, kWhite, kEdge);

    std::string sub;
    char buf[96];
    if (tab == kFiles) sub = T("Your copy of the game", "Tu copia del juego");
    else if (tab == kRemaster) sub = T("Each of its functions, on or off", "Cada una de sus funciones, sí o no");
    else if (tab == kGraphics) sub = T("API and picture", "API e imagen");
    else if (tab == kScreen) sub = T("Its shape, its sides and the HUD", "Su forma, sus lados y el HUD");
    else if (tab == kPerformance) sub = T("The Switch's clocks", "Los relojes de la Switch");
    else if (tab == kOptions) sub = T("Language, sound and controls", "Idioma, sonido y controles");
    else {
        std::snprintf(buf, sizeof buf, T("%u of %u unlocked", "%u de %u desbloqueados"), sm2::achievements::Unlocked(),
                      sm2::achievements::Total());
        sub = buf;
    }
    p.TextOutlined(serp, 82, 106, Up(sub, serp), kYellow, kEdge, 0.72f);

    const float list_y = 136, help_y = 338;
    std::vector<std::pair<char, std::string>> prompts = {{kGlyphShoulderL, ""}, {kGlyphShoulderR, T("Menus", "Menús")}};
    if (tab == kAchievements) {
        auto list = sm2::achievements::List();
        const int visible = 6;
        ach_top = std::clamp(ach_top, 0, std::max(0, int(list.size()) - visible));
        for (int i = 0; i < visible && ach_top + i < int(list.size()); i++) {
            const auto& e = list[size_t(ach_top + i)];
            const float y = list_y + i * 33;
            icons::DrawTile(out, int(kSideX + 78 * kScale), int((y + 3) * kScale), e.info->id, 2, e.unlocked,
                            e.info->game_award ? 0xFF2E10C8u : 0xFF40C8FFu);
            const int lang = Spanish() ? 1 : 0;
            p.Text(neue, 110, y + 2, Up(lang ? e.info->name[1] : text::Tr(e.info->name[0]), neue), e.unlocked ? kWhite : kGrey, 0.9f);
            std::string desc = Up(lang ? e.info->desc[1] : text::Tr(e.info->desc[0]), neue);
            while (desc.size() > 4 && art::TextWidth(neue, desc, 0.72f) > 330) desc = desc.substr(0, desc.size() - 4) + "...";
            p.Text(neue, 110, y + 17, desc, kDim, 0.72f);
            std::string status;
            if (e.unlocked) {
                char d[32] = "";
                std::time_t t = std::time_t(e.when);
                if (std::tm* tm = std::localtime(&t)) std::strftime(d, sizeof d, "%Y-%m-%d", tm);
                status = d;
            } else if (e.info->goal) {
                std::snprintf(buf, sizeof buf, "%u / %u", std::min(e.progress, e.info->goal), e.info->goal);
                status = buf;
            } else {
                status = T("Locked", "Bloqueado");
            }
            status = Up(status, neue);
            p.Text(neue, 558 - art::TextWidth(neue, status, 0.8f), y + 8, status, e.unlocked ? kGreen : kGrey, 0.8f);
            p.Fill(70, y + 31, 570, y + 32, Argb(50, 255, 255, 255));
        }
        // the game's arrows when there is more above or below
        if (ach_top > 0) ListArrow(p, list_y - 9, true);
        if (ach_top + visible < int(list.size())) ListArrow(p, list_y + visible * 33 - 1, false);
        std::string note = Up(T("Unlocked as you play in Remaster Mode; kept for every save on this console.",
                                "Se desbloquean al jugar en Modo Remaster; se guardan para todas las partidas de la consola."), neue);
        float hy = help_y + 10;
        for (const std::string& l : Wrap(note, neue, 0.8f, 476)) {
            p.Text(neue, 82, hy, l, kLight, 0.8f);
            hy += 15;
        }
        prompts.push_back({kGlyphUpDown, T("Scroll", "Desplazar")});
    } else {
        std::vector<Row> rows = Rows(tab);
        int& s = sel[tab];
        s = std::clamp(s, 0, std::max(0, int(rows.size()) - 1));
        const float rh = 21;
        // Screen & HUD: the rows at the left, the preview at the right
        const bool preview = tab == kScreen;
        const float row_r = preview ? 334 : 570, tsize = preview ? 0.82f : 0.95f;
        // as many rows as fit above the help; a longer list scrolls with the chosen row, the game's arrows saying so
        const int n = int(rows.size()), visible = 8;
        int& top = row_top[tab];
        top = std::clamp(top, std::max(0, s - visible + 1), std::min(s, std::max(0, n - visible)));
        row_rects.assign(rows.size(), Rect{});
        for (size_t i = size_t(top); i < rows.size() && int(i) < top + visible; i++) {
            const Row& r = rows[i];
            const float y = list_y + (int(i) - top) * rh;
            const bool on = int(i) == s;
            const bool locked = r.Off();  // its Remaster function turned off
            if (on) {
                // the pause menu's highlight: a light band with the bright line at its foot
                p.Fill(70, y - 2, row_r, y + rh - 3, Argb(46, 255, 255, 255));
                p.Fill(70, y + rh - 4, row_r, y + rh - 3, Argb(140, 255, 255, 255));
            }
            p.Fill(70, y + rh - 3, row_r, y + rh - 2, Argb(40, 255, 255, 255));
            row_rects[i] = Rect{70, y - 2, row_r, y + rh - 2};
            float x = 82;
            if (r.type == Row::kCopy || r.type == Row::kInfo) {
                // the pause menu's square: ticked for the copy chosen
                p.DrawElement(art->pause, "mi_goal_square_back_01", nullptr, 4, y + 1 - 238);
                p.DrawElement(art->pause, "mi_goal_square_01", nullptr, 4, y + 1 - 238);
                if (r.checked) p.DrawElement(art->pause, "mi_goal_X_01", nullptr, 4, y + 1 - 238);
                x = 104;
            }
            const uint32_t col = !r.enabled ? kGrey : on ? kYellow : kWhite;
            std::string label = Up(r.label, neue);
            float lsize = tsize;
            const float max_label = r.type == Row::kInfo ? 450 : preview ? 120 : 250;
            while (label.size() > 4 && art::TextWidth(neue, label, lsize) > max_label) label = label.substr(0, label.size() - 4) + "...";
            float lw = p.Text(neue, x, y, label, col, lsize);
            if (r.remaster && !preview)
                p.Text(neue, x + lw + 6, y + 3, Up(locked ? T("Turned off", "Desactivado") : T("Remaster", "Remaster"), neue),
                       Argb(255, 150, 120, 40), 0.65f);
            std::string value = r.type == Row::kChoice ? (r.Index() >= 0 ? r.opts[size_t(r.Index())].text : "?") : r.value;
            value = Up(value, neue);
            float vsize = tsize;
            // a long value made smaller to fit beside its label
            const float room = row_r - 24 - (x + lw + 14);
            if (art::TextWidth(neue, value, vsize) > room) vsize = std::max(0.6f, vsize * room / art::TextWidth(neue, value, vsize));
            float vw = art::TextWidth(neue, value, vsize);
            float vx = row_r - 24 - vw;
            p.Text(neue, vx, y + (tsize - vsize) * 8, value, !r.enabled || locked ? kGrey : on ? kWhite : kLight, vsize);
            if (on && r.type == Row::kChoice) {
                // the pause menu's arrows on either side of the value
                int idx = r.Index();
                const uint32_t off = Argb(255, 90, 90, 100);
                const uint32_t left = idx > 0 && !locked ? 0xFFFFFFFFu : off,
                               right = idx + 1 < int(r.opts.size()) && !locked ? 0xFFFFFFFFu : off;
                const float ax = vx - 12 - 249, bx = row_r - 19 - 380, ay = y + 4 - 51;
                p.DrawElement(art->pause, "arrow05", nullptr, ax, ay);
                p.DrawElement(art->pause, "arrow01", nullptr, ax, ay, left);
                p.DrawElement(art->pause, "arrow07", nullptr, bx, ay);
                p.DrawElement(art->pause, "arrow03", nullptr, bx, ay, right);
                value_rect = Rect{vx - 20, y - 2, row_r, y + rh - 2};
            }
        }
        if (top > 0) ListArrow(p, list_y - 9, true);
        if (top + visible < n) ListArrow(p, list_y + visible * rh - 1, false);
        if (preview && art->hud.w) {
            // the picture as these settings show it: the whole screen, or the HUD close up while its rows are chosen
            const bool hud_rows = !rows.empty() && (rows[size_t(s)].label == "HUD" || rows[size_t(s)].label == T("HUD style", "Estilo del HUD"));
            constexpr int kW = 336, kH = 189;
            const int ox = int(kSideX + 342 * kScale), oy = int(list_y * kScale);
            std::vector<uint32_t> pic(size_t(kW) * kH);
            DrawPreview(*art, WithFunctions(CurrentSettings()), hud_rows ? PreviewView::Hud : PreviewView::Screen, pic.data(), kW, kH);
            for (int yy = 0; yy < kH; yy++) std::copy_n(pic.data() + size_t(yy) * kW, kW, out.px.data() + size_t(oy + yy) * 1280 + ox);
            // a thin frame, the pause menu's grey
            p.Fill(341.3f, list_y - 0.7f, 342 + kW / kScale + 0.7f, list_y, Argb(160, 200, 205, 220));
            p.Fill(341.3f, list_y + kH / kScale, 342 + kW / kScale + 0.7f, list_y + kH / kScale + 0.7f, Argb(160, 200, 205, 220));
            p.Fill(341.3f, list_y, 342, list_y + kH / kScale, Argb(160, 200, 205, 220));
            p.Fill(342 + kW / kScale, list_y, 342 + kW / kScale + 0.7f, list_y + kH / kScale, Argb(160, 200, 205, 220));
            std::string cap = Up(hud_rows ? T("Preview: the HUD, close up", "Vista previa: el HUD, de cerca")
                                          : T("Preview: the whole screen", "Vista previa: la pantalla entera"), neue);
            p.Text(neue, 342 + (kW / kScale - art::TextWidth(neue, cap, 0.7f)) / 2, list_y + kH / kScale + 4, cap, kDim, 0.7f);
        }
        // the chosen row's words: its help, then what its choice does
        if (!rows.empty()) {
            const Row& r = rows[size_t(s)];
            std::string text = r.help;
            if (r.type == Row::kChoice && r.Index() >= 0 && !r.opts[size_t(r.Index())].note.empty())
                text += " " + r.opts[size_t(r.Index())].note;
            float hy = help_y;
            for (const std::string& l : Wrap(Up(text, neue), neue, 0.8f, 476)) {
                if (hy > help_y + 3 * 15) break;
                p.Text(neue, 82, hy, l, kLight, 0.8f);
                hy += 15;
            }
            const char* note = r.Off() ? T("Turned off on the Remaster page: as on the Xbox until you turn it on there.",
                                           "Desactivado en la página Remaster: como en Xbox hasta que lo actives allí.")
                               : tab == kRemaster ? T("Off, a function is as in Original Mode; the others stay as they are.",
                                                      "Desactivada, una función queda como en el Modo Original; las demás siguen igual.")
                               : r.remaster ? T("Remaster Mode only: Original Mode keeps the Xbox's own.",
                                                "Solo Modo Remaster: el Modo Original mantiene el de Xbox.")
                                            : nullptr;
            if (note) {
                float ny = std::max(hy, help_y + 45.0f);
                for (const std::string& l : Wrap(Up(note, neue), neue, 0.72f, 476)) {
                    p.Text(neue, 82, ny, l, Argb(255, 190, 160, 60), 0.72f);
                    ny += 12;
                }
            }
            if (r.type == Row::kChoice) prompts.push_back({kGlyphLeftRight, T("Change", "Cambiar")});
            else if (r.type != Row::kInfo) prompts.push_back({kGlyphA, r.type == Row::kCopy ? T("Choose", "Elegir") : T("Select", "Aceptar")});
        }
        if (!flash.empty()) {
            // under the list, or on the Screen & HUD page under the preview
            float fy = preview ? list_y + 189 / kScale + 18 : list_y + std::min(n, visible) * rh + 6;
            for (const std::string& l : Wrap(Up(flash, neue), neue, 0.85f, 476)) {
                p.Text(neue, 320 - art::TextWidth(neue, l, 0.85f) / 2, fy, l, kGreen, 0.85f);
                fy += 16;
            }
        }
    }
    prompts.push_back({kGlyphB, T("Back", "Volver")});
    Prompts(p, prompts, 418);
}

// ---------------------------------------------------------------- without it: the console's font

void Menu::Impl::DrawPlain(Canvas& out) {
    constexpr uint32_t kBack = 0xFF2A170Eu, kTitle = 0xFF2E10C8u, kText = 0xFFFFFFFFu, kGray = 0xFF9A9A9Au, kSel = 0xFF40C8FFu;
    out.Reset(1280, 720, kBack);
    hot.clear();
    row_rects.clear();
    auto text = [&](int x, int y, const std::string& s, uint32_t c, int scale = 1) { return out.Text(x, y, Cp437(s), c, scale); };
    text(64, 40, "Spider-Man 2 (Xbox) - " + version, kTitle, 2);
    if (page == 0) {
        const char* names[2] = {T("Original Mode", "Modo Original"), T("Remaster Mode", "Modo Remaster")};
        const char* descs[2] = {T("The game as it was released on the Xbox.", "El juego tal como salió en Xbox."),
                                T("Photo mode, achievements, the HUD button, 16:9 and more.", "Modo foto, logros, el botón del HUD, 16:9 y más.")};
        for (int i = 0; i < 2; i++) {
            int y = 180 + i * 120;
            if (mode_sel == i) out.Rect(56, y - 12, 1224, y + 76, 0xFF4A2A1Cu);
            text(80, y, names[i], mode_sel == i ? kSel : kText, 2);
            text(80, y + 44, descs[i], kGray);
            mode_rects[i] = Rect{(56 - kSideX) / kScale, (y - 12) / kScale, (1224 - kSideX) / kScale, (y + 76) / kScale};
        }
        text(80, 480, Summary(), kGray);
        text(80, 640, T("A: start   Y: settings   + and - held: quit", "A: empezar   Y: ajustes   + y - mantenidos: salir"), kGray);
        return;
    }
    static const char* kEn[kTabs] = {"Game file", "Remaster", "Graphics", "Screen & HUD", "Performance", "Achievements", "Options"};
    static const char* kEs[kTabs] = {"Archivo", "Remaster", "Gráficos", "Pantalla y HUD", "Rendimiento", "Logros", "Opciones"};
    int x = 64;
    for (int t = 0; t < kTabs; t++) x = text(x, 110, T(kEn[t], kEs[t]), t == tab ? kSel : kGray) + 24;
    if (tab == kAchievements) {
        auto list = sm2::achievements::List();
        for (int i = 0; i < 12 && ach_top + i < int(list.size()); i++) {
            const auto& e = list[size_t(ach_top + i)];
            text(64, 160 + i * 34, std::string(e.unlocked ? "[x] " : "[ ] ") + (Spanish() ? e.info->name[1] : text::Tr(e.info->name[0])), e.unlocked ? kText : kGray);
        }
    } else {
        std::vector<Row> rows = Rows(tab);
        int s = std::clamp(sel[tab], 0, std::max(0, int(rows.size()) - 1));
        for (size_t i = 0; i < rows.size(); i++) {
            const Row& r = rows[i];
            int y = 160 + int(i) * 34;
            if (int(i) == s) out.Rect(56, y - 8, 1224, y + 24, 0xFF4A2A1Cu);
            std::string value = r.type == Row::kChoice ? (r.Index() >= 0 ? r.opts[size_t(r.Index())].text : "?") : r.value;
            text(64, y, (r.checked ? "* " : "") + r.label + (r.remaster ? " (Remaster)" : ""), int(i) == s ? kSel : kText);
            text(760, y, value, kText);
            row_rects.push_back(Rect{(56 - kSideX) / kScale, (y - 8) / kScale, (1224 - kSideX) / kScale, (y + 24) / kScale});
        }
        value_rect = Rect{(760 - kSideX) / kScale, 0, (1224 - kSideX) / kScale, 0};
        if (!rows.empty()) {
            // the help in lines of 72 characters, at most three
            std::string h = rows[size_t(s)].help, line;
            int y = 560;
            for (size_t i = 0; i <= h.size() && y < 560 + 3 * 22; i++) {
                if (i == h.size() || (h[i] == ' ' && line.size() > 60)) {
                    text(64, y, line, kGray);
                    y += 22;
                    line.clear();
                } else {
                    line += h[i];
                }
            }
        }
    }
    text(64, 660, T("L/R: menus   Left/Right: change   B: back", "L/R: menús   Izq./Der.: cambiar   B: volver"), kGray);
}

}  // namespace sw::launcher
