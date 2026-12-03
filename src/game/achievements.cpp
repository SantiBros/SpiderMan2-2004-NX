// Achievements (achievements.h): the game's 40 awards, read from their script variables (gv_employee_of_the_month
// ... gv_game_master, 0 until the game gives the award: the Awards screen's own), and the port's own from the
// statistics the game keeps (gv_number_of_swings, gv_longest_combo, ...) and from photo mode.
#include "game/achievements.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <mutex>

#include "core/log.h"
#include "game/gamevars.h"
#include "kernel/kernel.h"

namespace sm2::achievements {

namespace {

// The game's awards in its Awards screen's order, with its own names (its English and Spanish text) and what each
// asks in a few words of the port's. Then the port's own.
const Info kList[] = {
    {"employee_of_the_month", {"Employee of the Month", "Empleado del mes"},
     {"Finish every pizza delivery.", "Termina todos los repartos de pizzas."}, 0, true, "gv_employee_of_the_month"},
    {"shutterbug", {"Shutterbug", "Fanático de la fotografía"},
     {"Finish every photo mission.", "Termina todas las misiones de fotos."}, 0, true, "gv_shutterbug"},
    {"knowledge_seeker", {"Knowledge Seeker", "Buscador de conocimiento"},
     {"Find every hint marker.", "Encuentra todos los marcadores de pistas."}, 0, true, "gv_knowledge_seeker"},
    {"silver_medalist", {"Silver Medalist", "Medalla de plata"},
     {"Beat every challenge.", "Supera todos los retos."}, 0, true, "gv_golden"},
    {"gold_medalist", {"Gold Medalist", "Medalla de oro"},
     {"Beat every challenge's mega time.", "Supera el megatiempo de todos los retos."}, 0, true, "gv_platinum"},
    {"drenched_explorer", {"Drenched Explorer", "Explorador empapado"},
     {"Collect every buoy token.", "Recoge todos los objetos de boyas."}, 0, true, "gv_drenched_explorer"},
    {"watchful_explorer", {"Watchful Explorer", "Explorador atento"},
     {"Collect every secret token.", "Recoge todos los objetos secretos."}, 0, true, "gv_watchful_explorer"},
    {"towering_explorer", {"Towering Explorer", "Explorador elevado"},
     {"Collect every skyscraper token.", "Recoge todos los objetos de rascacielos."}, 0, true, "gv_towering_explorer"},
    {"vigilant_explorer", {"Vigilant Explorer", "Explorador vigilante"},
     {"Collect every hideout token.", "Recoge todos los objetos de guaridas."}, 0, true, "gv_vigilant_explorer"},
    {"master_explorer", {"Master Explorer", "Maestro explorador"},
     {"Collect every exploration token.", "Recoge todos los objetos de exploración."}, 0, true, "gv_master_explorer"},
    {"friend_to_children", {"Friend to Children", "Amigo de los niños"},
     {"Return 25 balloons.", "Devuelve 25 globos."}, 0, true, "gv_friend_to_children"},
    {"peace_maker", {"Peace Maker", "Pacificador"},
     {"Stop 25 gang wars.", "Detén 25 peleas de bandas."}, 0, true, "gv_peace_maker"},
    {"bane_of_petty_thieves", {"Bane of Petty Thieves", "Maldición de ladronzuelos"},
     {"Stop 25 purse snatchings.", "Impide 25 robos de bolsos."}, 0, true, "gv_bane_of_petty_thieves"},
    {"thug_mugger", {"Thug Mugger", "Terror de los atracadores"},
     {"Stop 25 muggings.", "Impide 25 atracos."}, 0, true, "gv_thug_mugger"},
    {"watch_dog", {"Watch Dog", "Perro guardián"},
     {"Foil 25 break-ins.", "Impide 25 robos con escalo."}, 0, true, "gv_watch_dog"},
    {"anger_manager", {"Anger Manager", "Tranquilizador"},
     {"End 25 road rages.", "Detén 25 persecuciones."}, 0, true, "gv_anger_manager"},
    {"stick_up_artist", {"Stick Up Artist", "Artista del palo"},
     {"Foil 25 robberies.", "Impide 25 robos."}, 0, true, "gv_stick_up_artist"},
    {"party_crasher", {"Party Crasher", "Aguafiestas"},
     {"Stop 25 battles royal.", "Detén 25 tiroteos."}, 0, true, "gv_party_crasher"},
    {"lifter_of_spirits", {"Lifter of Spirits", "Levantador de ánimos"},
     {"Rescue 25 hanging citizens.", "Rescata a 25 ciudadanos colgando."}, 0, true, "gv_lifter_of_spirits"},
    {"sucker", {"Sucker", "Cándido"},
     {"Beat 25 ambushes.", "Supera 25 emboscadas."}, 0, true, "gv_sucker"},
    {"automobile_avenger", {"Automobile Avenger", "Vengador de automóviles"},
     {"Stop 25 carjackings.", "Impide 25 robos de coches."}, 0, true, "gv_automobile_avenger"},
    {"life_preserver", {"Life Preserver", "Salvavidas"},
     {"Rescue 25 sinking boats.", "Resuelve 25 naufragios."}, 0, true, "gv_life_preserver"},
    {"human_ambulance", {"Human Ambulance", "Ambulancia humana"},
     {"Get 25 people to the hospital.", "Resuelve 25 emergencias médicas."}, 0, true, "gv_human_ambulance"},
    {"honorary_deputy", {"Honorary Deputy", "Asistente honorífico"},
     {"Help the police 25 times.", "Ayuda a la policía 25 veces."}, 0, true, "gv_honorary_deputy"},
    {"crime_stopper", {"Crime Stopper", "Anticrimen"},
     {"Stop 250 petty crimes.", "Impide 250 delitos menores."}, 0, true, "gv_crime_stopper"},
    {"good_samaritan", {"Good Samaritan", "Buen samaritano"},
     {"Help 250 citizens in distress.", "Ayuda a 250 ciudadanos en apuros."}, 0, true, "gv_good_samaritan"},
    {"champ", {"Champ", "Campeón"},
     {"Defeat 200 enemies.", "Derrota a 200 enemigos."}, 200, true, "gv_champ", "gv_number_of_enemies_defeated"},
    {"mega_champ", {"Mega Champ", "Megacampeón"},
     {"Defeat 500 enemies.", "Derrota a 500 enemigos."}, 500, true, "gv_mega_champ", "gv_number_of_enemies_defeated"},
    {"shock_absorber", {"Shock Absorber", "Absorbedor de shocks"},
     {"Defeat Shocker.", "Derrota a Shocker."}, 0, true, "gv_shock_absorber"},
    {"alien_buster", {"Alien Buster", "Exterminador de alienígenas"},
     {"Defeat Mysterio.", "Derrota a Misterio."}, 0, true, "gv_alien_buster"},
    {"big_game_hunter", {"Big Game Hunter", "Cazador mayor"},
     {"Defeat Rhino.", "Derrota a Rino."}, 0, true, "gv_big_game_hunter"},
    {"tentacle_wrangler", {"Tentacle Wrangler", "Domador de tentáculos"},
     {"Defeat Doc Ock.", "Derrota a Doc Ock."}, 0, true, "gv_tentacle_wrangler"},
    {"speed_freak", {"Speed Freak", "Fanático de la velocidad"},
     {"Reach the top swing speed.", "Alcanza la velocidad de balanceo máxima."}, 0, true, "gv_speed_freak"},
    {"hardcore_gamer", {"Hardcore Gamer", "Jugador empedernido"},
     {"Beat every arcade game.", "Supera todos los juegos recreativos."}, 0, true, "gv_hardcore_gamer"},
    {"hero_in_training", {"Hero in Training", "Héroe entrenándose"},
     {"Earn 15,000 hero points.", "Acumula 15.000 puntos de héroe."}, 15000, true, "gv_wimpy_hero",
     "gv_total_hero_points_gained"},
    {"hero", {"Hero", "Héroe"},
     {"Earn 45,000 hero points.", "Acumula 45.000 puntos de héroe."}, 45000, true, "gv_hero", "gv_total_hero_points_gained"},
    {"super_hero", {"Super Hero", "Superhéroe"},
     {"Earn 100,000 hero points.", "Acumula 100.000 puntos de héroe."}, 100000, true, "gv_super_hero",
     "gv_total_hero_points_gained"},
    {"mega_hero", {"Mega Hero", "Megahéroe"},
     {"Earn 200,000 hero points.", "Acumula 200.000 puntos de héroe."}, 200000, true, "gv_mega_hero",
     "gv_total_hero_points_gained"},
    {"game_master", {"Game Master", "Maestro del juego"},
     {"Complete everything in the game.", "Completa todo el juego."}, 0, true, "gv_game_master"},
    {"lover_not_a_fighter", {"Lover Not a Fighter", "Amante, no luchador"},
     {"Finish every Mary Jane mission.", "Termina todas las misiones de Mary Jane."}, 0, true, "gv_lover_not_a_fighter"},

    // the port's own
    {"web_slinger", {"Web Slinger", "Lanzarredes"},
     {"Swing on a web 1,000 times.", "Balancéate con la telaraña 1.000 veces."}, 1000, false, nullptr,
     "gv_number_of_swings"},
    {"spring_loaded", {"Spring Loaded", "Con muelles"},
     {"Jump 1,000 times.", "Salta 1.000 veces."}, 1000, false, nullptr, "gv_number_of_jumps"},
    {"chain_reaction", {"Chain Reaction", "Reacción en cadena"},
     {"Land a 20-hit combo.", "Encadena un combo de 20 golpes."}, 20, false, nullptr, "gv_longest_combo"},
    {"street_decorator", {"Street Decorator", "Decorador urbano"},
     {"Hang 10 knocked-out enemies from lampposts.", "Cuelga a 10 enemigos inconscientes de las farolas."}, 10, false,
     nullptr, "gv_number_of_enemies_hung_from_lightpole"},
    {"hitchhiker", {"Hitchhiker", "Autoestopista"},
     {"Swing from a helicopter.", "Balancéate colgado de un helicóptero."}, 1, false, nullptr,
     "gv_number_of_helicopters_swung_from"},
    {"untouchable", {"Untouchable", "Intocable"},
     {"Dodge 100 bullets.", "Esquiva 100 balas."}, 100, false, nullptr, "gv_total_bullets_dodged"},
    {"making_a_splash", {"Making a Splash", "Chapuzón"},
     {"Fall into the water 10 times.", "Cae al agua 10 veces."}, 10, false, nullptr, "gv_times_fallen_in_water"},
    {"excuse_me", {"Excuse Me!", "¡Perdone!"},
     {"Bump into 100 pedestrians.", "Choca con 100 peatones."}, 100, false, nullptr, "gv_number_of_peds_jostled"},
    {"fast_delivery", {"Fast Delivery", "Entrega rápida"},
     {"Deliver 10 pizzas.", "Entrega 10 pizzas."}, 10, false, nullptr, "gv_pizzas_delivered"},
    {"unstoppable", {"Unstoppable", "Imparable"},
     {"Defeat 1,000 enemies.", "Derrota a 1.000 enemigos."}, 1000, false, nullptr, "gv_number_of_enemies_defeated"},
    {"halfway_there", {"Halfway There", "A medio camino"},
     {"Reach 50% complete.", "Llega al 50% completado."}, 50, false, nullptr, "gv_percent_total_complete"},
    {"every_last_corner", {"Every Last Corner", "Hasta el último rincón"},
     {"Reach 100% complete.", "Llega al 100% completado."}, 100, false, nullptr, "gv_percent_total_complete"},
    {"say_cheese", {"Say Cheese", "Patata"},
     {"Open photo mode.", "Abre el modo foto."}, 0, false},
    {"art_director", {"Art Director", "Director artístico"},
     {"Try every photo mode filter.", "Prueba todos los filtros del modo foto."}, 6, false},
};
constexpr uint32_t kCount = sizeof kList / sizeof kList[0];
constexpr uint32_t kSayCheese = kCount - 2, kArtDirector = kCount - 1;
// more than this many unlocked by one reading: a save that has them was loaded, one notice for them all
constexpr uint32_t kBulk = 3;

std::mutex g_lock;
Entry g_entries[kCount];
std::string g_path;
bool g_loaded = false;
std::vector<Notice> g_new;
uint32_t g_filters = 0;  // photo mode's filters used, a bit each (kept in art_director's progress)
std::chrono::steady_clock::time_point g_next{};

int64_t Now() { return int64_t(std::time(nullptr)); }

int Find(const char* id, size_t len) {
    for (uint32_t i = 0; i < kCount; i++)
        if (std::strlen(kList[i].id) == len && std::memcmp(kList[i].id, id, len) == 0) return int(i);
    return -1;
}

// lock held
void Save() {
    if (g_path.empty()) return;
    std::string tmp = g_path + ".tmp";
    FILE* f = std::fopen(tmp.c_str(), "w");
    if (!f) {
        LOGW("achievements: cannot write %s", tmp.c_str());
        return;
    }
    std::fprintf(f, "# Spider-Man 2 achievements: name, when it was unlocked (seconds since 1970, 0 not yet), progress\n");
    for (uint32_t i = 0; i < kCount; i++)
        std::fprintf(f, "%s %lld %u\n", kList[i].id, (long long)(g_entries[i].unlocked ? g_entries[i].when : 0),
                     g_entries[i].progress);
    std::fclose(f);
    std::remove(g_path.c_str());
    if (std::rename(tmp.c_str(), g_path.c_str()) != 0) LOGW("achievements: cannot replace %s", g_path.c_str());
}

// lock held
void Unlock(uint32_t i, std::vector<uint32_t>& now) {
    if (g_entries[i].unlocked) return;
    g_entries[i].unlocked = true;
    g_entries[i].when = Now();
    if (kList[i].goal) g_entries[i].progress = kList[i].goal;
    now.push_back(i);
}

// lock held: the notices for what one reading unlocked
void Announce(const std::vector<uint32_t>& now) {
    if (now.empty()) return;
    for (uint32_t i : now) LOGI("achievements: unlocked %s", kList[i].id);
    if (now.size() > kBulk) {
        g_new.push_back({nullptr, uint32_t(now.size())});
    } else {
        for (uint32_t i : now) g_new.push_back({&kList[i], 0});
    }
    Save();
}

void LoadLocked(const std::string& path) {
    g_path = path;
    g_loaded = true;
    for (uint32_t i = 0; i < kCount; i++) g_entries[i] = {&kList[i]};
    FILE* f = std::fopen(path.c_str(), "r");
    if (!f) return;
    char line[256];
    uint32_t n = 0;
    while (std::fgets(line, sizeof line, f)) {
        if (line[0] == '#') continue;
        const char* sp = std::strchr(line, ' ');
        if (!sp) continue;
        int i = Find(line, size_t(sp - line));
        if (i < 0) continue;
        long long when = 0;
        unsigned progress = 0;
        if (std::sscanf(sp + 1, "%lld %u", &when, &progress) < 1) continue;
        Entry& e = g_entries[i];
        e.unlocked = when != 0;
        e.when = when;
        e.progress = progress;
        n += e.unlocked;
    }
    std::fclose(f);
    g_filters = g_entries[kArtDirector].progress >= 6 ? 0x7E : 0;
    LOGI("achievements: %u of %u unlocked, from %s", n, kCount, path.c_str());
}

uint32_t Bits(uint32_t v) {
    uint32_t n = 0;
    for (; v; v &= v - 1) n++;
    return n;
}

}  // namespace

void Load(const std::string& path) {
    std::lock_guard<std::mutex> lock(g_lock);
    LoadLocked(path);
}

void Tick() {
    auto now = std::chrono::steady_clock::now();
    if (now < g_next) return;
    g_next = now + std::chrono::seconds(1);
    std::lock_guard<std::mutex> lock(g_lock);
    if (!g_loaded) LoadLocked("achievements.txt");
    std::vector<uint32_t> unlocked;
    bool changed = false;
    for (uint32_t i = 0; i < kCount; i++) {
        const Info& a = kList[i];
        Entry& e = g_entries[i];
        float v = 0;
        if (a.count && gv::Get(a.count, v) && std::isfinite(v) && v >= 0) {
            uint32_t p = v >= float(a.goal) ? a.goal : uint32_t(v);
            if (!e.unlocked && p != e.progress) e.progress = p, changed = true;
            if (!a.game_award && a.goal && v >= float(a.goal)) Unlock(i, unlocked);
        }
        if (a.flag && gv::Get(a.flag, v) && v != 0) Unlock(i, unlocked);
    }
    Announce(unlocked);
    // progress alone is written now and then (the file is small)
    static auto next_save = now;
    if (changed && unlocked.empty() && now >= next_save) {
        next_save = now + std::chrono::seconds(60);
        Save();
    }
}

void PhotoUsed(int filter) {
    std::lock_guard<std::mutex> lock(g_lock);
    if (!g_loaded) LoadLocked("achievements.txt");
    std::vector<uint32_t> unlocked;
    Unlock(kSayCheese, unlocked);
    if (filter >= 1 && filter <= 6) {
        g_filters |= 1u << filter;
        Entry& e = g_entries[kArtDirector];
        if (!e.unlocked) e.progress = Bits(g_filters);
        if (Bits(g_filters) >= 6) Unlock(kArtDirector, unlocked);
    }
    Announce(unlocked);
}

std::vector<Entry> List() {
    std::lock_guard<std::mutex> lock(g_lock);
    if (!g_loaded)
        for (uint32_t i = 0; i < kCount; i++) g_entries[i].info = &kList[i];
    return std::vector<Entry>(g_entries, g_entries + kCount);
}

uint32_t Unlocked() {
    std::lock_guard<std::mutex> lock(g_lock);
    uint32_t n = 0;
    for (const Entry& e : g_entries) n += e.unlocked;
    return n;
}

uint32_t Total() { return kCount; }

std::vector<Notice> TakeNew() {
    std::lock_guard<std::mutex> lock(g_lock);
    std::vector<Notice> out;
    out.swap(g_new);
    return out;
}

int Language() { return kernel::g_language == 5 ? 1 : 0; }
const char* Name(const Info& info) { return info.name[Language()]; }
const char* Desc(const Info& info) { return info.desc[Language()]; }

}  // namespace sm2::achievements
