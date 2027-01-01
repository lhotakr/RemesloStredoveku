#include "Campaign.h"

#include <algorithm>
#include <vector>
#include <cmath>

static bool AABB_Intersect(const SDL_Rect& a, const SDL_Rect& b)
{
    return (a.x < b.x + b.w) &&
        (a.x + a.w > b.x) &&
        (a.y < b.y + b.h) &&
        (a.y + a.h > b.y);
}
static SDL_Rect MakePlayerAABBAt(const Player& player, float testX, float testY)
{
    SDL_Rect r = player.worldAABB();

    const int curX = (int)std::lround(player.x);
    const int curY = (int)std::lround(player.y);

    const int newX = (int)std::lround(testX);
    const int newY = (int)std::lround(testY);

    r.x += (newX - curX);
    r.y += (newY - curY);
    return r;
}

static SDL_Rect ExpandRect(const SDL_Rect& r, int pad)
{
    SDL_Rect out = r;
    out.x -= pad;
    out.y -= pad;
    out.w += pad * 2;
    out.h += pad * 2;
    return out;
}

static SDL_Rect UnionRects(const std::vector<SDL_Rect>& rects)
{
    if (rects.empty())
        return SDL_Rect{ 0, 0, 0, 0 };

    int minX = rects[0].x;
    int minY = rects[0].y;
    int maxX = rects[0].x + rects[0].w;
    int maxY = rects[0].y + rects[0].h;

    for (size_t i = 1; i < rects.size(); ++i)
    {
        minX = std::min(minX, rects[i].x);
        minY = std::min(minY, rects[i].y);
        maxX = std::max(maxX, rects[i].x + rects[i].w);
        maxY = std::max(maxY, rects[i].y + rects[i].h);
    }


    return SDL_Rect{
        minX,
        minY,
        maxX - minX,
        maxY - minY
    };
}

static std::vector<SDL_Rect> GetWorldTerrainColliderRects(
    const TerrainTileset::TerrainTileDef& def,
    int wx,
    int wy,
    int tileSize)
{
    std::vector<SDL_Rect> out;

    if (!def.hasCollision)
        return out;

    for (const auto& rc : def.collisionRects)
    {
        SDL_Rect r{};
        r.x = wx + (int)std::lround(rc.x * tileSize);
        r.y = wy + (int)std::lround((1.0f - rc.y - rc.h) * tileSize);
        r.w = (int)std::lround(rc.w * tileSize);
        r.h = (int)std::lround(rc.h * tileSize);

        if (r.w > 0 && r.h > 0)
            out.push_back(r);
    }

    return out;
}

static std::vector<SDL_Rect> CollectWorldWalkableRectsFromObjects(
    const TileMap& map,
    const gameobj::ObjectCatalog& catalog)
{
    std::vector<SDL_Rect> out;

    for (int y = 0; y < map.height(); ++y)
    {
        for (int x = 0; x < map.width(); ++x)
        {
            const auto* def = map.getObjDefAt(catalog, x, y);
            if (!def || def->walkableRects.empty())
                continue;

            int wx = 0;
            int wy = 0;
            map.getObjPivotWorld(x, y, wx, wy);

            const float objScale = map.getObjScale(x, y) * def->scale;
            const auto rects = gameobj::GetWorldWalkableRects(*def, wx, wy, objScale);

            out.insert(out.end(), rects.begin(), rects.end());
        }
    }

    return out;
}

bool Campaign::wouldPlayerCollideWithTerrainAt(float testX, float testY) const
{
    const SDL_Rect playerRect = MakePlayerAABBAt(m_player, testX, testY);

    // sesbíráme v?echny pr?chozí zóny objekt? (mosty, lávky, mola...)
    const auto walkableRects =
        CollectWorldWalkableRectsFromObjects(m_map, m_objCatalog);

    for (int y = 0; y < m_map.height(); ++y)
    {
        for (int x = 0; x < m_map.width(); ++x)
        {
            const auto* def = m_tileset.collisionTileAt(m_map, x, y);
            if (!def || !def->hasCollision)
                continue;

            const int wx = x * m_tileSize;
            const int wy = y * m_tileSize;

            const auto rects = GetWorldTerrainColliderRects(*def, wx, wy, m_tileSize);
            const int baseId = m_map.get(x, y);
            const bool isWater = (baseId == 2);

            for (const SDL_Rect& c : rects)
            {
                if (!AABB_Intersect(playerRect, c))
                    continue;

                // voda m??e být p?ebita pr?chozí oblastí objektu (nap?. most)
                if (isWater)
                {
                    SDL_Rect overlap{};
                    if (SDL_IntersectRect(&playerRect, &c, &overlap))
                    {
                        if (gameobj::CoveredByWalkableRects(overlap, walkableRects))
                            continue;
                    }
                }

                return true;
            }
        }
    }

    return false;
}

