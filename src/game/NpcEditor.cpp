#include "NpcEditor.h"
#include "EditorWidgets.h"
#include "ui/MedievalUI.h"
#include <SDL_image.h>
#include <algorithm>
#include <cmath>

using nlohmann::json;
using namespace editorwidgets;
namespace
{
std::string Unique(const json& list, const char* key, std::string base)
{
    std::string id = base;
    auto used = [&](const std::string& value) { return std::any_of(list.begin(), list.end(), [&](const json& v) { return v.value(key, "") == value; }); };
    for (int n = 2; used(id); ++n) id = base + "_" + std::to_string(n);
    return id;
}
std::vector<std::string> Keys(const json& obj)
{
    std::vector<std::string> keys;
    for (auto it = obj.begin(); it != obj.end(); ++it) keys.push_back(it.key());
    return keys;
}
void PhaseList(json& obj, const char* key, const char* label)
{
    ImGui::PushID(key);
    if (ImGui::TreeNodeEx(label, ImGuiTreeNodeFlags_DefaultOpen))
    {
        auto list = obj.value(key, json::array());
        const auto before = list;
        int remove = -1;
        for (size_t i = 0; i < list.size(); ++i)
        {
            ImGui::PushID(static_cast<int>(i));
            Choice(list[i], "phase", "Denní fáze", {npccatalog::Phases.begin(), npccatalog::Phases.end()}, false);
            TextField(list[i], "zone", "ID cílové zóny");
            if (ImGui::SmallButton("Odebrat fázi")) remove = static_cast<int>(i);
            ImGui::PopID();
        }
        if (remove >= 0) list.erase(list.begin() + remove);
        const auto available = std::find_if(npccatalog::Phases.begin(), npccatalog::Phases.end(), [&](const char* phase)
        { return std::none_of(list.begin(), list.end(), [&](const json& entry) { return entry.value("phase", "") == phase; }); });
        ImGui::BeginDisabled(available == npccatalog::Phases.end());
        if (ImGui::SmallButton("Přidat fázi") && available != npccatalog::Phases.end()) list.push_back({{"phase", *available}, {"zone", "yard"}});
        ImGui::EndDisabled();
        if (before != list) obj[key] = std::move(list);
        ImGui::TreePop();
    }
    ImGui::PopID();
}
}

