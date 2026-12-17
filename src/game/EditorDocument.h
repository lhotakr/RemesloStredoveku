#pragma once
#include <nlohmann/json.hpp>
#include <filesystem>
#include <string>
#include <vector>

namespace editordata
{
struct Document
{
    std::filesystem::path path;
    nlohmann::json data, saved;
    std::string diskText;
    bool existed = false;
    bool dirty() const { return data != saved; }
};
Document Load(const std::filesystem::path& path, const nlohmann::json& missing);
bool Save(const std::vector<Document*>& documents, std::string& error);
}
