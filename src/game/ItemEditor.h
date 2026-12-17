#pragma once

#include "ItemCatalog.h"
#include <SDL.h>
#include <string>
#include <vector>

class ItemEditor
{
public:
    ItemEditor() = default;
    ~ItemEditor() { shutdown(); }
    ItemEditor(const ItemEditor&) = delete;
    ItemEditor& operator=(const ItemEditor&) = delete;
    bool init(SDL_Renderer* renderer, const std::filesystem::path& root);
    void shutdown();
    void render();
    void requestClose();
    void requestQuit();
    bool isOpen() const { return m_open; }
    bool wantsToQuit() const { return m_quit; }
    const std::string& lastError() const { return m_status; }

private:
    enum class Pending { None, Close, Reload, Quit };
    itemcatalog::Catalog m_catalog;
    std::filesystem::path m_root;
    SDL_Renderer* m_renderer = nullptr;
    SDL_Texture* m_preview = nullptr;
    std::string m_previewId, m_status, m_idDraft, m_raw;
    std::vector<std::string> m_icons;
    int m_source = 1, m_selected = -1;
    char m_filter[160] = {};
    bool m_open = false, m_error = false, m_rawEditing = false, m_quit = false;
    Pending m_pending = Pending::None;

    nlohmann::json* selected();
    void select(int index);
    void reload();
    bool save();
    bool applyRaw();
    bool applyId();
    void request(Pending action);
    void finish(Pending action);
    void renderDetails();
    void renderPreview(const std::string& spriteId);
    void renderPending();
};
