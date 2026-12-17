#include "Editor.h"
#include "PathUtils.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

namespace fs = std::filesystem;

namespace
{
    ImVec2 MapSize(const TileMap& map)
    {
        return {float(map.width() * map.tileSize()), float(map.height() * map.tileSize())};
    }

    ImVec2 CameraOrigin(ImVec2 center, ImVec2 size, float zoom)
    {
        // TerrainRenderer uses integer camera coordinates. Match them for picking too.
        return {std::round(center.x - size.x * .5f / zoom), std::round(center.y - size.y * .5f / zoom)};
    }
}

bool Editor::openSequenceMap(const std::string& map)
{
    std::string requested = map;
    if (requested.empty() && m_selectedSequenceIndex >= 0 && m_selectedSequenceIndex < int(m_sequences.size()))
    {
        // Prefer the last load_map up to this node. Before the first one, offer the first map in the sequence.
        const auto& nodes = m_sequences[m_selectedSequenceIndex].nodes;
        for (int i = 0; i < int(nodes.size()); ++i)
        {
            for (const auto& action : nodes[i].actions)
                if (action.type == "load_map")
                    requested = action.data.value("map", action.data.value("path", std::string()));
            if (i >= m_selectedSequenceNodeIndex && !requested.empty()) break;
        }
    }
    if (requested.empty()) requested = m_sequenceMapPath.empty() ? m_mapPath : m_sequenceMapPath;
    const auto path = sequence::ResolveMapPath(requested).string();
    if (path.empty()) return false;
    if (path != m_sequenceMapPath)
    {
        TileMap loaded(1, 1, 32);
        if (!loaded.loadFromFile(path))
        {
            m_lastIoStatus = "Mapu nelze načíst: " + path;
            return false;
        }
        if (!m_sequenceMapDrafts.contains(path))
        {
            std::vector<sequence::SequenceMarker> markers;
            if (!sequence::LoadMarkersForMap(path, markers, &m_lastIoStatus)) return false;
            m_sequenceSavedMapMarkers[path] = markers;
            m_sequenceMapDrafts[path] = std::move(markers);
        }
        m_sequenceMap = std::move(loaded);
        m_sequenceMapPath = path;
        m_sequenceMapFit = true;
        m_sequenceMapSelection = -1;
    }
    stopSequencePreview();
    m_sequenceMapView = true;
    m_sequenceDraggingImageLayer = m_sequenceDraggingMarker = -1;
    m_sequenceMarkerTool = 0;
    if (m_sequenceSelectionKind != SequenceEditorSelectionKind::Action)
        m_sequenceSelectionKind = SequenceEditorSelectionKind::MapMarker;
    return true;
}

void Editor::selectSequenceMapMarker(int index, bool center)
{
    const auto& marker = m_sequenceMapDrafts.at(m_sequenceMapPath)[index];
    m_sequenceMapSelection = index;
    if (m_sequencePickMarkerMode) assignSequenceMarkerToAction(marker.id);
    else m_sequenceSelectionKind = SequenceEditorSelectionKind::MapMarker;
    if (center)
    {
        stopSequencePreview();
        m_sequenceMapFit = false;
        m_sequenceMapCenter = {marker.x, marker.y};
        m_sequenceMapZoom = std::max(1.0f, m_sequenceMapZoom);
    }
}

void Editor::renderSequenceMapBrowser()
{
    ImGui::SeparatorText("Body mapy");
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##map_filter", "Hledat bod...", m_sequenceMarkerFilter, sizeof(m_sequenceMarkerFilter));
    const auto& markers = m_sequenceMapDrafts.at(m_sequenceMapPath);
    if (ImGui::BeginListBox("##map_markers", {-1, 155}))
    {
        for (int i = 0; i < int(markers.size()); ++i)
            if (markers[i].id.find(m_sequenceMarkerFilter) != std::string::npos &&
                ImGui::Selectable(markers[i].id.c_str(), m_sequenceMapSelection == i))
                selectSequenceMapMarker(i, true);
        ImGui::EndListBox();
    }
}

void Editor::renderSequenceMapTools()
{
    if (m_sequencePreviewCampaign)
    {
        if (ImGui::Button("Upravit body mapy")) stopSequencePreview();
        return;
    }
    if (m_sequencePickSequenceIndex != m_selectedSequenceIndex || m_sequencePickNodeIndex != m_selectedSequenceNodeIndex)
        m_sequencePickMarkerMode = false;
    if (ImGui::GetContentRegionAvail().x > 500) ImGui::SameLine();
    ImGui::SetNextItemWidth(145);
    if (ImGui::BeginCombo("##map_file", fs::path(m_sequenceMapPath).filename().string().c_str()))
    {
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator(pathutils::MapsDir(), ec))
            if (entry.path().extension() == ".rvm" && ImGui::Selectable(entry.path().filename().string().c_str(),
                m_sequenceMapPath == entry.path().string())) openSequenceMap(entry.path().string());
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    if (ImGui::Button("+ Bod")) { m_sequenceMarkerTool = 1; m_sequencePickMarkerMode = false; }
    ImGui::SameLine();
    if (ImGui::Button("Zobrazit body")) m_sequenceMapFit = true;
    if (m_sequenceMarkerTool || m_sequencePickMarkerMode)
    {
        ImGui::SetNextItemWidth(160);
        ImGui::InputText("ID bodu", m_sequenceMarkerId, sizeof(m_sequenceMarkerId));
        ImGui::SameLine();
        ImGui::TextDisabled(m_sequencePickMarkerMode ? "Vyberte bod nebo klikněte do mapy." : "Klikněte do mapy. Esc zruší vložení.");
    }
    else ImGui::TextDisabled("Body táhněte levým tlačítkem, mapu pravým. Kolečko přibližuje.");
}

