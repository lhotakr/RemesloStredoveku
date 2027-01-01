#include "Campaign.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <limits>
#include <numbers>

bool Campaign::loadQuestDefs(const std::string& path, std::string* outError)
{
    std::string error;
    if (quest::Load(path, m_questDefs, error))
    {
        refreshQuestTargets();
        return true;
    }
    if (outError) *outError = error;
    return false;
}

void Campaign::refreshQuestTargets()
{
    m_questTargets.clear();
    const auto mapName = std::filesystem::path(m_currentMapPath).filename();
    for (const auto& q : m_questDefs)
        if (q.goal && q.goal->map == mapName && !m_questTargets.contains(q.goal->objectId))
            m_questTargets.emplace(q.goal->objectId, quest::FindObjects(m_map, q.goal->objectId));
}

void Campaign::tryUseQuestTrigger()
{
    const auto mapName = std::filesystem::path(m_currentMapPath).filename();
    for (const auto& q : m_questDefs)
    {
        if (!q.goal || !isQuestActive(q) || q.readyFlag.empty() || hasStoryFlag(q.readyFlag))
            continue;
        const auto& goal = *q.goal;
        if (mapName != goal.map) continue;
        const auto target = quest::Nearest(m_questTargets.at(goal.objectId), m_player.x, m_player.y);
        if (!target || std::hypot(m_player.x - target->x, m_player.y - target->y) > goal.radiusPx)
            continue;

        setStoryFlag(q.readyFlag);
        m_questJournalOpen = true;
        m_questJournalFocus = true;
        consoleLog(q.title + " – " + (goal.returnText.empty() ? "Připraveno k odevzdání." : goal.returnText));
    }
}

namespace
{
    void drawQuestCircle(SDL_Renderer* renderer, float x, float y, float radius)
    {
        constexpr int segments = 80;
        SDL_FPoint points[segments + 1];
        for (int i = 0; i < segments; ++i)
        {
            const float angle = 2 * std::numbers::pi_v<float> * i / segments;
            points[i] = {x + radius * std::cos(angle), y + radius * std::sin(angle)};
        }
        points[segments] = points[0];
        SDL_RenderDrawLinesF(renderer, points, segments + 1);
    }
}

void Campaign::renderQuestMarkers(int screenW, int screenH) const
{
    const auto mapName = std::filesystem::path(m_currentMapPath).filename();
    float closest = std::numeric_limits<float>::max();
    SDL_FPoint arrowTarget{};
    for (const auto& q : m_questDefs)
    {
        if (!q.goal || !isQuestActive(q) || q.goal->map != mapName) continue;
        const auto& goal = *q.goal;
        if (!goal.showArrow && !goal.showCircle) continue;

        SDL_FPoint target;
        float radius;
        bool arrived = false;
        if (isQuestReadyToTurnIn(q))
        {
            if (goal.returnNpcId.empty()) continue;
            const auto& npcs = m_npcManager.npcs();
            const auto npc = std::find_if(npcs.begin(), npcs.end(), [&](const auto& n) {
                return n.id == goal.returnNpcId && n.hp > 0 && n.canTalk;
            });
            if (npc == npcs.end()) continue;
            target = {npc->x, npc->y};
            radius = 24;
            arrived = npc->playerInDialogRange;
        }
        else
        {
            const auto point = quest::Nearest(m_questTargets.at(goal.objectId), m_player.x, m_player.y);
            if (!point) continue;
            target = {float(point->x), float(point->y)};
            radius = float(goal.radiusPx);
        }

        const float distance = std::hypot(target.x - m_player.x, target.y - m_player.y);
        if (goal.showArrow && distance > radius && !arrived && distance < closest)
        {
            closest = distance;
            arrowTarget = target;
        }
        const float x = target.x - m_camX;
        const float y = target.y - m_camY;
        if (goal.showCircle && x >= -radius && y >= -radius && x <= screenW + radius && y <= screenH + radius)
        {
            SDL_SetRenderDrawColor(m_renderer, 57, 32, 10, 200);
            drawQuestCircle(m_renderer, x, y, radius + 1);
            SDL_SetRenderDrawColor(m_renderer, 255, 215, 94, 230);
            drawQuestCircle(m_renderer, x, y, radius);
        }
    }
    if (closest < std::numeric_limits<float>::max())
        renderDirectionArrow(arrowTarget.x, arrowTarget.y, 0, screenW, screenH);
}
