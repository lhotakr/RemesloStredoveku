#pragma once

#include "ItemDef.h"
#include "EditorDocument.h"
#include <nlohmann/json.hpp>
#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace itemcatalog
{
inline constexpr std::array Categories{"Clothing", "BeltItem", "Tool", "WeaponTool", "Food", "Drink",
    "WaterContainer", "Container", "Material", "Utility", "Medicine", "Quest"};
inline constexpr std::array EquipSlots{"None", "Head", "TorsoInner", "TorsoOuter", "Legs", "Feet", "Cloak",
    "Belt", "Back", "MainHand", "OffHand"};
inline constexpr std::array BeltSlots{"None", "Knife", "Pouch", "Utility1", "Utility2"};

// Shared by the campaign and editor, including older data/items definitions.
ItemDef FromJson(const nlohmann::json& item);
nlohmann::json DefaultItem();
bool ValidateItem(const nlohmann::json& item, std::string& error);

using Document = editordata::Document;

class Catalog
{
public:
    // Later sources override matching IDs, while unique IDs from both remain available.
    std::vector<Document> sources;
    std::array<Document, 2> localizations; // cs, en

    bool load(const std::filesystem::path& root, std::string& error);
    bool save(std::string& error);
    bool dirty() const;
    std::string uniqueId(const std::string& base) const;
    size_t add(size_t source, const nlohmann::json* prototype = nullptr);
    bool replace(size_t source, size_t index, const nlohmann::json& item, std::string& error);
    bool isOverridden(size_t source, const std::string& id) const;
};
}
