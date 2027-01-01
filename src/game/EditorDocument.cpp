#include "EditorDocument.h"
#include "JsonUtils.h"
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace editordata
{
namespace fs = std::filesystem;
namespace
{
std::string ReadText(const fs::path& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) throw std::runtime_error("Nelze číst: " + path.string());
    std::string text{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
    if (in.bad()) throw std::runtime_error("Chyba při čtení: " + path.string());
    return text;
}
}
Document Load(const fs::path& path, const nlohmann::json& missing)
{
    Document doc;
    doc.path = path;
    doc.existed = fs::exists(path);
    if (doc.existed)
    {
        std::string error;
        if (!jsonutils::LoadJsonFileSafe(path.string(), doc.data, error)) throw std::runtime_error(error);
        doc.diskText = ReadText(path);
    }
    else doc.data = missing;
    doc.saved = doc.data;
    return doc;
}
bool Save(const std::vector<Document*>& documents, std::string& error)
{
    struct Write { Document* doc; fs::path temp, backup; std::string text; bool backedUp = false, installed = false, staged = false; };
    std::vector<Write> writes;
    try
    {
        for (auto* doc : documents)
        {
            if (!doc->dirty()) continue;
            if (fs::exists(doc->path) != doc->existed || (doc->existed && ReadText(doc->path) != doc->diskText))
                throw std::runtime_error("Soubor byl změněn mimo editor. Nejprve znovu načti: " + doc->path.string());
            Write write{doc, doc->path.string() + ".editor.tmp", doc->path.string() + ".editor.bak", doc->data.dump(2) + "\n"};
            if (fs::exists(write.temp) || fs::exists(write.backup))
                throw std::runtime_error("Pomocný soubor již existuje: " + write.temp.string());
            writes.push_back(std::move(write));
        }
        for (auto& write : writes)
        {
            fs::create_directories(write.doc->path.parent_path());
            std::ofstream out(write.temp, std::ios::binary | std::ios::trunc);
            write.staged = true;
            out << write.text;
            out.close();
            if (!out) throw std::runtime_error("Nelze zapsat: " + write.doc->path.string());
        }
        for (auto& write : writes)
        {
            if (write.doc->existed) { fs::rename(write.doc->path, write.backup); write.backedUp = true; }
            fs::rename(write.temp, write.doc->path);
            write.installed = true;
        }
        for (auto& write : writes)
        {
            write.doc->saved = write.doc->data;
            write.doc->diskText = write.text;
            write.doc->existed = true;
            std::error_code ec;
            fs::remove(write.backup, ec);
        }
        error.clear();
        return true;
    }
    catch (const std::exception& ex)
    {
        error = ex.what();
        for (auto it = writes.rbegin(); it != writes.rend(); ++it)
        {
            std::error_code ec;
            if (it->installed) fs::remove(it->doc->path, ec);
            if (it->backedUp)
            {
                fs::rename(it->backup, it->doc->path, ec);
                if (ec) error += "\nPůvodní soubor je v záloze: " + it->backup.string();
            }
            if (it->staged) fs::remove(it->temp, ec);
        }
        return false;
    }
}
}
