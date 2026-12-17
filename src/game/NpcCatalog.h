#pragma once
#include "EditorDocument.h"
#include <array>
#include <utility>

namespace npccatalog
{
inline constexpr std::array RelationKinds{"family", "friends", "trusts", "respects", "tensions", "distance",
    "practical_links", "watches", "skeptical_of", "curious_about", "observed_by"};
inline constexpr std::array Phases{"dawn", "morning", "forenoon", "noon", "afternoon", "lateday", "evening", "night"};
inline constexpr std::array Seasons{"spring", "summer", "autumn", "winter"};
inline constexpr std::array BaseAnimations{"idle_down", "walk_down", "idle_left", "walk_left",
    "idle_right", "walk_right", "idle_up", "walk_up"};
nlohmann::json DefaultActor(bool player = false);

class Catalog
{
public:
    editordata::Document definitions, types, schedules;
    std::vector<editordata::Document> sheets, maps;
    bool load(const std::filesystem::path& root, std::string& error);
    bool save(std::string& error);
    bool dirty() const;
    bool validate(std::string& error) const;
    std::vector<std::string> warnings() const;
    nlohmann::json& actor(int index); // -1 is the player
    const nlohmann::json& actor(int index) const;
    std::vector<std::string> actorIds() const;
    std::vector<std::string> characterIds() const;
    nlohmann::json* character(const std::string& id);
    const nlohmann::json* character(const std::string& id) const;
    int addActor(int prototype = -2); // -2: blank, -1: copy the player
    bool renameActor(int index, const std::string& id, std::string& error);
    std::string cloneCharacter(const std::string& id);
    std::pair<int, int> sheetSize(const std::string& sheet) const;
    const std::filesystem::path& root() const { return m_root; }
private:
    std::filesystem::path m_root;
    std::vector<editordata::Document*> documents();
};
}
