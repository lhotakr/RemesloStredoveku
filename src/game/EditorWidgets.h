#pragma once
#include "imgui.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

namespace editorwidgets
{
using json = nlohmann::json;
inline bool Text(const char* label, std::string& value, bool multiline = false, ImVec2 size = {-1, 150},
                 ImGuiInputTextFlags flags = 0)
{
    auto callback = [](ImGuiInputTextCallbackData* data)
    {
        auto& text = *static_cast<std::string*>(data->UserData);
        text.resize(data->BufTextLen);
        data->Buf = text.data();
        return 0;
    };
    value.reserve(std::max<size_t>(256, value.capacity()));
    flags |= ImGuiInputTextFlags_CallbackResize;
    bool changed = multiline
        ? ImGui::InputTextMultiline(label, value.data(), value.capacity() + 1, size, flags, callback, &value)
        : ImGui::InputText(label, value.data(), value.capacity() + 1, flags, callback, &value);
    if (changed) value.resize(std::strlen(value.c_str()));
    return changed;
}
inline void TextField(json& obj, const char* key, const char* label)
{
    auto value = obj.value(key, "");
    ImGui::PushID(key);
    ImGui::TextUnformatted(label); ImGui::SetNextItemWidth(-1);
    if (Text("##value", value)) obj[key] = value;
    ImGui::PopID();
}
inline void Number(json& obj, const char* key, const char* label, float fallback, float low, float high, bool integer = false)
{
    ImGui::PushID(key);
    ImGui::TextUnformatted(label); ImGui::SetNextItemWidth(-1);
    if (integer)
    {
        int value = obj.value(key, static_cast<int>(fallback));
        if (ImGui::InputInt("##value", &value)) obj[key] = std::clamp(value, static_cast<int>(low), static_cast<int>(high));
    }
    else
    {
        float value = obj.value(key, fallback);
        if (ImGui::SliderFloat("##value", &value, low, high, high <= 1 ? "%.2f" : "%.1f")) obj[key] = value;
    }
    ImGui::PopID();
}
inline void Check(json& obj, const char* key, const char* label, bool fallback = true)
{
    bool value = obj.value(key, fallback);
    if (ImGui::Checkbox(label, &value)) obj[key] = value;
}
inline bool Choice(json& obj, const char* key, const char* label, const std::vector<std::string>& choices, bool allowEmpty = true)
{
    const std::string value = obj.value(key, "");
    bool changed = false;
    ImGui::PushID(key); ImGui::TextUnformatted(label); ImGui::SetNextItemWidth(-1);
    if (ImGui::BeginCombo("##choice", value.empty() ? "—" : value.c_str()))
    {
        if (allowEmpty && ImGui::Selectable("—", value.empty())) { obj[key] = ""; changed = true; }
        for (const auto& choice : choices)
            if (ImGui::Selectable(choice.c_str(), choice == value)) { obj[key] = choice; changed = true; }
        ImGui::EndCombo();
    }
    ImGui::PopID();
    return changed;
}
template<class Draw>
void Object(json& parent, const char* key, Draw draw)
{
    auto value = parent.value(key, json::object());
    const auto before = value;
    ImGui::PushID(key);
    draw(value);
    ImGui::PopID();
    if (value != before) parent[key] = std::move(value);
}
inline void StringList(json& obj, const char* key, const char* label, const std::vector<std::string>& choices = {})
{
    ImGui::PushID(key);
    if (ImGui::TreeNodeEx(label, ImGuiTreeNodeFlags_DefaultOpen))
    {
        auto list = obj.value(key, json::array());
        const auto before = list;
        int remove = -1;
        for (size_t i = 0; i < list.size(); ++i)
        {
            ImGui::PushID(static_cast<int>(i));
            ImGui::SetNextItemWidth(std::max(40.0f, ImGui::GetContentRegionAvail().x - 72));
            auto text = list[i].get<std::string>();
            if (Text("##entry", text)) list[i] = text;
            ImGui::SameLine();
            if (ImGui::SmallButton("×")) remove = static_cast<int>(i);
            ImGui::PopID();
        }
        if (remove >= 0) list.erase(list.begin() + remove);
        if (choices.empty()) { if (ImGui::SmallButton("Přidat")) list.push_back("new_entry"); }
        else if (ImGui::BeginCombo("Přidat vztah", "Vyber postavu…"))
        {
            for (const auto& choice : choices)
                if (std::find(list.begin(), list.end(), json(choice)) == list.end() && ImGui::Selectable(choice.c_str())) list.push_back(choice);
            ImGui::EndCombo();
        }
        if (list != before) obj[key] = std::move(list);
        ImGui::TreePop();
    }
    ImGui::PopID();
}
// For extension fields and structured schedules; edits retain unknown metadata.
inline void Fields(json& value)
{
    if (value.is_object())
    {
        for (auto it = value.begin(); it != value.end(); ++it)
        {
            ImGui::PushID(it.key().c_str());
            if (it.value().is_structured())
            {
                if (ImGui::TreeNode(it.key().c_str())) { Fields(it.value()); ImGui::TreePop(); }
            }
            else if (it.value().is_string()) TextField(value, it.key().c_str(), it.key().c_str());
            else if (it.value().is_boolean()) Check(value, it.key().c_str(), it.key().c_str());
            else if (it.value().is_number_integer())
            {
                int n = it.value().get<int>();
                if (ImGui::InputInt(it.key().c_str(), &n)) it.value() = n;
            }
            else if (it.value().is_number())
            {
                float n = it.value().get<float>();
                if (ImGui::InputFloat(it.key().c_str(), &n)) it.value() = n;
            }
            ImGui::PopID();
        }
    }
    else if (value.is_array())
        for (size_t i = 0; i < value.size(); ++i)
        {
            ImGui::PushID(static_cast<int>(i));
            Fields(value[i]);
            ImGui::PopID();
        }
}
}
