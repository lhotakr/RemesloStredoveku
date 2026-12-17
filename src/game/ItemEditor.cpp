#include "ItemEditor.h"
#include "ui/MedievalUI.h"
#include "InventorySpriteCatalog.h"
#include "imgui.h"
#include <SDL_image.h>
#include <algorithm>
#include <cstring>
#include <set>

namespace fs = std::filesystem;
using json = nlohmann::json;
namespace
{
bool TextInput(const char* label, std::string& text, bool multiline = false, ImVec2 size = {})
{
    auto resize = [](ImGuiInputTextCallbackData* data)
    {
        auto& value = *static_cast<std::string*>(data->UserData);
        value.resize(static_cast<size_t>(data->BufTextLen));
        data->Buf = value.data();
        return 0;
    };
    text.reserve(std::max<size_t>(text.capacity(), 256));
    const auto flags = ImGuiInputTextFlags_CallbackResize;
    const bool changed = multiline
        ? ImGui::InputTextMultiline(label, text.data(), text.capacity() + 1, size, flags, resize, &text)
        : ImGui::InputText(label, text.data(), text.capacity() + 1, flags, resize, &text);
    if (changed) text.resize(std::strlen(text.c_str()));
    return changed;
}

void TextField(json& item, const char* key, const char* label, bool multiline = false)
{
    std::string text = item.value(key, "");
    ImGui::TextUnformatted(label);
    ImGui::SetNextItemWidth(-1);
    ImGui::PushID(key);
    if (TextInput("##value", text, multiline, {-1, ImGui::GetTextLineHeightWithSpacing() * 4})) item[key] = text;
    ImGui::PopID();
}

void CheckField(json& item, const char* key, const char* label)
{
    bool value = item.value(key, false);
    if (ImGui::Checkbox(label, &value)) item[key] = value;
}

void NumberField(json& item, const char* key, const char* label, bool nonnegative = false)
{
    float value = item.value(key, 0.0f);
    ImGui::TextUnformatted(label);
    ImGui::SetNextItemWidth(-1);
    ImGui::PushID(key);
    if (ImGui::InputFloat("##value", &value, 0.1f, 1.0f, "%.3f"))
        item[key] = nonnegative ? std::max(0.0f, value) : value;
    ImGui::PopID();
}

template<size_t N>
void ChoiceField(json& item, const char* key, const char* label,
                 const std::array<const char*, N>& choices, const char* fallback)
{
    const std::string value = item.value(key, fallback);
    ImGui::TextUnformatted(label);
    ImGui::SetNextItemWidth(-1);
    ImGui::PushID(key);
    if (ImGui::BeginCombo("##value", value.c_str()))
    {
        for (const char* choice : choices)
            if (ImGui::Selectable(choice, value == choice)) item[key] = choice;
        ImGui::EndCombo();
    }
    ImGui::PopID();
}
}

bool ItemEditor::init(SDL_Renderer* renderer, const fs::path& root)
{
    m_renderer = renderer;
    m_root = root;
    if (!m_catalog.load(root, m_status)) return false;
    std::set<std::string> icons;
    for (const auto& choice : inventorysprites::Load(root)) icons.insert(choice.spriteId);
    std::error_code ec;
    const auto iconDir = root / "assets/data/items";
    if (fs::is_directory(iconDir, ec))
        for (const auto& entry : fs::recursive_directory_iterator(iconDir))
            if (entry.is_regular_file() && entry.path().extension() == ".png")
            {
                auto path = entry.path().lexically_relative(iconDir);
                path.replace_extension();
                icons.insert(path.has_parent_path()
                    ? entry.path().lexically_relative(root).generic_string() : path.generic_string());
            }
    m_icons.assign(icons.begin(), icons.end());
    m_open = true;
    select(m_catalog.sources[m_source].data["items"].empty() ? -1 : 0);
    return true;
}

void ItemEditor::shutdown()
{
    if (m_preview) SDL_DestroyTexture(m_preview);
    m_preview = nullptr;
    m_previewId.clear();
    m_open = false;
}

json* ItemEditor::selected()
{
    auto& items = m_catalog.sources.at(m_source).data["items"];
    return m_selected >= 0 && m_selected < static_cast<int>(items.size()) ? &items[m_selected] : nullptr;
}

void ItemEditor::select(int index)
{
    m_selected = index;
    m_rawEditing = false;
    if (const auto* item = selected()) m_idDraft = item->at("id").get<std::string>();
    else m_idDraft.clear();
}

