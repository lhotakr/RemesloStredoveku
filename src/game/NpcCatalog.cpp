#include "NpcCatalog.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <limits>
#include <set>
#include <stdexcept>

namespace npccatalog
{
namespace fs = std::filesystem;
using json = nlohmann::json;
namespace
{
void Require(bool condition, const std::string& error) { if (!condition) throw std::runtime_error(error); }
void String(const json& value, const char* key)
{
    Require(!value.contains(key) || value[key].is_string(), std::string("Textové pole: ") + key);
}
void Number(const json& obj, const char* key, double lo, double hi, bool integer = false)
{
    if (!obj.contains(key)) return;
    const auto& v = obj[key];
    Require(v.is_number() && (!integer || v.is_number_integer()), std::string("Číselné pole: ") + key);
    const double n = v.get<double>();
    Require(std::isfinite(n) && n >= lo && n <= hi, std::string("Hodnota mimo rozsah: ") + key);
}
void Strings(const json& list, const std::string& context)
{
    Require(list.is_array(), "Očekáváno pole: " + context);
    for (const auto& v : list) Require(v.is_string() && !v.get<std::string>().empty(), "Neplatná položka: " + context);
}
void Unique(const json& list, const char* key)
{
    Require(list.is_array(), std::string("Očekáváno pole: ") + key);
    std::set<std::string> ids;
    for (const auto& entry : list)
    {
        Require(entry.is_object() && entry.contains(key) && entry[key].is_string(), std::string("Chybí ID: ") + key);
        const auto id = entry[key].get<std::string>();
        Require(id.find_first_not_of(" \t\r\n") != std::string::npos && ids.insert(id).second, "Prázdné nebo duplicitní ID: " + id);
    }
}
void ValidateActor(const json& actor, bool player)
{
    Require(actor.is_object(), "Neplatná definice postavy.");
    for (const char* key : {"npc_id", "type_id", "script_id", "character_id", "greeting"}) String(actor, key);
    Require(actor.contains("npc_id") && !actor["npc_id"].get<std::string>().empty(), "Chybí NPC ID.");
    Require(player == (actor["npc_id"] == "player"), "ID player je vyhrazeno hlavní postavě.");
    if (actor.contains("identity"))
    {
        const auto& id = actor["identity"];
        Require(id.is_object(), "Identita musí být objekt.");
        for (const char* key : {"name", "surname", "gender", "profession", "social_status", "authority_level", "temperament"}) String(id, key);
        Number(id, "age", 0, 130, true);
    }
    for (const char* key : {"household", "schedule_profile", "relationships", "reputation_sensitivity", "language_profile",
                           "access_profile", "personality", "initial_state", "relationship_states"})
        Require(!actor.contains(key) || actor[key].is_object(), std::string("Očekáván objekt: ") + key);
    for (const char* key : {"system_roles", "dialogue_hooks", "quest_hooks"})
        if (actor.contains(key)) Strings(actor[key], key);
    if (actor.contains("household"))
        for (const char* key : {"household_id", "role_in_household"}) String(actor["household"], key);
    if (actor.contains("schedule_profile"))
        for (const auto& entries : actor["schedule_profile"])
        {
            Require(entries.is_object(), "Fáze rozvrhu musí být objekt.");
            for (const auto& zone : entries) Require(zone.is_string(), "Zóna rozvrhu musí být text.");
        }
    if (actor.contains("relationships"))
        for (const auto& list : actor["relationships"]) Strings(list, "relationships");
    if (actor.contains("personality"))
        for (auto it = actor["personality"].begin(); it != actor["personality"].end(); ++it) Number(actor["personality"], it.key().c_str(), 0, 100);
    if (actor.contains("reputation_sensitivity"))
        for (auto it = actor["reputation_sensitivity"].begin(); it != actor["reputation_sensitivity"].end(); ++it)
            Number(actor["reputation_sensitivity"], it.key().c_str(), 0, 1);
    if (actor.contains("language_profile"))
    {
        for (const char* key : {"primary_language", "secondary_language", "learned_language", "speech_style"}) String(actor["language_profile"], key);
        Number(actor["language_profile"], "error_tolerance", 0, 1);
    }
    if (actor.contains("access_profile"))
    {
        for (const char* key : {"allows_public_talk", "allows_yard_talk", "allows_house_talk", "requires_trust_for_house"})
            Require(!actor["access_profile"].contains(key) || actor["access_profile"][key].is_boolean(), std::string("Logické pole: ") + key);
        Number(actor["access_profile"], "min_trust_for_house", -100, 100);
    }
    if (actor.contains("initial_state"))
    {
        const auto& state = actor["initial_state"];
        for (const char* key : {"hp", "mood", "stamina", "nutrition", "hydration", "fatigue", "morale", "hygiene", "stress", "wetness", "pain", "disease_load", "body_temperature"})
            Number(state, key, 0, 100);
        Number(state, "facing", 0, 3, true);
        for (const char* key : {"move_speed", "awareness_radius", "greeting_radius", "dialog_radius"}) Number(state, key, 0, 10000);
        for (const char* key : {"can_move", "can_talk", "poisoned", "injured", "fracture", "bleeding", "treated_wound"})
            Require(!state.contains(key) || state[key].is_boolean(), std::string("Logické pole: ") + key);
    }
    if (actor.contains("relationship_states"))
        for (auto it = actor["relationship_states"].begin(); it != actor["relationship_states"].end(); ++it)
        {
            Require(it.key() != actor["npc_id"].get<std::string>() && !it.key().empty(), "Vztah musí směřovat na jinou postavu.");
            Require(it.value().is_object(), "Stav vztahu musí být objekt.");
            for (const char* key : {"trust", "respect", "affection"}) Number(it.value(), key, -100, 100);
            for (const char* key : {"fear", "anger"}) Number(it.value(), key, 0, 100);
            String(it.value(), "status");
        }
}
}

json DefaultActor(bool player)
{
    return {{"npc_id", player ? "player" : "new_npc"}, {"type_id", player ? "" : "farmer"},
        {"script_id", ""}, {"character_id", player ? "patrik" : "Character_2_char_01"},
        {"identity", {{"name", player ? "Karel" : "Nová postava"}, {"surname", player ? "Fischer" : ""},
            {"age", 25}, {"gender", "male"}, {"profession", ""}, {"social_status", ""}, {"authority_level", ""}, {"temperament", ""}}},
        {"household", {{"household_id", ""}, {"role_in_household", ""}}}, {"system_roles", json::array()},
        {"relationships", json::object()}, {"relationship_states", json::object()}, {"personality", json::object()},
        {"initial_state", json::object()}, {"schedule_profile", json::object()}, {"reputation_sensitivity", json::object()},
        {"language_profile", {{"primary_language", "medieval_czech"}, {"secondary_language", ""}, {"learned_language", ""},
            {"speech_style", ""}, {"error_tolerance", 0.5}}},
        {"access_profile", {{"allows_public_talk", true}, {"allows_yard_talk", true}, {"allows_house_talk", false},
            {"requires_trust_for_house", true}, {"min_trust_for_house", 20}}},
        {"dialogue_hooks", json::array()}, {"quest_hooks", json::array()}};
}

bool Catalog::load(const fs::path& root, std::string& error)
{
    try
    {
        Catalog next;
        next.m_root = root;
        next.definitions = editordata::Load(root / "data/npcs/NpcDefinitions.json", {{"npcs", json::array()}});
        next.types = editordata::Load(root / "data/npcs/NpcTypes.json", {{"types", json::array()}});
        next.schedules = editordata::Load(root / "data/npcs/schedules.json", {{"schedules", json::array()}});
        Require(next.definitions.existed && next.types.existed, "Chybí katalog NPC nebo typů NPC.");
        if (!next.definitions.data.contains("player"))
        {
            next.definitions.data["player"] = DefaultActor(true);
            next.definitions.saved = next.definitions.data;
        }
        std::vector<fs::path> paths;
        if (fs::exists(root / "assets/characters"))
            for (const auto& entry : fs::directory_iterator(root / "assets/characters"))
                if (entry.is_regular_file() && entry.path().extension() == ".json") paths.push_back(entry.path());
        std::sort(paths.begin(), paths.end());
        for (const auto& path : paths) next.sheets.push_back(editordata::Load(path, json::object()));
        paths.clear();
        if (fs::exists(root / "data/maps"))
            for (const auto& entry : fs::directory_iterator(root / "data/maps"))
                if (entry.is_regular_file() && entry.path().filename().string().ends_with(".npcs.json")) paths.push_back(entry.path());
        std::sort(paths.begin(), paths.end());
        for (const auto& path : paths) next.maps.push_back(editordata::Load(path, json::object()));
        if (!next.validate(error)) return false;
        *this = std::move(next);
        error.clear();
        return true;
    }
    catch (const std::exception& ex) { error = ex.what(); return false; }
}

std::vector<editordata::Document*> Catalog::documents()
{
    std::vector<editordata::Document*> docs{&definitions, &types, &schedules};
    for (auto& doc : sheets) docs.push_back(&doc);
    for (auto& doc : maps) docs.push_back(&doc);
    return docs;
}
bool Catalog::dirty() const
{
    if (definitions.dirty() || types.dirty() || schedules.dirty()) return true;
    for (const auto& docs : {&sheets, &maps}) for (const auto& doc : *docs) if (doc.dirty()) return true;
    return false;
}
bool Catalog::save(std::string& error)
{
    return validate(error) && editordata::Save(documents(), error);
}
json& Catalog::actor(int index) { return index == -1 ? definitions.data["player"] : definitions.data["npcs"].at(index); }
const json& Catalog::actor(int index) const { return index == -1 ? definitions.data.at("player") : definitions.data.at("npcs").at(index); }
std::vector<std::string> Catalog::actorIds() const
{
    std::vector<std::string> ids{"player"};
    for (const auto& npc : definitions.data.at("npcs")) ids.push_back(npc.at("npc_id").get<std::string>());
    return ids;
}
std::vector<std::string> Catalog::characterIds() const
{
    std::vector<std::string> ids;
    for (const auto& doc : sheets) for (const auto& ch : doc.data.at("characters")) ids.push_back(ch.at("id").get<std::string>());
    std::sort(ids.begin(), ids.end());
    return ids;
}
json* Catalog::character(const std::string& id)
{
    for (auto& doc : sheets) for (auto& ch : doc.data["characters"]) if (ch.at("id").get<std::string>() == id) return &ch;
    return nullptr;
}
const json* Catalog::character(const std::string& id) const
{
    for (const auto& doc : sheets) for (const auto& ch : doc.data.at("characters")) if (ch.at("id").get<std::string>() == id) return &ch;
    return nullptr;
}
int Catalog::addActor(int prototype)
{
    json npc = prototype == -2 ? DefaultActor() : actor(prototype);
    std::string base = prototype == -2 ? "new_npc" : npc.at("npc_id").get<std::string>() + "_copy";
    const auto used = actorIds();
    std::string id = base;
    for (int n = 2; std::find(used.begin(), used.end(), id) != used.end(); ++n) id = base + "_" + std::to_string(n);
    npc["npc_id"] = id;
    if (npc.value("type_id", "").empty()) npc["type_id"] = "farmer";
    definitions.data["npcs"].push_back(std::move(npc));
    return static_cast<int>(definitions.data["npcs"].size()) - 1;
}
bool Catalog::renameActor(int index, const std::string& id, std::string& error)
{
    const auto oldId = actor(index).at("npc_id").get<std::string>();
    if (id == oldId) return true;
    const auto ids = actorIds();
    if (index < 0 || id.find_first_not_of(" \t\r\n") == std::string::npos || std::find(ids.begin(), ids.end(), id) != ids.end())
    { error = "Neplatné nebo obsazené ID postavy."; return false; }
    actor(index)["npc_id"] = id;
    for (int i = -1; i < static_cast<int>(definitions.data["npcs"].size()); ++i)
    {
        auto& npc = actor(i);
        if (npc.contains("relationships"))
            for (auto& list : npc["relationships"]) for (auto& target : list) if (target == oldId.c_str()) target = id;
        if (npc.contains("relationship_states") && npc["relationship_states"].contains(oldId))
        {
            auto state = npc["relationship_states"][oldId];
            npc["relationship_states"].erase(oldId);
            npc["relationship_states"][id] = std::move(state);
        }
    }
    for (auto& map : maps) for (auto& spawn : map.data["npcs"])
        if (spawn.value("npc_id", "") == oldId) spawn["npc_id"] = id;
    // schedules.npc_id names the map occurrence, whose ID is unchanged here.
    error.clear();
    return true;
}
std::string Catalog::cloneCharacter(const std::string& id)
{
    const auto* source = character(id);
    if (!source) return {};
    json copy = *source;
    std::string next = id + "_copy";
    for (int n = 2; character(next); ++n) next = id + "_copy_" + std::to_string(n);
    copy["id"] = next;
    copy["name"] = copy.value("name", id) + " (kopie)";
    for (auto& doc : sheets)
        for (const auto& ch : doc.data["characters"])
            if (ch.at("id").get<std::string>() == id) { doc.data["characters"].push_back(std::move(copy)); return next; }
    return {};
}
std::pair<int, int> Catalog::sheetSize(const std::string& sheet) const
{
    std::ifstream in(m_root / "assets/characters" / sheet, std::ios::binary);
    unsigned char header[24]{};
    in.read(reinterpret_cast<char*>(header), sizeof(header));
    if (in.gcount() != 24 || header[0] != 137 || header[1] != 'P' || header[2] != 'N' || header[3] != 'G') return {};
    auto word = [&](int offset) -> int
    {
        const uint32_t v = (uint32_t(header[offset]) << 24) | (uint32_t(header[offset + 1]) << 16) |
            (uint32_t(header[offset + 2]) << 8) | uint32_t(header[offset + 3]);
        return v <= uint32_t(std::numeric_limits<int>::max()) ? static_cast<int>(v) : 0;
    };
    return {word(16), word(20)};
}
bool Catalog::validate(std::string& error) const
{
    try
    {
        Unique(definitions.data.at("npcs"), "npc_id");
        ValidateActor(definitions.data.at("player"), true);
        for (const auto& npc : definitions.data.at("npcs")) ValidateActor(npc, false);
        Unique(types.data.at("types"), "type_id");
        for (const auto& type : types.data.at("types"))
        {
            for (const char* key : {"name", "character_id", "default_script_id"}) String(type, key);
            Number(type, "default_hp", 0, 100, true); Number(type, "default_mood", 0, 100, true);
        }
        std::set<std::string> chars;
        for (const auto& doc : sheets)
        {
            Unique(doc.data.at("characters"), "id");
            for (const auto& ch : doc.data.at("characters"))
            {
                const std::string id = ch.at("id");
                Require(chars.insert(id).second, "Duplicitní vzhled: " + id);
                String(ch, "name"); String(ch, "sheet");
                Require(ch.contains("animations") && ch["animations"].is_object(), "Chybí animace: " + id);
                const auto [width, height] = sheetSize(ch.value("sheet", ""));
                Require(width > 0 && height > 0, "Nelze načíst PNG atlas: " + ch.value("sheet", ""));
                for (auto anim = ch["animations"].begin(); anim != ch["animations"].end(); ++anim)
                {
                    Require(!anim.key().empty() && anim.value().is_object(), "Neplatná animace.");
                    const auto& a = anim.value();
                    Number(a, "fps", 1, 240, true);
                    Require(!a.contains("loop") || a["loop"].is_boolean(), "Smyčka musí být logická hodnota.");
                    Require(a.contains("frames") && a["frames"].is_array() && !a["frames"].empty(), "Animace nemá snímky: " + anim.key());
                    for (const auto& f : a["frames"])
                    {
                        Require(f.is_object(), "Snímek musí být objekt.");
                        for (const char* key : {"x", "y", "w", "h"}) Require(f.contains(key), "Snímku chybí souřadnice.");
                        Number(f, "x", 0, width - 1, true); Number(f, "y", 0, height - 1, true);
                        Number(f, "w", 1, width, true); Number(f, "h", 1, height, true);
                        Require(f["x"].get<int>() + f["w"].get<int>() <= width && f["y"].get<int>() + f["h"].get<int>() <= height,
                            "Snímek přesahuje atlas: " + id + "/" + anim.key());
                    }
                }
            }
        }
        for (const auto& map : maps)
        {
            Unique(map.data.at("npcs"), "id");
            for (const auto& spawn : map.data.at("npcs"))
            {
                for (const char* key : {"npc_id", "type_id", "character_id", "name", "surname", "greeting", "script_id"}) String(spawn, key);
                Number(spawn, "hp", 0, 100, true); Number(spawn, "mood", 0, 100, true);
                Number(spawn, "tile_x", 0, 100000, true); Number(spawn, "tile_y", 0, 100000, true);
            }
        }
        Unique(schedules.data.at("schedules"), "npc_id");
        for (const auto& schedule : schedules.data.at("schedules"))
        {
            auto entries = [&](const json& list)
            {
                Require(list.is_array(), "Rozvrh musí obsahovat pole fází.");
                std::set<std::string> phases;
                for (const auto& entry : list)
                {
                    Require(entry.is_object(), "Fáze rozvrhu musí být objekt.");
                    String(entry, "phase"); String(entry, "zone");
                    const auto phase = entry.value("phase", "");
                    Require(std::find(Phases.begin(), Phases.end(), phase) != Phases.end(), "Neznámá denní fáze: " + phase);
                    Require(phases.insert(phase).second, "Duplicitní denní fáze: " + phase);
                    Require(!entry.value("zone", "").empty(), "Fáze rozvrhu nemá cílovou zónu.");
                }
            };
            if (schedule.contains("seasonal_schedule"))
            {
                Require(schedule["seasonal_schedule"].is_object(), "Sezónní rozvrh musí být objekt.");
                for (const char* season : Seasons)
                    if (schedule["seasonal_schedule"].contains(season)) entries(schedule["seasonal_schedule"][season]);
            }
            if (schedule.contains("sunday_schedule")) entries(schedule["sunday_schedule"]);
            if (schedule.contains("feast_schedule"))
            {
                const auto& feasts = schedule["feast_schedule"];
                Require(feasts.is_object(), "Sváteční rozvrh musí být objekt.");
                if (feasts.contains("default")) entries(feasts["default"]);
                for (const char* key : {"by_id", "by_tag"})
                    if (feasts.contains(key))
                    {
                        Require(feasts[key].is_object(), std::string("Očekáván objekt rozvrhů: ") + key);
                        for (const auto& list : feasts[key]) entries(list);
                    }
            }
        }
        error.clear(); return true;
    }
    catch (const std::exception& ex) { error = ex.what(); return false; }
}
std::vector<std::string> Catalog::warnings() const
{
    std::vector<std::string> result;
    const auto ids = actorIds();
    std::set<std::string> typeIds;
    for (const auto& type : types.data.at("types"))
    {
        const auto id = type.at("type_id").get<std::string>();
        typeIds.insert(id);
        if (!character(type.value("character_id", ""))) result.push_back("Typ " + id + ": chybí vzhled " + type.value("character_id", ""));
    }
    for (int i = -1; i < static_cast<int>(definitions.data.at("npcs").size()); ++i)
    {
        const auto& npc = actor(i);
        const std::string id = npc.at("npc_id");
        if (!character(npc.value("character_id", ""))) result.push_back(id + ": chybí vzhled " + npc.value("character_id", ""));
        if (!npc.value("type_id", "").empty() && !typeIds.contains(npc.value("type_id", "")))
            result.push_back(id + ": neznámý typ " + npc.value("type_id", ""));
        if (npc.contains("relationships"))
            for (const auto& list : npc["relationships"]) for (const auto& target : list)
                if (std::find(ids.begin(), ids.end(), target.get<std::string>()) == ids.end()) result.push_back(id + ": neznámý vztah " + target.get<std::string>());
        if (npc.contains("relationship_states"))
            for (auto it = npc["relationship_states"].begin(); it != npc["relationship_states"].end(); ++it)
                if (std::find(ids.begin(), ids.end(), it.key()) == ids.end()) result.push_back(id + ": neznámý cíl stavu vztahu " + it.key());
    }
    for (const auto& map : maps) for (const auto& spawn : map.data.at("npcs"))
    {
        const auto context = map.path.filename().string() + "/" + spawn.value("id", "");
        const auto id = spawn.value("npc_id", "");
        if (id.empty()) result.push_back(context + ": výskyt nemá přiřazenou definici NPC");
        else if (id == "player" || std::find(ids.begin(), ids.end(), id) == ids.end()) result.push_back(context + ": neznámá definice NPC " + id);
        if (!typeIds.contains(spawn.value("type_id", ""))) result.push_back(context + ": neznámý typ " + spawn.value("type_id", ""));
        if (!spawn.value("character_id", "").empty() && !character(spawn.value("character_id", ""))) result.push_back(context + ": neznámý vzhled " + spawn.value("character_id", ""));
    }
    return result;
}
}
