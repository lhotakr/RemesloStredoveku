#pragma once

#include <filesystem>
#include <initializer_list>
#include <string>
#include <nlohmann/json.hpp>

namespace jsonutils
{
    bool ReadTextFileUtf8Safe(const std::string& path, std::string& outText, std::string& outError);

    bool LoadJsonFileSafe(const std::string& path, nlohmann::json& outJson, std::string& outError);

    std::string NextCopyId(std::string id, std::initializer_list<std::filesystem::path> directories);
    bool CreateJsonFile(const std::filesystem::path& path, const nlohmann::json& document, std::string& error);
}