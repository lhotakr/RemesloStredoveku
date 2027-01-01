#include "Editor.h"
#include "EditorHelpers.h"
#include "PathUtils.h"


#include <algorithm>
#include <cmath>
#include <filesystem>
#include <map>
#include "imgui.h"

namespace fs = std::filesystem;


namespace
{
    void QuestText(const char* label, std::string& value, bool multiline = false)
    {
        char buffer[1024]{};
        strncpy_s(buffer, value.c_str(), _TRUNCATE);
        const bool changed = multiline
            ? ImGui::InputTextMultiline(label, buffer, sizeof(buffer), {0, ImGui::GetTextLineHeightWithSpacing() * 3})
            : ImGui::InputText(label, buffer, sizeof(buffer));
        if (changed) value = buffer;
    }

    constexpr float kQuestGraphQuestWidth = 260.0f;
    constexpr float kQuestGraphFlagWidth = 230.0f;
    constexpr float kQuestGraphNodeHeight = 86.0f;
    constexpr float kQuestGraphRowHeight = 132.0f;

    static float QuestClampFloat(float value, float minValue, float maxValue)
    {
        return std::max(minValue, std::min(value, maxValue));
    }

    static ImVec2 QuestAdd(const ImVec2& a, const ImVec2& b)
    {
        return ImVec2(a.x + b.x, a.y + b.y);
    }

    static ImVec2 QuestWorldToScreen(const ImVec2& canvasPos, float panX, float panY, float zoom, float x, float y)
    {
        return ImVec2(canvasPos.x + panX + x * zoom, canvasPos.y + panY + y * zoom);
    }

    static ImVec2 QuestScreenToWorld(const ImVec2& canvasPos, float panX, float panY, float zoom, const ImVec2& screen)
    {
        return ImVec2((screen.x - canvasPos.x - panX) / zoom, (screen.y - canvasPos.y - panY) / zoom);
    }

    static bool QuestPointInRect(const ImVec2& point, const ImVec2& min, const ImVec2& max)
    {
        return point.x >= min.x && point.y >= min.y && point.x <= max.x && point.y <= max.y;
    }

    static void DrawQuestGraphGrid(ImDrawList* drawList, const ImVec2& canvasPos, const ImVec2& canvasSize, float panX, float panY, float zoom)
    {
        const float gridStep = 48.0f * zoom;
        if (gridStep < 8.0f)
            return;

        float startX = std::fmod(panX, gridStep);
        float startY = std::fmod(panY, gridStep);
        if (startX < 0.0f) startX += gridStep;
        if (startY < 0.0f) startY += gridStep;

        const ImU32 gridColor = IM_COL32(64, 69, 78, 85);
        for (float x = startX; x < canvasSize.x; x += gridStep)
            drawList->AddLine(ImVec2(canvasPos.x + x, canvasPos.y), ImVec2(canvasPos.x + x, canvasPos.y + canvasSize.y), gridColor);

        for (float y = startY; y < canvasSize.y; y += gridStep)
            drawList->AddLine(ImVec2(canvasPos.x, canvasPos.y + y), ImVec2(canvasPos.x + canvasSize.x, canvasPos.y + y), gridColor);
    }

    static void DrawQuestLink(ImDrawList* drawList, const ImVec2& start, const ImVec2& end, ImU32 color, float zoom)
    {
        const float handle = 62.0f * zoom;
        drawList->AddBezierCubic(
            start,
            ImVec2(start.x + handle, start.y),
            ImVec2(end.x - handle, end.y),
            end,
            color,
            std::max(1.5f, 2.2f * zoom),
            20);
    }
}

void Editor::renderQuestEditor()
{
    if (!ImGui::Begin("Quest Editor"))
    {
        ImGui::End();
        return;
    }

    renderQuestEditorContents();
    ImGui::End();
}