bool NpcEditor::init(SDL_Renderer* renderer, const std::filesystem::path& root)
{
    shutdown();
    m_renderer = renderer;
    if (!m_catalog.load(root, m_status)) { m_error = true; return false; }
    m_open = true; m_quit = false; m_error = false;
    select(-1);
    return true;
}
void NpcEditor::shutdown()
{
    if (m_texture) SDL_DestroyTexture(m_texture);
    m_texture = nullptr; m_sheetPath.clear(); m_renderer = nullptr; m_open = false;
}
json* NpcEditor::current()
{
    if (m_page == 0) return &m_catalog.actor(m_actor);
    if (m_page == 1)
    {
        auto& list = m_catalog.types.data["types"];
        return m_entry >= 0 && m_entry < static_cast<int>(list.size()) ? &list[m_entry] : nullptr;
    }
    if (m_page == 2)
    {
        if (m_map < 0 || m_map >= static_cast<int>(m_catalog.maps.size())) return nullptr;
        auto& list = m_catalog.maps[m_map].data["npcs"];
        return m_entry >= 0 && m_entry < static_cast<int>(list.size()) ? &list[m_entry] : nullptr;
    }
    auto& list = m_catalog.schedules.data["schedules"];
    return m_entry >= 0 && m_entry < static_cast<int>(list.size()) ? &list[m_entry] : nullptr;
}
void NpcEditor::select(int index)
{
    if (m_page == 0) m_actor = index; else m_entry = index;
    auto* entry = current();
    m_idDraft = entry ? entry->value(m_page == 1 ? "type_id" : m_page == 2 ? "id" : "npc_id", "") : "";
    m_frame = 0; m_animTime = 0; m_rawEditing = false;
}
bool NpcEditor::applyId()
{
    auto* entry = current();
    if (!entry) return true;
    const char* key = m_page == 1 ? "type_id" : m_page == 2 ? "id" : "npc_id";
    const auto oldId = entry->value(key, "");
    if (m_idDraft == oldId) return true;
    if (m_page == 0)
    {
        if (!m_catalog.renameActor(m_actor, m_idDraft, m_status)) { m_error = true; return false; }
    }
    else
    {
        const auto& list = m_page == 1 ? m_catalog.types.data["types"] : m_page == 2 ? m_catalog.maps[m_map].data["npcs"] : m_catalog.schedules.data["schedules"];
        if (m_idDraft.find_first_not_of(" \t\r\n") == std::string::npos || std::any_of(list.begin(), list.end(), [&](const json& v) { return v.value(key, "") == m_idDraft; }))
        { m_status = "ID je prázdné nebo již existuje."; m_error = true; return false; }
        (*entry)[key] = m_idDraft;
        if (m_page == 1)
        {
            for (auto& npc : m_catalog.definitions.data["npcs"]) if (npc.value("type_id", "") == oldId) npc["type_id"] = m_idDraft;
            if (m_catalog.actor(-1).value("type_id", "") == oldId) m_catalog.actor(-1)["type_id"] = m_idDraft;
            for (auto& map : m_catalog.maps) for (auto& spawn : map.data["npcs"]) if (spawn.value("type_id", "") == oldId) spawn["type_id"] = m_idDraft;
        }
        if (m_page == 2)
            for (auto& schedule : m_catalog.schedules.data["schedules"]) if (schedule.value("npc_id", "") == oldId) schedule["npc_id"] = m_idDraft;
    }
    m_status.clear(); m_error = false; return true;
}
bool NpcEditor::applyRaw()
{
    if (!m_rawEditing) return true;
    auto backup = m_catalog;
    const auto previousDraft = m_idDraft;
    try
    {
        auto parsed = json::parse(m_raw);
        if (!parsed.is_object()) throw std::runtime_error("Definice musí být JSON objekt.");
        const char* key = m_page == 1 ? "type_id" : m_page == 2 ? "id" : "npc_id";
        m_idDraft = parsed.at(key).get<std::string>();
        if (!applyId()) throw std::runtime_error(m_status);
        *current() = std::move(parsed);
        if (!m_catalog.validate(m_status)) throw std::runtime_error(m_status);
        m_rawEditing = false; m_error = false; m_status = "JSON byl použit do pracovního návrhu.";
        return true;
    }
    catch (const std::exception& ex)
    {
        m_catalog = std::move(backup); m_idDraft = previousDraft;
        m_status = ex.what(); m_error = true; return false;
    }
}
bool NpcEditor::save()
{
    if (!applyRaw() || !applyId()) return false;
    m_error = !m_catalog.save(m_status);
    if (!m_error) m_status = "Uloženo. Změny se načtou při novém spuštění kampaně; uložená hra zachovává své stavy.";
    return !m_error;
}
void NpcEditor::requestClose(bool quit) { request(quit ? Pending::Quit : Pending::Close); }
void NpcEditor::request(Pending action)
{
    const auto* entry = current();
    const bool idChanged = entry && m_idDraft != entry->value(m_page == 1 ? "type_id" : m_page == 2 ? "id" : "npc_id", "");
    if (m_catalog.dirty() || m_rawEditing || idChanged) m_pending = action;
    else finish(action);
}
void NpcEditor::finish(Pending action)
{
    m_pending = Pending::None;
    if (action == Pending::Reload)
    {
        const auto root = m_catalog.root();
        if (!m_catalog.load(root, m_status)) { m_error = true; return; }
        m_page = 0; m_map = 0; select(-1); m_status = "Znovu načteno."; m_error = false;
    }
    else { m_open = false; m_quit = action == Pending::Quit; }
}
void NpcEditor::renderPending()
{
    if (m_pending != Pending::None) ImGui::OpenPopup("Neuložené změny NPC");
    if (ImGui::BeginPopupModal("Neuložené změny NPC", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted("Uložit změny před pokračováním?");
        if (ImGui::Button("Uložit a pokračovat") && save()) { const auto action = m_pending; ImGui::CloseCurrentPopup(); finish(action); }
        if (ImGui::Button("Zahodit změny")) { const auto action = m_pending; ImGui::CloseCurrentPopup(); finish(action); }
        if (ImGui::Button("Zůstat v editoru")) { m_pending = Pending::None; ImGui::CloseCurrentPopup(); }
        if (m_error) ImGui::TextWrapped("%s", m_status.c_str());
        ImGui::EndPopup();
    }
}
void NpcEditor::add(bool copy)
{
    if (!applyId()) return;
    if (m_page == 0) select(m_catalog.addActor(copy ? m_actor : -2));
    else
    {
        auto* source = current();
        auto value = copy && source ? *source : json::object();
        const char* key = m_page == 1 ? "type_id" : m_page == 2 ? "id" : "npc_id";
        auto& list = m_page == 1 ? m_catalog.types.data["types"] : m_page == 2 ? m_catalog.maps[m_map].data["npcs"] : m_catalog.schedules.data["schedules"];
        if (!copy || !source)
        {
            if (m_page == 1) value = {{"type_id", "new_type"}, {"name", "Nový typ"}, {"character_id", "Character_2_char_01"}, {"default_hp", 100}, {"default_mood", 50}, {"default_script_id", ""}};
            else if (m_page == 2) value = {{"id", "new_spawn"}, {"npc_id", ""}, {"type_id", "farmer"}, {"tile_x", 0}, {"tile_y", 0}};
            else value = {{"npc_id", "new_schedule"}, {"seasonal_schedule", json::object()}, {"sunday_schedule", json::array()}, {"feast_schedule", json::object()}};
        }
        value[key] = Unique(list, key, value.value(key, "new") + (copy ? "_copy" : ""));
        list.push_back(std::move(value)); select(static_cast<int>(list.size()) - 1);
    }
    m_filter[0] = 0;
}
void NpcEditor::renderRelationships(json& actor)
{
    auto targets = m_catalog.actorIds();
    std::erase(targets, actor.value("npc_id", ""));
    ImGui::TextWrapped("Vztahy jsou směrové. Důvěra NPC k hráči ovlivňuje vstup do domu; ostatní hodnoty jsou podklady pro dialogy a AI.");
    Object(actor, "relationships", [&](json& rel)
    {
        const char* labels[]{"Rodina", "Přátelé", "Důvěřuje", "Respektuje", "Napětí", "Odstup", "Praktické vazby", "Sleduje", "Nedůvěřuje", "Zajímá se", "Je sledován"};
        for (size_t i = 0; i < npccatalog::RelationKinds.size(); ++i) StringList(rel, npccatalog::RelationKinds[i], labels[i], targets);
    });
    ImGui::SeparatorText("Číselné stavy vztahů");
    Object(actor, "relationship_states", [&](json& states)
    {
        std::string remove;
        for (auto it = states.begin(); it != states.end(); ++it)
        {
            ImGui::PushID(it.key().c_str());
            if (ImGui::TreeNodeEx(it.key().c_str(), ImGuiTreeNodeFlags_DefaultOpen))
            {
                auto& state = it.value();
                TextField(state, "status", "Stav vztahu / poznámka");
                Number(state, "trust", "Důvěra", 0, -100, 100);
                Number(state, "respect", "Respekt", 0, -100, 100);
                Number(state, "affection", "Náklonnost", 0, -100, 100);
                Number(state, "fear", "Strach", 0, 0, 100);
                Number(state, "anger", "Hněv", 0, 0, 100);
                if (ImGui::SmallButton("Odebrat stav vztahu")) remove = it.key();
                ImGui::TreePop();
            }
            ImGui::PopID();
        }
        if (!remove.empty()) states.erase(remove);
        if (ImGui::BeginCombo("Přidat stav vůči", "Vyber postavu…"))
        {
            for (const auto& target : targets) if (!states.contains(target) && ImGui::Selectable(target.c_str()))
                states[target] = {{"trust", 0}, {"respect", 0}, {"affection", 0}, {"fear", 0}, {"anger", 0}, {"status", ""}};
            ImGui::EndCombo();
        }
    });
}
void NpcEditor::renderAnimationPreview(json& character, json& animation)
{
    auto& frames = animation["frames"];
    if (frames.empty()) return;
    const auto path = (m_catalog.root() / "assets/characters" / character.value("sheet", "")).string();
    if (m_sheetPath != path)
    {
        if (m_texture) SDL_DestroyTexture(m_texture);
        m_texture = IMG_LoadTexture(m_renderer, path.c_str()); m_sheetPath = path;
        if (m_texture) { SDL_QueryTexture(m_texture, nullptr, nullptr, &m_sheetW, &m_sheetH); SDL_SetTextureScaleMode(m_texture, SDL_ScaleModeNearest); }
    }
    if (!m_texture || m_sheetW <= 0 || m_sheetH <= 0) { ImGui::TextWrapped("Nelze načíst atlas: %s", path.c_str()); return; }
    if (ImGui::Button(m_playing ? "Pozastavit" : "Přehrát")) m_playing = !m_playing;
    ImGui::SameLine();
    if (ImGui::Button("Další snímek")) { m_playing = false; m_frame = (m_frame + 1) % static_cast<int>(frames.size()); }
    ImGui::SameLine(); if (ImGui::Button("Od začátku")) { m_animTime = 0; m_frame = 0; }
    ImGui::SliderFloat("Rychlost náhledu", &m_speed, 0.1f, 3.0f, "%.1fx");
    ImGui::SliderFloat("Zvětšení postavy", &m_zoom, 0.5f, 4.0f, "%.1fx");
    if (m_playing)
    {
        m_animTime += ImGui::GetIO().DeltaTime * m_speed;
        const int frame = static_cast<int>(m_animTime * animation.value("fps", 6));
        m_frame = animation.value("loop", true) ? frame % static_cast<int>(frames.size()) : std::min(frame, static_cast<int>(frames.size()) - 1);
    }
    m_frame = std::clamp(m_frame, 0, static_cast<int>(frames.size()) - 1);
    const auto& f = frames[m_frame];
    const float x = f.value("x", 0), y = f.value("y", 0), w = f.value("w", 48), h = f.value("h", 96);
    ImGui::Text("Snímek %d / %d", m_frame + 1, static_cast<int>(frames.size()));
    ImGui::Image((ImTextureID)(intptr_t)m_texture, {w * m_zoom, h * m_zoom}, {x / m_sheetW, y / m_sheetH}, {(x + w) / m_sheetW, (y + h) / m_sheetH});
    if (ImGui::TreeNode("Atlas — kliknutím nastav pozici vybraného snímku"))
    {
        ImGui::SliderFloat("Zvětšení atlasu", &m_atlasZoom, 0.1f, 2.0f);
        ImGui::BeginChild("##atlas", {0, 300}, ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar);
        const auto origin = ImGui::GetCursorScreenPos();
        ImGui::Image((ImTextureID)(intptr_t)m_texture, {m_sheetW * m_atlasZoom, m_sheetH * m_atlasZoom});
        if (ImGui::IsItemClicked())
        {
            const auto mouse = ImGui::GetIO().MousePos;
            const int fw = std::max(1, static_cast<int>(w)), fh = std::max(1, static_cast<int>(h));
            frames[m_frame]["x"] = std::clamp(static_cast<int>((mouse.x - origin.x) / m_atlasZoom) / fw * fw, 0, m_sheetW - fw);
            frames[m_frame]["y"] = std::clamp(static_cast<int>((mouse.y - origin.y) / m_atlasZoom) / fh * fh, 0, m_sheetH - fh);
            m_playing = false;
        }
        ImGui::GetWindowDrawList()->AddRect({origin.x + x * m_atlasZoom, origin.y + y * m_atlasZoom}, {origin.x + (x + w) * m_atlasZoom, origin.y + (y + h) * m_atlasZoom}, IM_COL32(255, 190, 60, 255), 0, 0, 2);
        ImGui::EndChild(); ImGui::TreePop();
    }
}
void NpcEditor::renderAnimation(json& actor)
{
    if (Choice(actor, "character_id", "Vzhled / sada animací", m_catalog.characterIds())) { m_animTime = 0; m_frame = 0; }
    auto* ch = m_catalog.character(actor.value("character_id", ""));
    if (!ch) { ImGui::TextWrapped("Odkaz na vzhled neexistuje. Vyber dostupnou sadu animací."); return; }
    ImGui::TextWrapped("Úpravy sady sdílí všechny postavy s tímto vzhledem. Pro vlastní animace vytvoř nezávislou kopii.");
    if (ImGui::Button("Vytvořit vlastní kopii sady")) { actor["character_id"] = m_catalog.cloneCharacter(actor.value("character_id", "")); ch = m_catalog.character(actor["character_id"]); }
    TextField(*ch, "name", "Název sady");
    auto& animations = (*ch)["animations"];
    if (!animations.contains(m_animation)) m_animation = animations.empty() ? "" : animations.begin().key();
    if (ImGui::BeginCombo("Animace", m_animation.c_str()))
    {
        for (const auto& key : Keys(animations)) if (ImGui::Selectable(key.c_str(), key == m_animation)) { m_animation = key; m_animTime = 0; m_frame = 0; }
        ImGui::EndCombo();
    }
    Text("ID nové animace", m_newAnimation);
    ImGui::BeginDisabled(m_newAnimation.empty() || animations.contains(m_newAnimation));
    if (ImGui::Button("Přidat animaci"))
    {
        animations[m_newAnimation] = {{"fps", 6}, {"loop", true}, {"frames", json::array({{{"x", 0}, {"y", 0}, {"w", 48}, {"h", 96}}})}};
        m_animation = m_newAnimation; m_newAnimation.clear(); m_animTime = 0;
    }
    ImGui::SameLine();
    if (ImGui::Button("Kopírovat vybranou animaci") && animations.contains(m_animation))
    { const auto copy = animations[m_animation]; animations[m_newAnimation] = copy; m_animation = m_newAnimation; m_newAnimation.clear(); m_animTime = 0; }
    ImGui::EndDisabled();
    if (!animations.contains(m_animation)) return;
    ImGui::TextWrapped("Hra používá idle_ a walk_ pro směry down, left, right, up. Další názvy jsou připravené pro skripty.");
    auto& animation = animations[m_animation];
    const auto dimensions = m_catalog.sheetSize(ch->value("sheet", ""));
    m_sheetW = dimensions.first; m_sheetH = dimensions.second;
    Number(animation, "fps", "Snímků za sekundu", 6, 1, 240, true);
    Check(animation, "loop", "Opakovat ve smyčce");
    renderAnimationPreview(*ch, animation);
    auto& frames = animation["frames"];
    if (ImGui::Button("Přidat snímek")) frames.push_back(frames.empty() ? json{{"x", 0}, {"y", 0}, {"w", 48}, {"h", 96}} : json(frames.back()));
    ImGui::SameLine();
    if (ImGui::Button("Duplikovat snímek")) { const auto copy = frames[m_frame]; frames.insert(frames.begin() + m_frame + 1, copy); ++m_frame; m_playing = false; }
    ImGui::BeginDisabled(frames.size() <= 1);
    if (ImGui::Button("Odebrat vybraný snímek")) { frames.erase(frames.begin() + m_frame); m_frame = 0; m_animTime = 0; }
    ImGui::EndDisabled();
    ImGui::BeginDisabled(m_frame <= 0);
    if (ImGui::SmallButton("Posunout doleva")) { std::swap(frames[m_frame], frames[m_frame - 1]); --m_frame; m_playing = false; }
    ImGui::EndDisabled(); ImGui::SameLine();
    ImGui::BeginDisabled(m_frame + 1 >= static_cast<int>(frames.size()));
    if (ImGui::SmallButton("Posunout doprava")) { std::swap(frames[m_frame], frames[m_frame + 1]); ++m_frame; m_playing = false; }
    ImGui::EndDisabled();
    int frame = m_frame + 1;
    if (ImGui::SliderInt("Upravit snímek", &frame, 1, static_cast<int>(frames.size()))) { m_frame = frame - 1; m_playing = false; }
    auto& f = frames[m_frame];
    Number(f, "x", "X v atlasu (px)", 0, 0, m_sheetW - f.value("w", 48), true);
    Number(f, "y", "Y v atlasu (px)", 0, 0, m_sheetH - f.value("h", 96), true);
    Number(f, "w", "Šířka snímku (px)", 48, 1, m_sheetW - f.value("x", 0), true);
    Number(f, "h", "Výška snímku (px)", 96, 1, m_sheetH - f.value("y", 0), true);
}
void NpcEditor::renderActor()
{
    auto& actor = *current();
    if (ImGui::BeginTabBar("##actor_tabs"))
    {
        if (ImGui::BeginTabItem("Identita"))
        {
            ImGui::BeginDisabled(m_rawEditing);
            std::vector<std::string> types;
            for (const auto& type : m_catalog.types.data["types"]) types.push_back(type.value("type_id", ""));
            Choice(actor, "type_id", "Typ NPC", types);
            TextField(actor, "script_id", "ID dialogového skriptu"); TextField(actor, "greeting", "Pozdrav (prázdný = podle typu)");
            Object(actor, "identity", [&](json& id)
            {
                TextField(id, "name", "Jméno"); TextField(id, "surname", "Příjmení"); Number(id, "age", "Věk", 25, 0, 130, true);
                Choice(id, "gender", "Pohlaví", {"male", "female", "other"});
                TextField(id, "profession", "Povolání"); TextField(id, "social_status", "Společenské postavení");
                TextField(id, "authority_level", "Autorita"); TextField(id, "temperament", "Povaha — slovní popis");
            });
            Object(actor, "household", [&](json& obj) { TextField(obj, "household_id", "ID domácnosti"); TextField(obj, "role_in_household", "Role v domácnosti"); });
            StringList(actor, "system_roles", "Systémové role");
            if (m_actor == -1 && ImGui::Button("Otevřít editor statistik a původu hráče")) m_profileRequested = true;
            ImGui::EndDisabled(); ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Povaha a stavy"))
        {
            ImGui::BeginDisabled(m_rawEditing);
            ImGui::SeparatorText("Povahové rysy (0–100)");
            ImGui::TextWrapped("Rysy se načítají jako data postavy. Samy zatím netvoří nové chování AI.");
            Object(actor, "personality", [&](json& obj)
            {
                const char* keys[]{"sociability", "empathy", "courage", "aggression", "honesty", "patience", "curiosity", "diligence", "loyalty", "generosity", "piety", "ambition"};
                const char* names[]{"Společenskost", "Empatie", "Odvaha", "Agresivita", "Poctivost", "Trpělivost", "Zvídavost", "Pracovitost", "Loajalita", "Štědrost", "Zbožnost", "Ctižádost"};
                for (int i = 0; i < 12; ++i) Number(obj, keys[i], names[i], 50, 0, 100);
            });
            ImGui::SeparatorText("Výchozí stav nové kampaně");
            Object(actor, "initial_state", [&](json& obj)
            {
                Number(obj, "hp", "Zdraví", 100, 0, 100, true);
                if (m_actor != -1)
                {
                    Number(obj, "mood", "Nálada", 50, 0, 100, true);
                    Check(obj, "can_move", "Může se pohybovat"); Check(obj, "can_talk", "Může mluvit");
                    Number(obj, "move_speed", "Rychlost pohybu (px/s)", 30, 0, 300);
                    Number(obj, "facing", "Směr: 0 nahoru, 1 vpravo, 2 dolů, 3 vlevo", 2, 0, 3, true);
                    Number(obj, "awareness_radius", "Dosah vnímání (px)", 96, 0, 1000);
                    Number(obj, "greeting_radius", "Dosah pozdravu (px)", 64, 0, 1000);
                    Number(obj, "dialog_radius", "Dosah rozhovoru (px)", 42, 0, 1000);
                }
                else
                {
                    const char* keys[]{"stamina", "nutrition", "hydration", "fatigue", "morale", "hygiene", "stress", "wetness", "pain", "disease_load", "body_temperature"};
                    const char* labels[]{"Výdrž (%)", "Výživa (%)", "Hydratace (%)", "Únava (%)", "Morálka (%)", "Hygiena (%)", "Stres (%)", "Promočení (%)", "Bolest (%)", "Nemoc (%)", "Teplota (0 zima, 50 neutrální, 100 horko)"};
                    for (int i = 0; i < 11; ++i) Number(obj, keys[i], labels[i], i < 3 ? 100 : i == 4 ? 60 : i == 5 ? 70 : i == 6 ? 15 : i == 10 ? 50 : 0, 0, 100);
                    Check(obj, "poisoned", "Otrávený", false); Check(obj, "injured", "Zraněný", false);
                    Check(obj, "fracture", "Zlomenina", false); Check(obj, "bleeding", "Krvácení", false); Check(obj, "treated_wound", "Ošetřená rána", false);
                }
            });
            ImGui::EndDisabled(); ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Vztahy")) { ImGui::BeginDisabled(m_rawEditing); renderRelationships(actor); ImGui::EndDisabled(); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Animace")) { ImGui::BeginDisabled(m_rawEditing); renderAnimation(actor); ImGui::EndDisabled(); ImGui::EndTabItem(); }
        if (ImGui::BeginTabItem("Chování a dialogy"))
        {
            ImGui::BeginDisabled(m_rawEditing);
            Object(actor, "language_profile", [&](json& obj)
            {
                TextField(obj, "primary_language", "Hlavní jazyk"); TextField(obj, "secondary_language", "Druhý jazyk"); TextField(obj, "learned_language", "Učený jazyk");
                TextField(obj, "speech_style", "Styl řeči"); Number(obj, "error_tolerance", "Tolerance jazykových chyb", .5f, 0, 1);
            });
            Object(actor, "access_profile", [&](json& obj)
            {
                Check(obj, "allows_public_talk", "Hovoří na veřejnosti"); Check(obj, "allows_yard_talk", "Hovoří na dvoře"); Check(obj, "allows_house_talk", "Hovoří v domě", false);
                Check(obj, "requires_trust_for_house", "V domě vyžaduje důvěru"); Number(obj, "min_trust_for_house", "Požadovaná důvěra", 20, -100, 100);
            });
            Object(actor, "reputation_sensitivity", [&](json& obj)
            {
                ImGui::SeparatorText("Citlivost na reputaci");
                for (const char* key : {"work_ethic", "faith", "honesty", "helpfulness", "authority", "combat", "tradition"}) Number(obj, key, key, .5f, 0, 1);
                if (ImGui::TreeNode("Další váhy")) { Fields(obj); ImGui::TreePop(); }
            });
            Object(actor, "schedule_profile", [&](json& obj)
            {
                ImGui::SeparatorText("Obvyklé zóny podle denní fáze");
                for (const char* key : {"default", "sunday"}) Object(obj, key, [&](json& zones)
                { ImGui::TextUnformatted(key); for (const char* phase : npccatalog::Phases) TextField(zones, phase, phase); });
                Object(obj, "seasonal_focus", [&](json& focus) { for (const char* season : npccatalog::Seasons) TextField(focus, season, season); });
            });
            StringList(actor, "dialogue_hooks", "Dialogové vazby"); StringList(actor, "quest_hooks", "Vazby na úkoly");
            ImGui::EndDisabled(); ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("JSON")) { renderJson(); ImGui::EndTabItem(); }
        ImGui::EndTabBar();
    }
}
void NpcEditor::renderSpawns()
{
    auto* entry = current(); if (!entry) return;
    auto& spawn = *entry;
    ImGui::TextWrapped("Výskyt propojuje definici s mapou. Neprázdné texty, vzhled a skript ve výskytu mají přednost; zdraví a náladu lze přepsat zde.");
    auto ids = m_catalog.actorIds(); std::erase(ids, std::string("player"));
    Choice(spawn, "npc_id", "Definice NPC (prázdné = pouze typ)", ids);
    std::vector<std::string> types;
    for (const auto& type : m_catalog.types.data["types"]) types.push_back(type.value("type_id", ""));
    Choice(spawn, "type_id", "Typ", types);
    Choice(spawn, "character_id", "Přepsat vzhled (prázdné = definice / typ)", m_catalog.characterIds());
    for (const char* key : {"name", "surname", "greeting", "script_id"}) TextField(spawn, key, key);
    Number(spawn, "tile_x", "Pozice X (dlaždice)", 0, 0, 100000, true); Number(spawn, "tile_y", "Pozice Y (dlaždice)", 0, 0, 100000, true);
    Number(spawn, "hp", "Zdraví", 100, 0, 100, true); Number(spawn, "mood", "Nálada", 50, 0, 100, true);
    if (ImGui::Button("Použít zdraví a náladu z definice / typu")) { spawn.erase("hp"); spawn.erase("mood"); }
}
void NpcEditor::renderSchedule(json& schedule)
{
    ImGui::TextWrapped("ID rozvrhu odpovídá ID výskytu na mapě. Zóny musí existovat v příslušné mapě. Jednotlivé fáze mohou mít vlastní doplňková pole v JSONu.");
    Object(schedule, "seasonal_schedule", [&](json& obj) { for (const char* season : npccatalog::Seasons) PhaseList(obj, season, season); });
    PhaseList(schedule, "sunday_schedule", "Neděle");
    Object(schedule, "feast_schedule", [&](json& obj)
    {
        PhaseList(obj, "default", "Svátky — výchozí");
        for (const char* key : {"by_id", "by_tag"}) Object(obj, key, [&](json& groups)
        {
            ImGui::PushID(key); ImGui::TextUnformatted(key);
            std::string remove;
            for (const auto& name : Keys(groups))
            { PhaseList(groups, name.c_str(), name.c_str()); ImGui::PushID(name.c_str()); if (ImGui::SmallButton("Odebrat svátek")) remove = name; ImGui::PopID(); }
            if (!remove.empty()) groups.erase(remove);
            // Keep the draft in ImGui storage through a local static keyed by the section.
            static std::string newId[2]; auto& draft = newId[std::string(key) == "by_id" ? 0 : 1];
            Text("ID svátku / štítek", draft);
            if (ImGui::Button("Přidat svátek") && !draft.empty() && !groups.contains(draft)) { groups[draft] = json::array(); draft.clear(); }
            ImGui::PopID();
        });
    });
}
void NpcEditor::renderJson()
{
    auto* entry = current(); if (!entry) return;
    ImGui::TextWrapped("Úplná definice. Doplňková pole zůstanou zachována i při úpravách formulářem.");
    if (!m_rawEditing)
    {
        if (ImGui::Button("Upravit JSON") && applyId()) { m_raw = entry->dump(2); m_rawEditing = true; }
        const auto raw = entry->dump(2); ImGui::TextUnformatted(raw.c_str());
    }
    else
    {
        if (ImGui::Button("Použít JSON")) applyRaw(); ImGui::SameLine();
        if (ImGui::Button("Zrušit úpravu JSON")) m_rawEditing = false;
        Text("##raw_npc", m_raw, true, {-1, std::max(180.0f, ImGui::GetContentRegionAvail().y - 10)});
    }
}
void NpcEditor::render()
{
    if (!m_open) return;
    auto& ui = medieval::UI::Get();
    ImGui::PushFont(ui.font(medieval::FontRole::Fallback), ui.fontSize(medieval::FontRole::Fallback) * .82f);
    auto* vp = ImGui::GetMainViewport(); ImGui::SetNextWindowPos(vp->WorkPos); ImGui::SetNextWindowSize(vp->WorkSize);
    bool open = true;
    if (ImGui::Begin("Editor NPC a postav (DEV)", &open, ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings))
    {
        if (ImGui::Button("Zpět")) requestClose(); ImGui::SameLine();
        if (ImGui::Button("Uložit vše (Ctrl+S)")) save(); ImGui::SameLine();
        if (ImGui::Button("Znovu načíst")) request(Pending::Reload);
        const auto* selected = current();
        const bool changedId = selected && m_idDraft != selected->value(m_page == 1 ? "type_id" : m_page == 2 ? "id" : "npc_id", "");
        ImGui::TextUnformatted(m_catalog.dirty() || m_rawEditing || changedId ? "Neuložené změny" : "Uloženo");
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_S)) save();
        if (!m_status.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, m_error ? ImVec4(1,.45f,.38f,1) : ImVec4(.65f,.86f,.6f,1));
            ImGui::TextWrapped("%s", m_status.c_str()); ImGui::PopStyleColor();
        }
        ImGui::BeginDisabled(m_rawEditing);
        const char* pages[]{"Postavy včetně hráče", "Typy NPC", "Výskyty na mapách", "Denní rozvrhy"};
        int page = m_page; ImGui::SetNextItemWidth(-1);
        if (ImGui::Combo("##npc_page", &page, pages, 4) && applyId()) { m_page = page; select(page == 0 ? -1 : 0); }
        if (m_page == 2)
        {
            const auto mapName = m_catalog.maps.empty() ? "Žádné mapy" : m_catalog.maps[m_map].path.filename().string();
            if (ImGui::BeginCombo("Mapa", mapName.c_str()))
            {
                for (int i = 0; i < static_cast<int>(m_catalog.maps.size()); ++i)
                    if (ImGui::Selectable(m_catalog.maps[i].path.filename().string().c_str(), i == m_map) && applyId()) { m_map = i; select(0); }
                ImGui::EndCombo();
            }
        }
        ImGui::BeginDisabled(m_page == 2 && m_catalog.maps.empty());
        if (ImGui::Button("Přidat nový")) add(false); ImGui::SameLine();
        ImGui::BeginDisabled(!current()); if (ImGui::Button("Přidat dle předlohy")) add(true); ImGui::EndDisabled(); ImGui::EndDisabled();
        ImGui::EndDisabled();
        if (ImGui::BeginTable("##npc_columns", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV))
        {
            ImGui::TableSetupColumn("Seznam", ImGuiTableColumnFlags_WidthFixed, std::clamp(ImGui::GetContentRegionAvail().x * .26f, 145.f, 300.f));
            ImGui::TableSetupColumn("Detail", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableNextColumn(); ImGui::SetNextItemWidth(-1);
            ImGui::InputTextWithHint("##filter", "Hledat ID / jméno…", m_filter, sizeof(m_filter));
            ImGui::BeginChild("##npc_list", {0, 0}); ImGui::BeginDisabled(m_rawEditing);
            auto row = [&](int index, const json& value, const char* key)
            {
                const auto id = value.value(key, "");
                const auto name = m_page == 0 ? value.value("identity", json::object()).value("name", id) : value.value("name", id);
                ImGuiTextFilter filter(m_filter); if (!filter.PassFilter(id.c_str()) && !filter.PassFilter(name.c_str())) return;
                ImGui::PushID(index);
                const auto label = m_page == 0 && index == -1 ? "Hlavní postava — " + name : name;
                if (ImGui::Selectable(label.c_str(), index == (m_page == 0 ? m_actor : m_entry)) && applyId()) select(index);
                ImGui::TextDisabled("%s", id.c_str()); ImGui::PopID();
            };
            if (m_page == 0)
            {
                row(-1, m_catalog.actor(-1), "npc_id"); const auto& list = m_catalog.definitions.data["npcs"];
                for (int i = 0; i < static_cast<int>(list.size()); ++i) row(i, list[i], "npc_id");
            }
            else if (m_page != 2 || !m_catalog.maps.empty())
            {
                const auto& list = m_page == 1 ? m_catalog.types.data["types"] : m_page == 2 ? m_catalog.maps[m_map].data["npcs"] : m_catalog.schedules.data["schedules"];
                for (int i = 0; i < static_cast<int>(list.size()); ++i) row(i, list[i], m_page == 1 ? "type_id" : m_page == 2 ? "id" : "npc_id");
            }
            ImGui::EndDisabled();
            if (ImGui::TreeNode("Kontrola odkazů")) { for (const auto& warning : m_catalog.warnings()) ImGui::TextWrapped("%s", warning.c_str()); ImGui::TreePop(); }
            ImGui::EndChild(); ImGui::TableNextColumn(); ImGui::BeginChild("##npc_detail", {0, 0});
            if (auto* entry = current())
            {
                ImGui::BeginDisabled(m_rawEditing || (m_page == 0 && m_actor == -1));
                Text("ID", m_idDraft); ImGui::SameLine(); if (ImGui::Button("Použít ID")) applyId(); ImGui::EndDisabled();
                if (m_page == 0) renderActor();
                else if (ImGui::BeginTabBar("##entry_tabs"))
                {
                    if (ImGui::BeginTabItem("Nastavení"))
                    {
                        ImGui::BeginDisabled(m_rawEditing);
                        if (m_page == 1)
                        {
                            TextField(*entry, "name", "Název typu"); Choice(*entry, "character_id", "Výchozí vzhled", m_catalog.characterIds());
                            TextField(*entry, "default_script_id", "Výchozí dialogový skript");
                            Number(*entry, "default_hp", "Výchozí zdraví", 100, 0, 100, true); Number(*entry, "default_mood", "Výchozí nálada", 50, 0, 100, true);
                        }
                        else if (m_page == 2) renderSpawns(); else renderSchedule(*entry);
                        ImGui::EndDisabled(); ImGui::EndTabItem();
                    }
                    if (ImGui::BeginTabItem("JSON")) { renderJson(); ImGui::EndTabItem(); }
                    ImGui::EndTabBar();
                }
            }
            else ImGui::TextWrapped("Vyber položku nebo přidej novou.");
            ImGui::EndChild(); ImGui::EndTable();
        }
        renderPending();
    }
    if (!open) requestClose();
    ImGui::End(); ImGui::PopFont();
}