void ItemEditor::reload()
{
    m_error = !m_catalog.load(m_root, m_status);
    if (!m_error)
    {
        select(m_catalog.sources[m_source].data["items"].empty() ? -1 : 0);
        m_status = "Katalogy znovu načteny.";
    }
}

bool ItemEditor::applyId()
{
    auto* item = selected();
    if (!item || m_idDraft == item->at("id").get<std::string>()) return true;
    auto renamed = *item;
    renamed["id"] = m_idDraft;
    m_error = !m_catalog.replace(m_source, m_selected, renamed, m_status);
    return !m_error;
}

bool ItemEditor::applyRaw()
{
    if (!m_rawEditing) return true;
    try
    {
        auto item = json::parse(m_raw);
        m_error = !m_catalog.replace(m_source, m_selected, item, m_status);
        if (m_error) return false;
        m_rawEditing = false;
        m_idDraft = item.at("id").get<std::string>();
        return true;
    }
    catch (const std::exception& ex) { m_status = ex.what(); m_error = true; return false; }
}

bool ItemEditor::save()
{
    if (!applyRaw() || !applyId()) return false;
    m_error = !m_catalog.save(m_status);
    if (!m_error) m_status = "Předměty a lokalizace uloženy. Kampaň je načte při příštím spuštění.";
    return !m_error;
}

void ItemEditor::request(Pending action)
{
    const auto* item = selected();
    if (m_catalog.dirty() || m_rawEditing || (item && m_idDraft != item->at("id").get<std::string>())) m_pending = action;
    else finish(action);
}

void ItemEditor::requestClose() { request(Pending::Close); }
void ItemEditor::requestQuit() { request(Pending::Quit); }

void ItemEditor::finish(Pending action)
{
    m_pending = Pending::None;
    m_quit = action == Pending::Quit;
    if (action == Pending::Close || action == Pending::Quit) m_open = false;
    else if (action == Pending::Reload) reload();
}