void Editor::renderQuestEditorContents()
{
    if (ImGui::Button("Load quests")) loadQuests();
    ImGui::SameLine();
    if (ImGui::Button("Save quests")) saveQuests();
    ImGui::SameLine();
    if (ImGui::Button("New quest"))
    {
        EditorQuestDef q;
        q.id = "new_quest";
        for (int n = 2; questIdDuplicate(q.id); ++n)
            q.id = "new_quest_" + std::to_string(n);
        q.title = "New quest";
        m_questDefs.push_back(std::move(q));
        m_selectedQuestIndex = static_cast<int>(m_questDefs.size()) - 1;
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(m_selectedQuestIndex < 0 || m_selectedQuestIndex >= int(m_questDefs.size()));
    if (ImGui::Button("Delete quest"))
    {
        m_questDefs.erase(m_questDefs.begin() + m_selectedQuestIndex);
        m_selectedQuestIndex = std::min(m_selectedQuestIndex, int(m_questDefs.size()) - 1);
        m_lastIoStatus = "Quest deleted.";
    }
    ImGui::EndDisabled();

    if (ImGui::BeginListBox("##quests", {-1, ImGui::GetTextLineHeightWithSpacing() * 5.5f}))
    {
        for (int i = 0; i < int(m_questDefs.size()); ++i)
        {
            const auto& q = m_questDefs[i];
            ImGui::PushID(i);
            if (ImGui::Selectable((q.title + "  [" + q.id + "]").c_str(), i == m_selectedQuestIndex))
                m_selectedQuestIndex = i;
            ImGui::PopID();
        }
        ImGui::EndListBox();
    }

    if (m_selectedQuestIndex < 0 || m_selectedQuestIndex >= int(m_questDefs.size()))
    {
        ImGui::TextDisabled("No quest selected.");
        return;
    }

    auto& q = m_questDefs[m_selectedQuestIndex];
    ImGui::PushID(m_selectedQuestIndex);
    QuestText("Quest ID", q.id);
    QuestText("Title", q.title);
    QuestText("Description", q.description, true);
    renderQuestGoal(q);
    renderQuestDialogueLinks(q);

    if (ImGui::CollapsingHeader("Příznaky úkolu"))
    {
        if (!q.id.empty() && q.startedFlag.empty() && q.readyFlag.empty() && q.doneFlag.empty() &&
            ImGui::SmallButton("Vytvořit příznaky podle ID úkolu"))
        {
            const auto prefix = "quest_" + q.id;
            q.startedFlag = prefix + "_started";
            q.readyFlag = prefix + "_ready";
            q.doneFlag = prefix + "_done";
        }
        QuestText("Started flag", q.startedFlag);
        QuestText("Ready flag", q.readyFlag);
        QuestText("Done flag", q.doneFlag);
    }
    ImGui::PopID();
    if (ImGui::CollapsingHeader("Quest graph"))
        renderQuestNodeEditor();
}

void Editor::renderQuestGoal(EditorQuestDef& q)
{
    ImGui::SeparatorText("Cíl úkolu");
    bool enabled = q.goal.has_value();
    if (ImGui::Checkbox("Návštěva objektu na mapě", &enabled))
    {
        if (enabled)
            q.goal.emplace().map = fs::path(m_mapPath).filename().string();
        else
            q.goal.reset();
    }
    if (!q.goal) return;
    auto& goal = *q.goal;

    if (ImGui::BeginCombo("Mapa", goal.map.c_str()))
    {
        for (const auto& entry : fs::directory_iterator(pathutils::MapsDir()))
        {
            if (entry.path().extension() != ".rvm") continue;
            const auto name = entry.path().filename().string();
            if (ImGui::Selectable(name.c_str(), goal.map == name))
                goal.map = name;
        }
        ImGui::EndCombo();
    }

    // Inspect the live draft when possible. Browsing another map must not replace it.
    const bool current = fs::path(m_mapPath).filename() == goal.map;
    if (!current && ImGui::SmallButton("Obnovit objekty z mapy"))
        m_questPreviewPath.clear();
    if (!current && m_questPreviewPath != goal.map)
    {
        m_questPreviewPath = goal.map;
        TileMap preview(1, 1, 32);
        const auto path = (pathutils::MapsDir() / fs::path(goal.map).filename()).string();
        readNpcSpawns(path, m_questPreviewNpcs);
        if (!preview.loadFromFile(path))
            preview = TileMap(1, 1, 32);
        m_questPreviewMap = std::move(preview);
    }
    const auto& map = current ? m_map : m_questPreviewMap;
    const auto* target = m_objCatalog.FindById(goal.objectId);
    const std::string preview = target ? target->name + "  [" + goal.objectId + "]" : goal.objectId;
    const bool picking = ImGui::BeginCombo("Objekt", preview.empty() ? "Vyber objekt..." : preview.c_str());
    std::map<std::string, int> counts;
    int count = 0, firstX = 0, firstY = 0;
    for (int y = 0; y < map.height(); ++y)
    {
        for (int x = 0; x < map.width(); ++x)
        {
            const auto& id = map.getObjId(x, y);
            if (id.empty() || id == "0") continue;
            if (picking) ++counts[id];
            if (id != goal.objectId) continue;
            if (count++ == 0) { firstX = x; firstY = y; }
        }
    }
    if (picking)
    {
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##object_filter", "Hledej podle názvu nebo ID", m_questObjectFilter, sizeof(m_questObjectFilter));
        for (bool placed : {true, false})
        {
            ImGui::SeparatorText(placed ? "Na mapě" : "Další objekty v katalogu");
            for (const auto& def : m_objCatalog.Objects())
            {
                if (placed != counts.contains(def.id)) continue;
                if (!ContainsNoCase(def.name, m_questObjectFilter) && !ContainsNoCase(def.id, m_questObjectFilter)) continue;
                const auto label = def.name + "  [" + def.id + "]" + (placed ? "  × " + std::to_string(counts.at(def.id)) : "");
                if (ImGui::Selectable(label.c_str(), def.id == goal.objectId))
                {
                    goal.objectId = def.id;
                    m_questObjectFilter[0] = '\0';
                }
            }
        }
        ImGui::EndCombo();
    }
    if (!target || !count)
        ImGui::TextColored({1, .65f, .28f, 1}, "Vybraný objekt na mapě chybí.");
    else
        ImGui::TextDisabled("První výskyt (%d, %d)   •   Platí pro všechny výskyty (%d)", firstX, firstY, count);

    ImGui::DragInt("Dosah (px)", &goal.radiusPx, 1, 1, 1024, "%d", ImGuiSliderFlags_AlwaysClamp);
    ImGui::TextWrapped("Po přiblížení k objektu se úkol automaticky připraví k odevzdání.");
    QuestText("Cesta k objektu", goal.visitText);
    QuestText("Po vyzvednutí", goal.returnText);

    ImGui::SeparatorText("Značení cíle ve hře");
    ImGui::Checkbox("Směrová šipka", &goal.showArrow);
    ImGui::SameLine();
    ImGui::Checkbox("Kruh kolem cíle", &goal.showCircle);
    const auto& npcs = current ? m_npcSpawns : m_questPreviewNpcs;
    const auto npc = std::find_if(npcs.begin(), npcs.end(), [&](const auto& n) { return n.id == goal.returnNpcId; });
    const auto npcLabel = [](const NpcSpawn& n) { return n.name + " " + n.surname + "  [" + n.id + "]"; };
    const auto selected = goal.returnNpcId.empty() ? std::string("Bez značení návratu")
        : npc == npcs.end() ? goal.returnNpcId : npcLabel(*npc);
    if (ImGui::BeginCombo("Návrat k NPC", selected.c_str()))
    {
        if (ImGui::Selectable("Bez značení návratu", goal.returnNpcId.empty()))
            goal.returnNpcId.clear();
        for (const auto& n : npcs)
            if (!n.id.empty() && ImGui::Selectable(npcLabel(n).c_str(), n.id == goal.returnNpcId))
                goal.returnNpcId = n.id;
        ImGui::EndCombo();
    }
    if (!goal.returnNpcId.empty() && npc == npcs.end())
        ImGui::TextColored({1, .65f, .28f, 1}, "NPC pro návrat na této mapě chybí.");
    ImGui::TextWrapped("Po návštěvě objektu se značení přesune k vybranému NPC. Odevzdání nastav v rozhovoru.");
}

void Editor::renderQuestDialogueLinks(const EditorQuestDef& q)
{
    ImGui::SeparatorText("Rozhovory");
    auto links = [&](const char* label, const std::string& flag)
    {
        ImGui::PushID(label);
        ImGui::TextUnformatted(label);
        bool found = false;
        for (int d = 0; d < int(m_dialogDefs.size()) && !flag.empty(); ++d)
        {
            const auto& dialog = m_dialogDefs[d];
            for (int n = 0; n < int(dialog.nodes.size()); ++n)
            {
                const auto& node = dialog.nodes[n];
                const auto setsFlag = [&](const EditorDialogChoice& choice) {
                    return choice.setFlag == flag || std::find(choice.setFlags.begin(), choice.setFlags.end(), flag) != choice.setFlags.end();
                };
                if (std::none_of(node.choices.begin(), node.choices.end(), setsFlag)) continue;
                if (!found) ImGui::SameLine();
                found = true;
                const std::string button = node.speaker + "  /  " + dialog.dialogId + "  /  " + node.id;
                if (ImGui::SmallButton(button.c_str()))
                {
                    selectDialog(d);
                    selectDialogNode(n);
                    m_selectDialogsTab = true;
                }
                if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", node.text.c_str());
            }
        }
        if (!found)
        {
            ImGui::SameLine();
            ImGui::TextDisabled("Bez navázaného dialogu");
        }
        ImGui::PopID();
    };
    links("Zadání", q.startedFlag);
    links("Odevzdání", q.doneFlag);
}

void Editor::renderQuestNodeEditor()
{
    ImGui::Separator();

    if (ImGui::SmallButton("Reset view##quest_graph"))
    {
        m_questGraphPanX = 32.0f;
        m_questGraphPanY = 42.0f;
        m_questGraphZoom = 1.0f;
    }
    if (ImGui::IsItemHovered())
        ImGui::SetItemTooltip("Reset graph pan and zoom.");

    const float canvasHeight = 280.0f;
    if (!ImGui::BeginChild("QuestNodeGraphCanvas", ImVec2(0.0f, canvasHeight), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse))
    {
        ImGui::EndChild();
        return;
    }

    ImGuiIO& io = ImGui::GetIO();
    ImDrawList* drawList = ImGui::GetWindowDrawList();
    const ImVec2 canvasPos = ImGui::GetCursorScreenPos();
    ImVec2 canvasSize = ImGui::GetContentRegionAvail();
    canvasSize.x = std::max(canvasSize.x, 64.0f);
    canvasSize.y = std::max(canvasSize.y, 64.0f);
    const ImVec2 canvasMax = QuestAdd(canvasPos, canvasSize);
    const bool canvasHovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) &&
        QuestPointInRect(io.MousePos, canvasPos, canvasMax);

    if (canvasHovered && io.MouseWheel != 0.0f)
    {
        const float oldZoom = m_questGraphZoom;
        const ImVec2 mouseWorld = QuestScreenToWorld(canvasPos, m_questGraphPanX, m_questGraphPanY, oldZoom, io.MousePos);
        m_questGraphZoom = QuestClampFloat(m_questGraphZoom + io.MouseWheel * 0.08f, 0.55f, 1.65f);
        m_questGraphPanX = io.MousePos.x - canvasPos.x - mouseWorld.x * m_questGraphZoom;
        m_questGraphPanY = io.MousePos.y - canvasPos.y - mouseWorld.y * m_questGraphZoom;
    }

    drawList->AddRectFilled(canvasPos, canvasMax, IM_COL32(26, 28, 33, 255));
    DrawQuestGraphGrid(drawList, canvasPos, canvasSize, m_questGraphPanX, m_questGraphPanY, m_questGraphZoom);
    drawList->PushClipRect(canvasPos, canvasMax, true);

    struct QuestHitRect
    {
        int questIndex = -1;
        ImVec2 min;
        ImVec2 max;
    };

    std::vector<QuestHitRect> hitRects;
    hitRects.reserve(m_questDefs.size() * 4);

    const float zoom = m_questGraphZoom;
    const float fontSize = ImGui::GetFontSize() * QuestClampFloat(zoom, 0.75f, 1.25f);
    const ImU32 textColor = IM_COL32(235, 238, 245, 255);
    const ImU32 mutedTextColor = IM_COL32(170, 178, 190, 255);
    const ImU32 linkColor = IM_COL32(116, 173, 245, 210);

    auto drawQuestNode = [&](int questIndex, float x, float y, float width, const char* label, const std::string& value, ImU32 fillColor, ImU32 accentColor)
    {
        const ImVec2 min = QuestWorldToScreen(canvasPos, m_questGraphPanX, m_questGraphPanY, zoom, x, y);
        const ImVec2 max = QuestAdd(min, ImVec2(width * zoom, kQuestGraphNodeHeight * zoom));
        const float rounding = std::max(3.0f, 7.0f * zoom);
        const bool selected = (questIndex == m_selectedQuestIndex);

        drawList->AddRectFilled(min, max, fillColor, rounding);
        drawList->AddRectFilled(min, ImVec2(max.x, min.y + 24.0f * zoom), accentColor, rounding);
        drawList->AddRect(min, max, selected ? IM_COL32(112, 175, 255, 255) : IM_COL32(88, 96, 110, 255), rounding, 0, selected ? 2.5f : 1.0f);

        const ImVec4 clipRect(min.x + 10.0f * zoom, min.y, max.x - 10.0f * zoom, max.y);
        drawList->AddText(
            ImGui::GetFont(),
            fontSize,
            ImVec2(min.x + 10.0f * zoom, min.y + 5.0f * zoom),
            IM_COL32(255, 255, 255, 255),
            label,
            nullptr,
            0.0f,
            &clipRect);

        const std::string displayValue = value.empty() ? std::string("(empty)") : value;
        drawList->AddText(
            ImGui::GetFont(),
            fontSize,
            ImVec2(min.x + 10.0f * zoom, min.y + 36.0f * zoom),
            value.empty() ? IM_COL32(255, 135, 135, 255) : textColor,
            displayValue.c_str(),
            nullptr,
            0.0f,
            &clipRect);

        hitRects.push_back(QuestHitRect{ questIndex, min, max });
        return std::pair<ImVec2, ImVec2>(min, max);
    };

    for (int i = 0; i < (int)m_questDefs.size(); ++i)
    {
        const auto& q = m_questDefs[i];
        const float y = 22.0f + i * kQuestGraphRowHeight;
        const float questX = 24.0f;
        const float startedX = 342.0f;
        const float readyX = 622.0f;
        const float doneX = 902.0f;

        const auto questRect = std::pair<ImVec2, ImVec2>(
            QuestWorldToScreen(canvasPos, m_questGraphPanX, m_questGraphPanY, zoom, questX, y),
            QuestWorldToScreen(canvasPos, m_questGraphPanX, m_questGraphPanY, zoom, questX + kQuestGraphQuestWidth, y + kQuestGraphNodeHeight));
        const auto startedRect = std::pair<ImVec2, ImVec2>(
            QuestWorldToScreen(canvasPos, m_questGraphPanX, m_questGraphPanY, zoom, startedX, y),
            QuestWorldToScreen(canvasPos, m_questGraphPanX, m_questGraphPanY, zoom, startedX + kQuestGraphFlagWidth, y + kQuestGraphNodeHeight));
        const auto readyRect = std::pair<ImVec2, ImVec2>(
            QuestWorldToScreen(canvasPos, m_questGraphPanX, m_questGraphPanY, zoom, readyX, y),
            QuestWorldToScreen(canvasPos, m_questGraphPanX, m_questGraphPanY, zoom, readyX + kQuestGraphFlagWidth, y + kQuestGraphNodeHeight));
        const auto doneRect = std::pair<ImVec2, ImVec2>(
            QuestWorldToScreen(canvasPos, m_questGraphPanX, m_questGraphPanY, zoom, doneX, y),
            QuestWorldToScreen(canvasPos, m_questGraphPanX, m_questGraphPanY, zoom, doneX + kQuestGraphFlagWidth, y + kQuestGraphNodeHeight));

        DrawQuestLink(drawList, ImVec2(questRect.second.x, (questRect.first.y + questRect.second.y) * 0.5f), ImVec2(startedRect.first.x, (startedRect.first.y + startedRect.second.y) * 0.5f), linkColor, zoom);
        DrawQuestLink(drawList, ImVec2(startedRect.second.x, (startedRect.first.y + startedRect.second.y) * 0.5f), ImVec2(readyRect.first.x, (readyRect.first.y + readyRect.second.y) * 0.5f), linkColor, zoom);
        DrawQuestLink(drawList, ImVec2(readyRect.second.x, (readyRect.first.y + readyRect.second.y) * 0.5f), ImVec2(doneRect.first.x, (doneRect.first.y + doneRect.second.y) * 0.5f), linkColor, zoom);

        const std::string questValue = q.title.empty() ? q.id : q.title + " [" + q.id + "]";
        drawQuestNode(i, questX, y, kQuestGraphQuestWidth, "Quest", questValue, IM_COL32(35, 38, 44, 255), IM_COL32(50, 57, 68, 255));
        drawQuestNode(i, startedX, y, kQuestGraphFlagWidth, "Started flag", q.startedFlag, q.startedFlag.empty() ? IM_COL32(62, 40, 42, 255) : IM_COL32(34, 52, 43, 255), IM_COL32(48, 116, 74, 255));
        drawQuestNode(i, readyX, y, kQuestGraphFlagWidth, "Ready flag", q.readyFlag, q.readyFlag.empty() ? IM_COL32(62, 40, 42, 255) : IM_COL32(42, 47, 64, 255), IM_COL32(94, 117, 196, 255));
        drawQuestNode(i, doneX, y, kQuestGraphFlagWidth, "Done flag", q.doneFlag, q.doneFlag.empty() ? IM_COL32(62, 40, 42, 255) : IM_COL32(51, 47, 35, 255), IM_COL32(183, 137, 58, 255));
    }

    if (m_questDefs.empty())
    {
        drawList->AddText(
            ImVec2(canvasPos.x + 20.0f, canvasPos.y + 20.0f),
            mutedTextColor,
            "No quests loaded.");
    }

    drawList->PopClipRect();

    for (int i = 0; i < (int)hitRects.size(); ++i)
    {
        const auto& hit = hitRects[i];
        ImGui::PushID(i);
        ImGui::SetCursorScreenPos(hit.min);
        ImGui::InvisibleButton("quest_graph_node", ImVec2(std::max(1.0f, hit.max.x - hit.min.x), std::max(1.0f, hit.max.y - hit.min.y)), ImGuiButtonFlags_MouseButtonLeft);
        if (ImGui::IsItemClicked(ImGuiMouseButton_Left))
            m_selectedQuestIndex = hit.questIndex;
        if (ImGui::IsItemHovered())
            ImGui::SetItemTooltip("Click to select quest.");
        ImGui::PopID();
    }

    if (canvasHovered && ImGui::IsMouseDragging(ImGuiMouseButton_Middle, 0.0f))
    {
        m_questGraphPanX += io.MouseDelta.x;
        m_questGraphPanY += io.MouseDelta.y;
    }

    if (canvasHovered &&
        ImGui::IsMouseDragging(ImGuiMouseButton_Right, 0.0f) &&
        !ImGui::IsAnyItemActive())
    {
        m_questGraphPanX += io.MouseDelta.x;
        m_questGraphPanY += io.MouseDelta.y;
    }

    ImGui::SetCursorScreenPos(canvasPos);
    ImGui::Dummy(canvasSize);
    ImGui::EndChild();
}

