#include "ItemCatalog.h"
#include "JsonUtils.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>
#include <limits>
#include <set>
#include <stdexcept>

namespace itemcatalog
{
using json = nlohmann::json;
namespace fs = std::filesystem;
namespace
{
template<size_t N>
bool Contains(const std::array<const char*, N>& values, const std::string& value)
{
    return std::find(values.begin(), values.end(), value) != values.end();
}

template<class Enum, size_t N>
Enum EnumValue(const std::array<const char*, N>& values, const std::string& value, Enum fallback)
{
    const auto it = std::find(values.begin(), values.end(), value);
    return it == values.end() ? fallback : static_cast<Enum>(it - values.begin());
}

void CopyTranslations(std::array<Document, 2>& docs, const std::string& from, const std::string& to)
{
    for (auto& doc : docs)
        if (doc.data["items"].contains(from)) doc.data["items"][to] = doc.data["items"][from];
}

void ValidateTranslations(const Document& doc)
{
    if (!doc.data.is_object() || !doc.data.contains("items") || !doc.data["items"].is_object())
        throw std::runtime_error("V lokalizaci chybí objekt items: " + doc.path.string());
    for (const auto& text : doc.data["items"])
    {
        if (!text.is_object()) throw std::runtime_error("Neplatná lokalizace předmětu: " + doc.path.string());
        for (const char* key : {"name", "description", "flavorText", "flavor_text"})
            if (text.contains(key) && !text[key].is_string())
                throw std::runtime_error("Lokalizovaný text musí být řetězec: " + std::string(key));
    }
}
}

json DefaultItem()
{
    return {{"id", "new_item"}, {"name", "Nový předmět"}, {"description", ""}, {"flavorText", ""},
        {"spriteId", "item_default"}, {"audioNoteSfx", ""}, {"category", "Utility"},
        {"weight", 0.0f}, {"volume", 0.0f}, {"stackable", false}, {"maxStack", 1},
        {"equippable", false}, {"equipSlot", "None"}, {"beltCompatible", false}, {"preferredBeltSlot", "None"},
        {"isContainer", false}, {"containerWeightCapacity", 0.0f}, {"containerVolumeCapacity", 0.0f},
        {"warmth", 0.0f}, {"rainProtection", 0.0f}, {"outfitAuthenticity", 0.0f}, {"socialValue", 0.0f},
        {"waterCapacity", 0.0f}, {"toolPower", 0.0f}, {"quickUsable", false}, {"lockedInInventory", false}};
}

ItemDef FromJson(const json& item)
{
    ItemDef def;
    def.id = item.value("id", "");
    def.name = item.value("name", def.id);
    def.description = item.value("description", "");
    def.flavorText = item.value("flavorText", "");
    def.spriteId = item.value("spriteId", "item_default");
    def.audioNoteSfx = item.value("audioNoteSfx", "");
    def.lockedInInventory = item.value("lockedInInventory", false);
    std::string category = item.value("category", "Utility");
    if (!item.contains("category"))
    {
        if (item.value("food", false)) category = "Food";
        else if (item.value("drink", false)) category = "Drink";
        else if (item.value("medicine", false)) category = "Medicine";
    }
    def.category = EnumValue(Categories, category, ItemCategory::Utility);
    def.weight = item.value("weight", 0.0f);
    def.volume = item.value("volume", 0.0f);
    def.stackable = item.value("stackable", false);
    def.maxStack = item.contains("maxStack") ? item.at("maxStack").get<int>() : item.value("max_stack", 1);
    def.maxStack = def.stackable ? std::max(1, def.maxStack) : 1;
    def.equippable = item.value("equippable", false);
    const std::string equipSlot = item.value("equipSlot", "None");
    def.equipSlot = EnumValue(EquipSlots, equipSlot == "ToolHand" ? "MainHand" : equipSlot, EquipSlot::None);
    def.beltCompatible = item.value("beltCompatible", false);
    const std::string beltSlot = item.value("preferredBeltSlot", "None");
    def.preferredBeltSlot = EnumValue(BeltSlots,
        beltSlot == "Food" || beltSlot == "Tool" || beltSlot == "Utility" ? "Utility1" : beltSlot, BeltSlot::None);
    def.isContainer = item.value("isContainer", false);
    def.containerWeightCapacity = item.value("containerWeightCapacity", 0.0f);
    def.containerVolumeCapacity = item.value("containerVolumeCapacity", 0.0f);
    def.warmth = item.value("warmth", 0.0f);
    def.rainProtection = item.value("rainProtection", 0.0f);
    def.outfitAuthenticity = item.value("outfitAuthenticity", 0.0f);
    def.socialValue = item.value("socialValue", 0.0f);
    def.waterCapacity = item.value("waterCapacity", 0.0f);
    def.toolPower = item.value("toolPower", 0.0f);
    def.quickUsable = item.value("quickUsable", false);
    if (def.name.empty()) def.name = def.id;
    if (def.spriteId.empty()) def.spriteId = "item_default";
    return def;
}

bool ValidateItem(const json& item, std::string& error)
{
    try
    {
        if (!item.is_object() || !item.contains("id") || !item["id"].is_string() ||
            item["id"].get<std::string>().find_first_not_of(" \t\r\n") == std::string::npos)
            throw std::runtime_error("Předmět musí mít neprázdné textové ID.");
        const auto defaults = DefaultItem();
        for (auto it = defaults.begin(); it != defaults.end(); ++it)
        {
            if (!item.contains(it.key())) continue;
            const auto& value = item[it.key()];
            bool valid = it.value().is_boolean() ? value.is_boolean() :
                it.value().is_string() ? value.is_string() :
                it.value().is_number_integer() ? value.is_number_integer() : value.is_number();
            if (value.is_number()) valid &= std::isfinite(value.get<double>()) &&
                std::abs(value.get<double>()) <= (it.value().is_number_integer()
                    ? static_cast<double>(std::numeric_limits<int>::max()) : static_cast<double>(std::numeric_limits<float>::max()));
            if (!valid) throw std::runtime_error("Neplatný typ nebo hodnota pole: " + it.key());
        }
        const std::string equipSlot = item.value("equipSlot", "None");
        const std::string beltSlot = item.value("preferredBeltSlot", "None");
        if (!Contains(Categories, item.value("category", "Utility")) ||
            (!Contains(EquipSlots, equipSlot) && equipSlot != "ToolHand") ||
            (!Contains(BeltSlots, beltSlot) && beltSlot != "Food" && beltSlot != "Tool" && beltSlot != "Utility"))
            throw std::runtime_error("Neplatná kategorie nebo slot vybavení.");
        const auto def = FromJson(item);
        if (def.weight < 0 || def.volume < 0 || def.waterCapacity < 0 || def.toolPower < 0 ||
            def.containerWeightCapacity < 0 || def.containerVolumeCapacity < 0)
            throw std::runtime_error("Hmotnost, objem, výkon a kapacity musí být nezáporné.");
        if ((item.contains("maxStack") && item.at("maxStack").get<int>() < 1) ||
            (item.contains("max_stack") && item.at("max_stack").get<int>() < 1))
            throw std::runtime_error("Maximum ve stohu musí být alespoň 1.");
        error.clear();
        return true;
    }
    catch (const std::exception& ex) { error = ex.what(); return false; }
}

bool Catalog::load(const fs::path& root, std::string& error)
{
    try
    {
        Catalog next;
        for (const auto& file : {root / "data/items/Items.json", root / "assets/data/Items.json"})
        {
            auto doc = editordata::Load(file, {{"items", json::array()}});
            if (!doc.existed) throw std::runtime_error("Katalog nebyl nalezen: " + file.string());
            if (!doc.data.is_object() || !doc.data.contains("items") || !doc.data["items"].is_array())
                throw std::runtime_error("V katalogu chybí pole items: " + file.string());
            std::set<std::string> ids;
            for (const auto& item : doc.data["items"])
            {
                if (!ValidateItem(item, error)) throw std::runtime_error(file.string() + ": " + error);
                if (!ids.insert(item.at("id").get<std::string>()).second)
                    throw std::runtime_error("Duplicitní ID v katalogu: " + item.at("id").get<std::string>());
            }
            next.sources.push_back(std::move(doc));
        }
        for (size_t i = 0; i < next.localizations.size(); ++i)
        {
            const char* lang = i == 0 ? "cs" : "en";
            auto doc = editordata::Load(root / "data/localization" / lang / "items.json",
                {{"schema", 1}, {"language", lang}, {"items", json::object()}});
            ValidateTranslations(doc);
            next.localizations[i] = std::move(doc);
        }
        *this = std::move(next);
        error.clear();
        return true;
    }
    catch (const std::exception& ex) { error = ex.what(); return false; }
}

bool Catalog::dirty() const
{
    return std::any_of(sources.begin(), sources.end(), [](const auto& d) { return d.dirty(); }) ||
        std::any_of(localizations.begin(), localizations.end(), [](const auto& d) { return d.dirty(); });
}

bool Catalog::isOverridden(size_t source, const std::string& id) const
{
    for (size_t i = source + 1; i < sources.size(); ++i)
        for (const auto& item : sources[i].data.at("items"))
            if (item.at("id").get<std::string>() == id) return true;
    return false;
}

std::string Catalog::uniqueId(const std::string& base) const
{
    auto used = [&](const std::string& id)
    {
        for (const auto& source : sources)
            for (const auto& item : source.data.at("items"))
                if (item.at("id").get<std::string>() == id) return true;
        for (const auto& doc : localizations)
            if (doc.data.at("items").contains(id)) return true;
        return false;
    };
    const std::string prefix = base.empty() ? "new_item" : base;
    std::string id = prefix;
    for (int n = 2; used(id); ++n) id = prefix + "_" + std::to_string(n);
    return id;
}

size_t Catalog::add(size_t source, const json* prototype)
{
    json item = prototype ? *prototype : DefaultItem();
    const auto originalId = item.at("id").get<std::string>();
    const auto id = uniqueId(prototype ? originalId + "_copy" : "new_item");
    item["id"] = id;
    if (prototype) CopyTranslations(localizations, originalId, id);
    auto& items = sources.at(source).data["items"];
    items.push_back(std::move(item));
    return items.size() - 1;
}

bool Catalog::replace(size_t source, size_t index, const json& item, std::string& error)
{
    if (!ValidateItem(item, error)) return false;
    const std::string id = item.at("id");
    const std::string oldId = sources.at(source).data.at("items").at(index).at("id");
    for (size_t s = 0; s < sources.size(); ++s)
        for (size_t i = 0; i < sources[s].data.at("items").size(); ++i)
            if ((s != source || i != index) && sources[s].data["items"][i]["id"].get<std::string>() == id &&
                (s == source || id != oldId))
            {
                error = "ID už existuje: " + id;
                return false;
            }
    if (id != oldId)
    {
        for (const auto& doc : localizations)
            if (doc.data["items"].contains(id))
            {
                error = "Pro nové ID už existuje lokalizace: " + id;
                return false;
            }
        CopyTranslations(localizations, oldId, id);
    }
    sources[source].data["items"][index] = item;
    error.clear();
    return true;
}

bool Catalog::save(std::string& error)
{
    try
    {
        for (auto& doc : sources)
        {
            std::set<std::string> ids;
            for (const auto& item : doc.data.at("items"))
            {
                if (!ValidateItem(item, error)) throw std::runtime_error(error);
                if (!ids.insert(item.at("id").get<std::string>()).second)
                    throw std::runtime_error("Duplicitní ID: " + item.at("id").get<std::string>());
            }
        }
        std::vector<Document*> documents;
        for (auto& doc : sources) documents.push_back(&doc);
        for (auto& doc : localizations) { ValidateTranslations(doc); documents.push_back(&doc); }
        return editordata::Save(documents, error);
    }
    catch (const std::exception& ex) { error = ex.what(); return false; }
}
}