bool Campaign::wouldPlayerCollideWithNPCsAt(float testX, float testY) const
{
    const SDL_Rect playerRect = MakePlayerAABBAt(m_player, testX, testY);

    const auto& npcs = m_npcManager.npcs();

    for (const auto& npc : npcs)
    {
        SDL_Rect npcRect{};
        npcRect.w = (int)std::lround(m_tileSize * 0.70f);
        npcRect.h = (int)std::lround(m_tileSize * 0.70f);

        npcRect.x = (int)std::lround(npc.x - npcRect.w * 0.5f);
        npcRect.y = (int)std::lround(npc.y - npcRect.h);

        if (AABB_Intersect(playerRect, npcRect))
            return true;
    }

    return false;
}

void Campaign::resolvePlayerVsObjects()
{
    auto testAndResolveAxis = [&](bool resolveX)
    {
        SDL_Rect pp = m_player.worldAABB();
        SDL_Rect broadPhase = ExpandRect(pp, 64);

        for (int y = 0; y < m_map.height(); ++y)
        {
            for (int x = 0; x < m_map.width(); ++x)
            {
                const auto* def = m_map.getObjDefAt(m_objCatalog, x, y);
                if (!def)
                    continue;

                int wx = 0;
                int wy = 0;
                m_map.getObjPivotWorld(x, y, wx, wy);

                const float objScale = m_map.getObjScale(x, y) * def->scale;
                const auto rects = gameobj::GetWorldColliderRects(*def, wx, wy, objScale);
                if (rects.empty() || !AABB_Intersect(broadPhase, UnionRects(rects)))
                    continue;

                const auto walkableRects = gameobj::GetWorldWalkableRects(*def, wx, wy, objScale);
                for (const SDL_Rect& c : rects)
                {
                    SDL_Rect overlap{};
                    if (!SDL_IntersectRect(&pp, &c, &overlap) || gameobj::CoveredByWalkableRects(overlap, walkableRects))
                        continue;

                    if (resolveX)
                    {
                        const int leftPen = (pp.x + pp.w) - c.x;
                        const int rightPen = (c.x + c.w) - pp.x;
                        m_player.x += static_cast<float>(leftPen < rightPen ? -leftPen : rightPen);
                    }
                    else
                    {
                        const int upPen = (pp.y + pp.h) - c.y;
                        const int downPen = (c.y + c.h) - pp.y;
                        m_player.y += static_cast<float>(upPen < downPen ? -upPen : downPen);
                    }
                    pp = m_player.worldAABB();
                    broadPhase = ExpandRect(pp, 64);
                }
            }
        }
    };

    testAndResolveAxis(true);
    testAndResolveAxis(false);
}

bool Campaign::wouldPlayerCollideWithObjectsAt(float testX, float testY) const
{
    const SDL_Rect playerRect = MakePlayerAABBAt(m_player, testX, testY);

    for (int y = 0; y < m_map.height(); ++y)
    {
        for (int x = 0; x < m_map.width(); ++x)
        {
            const auto* def = m_map.getObjDefAt(m_objCatalog, x, y);
            if (!def)
                continue;

            int wx = 0;
            int wy = 0;
            m_map.getObjPivotWorld(x, y, wx, wy);

            const float objScale = m_map.getObjScale(x, y) * def->scale;
            const auto rects = gameobj::GetWorldColliderRects(*def, wx, wy, objScale);
            if (rects.empty())
                continue;

            const auto walkableRects = gameobj::GetWorldWalkableRects(*def, wx, wy, objScale);
            for (const SDL_Rect& r : rects)
            {
                SDL_Rect overlap{};
                if (SDL_IntersectRect(&playerRect, &r, &overlap) && !gameobj::CoveredByWalkableRects(overlap, walkableRects))
                    return true;
            }
        }
    }

    return false;
}

void Campaign::clampPlayerToMap()
{
    SDL_Rect aabb = m_player.worldAABB();

    const int mapPixelW = m_map.width() * m_tileSize;
    const int mapPixelH = m_map.height() * m_tileSize;

    if (aabb.x < 0)
        m_player.x += (float)(-aabb.x);

    if (aabb.y < 0)
        m_player.y += (float)(-aabb.y);

    if (aabb.x + aabb.w > mapPixelW)
        m_player.x -= (float)((aabb.x + aabb.w) - mapPixelW);

    if (aabb.y + aabb.h > mapPixelH)
        m_player.y -= (float)((aabb.y + aabb.h) - mapPixelH);
}
