#include "SequenceTextOverlay.h"

#include "game/sequence/SequenceRuntime.h"

#include <algorithm>
#include <cfloat>

namespace sequenceui
{
const TextFont& FindTextFont(const std::string& id)
{
    for (const auto& font : TextFonts)
        if (id == font.id) return font;
    return TextFonts[0];
}

void DrawSequenceText(ImDrawList& draw, ImVec2 position, ImVec2 size,
                      const std::string& text, const sequence::TextStyle& style)
{
    if (text.empty() || size.x <= 1.0f || size.y <= 1.0f) return;

    ImFont* font = medieval::UI::Get().font(FindTextFont(style.font).role);
    if (!font) font = ImGui::GetFont();
    const float scale = std::min(size.x / 1920.0f, size.y / 1080.0f);
    const float padX = 12.0f * scale;
    const float padY = 7.0f * scale;
    const float availableWidth = size.x - 2.0f * padX;
    const float availableHeight = size.y - 2.0f * padY;
    const float wrapWidth = std::min(availableWidth, size.x * style.wrapWidth);
    float fontSize = std::max(1.0f, style.fontSize * scale);
    const char* start = text.data();
    const char* end = start + text.size();
    ImVec2 measured = font->CalcTextSizeA(fontSize, FLT_MAX, wrapWidth, start, end);
    while ((measured.y > availableHeight || measured.x > availableWidth) && fontSize > 1.0f)
    {
        fontSize = std::max(1.0f, fontSize - std::max(1.0f, fontSize * 0.12f));
        measured = font->CalcTextSizeA(fontSize, FLT_MAX, wrapWidth, start, end);
    }

    const float x = position.x + std::clamp(size.x * style.x - measured.x / 2.0f,
                                            padX, std::max(padX, size.x - padX - measured.x));
    const float y = position.y + std::clamp(size.y * style.y - measured.y,
                                            padY, std::max(padY, size.y - padY - measured.y));
    const auto farEdge = ImVec2(position.x + size.x, position.y + size.y);
    draw.PushClipRect(position, farEdge, true);
    draw.AddRectFilled({x - padX, y - padY}, {x + measured.x + padX, y + measured.y + padY},
                       IM_COL32(13, 11, 9, 225), 5.0f * scale);
    draw.AddText(font, fontSize, {x, y}, IM_COL32(245, 238, 220, 255), start, end, wrapWidth);
    draw.PopClipRect();
}
}
