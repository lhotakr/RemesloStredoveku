#pragma once

#include "MedievalUI.h"

namespace sequence { struct TextStyle; }

namespace sequenceui
{
    struct TextFont
    {
        const char* id;
        const char* name;
        medieval::FontRole role;
    };

    inline constexpr TextFont TextFonts[]{
        {"noto_sans", "Noto Sans", medieval::FontRole::Fallback},
        {"junicode", "Junicode", medieval::FontRole::Body},
        {"medieval_sharp", "MedievalSharp", medieval::FontRole::Heading},
        {"missaali", "Missaali", medieval::FontRole::ChurchDocument},
        {"aboensis", "Aboensis", medieval::FontRole::NobleDocument},
    };

    const TextFont& FindTextFont(const std::string& id);
    void DrawSequenceText(ImDrawList& draw, ImVec2 position, ImVec2 size,
                          const std::string& text, const sequence::TextStyle& style);
}
