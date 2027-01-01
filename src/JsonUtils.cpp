#include "JsonUtils.h"

#include <cerrno>
#include <cstdio>
#include <fstream>
#include <sstream>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

namespace
{
    bool ReadFileRaw(const std::string& path, std::string& outText)
    {
        std::ifstream f(path, std::ios::binary);
        if (!f) return false;

        std::ostringstream ss;
        ss << f.rdbuf();
        outText = ss.str();
        return true;
    }

#ifdef _WIN32
    bool ConvertAnsiCp1250ToUtf8(const std::string& input, std::string& output)
    {
        if (input.empty()) {
            output.clear();
            return true;
        }

        const int wideLen = MultiByteToWideChar(
            1250, 0,
            input.data(), (int)input.size(),
            nullptr, 0);

        if (wideLen <= 0)
            return false;

        std::wstring wide((size_t)wideLen, L'\0');
        if (MultiByteToWideChar(
            1250, 0,
            input.data(), (int)input.size(),
            wide.data(), wideLen) <= 0)
        {
            return false;
        }

        const int utf8Len = WideCharToMultiByte(
            CP_UTF8, 0,
            wide.data(), (int)wide.size(),
            nullptr, 0,
            nullptr, nullptr);

        if (utf8Len <= 0)
            return false;

        output.resize((size_t)utf8Len);
        if (WideCharToMultiByte(
            CP_UTF8, 0,
            wide.data(), (int)wide.size(),
            output.data(), utf8Len,
            nullptr, nullptr) <= 0)
        {
            return false;
        }

        return true;
    }
#endif

    bool StripUtf8Bom(std::string& text)
    {
        if (text.size() >= 3 &&
            (unsigned char)text[0] == 0xEF &&
            (unsigned char)text[1] == 0xBB &&
            (unsigned char)text[2] == 0xBF)
        {
            text.erase(0, 3);
            return true;
        }
        return false;
    }
}

namespace jsonutils
{
    std::string NextCopyId(std::string id, std::initializer_list<std::filesystem::path> directories)
    {
        for (char& ch : id)
            if (!(ch >= 'a' && ch <= 'z') && !(ch >= 'A' && ch <= 'Z') &&
                !(ch >= '0' && ch <= '9') && ch != '-' && ch != '_')
                ch = '_';
        const std::string base = id.substr(0, 200) + "_copy";
        const auto exists = [&](const std::string& candidate)
        {
            for (const auto& directory : directories)
            {
                std::error_code ec;
                const auto status = std::filesystem::symlink_status(directory / (candidate + ".json"), ec);
                if (std::filesystem::exists(status))
                    return true;
            }
            return false;
        };
        std::string candidate = base;
        for (int number = 2; exists(candidate); ++number)
            candidate = base + '_' + std::to_string(number);
        return candidate;
    }

    bool CreateJsonFile(const std::filesystem::path& path, const nlohmann::json& document, std::string& error)
    {
        std::string text;
        try { text = document.dump(2) + '\n'; }
        catch (const std::exception& ex) { error = ex.what(); return false; }

        std::error_code ec;
        if (path.has_parent_path())
            std::filesystem::create_directories(path.parent_path(), ec);
        if (ec)
        {
            error = "Cannot create directory: " + path.parent_path().string() + " | " + ec.message();
            return false;
        }

#ifdef _WIN32
        std::FILE* file = _wfopen(path.c_str(), L"wbx");
#else
        std::FILE* file = std::fopen(path.c_str(), "wbx");
#endif
        if (!file)
        {
            const std::error_code openError(errno, std::generic_category());
            error = "Cannot create file: " + path.string() + " | " + openError.message();
            return false;
        }

        const bool written = std::fwrite(text.data(), 1, text.size(), file) == text.size();
        const bool closed = std::fclose(file) == 0;
        if (!written || !closed)
        {
            error = "Cannot write file: " + path.string();
            std::filesystem::remove(path, ec);
            if (ec) error += " | Cannot remove incomplete file: " + ec.message();
            return false;
        }
        error.clear();
        return true;
    }

    bool ReadTextFileUtf8Safe(const std::string& path, std::string& outText, std::string& outError)
    {
        std::string raw;
        if (!ReadFileRaw(path, raw)) {
            outError = "Nepodarilo se otevrit soubor: " + path;
            return false;
        }

        StripUtf8Bom(raw);

        // 1) nejdriv zkusime, ze soubor uz je validni UTF-8
        try {
            // json parser je tady jen jako validator UTF-8 stringu pres parse string literal
            nlohmann::json tmp = raw;
            (void)tmp;
            outText = raw;
            return true;
        }
        catch (...) {
            // pokraèujeme fallbackem
        }

#ifdef _WIN32
        // 2) fallback: ANSI CP1250 -> UTF-8
        std::string converted;
        if (ConvertAnsiCp1250ToUtf8(raw, converted)) {
            outText = converted;
            return true;
        }
#endif

        outError = "Soubor neni validni UTF-8 a fallback konverze selhala: " + path;
        return false;
    }

    bool LoadJsonFileSafe(const std::string& path, nlohmann::json& outJson, std::string& outError)
    {
        std::string raw;
        if (!ReadFileRaw(path, raw)) {
            outError = "Nepodarilo se otevrit JSON soubor: " + path;
            return false;
        }

        StripUtf8Bom(raw);

        // 1) normalni parse
        try {
            outJson = nlohmann::json::parse(raw);
            return true;
        }
        catch (const std::exception& exUtf8) {
#ifdef _WIN32
            // 2) fallback CP1250 -> UTF-8
            std::string converted;
            if (ConvertAnsiCp1250ToUtf8(raw, converted)) {
                try {
                    outJson = nlohmann::json::parse(converted);
                    return true;
                }
                catch (const std::exception& exAnsi) {
                    outError =
                        std::string("JSON parse failed (UTF-8 i CP1250 fallback): ") +
                        exAnsi.what() + " | soubor: " + path;
                    return false;
                }
            }
#endif
            outError =
                std::string("JSON parse failed: ") +
                exUtf8.what() + " | soubor: " + path;
            return false;
        }
    }
}