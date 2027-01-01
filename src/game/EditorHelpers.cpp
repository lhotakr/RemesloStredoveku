#include "EditorHelpers.h"

#include <SDL_image.h>

static std::string ToLower(std::string s)
{
    std::transform(s.begin(), s.end(), s.begin(),
        [](unsigned char c) { return (char)std::tolower(c); });
    return s;
}

static std::string FileNameOnlyLower(const std::string& path)
{
    std::string s = path;
    const size_t p = s.find_last_of("/\\");
    if (p != std::string::npos)
        s = s.substr(p + 1);

    std::transform(s.begin(), s.end(), s.begin(),
        [](unsigned char c) { return (char)std::tolower(c); });

    return s;
}

const char* ObjectCategoryLabel(const gameobj::ObjectDef& o)
{
    if (!o.has_sprite) return "tech";

    const auto file = FileNameOnlyLower(o.sourceFile);
    if (file == "treeandstonesprites.json") return "nature";
    if (file == "castleobjects.json") return "castle";
    if (file == "houses.json" || file == "blatcebuildings.json") return "house";
    if (file == "decoration.json" || file == "blatcebridges.json" ||
        file == "blatcefences_v2.json" || file == "blatceprops.json" ||
        file == "blatceruins.json" || file == "piskovec_v3.json") return "decoration";
    return "object";
}

static std::vector<int> BuildVisibleSortedObjectIndices(
    const gameobj::ObjectCatalog& cat,
    const std::string& filter,
    const std::string& category)
{
    std::vector<int> out;
    const auto& defs = cat.Objects();

    for (int i = 0; i < (int)defs.size(); ++i)
    {
        const auto& o = defs[i];
        if (!o.has_sprite) continue;
        if (ObjectCategoryLabel(o) != category) continue;
        if (!ContainsNoCase(o.id + " " + o.name, filter) &&
            std::none_of(o.tags.begin(), o.tags.end(), [&](const auto& tag) { return ContainsNoCase(tag, filter); }))
            continue;

        out.push_back(i);
    }

    std::sort(out.begin(), out.end(),
        [&](int a, int b)
        {
            const auto& A = defs[a];
            const auto& B = defs[b];

            std::string an = A.name.empty() ? A.id : A.name;
            std::string bn = B.name.empty() ? B.id : B.name;

            an = ToLower(an);
            bn = ToLower(bn);

            if (an != bn) return an < bn;
            return ToLower(A.id) < ToLower(B.id);
        });

    return out;
}

std::vector<int> BuildNatureObjectIndices(
    const gameobj::ObjectCatalog& cat,
    const char* filter)
{
    return BuildVisibleSortedObjectIndices(cat, filter ? filter : "", "nature");
}

int FindNthTechObject(
    const gameobj::ObjectCatalog& cat,
    int nth,
    const char* filter)
{
    const std::string f = filter ? filter : "";
    const auto& defs = cat.Objects();
    int visibleIndex = 0;

    for (int i = 0; i < (int)defs.size(); ++i)
    {
        const auto& o = defs[i];
        if (!IsTechObject(o)) continue;
        if (!ContainsNoCase(o.id + " " + o.name, f)) continue;

        if (visibleIndex == nth)
            return i;

        ++visibleIndex;
    }

    return -1;
}

std::vector<int> BuildCastleObjectIndices(
    const gameobj::ObjectCatalog& cat,
    const char* filter)
{
    return BuildVisibleSortedObjectIndices(cat, filter ? filter : "", "castle");
}

std::vector<int> BuildDecorationObjectIndices(
    const gameobj::ObjectCatalog& cat,
    const char* filter)
{
    return BuildVisibleSortedObjectIndices(cat, filter ? filter : "", "decoration");
}

std::vector<int> BuildHouseObjectIndices(
    const gameobj::ObjectCatalog& cat,
    const char* filter)
{
    return BuildVisibleSortedObjectIndices(cat, filter ? filter : "", "house");
}

ImVec2 WorldToScreen(float worldX, float worldY, int camX, int camY, float zoom)
{
    return ImVec2(
        (worldX - (float)camX) * zoom,
        (worldY - (float)camY) * zoom
    );
}

void DrawObjectZones(SDL_Renderer* renderer, const gameobj::ObjectDef& def, int sx, int sy, float scale)
{
    auto draw = [&](const std::vector<SDL_Rect>& rects, SDL_Color color)
    {
        SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, 255);
        for (const SDL_Rect& r : rects)
            SDL_RenderDrawRect(renderer, &r);
    };
    draw(gameobj::GetWorldFadeRects(def, sx, sy, scale), {255, 220, 40});
    draw(gameobj::GetWorldWalkableRects(def, sx, sy, scale), {0, 220, 255});
    draw(gameobj::GetWorldColliderRects(def, sx, sy, scale), {255, 70, 70});
}

SDL_Texture* loadTextureFile(SDL_Renderer* renderer, const std::string& path)
{
    SDL_Surface* surf = IMG_Load(path.c_str());
    if (!surf)
        return nullptr;

    SDL_Texture* tex = SDL_CreateTextureFromSurface(renderer, surf);
    SDL_FreeSurface(surf);
    return tex;
}

uint32_t hash2d(int x, int y, uint32_t seed)
{
    uint32_t h = seed;
    h ^= static_cast<uint32_t>(x) + 0x9e3779b9u + (h << 6) + (h >> 2);
    h ^= static_cast<uint32_t>(y) + 0x9e3779b9u + (h << 6) + (h >> 2);
    return h;
}

bool ContainsNoCase(const std::string& haystack, const std::string& needle)
{
    if (needle.empty()) return true;
    return ToLower(haystack).find(ToLower(needle)) != std::string::npos;
}

bool IsTechObject(const gameobj::ObjectDef& o)
{
    return !o.has_sprite || o.HasTag("map_link") || o.HasTag("spawn");
}

int CountVisibleTechObjects(const gameobj::ObjectCatalog& cat, const std::string& filter)
{
    const auto& defs = cat.Objects();
    int count = 0;
    for (const auto& o : defs) {
        if (!IsTechObject(o)) continue;
        if (!ContainsNoCase(o.id + " " + o.name, filter)) continue;
        ++count;
    }
    return count;
}
