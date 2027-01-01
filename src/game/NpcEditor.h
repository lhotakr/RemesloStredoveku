#pragma once
#include "NpcCatalog.h"
#include <SDL.h>

class NpcEditor
{
public:
    NpcEditor() = default;
    ~NpcEditor() { shutdown(); }
    NpcEditor(const NpcEditor&) = delete;
    NpcEditor& operator=(const NpcEditor&) = delete;
    bool init(SDL_Renderer* renderer, const std::filesystem::path& root);
    void shutdown();
    void render();
    void requestClose(bool quit = false);
    bool isOpen() const { return m_open; }
    bool wantsToQuit() const { return m_quit; }
    bool consumeProfileRequest() { bool value = m_profileRequested; m_profileRequested = false; return value; }
    const std::string& lastError() const { return m_status; }

private:
    enum class Pending { None, Close, Reload, Quit };
    npccatalog::Catalog m_catalog;
    SDL_Renderer* m_renderer = nullptr;
    SDL_Texture* m_texture = nullptr;
    int m_page = 0, m_actor = -1, m_entry = 0, m_map = 0, m_frame = 0;
    int m_sheetW = 0, m_sheetH = 0;
    bool m_open = false, m_quit = false, m_error = false, m_rawEditing = false, m_playing = true, m_profileRequested = false;
    float m_animTime = 0, m_speed = 1, m_zoom = 2, m_atlasZoom = 0.6f;
    std::string m_status, m_idDraft, m_raw, m_sheetPath, m_animation = "idle_down", m_newAnimation, m_relationTarget;
    char m_filter[160] = {};
    Pending m_pending = Pending::None;

    nlohmann::json* current();
    void select(int index);
    bool save();
    bool applyRaw();
    bool applyId();
    void request(Pending action);
    void finish(Pending action);
    void renderPending();
    void renderActor();
    void renderRelationships(nlohmann::json& actor);
    void renderAnimation(nlohmann::json& actor);
    void renderAnimationPreview(nlohmann::json& character, nlohmann::json& animation);
    void renderSpawns();
    void renderSchedule(nlohmann::json& schedule);
    void renderJson();
    void add(bool copy);
};