bool Editor::loadQuests()
{
    const auto path = pathutils::DataDir() / "quests" / "quests.json";
    if (!quest::Load(path.string(), m_questDefs, m_lastIoStatus))
        return false;
    m_questPreviewPath.clear();
    m_selectedQuestIndex = m_questDefs.empty() ? -1 : 0;
    m_lastIoStatus = "Quests loaded";
    return true;
}

bool Editor::saveQuests()
{
    for (int i = 0; i < int(m_questDefs.size()); ++i)
    {
        const auto& q = m_questDefs[i];
        if (q.id.empty() || questIdDuplicate(q.id, i))
        {
            m_selectedQuestIndex = i;
            m_lastIoStatus = "Každý úkol potřebuje unikátní ID.";
            return false;
        }
        if (q.goal && (q.goal->map.empty() || q.goal->objectId.empty() || q.startedFlag.empty() ||
            q.readyFlag.empty() || q.doneFlag.empty() || q.startedFlag == q.readyFlag ||
            q.startedFlag == q.doneFlag || q.readyFlag == q.doneFlag))
        {
            m_selectedQuestIndex = i;
            m_lastIoStatus = q.id + " – vyber mapu, objekt a tři různé příznaky úkolu.";
            return false;
        }
    }
    const auto path = pathutils::DataDir() / "quests" / "quests.json";
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    if (!quest::Save(path.string(), m_questDefs, m_lastIoStatus))
        return false;
    m_lastIoStatus = "Quests saved";
    return true;
}

int Editor::findQuestIndexById(const std::string& questId) const
{
    for (int i = 0; i < (int)m_questDefs.size(); ++i)
    {
        if (m_questDefs[i].id == questId)
            return i;
    }
    return -1;
}

bool Editor::questIdDuplicate(const std::string& questId, int ignoreIndex) const
{
    if (questId.empty())
        return false;

    for (int i = 0; i < (int)m_questDefs.size(); ++i)
    {
        if (i == ignoreIndex)
            continue;

        if (m_questDefs[i].id == questId)
            return true;
    }

    return false;
}