void ItemEditor::renderPending()
{
    if (m_pending != Pending::None) ImGui::OpenPopup("Neuložené předměty");
    if (ImGui::BeginPopupModal("Neuložené předměty", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted("Uložit změny před pokračováním?");
        if (m_error) ImGui::TextWrapped("%s", m_status.c_str());
        if (ImGui::Button("Uložit"))
        {
            if (save()) { const auto action = m_pending; ImGui::CloseCurrentPopup(); finish(action); }
        }
        ImGui::SameLine();
        if (ImGui::Button("Zahodit změny"))
        {
            const auto action = m_pending;
            ImGui::CloseCurrentPopup();
            finish(action);
        }
        ImGui::SameLine();
        if (ImGui::Button("Zrušit")) { m_pending = Pending::None; ImGui::CloseCurrentPopup(); }
        ImGui::EndPopup();
    }
}

void ItemEditor::renderPreview(const std::string& spriteId)
{
    if (m_previewId != spriteId)
    {
        if (m_preview) SDL_DestroyTexture(m_preview);
        m_preview = nullptr;
        m_previewId = spriteId;
        std::string image = spriteId;
        std::replace(image.begin(), image.end(), '\\', '/');
        fs::path path = image.find('/') == std::string::npos ? fs::path("assets/data/items") / image : fs::path(image);
        if (!path.has_extension()) path += ".png";
        if (spriteId == "item_default") path = "assets/data/default.png";
        if (!spriteId.starts_with("forage:")) m_preview = IMG_LoadTexture(m_renderer, (m_root / path).string().c_str());
    }
    if (m_preview)
    {
        int w = 0, h = 0;
        SDL_QueryTexture(m_preview, nullptr, nullptr, &w, &h);
        const float scale = 112.0f / std::max({1, w, h});
        ImGui::Image((ImTextureID)(intptr_t)m_preview, {w * scale, h * scale});
    }
    else ImGui::TextDisabled("%s", spriteId.starts_with("forage:") ? "Ikona z katalogu přírodnin" : "Ikona nenalezena");
}

void ItemEditor::renderDetails()
{
    auto* item = selected();
    if (!item) { ImGui::TextWrapped("Vyber předmět nebo vytvoř nový."); return; }
    const auto id = item->at("id").get<std::string>();
    ImGui::Text("%s", item->value("name", id).c_str());
    if (m_catalog.isOverridden(m_source, id))
        ImGui::TextWrapped("Toto ID přepisuje herní katalog v assets/data/Items.json.");
    if (ImGui::BeginTabBar("ItemProperties"))
    {
        if (ImGui::BeginTabItem("Vlastnosti"))
        {
            ImGui::BeginDisabled(m_rawEditing);
            ImGui::TextUnformatted("ID předmětu");
            ImGui::SetNextItemWidth(-1);
            TextInput("##item_id", m_idDraft);
            if (ImGui::IsItemDeactivatedAfterEdit()) applyId();
            if (m_idDraft != id && ImGui::Button("Použít nové ID")) applyId();
            ImGui::TextDisabled("ID používají inventáře, úkoly a uložené pozice.");
            TextField(*item, "name", "Výchozí název");
            ChoiceField(*item, "category", "Kategorie", itemcatalog::Categories, "Utility");
            TextField(*item, "description", "Výchozí popis", true);
            TextField(*item, "flavorText", "Výchozí doprovodný text", true);
            TextField(*item, "spriteId", "Ikona (ID nebo cesta)");
            if (ImGui::BeginCombo("##icon_picker", "Vybrat existující ikonu…"))
            {
                for (const auto& icon : m_icons)
                    if (ImGui::Selectable(icon.c_str(), item->value("spriteId", "") == icon)) (*item)["spriteId"] = icon;
                ImGui::EndCombo();
            }
            renderPreview(item->value("spriteId", "item_default"));
            TextField(*item, "audioNoteSfx", "Zvuková poznámka (ID zvuku)");
            ImGui::TextDisabled("assets/audio/items/<ID>.ogg");
            ImGui::SeparatorText("Fyzické vlastnosti a zásoba");
            NumberField(*item, "weight", "Hmotnost (kg)", true);
            NumberField(*item, "volume", "Objem", true);
            CheckField(*item, "stackable", "Lze stohovat");
            int maxStack = item->contains("maxStack") ? (*item)["maxStack"].get<int>() : item->value("max_stack", 1);
            if (ImGui::InputInt("Maximum ve stohu", &maxStack)) (*item)["maxStack"] = std::max(1, maxStack);
            CheckField(*item, "lockedInInventory", "Nelze odhodit ani odložit do kontejneru");
            CheckField(*item, "quickUsable", "Rychlé použití");
            ImGui::SeparatorText("Vybavení a opasek");
            CheckField(*item, "equippable", "Lze vybavit");
            ChoiceField(*item, "equipSlot", "Slot vybavení", itemcatalog::EquipSlots, "None");
            CheckField(*item, "beltCompatible", "Lze zavěsit na opasek");
            ChoiceField(*item, "preferredBeltSlot", "Slot na opasku", itemcatalog::BeltSlots, "None");
            ImGui::SeparatorText("Nádoby a kapacity");
            CheckField(*item, "isContainer", "Slouží jako kontejner");
            NumberField(*item, "containerWeightCapacity", "Nosnost kontejneru (kg)", true);
            NumberField(*item, "containerVolumeCapacity", "Objem kontejneru", true);
            NumberField(*item, "waterCapacity", "Kapacita vody", true);
            ImGui::SeparatorText("Herní hodnoty");
            NumberField(*item, "warmth", "Tepelná ochrana");
            NumberField(*item, "rainProtection", "Ochrana před deštěm");
            NumberField(*item, "outfitAuthenticity", "Dobová věrohodnost");
            NumberField(*item, "socialValue", "Společenská hodnota");
            NumberField(*item, "toolPower", "Účinnost nástroje", true);
            ImGui::EndDisabled();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("Texty CS / EN"))
        {
            ImGui::BeginDisabled(m_rawEditing);
            ImGui::TextWrapped("Vyplněné překlady mají ve hře přednost před výchozími texty. Prázdné pole používá výchozí text.");
            for (size_t i = 0; i < m_catalog.localizations.size(); ++i)
            {
                ImGui::PushID(static_cast<int>(i));
                ImGui::SeparatorText(i == 0 ? "Čeština" : "English");
                auto& translations = m_catalog.localizations[i].data["items"];
                json text = translations.value(id, json::object());
                const auto before = text;
                TextField(text, "name", "Název");
                TextField(text, "description", "Popis", true);
                TextField(text, "flavorText", "Doprovodný text", true);
                if (text != before) translations[id] = std::move(text);
                ImGui::PopID();
            }
            ImGui::EndDisabled();
            ImGui::EndTabItem();
        }
        if (ImGui::BeginTabItem("JSON"))
        {
            ImGui::TextWrapped("Úplná definice včetně doplňkových polí. Neznámá pole se při úpravách zachovají.");
            if (!m_rawEditing)
            {
                if (ImGui::Button("Upravit JSON")) { m_raw = item->dump(2); m_rawEditing = true; }
                const auto text = item->dump(2);
                ImGui::TextUnformatted(text.c_str());
            }
            else
            {
                if (ImGui::Button("Použít JSON")) applyRaw();
                ImGui::SameLine();
                if (ImGui::Button("Zrušit úpravu JSON")) m_rawEditing = false;
                TextInput("##raw_item", m_raw, true, {-1, std::max(100.0f, ImGui::GetContentRegionAvail().y - 8)});
            }
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
}

void ItemEditor::render()
{
    if (!m_open) return;
    auto& ui = medieval::UI::Get();
    ImGui::PushFont(ui.font(medieval::FontRole::Fallback), ui.fontSize(medieval::FontRole::Fallback) * 0.82f);
    auto* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    bool open = true;
    const bool visible = ImGui::Begin("Editor předmětů (DEV)", &open,
        ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings);
    if (!open) requestClose();
    if (visible)
    {
        if (ImGui::Button("Zpět")) requestClose();
        ImGui::SameLine();
        if (ImGui::Button("Uložit vše (Ctrl+S)")) save();
        ImGui::SameLine();
        if (ImGui::Button("Znovu načíst")) request(Pending::Reload);
        ImGui::SameLine();
        ImGui::TextUnformatted(m_catalog.dirty() || m_rawEditing ? "Neuložené změny" : "Uloženo");
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_S)) save();
        if (!m_status.empty())
        {
            ImGui::PushStyleColor(ImGuiCol_Text, m_error ? ImVec4(1, 0.45f, 0.38f, 1) : ImVec4(0.65f, 0.86f, 0.6f, 1));
            ImGui::TextWrapped("%s", m_status.c_str());
            ImGui::PopStyleColor();
        }
        ImGui::BeginDisabled(m_rawEditing);
        ImGui::SetNextItemWidth(-1);
        const char* sourceNames[]{"Doplňkový katalog — data/items/Items.json", "Herní katalog — assets/data/Items.json"};
        int source = m_source;
        if (ImGui::Combo("##catalog_source", &source, sourceNames, 2))
        {
            if (applyId()) { m_source = source; select(m_catalog.sources[m_source].data["items"].empty() ? -1 : 0); }
        }
        if (ImGui::Button("Přidat nový"))
        {
            if (applyId()) { select(static_cast<int>(m_catalog.add(m_source))); m_filter[0] = 0; }
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(!selected());
        if (ImGui::Button("Přidat dle předlohy"))
        {
            if (applyId()) { const json prototype = *selected(); select(static_cast<int>(m_catalog.add(m_source, &prototype))); m_filter[0] = 0; }
        }
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        const float listWidth = std::clamp(ImGui::GetContentRegionAvail().x * 0.27f, 165.0f, 320.0f);
        if (ImGui::BeginTable("ItemEditorColumns", 2, ImGuiTableFlags_Resizable | ImGuiTableFlags_BordersInnerV))
        {
            ImGui::TableSetupColumn("Seznam", ImGuiTableColumnFlags_WidthFixed, listWidth);
            ImGui::TableSetupColumn("Detail", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableNextColumn();
            ImGui::SetNextItemWidth(-1);
            ImGui::InputTextWithHint("##item_filter", "Hledat název nebo ID…", m_filter, sizeof(m_filter));
            ImGui::BeginChild("##item_list", {0, 0});
            ImGui::BeginDisabled(m_rawEditing);
            const auto& items = m_catalog.sources[m_source].data["items"];
            ImGuiTextFilter filter(m_filter);
            for (size_t i = 0; i < items.size(); ++i)
            {
                const auto& item = items[i];
                const std::string id = item.at("id");
                const std::string name = item.value("name", id);
                if (!filter.PassFilter(id.c_str()) && !filter.PassFilter(name.c_str())) continue;
                ImGui::PushID(static_cast<int>(i));
                if (ImGui::Selectable(name.c_str(), m_selected == static_cast<int>(i)) && applyId()) select(static_cast<int>(i));
                ImGui::TextDisabled("%s", id.c_str());
                ImGui::PopID();
            }
            ImGui::EndDisabled();
            ImGui::EndChild();
            ImGui::TableNextColumn();
            ImGui::BeginChild("##item_details", {0, 0});
            renderDetails();
            ImGui::EndChild();
            ImGui::EndTable();
        }
        renderPending();
    }
    ImGui::End();
    ImGui::PopFont();
}