void Editor::renderSequenceMapTerrain(ImVec2 size)
{
    const auto extent = MapSize(m_sequenceMap);
    if (m_sequenceMapFit)
    {
        const auto& markers = m_sequenceMapDrafts.at(m_sequenceMapPath);
        ImVec2 lo{}, hi = extent;
        if (!markers.empty())
        {
            lo = hi = {markers.front().x, markers.front().y};
            for (const auto& marker : markers)
            {
                lo.x = std::min(lo.x, marker.x);
                lo.y = std::min(lo.y, marker.y);
                hi.x = std::max(hi.x, marker.x);
                hi.y = std::max(hi.y, marker.y);
            }
        }
        m_sequenceMapCenter = {(lo.x + hi.x) * .5f, (lo.y + hi.y) * .5f};
        // Whole screen pixels per tile prevent gaps between separately rendered tiles.
        const float fit = std::min(size.x / (hi.x - lo.x + 96), size.y / (hi.y - lo.y + 96));
        const float tile = float(m_sequenceMap.tileSize());
        m_sequenceMapZoom = std::clamp(std::floor(fit * tile), 1.f, 2.f * tile) / tile;
        m_sequenceMapFit = false;
    }

    const auto camera = CameraOrigin(m_sequenceMapCenter, size, m_sequenceMapZoom);
    const int tile = m_sequenceMap.tileSize();
    // Clip to real terrain and avoid visiting tiles outside the map at distant zoom levels.
    const int x = std::max(0, int(camera.x)), y = std::max(0, int(camera.y));
    const int w = std::min(int(extent.x), int(camera.x + std::ceil(size.x / m_sequenceMapZoom))) - x;
    const int h = std::min(int(extent.y), int(camera.y + std::ceil(size.y / m_sequenceMapZoom))) - y;
    if (w <= 0 || h <= 0) return;
    SDL_RenderSetScale(m_renderer, m_sequenceMapZoom, m_sequenceMapZoom);
    SDL_Rect viewport{x - int(camera.x), y - int(camera.y), w, h};
    SDL_RenderSetViewport(m_renderer, &viewport);
    TerrainRenderer::View view{x, y, tile, w, h};
    m_terrainRenderer.renderTerrain(m_renderer, m_tileset, m_sequenceMap, view);
    for (int row = std::max(0, y / tile - 4); row < std::min(m_sequenceMap.height(), (y + h) / tile + 6); ++row)
        for (int col = std::max(0, x / tile - 4); col < std::min(m_sequenceMap.width(), (x + w) / tile + 6); ++col)
        {
            const auto* def = m_sequenceMap.getObjDefAt(m_objCatalog, col, row);
            if (!def || !def->has_sprite) continue;
            if (auto* texture = textureForObject(*def))
            {
                int wx, wy;
                m_sequenceMap.getObjPivotWorld(col, row, wx, wy);
                gameobj::RenderObjectAtPivot(m_renderer, texture, *def, wx - x, wy - y,
                    def->scale * m_sequenceMap.getObjScale(col, row));
            }
        }
    SDL_RenderSetScale(m_renderer, 1.f, 1.f);
    SDL_RenderSetViewport(m_renderer, nullptr);
}

void Editor::renderSequenceMapViewport(ImVec2 pos, ImVec2 size)
{
    ImGui::InvisibleButton("SequenceMapCanvas", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    const auto extent = MapSize(m_sequenceMap);
    const auto camera = CameraOrigin(m_sequenceMapCenter, size, m_sequenceMapZoom);
    const ImVec2 origin{pos.x - camera.x * m_sequenceMapZoom, pos.y - camera.y * m_sequenceMapZoom};
    auto* draw = ImGui::GetWindowDrawList();
    draw->PushClipRect(pos, {pos.x + size.x, pos.y + size.y}, true);
    handleSequencePointInput(origin, m_sequenceMapZoom, extent);
    draw->PopClipRect();

    const auto& io = ImGui::GetIO();
    if (m_sequenceDraggingMarker >= 0) return;
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Right))
    {
        m_sequenceMapCenter.x -= io.MouseDelta.x / m_sequenceMapZoom;
        m_sequenceMapCenter.y -= io.MouseDelta.y / m_sequenceMapZoom;
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    }
    if (ImGui::IsItemHovered() && io.MouseWheel != 0)
    {
        const float tile = float(m_sequenceMap.tileSize());
        const float pixels = m_sequenceMapZoom * tile * std::pow(1.25f, io.MouseWheel);
        const float step = io.MouseWheel > 0 ? std::ceil(pixels) : std::floor(pixels);
        const float next = std::clamp(step, 1.f, 8.f * tile) / tile;
        m_sequenceMapCenter.x = (io.MousePos.x - origin.x) / m_sequenceMapZoom - (io.MousePos.x - pos.x - size.x * .5f) / next;
        m_sequenceMapCenter.y = (io.MousePos.y - origin.y) / m_sequenceMapZoom - (io.MousePos.y - pos.y - size.y * .5f) / next;
        m_sequenceMapZoom = next;
    }
    m_sequenceMapCenter.x = std::clamp(m_sequenceMapCenter.x, 0.f, extent.x);
    m_sequenceMapCenter.y = std::clamp(m_sequenceMapCenter.y, 0.f, extent.y);
}
