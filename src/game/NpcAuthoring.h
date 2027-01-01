#pragma once
#include "NpcManager.h"
#include "NpcDefinition.h"
#include "Player.h"
#include <algorithm>

namespace npcauthoring
{
inline void Apply(NpcInstance& npc, const NpcDefinition& def)
{
    const auto& overrides = npc.spawnOverrides;
    auto inheritedText = [&](const char* key, std::string& value, const std::string& authored)
    {
        if (overrides.value(key, "").empty() && !authored.empty()) value = authored;
    };
    inheritedText("name", npc.name, def.identity.name);
    inheritedText("surname", npc.surname, def.identity.surname);
    inheritedText("greeting", npc.greeting, def.greeting);
    inheritedText("script_id", npc.scriptId, def.scriptId);
    inheritedText("character_id", npc.characterId, def.characterId);
    npc.personality = def.personality;
    npc.relationshipStates = def.relationshipStates;
    const auto& s = def.initialState;
    if (!overrides.contains("hp")) npc.hp = std::clamp(s.value("hp", npc.hp), 0, 100);
    if (!overrides.contains("mood")) npc.mood = std::clamp(s.value("mood", npc.mood), 0, 100);
    npc.canMove = s.value("can_move", true);
    npc.canTalk = s.value("can_talk", true);
    npc.moveSpeed = std::clamp(s.value("move_speed", 30.f), 0.f, 10000.f);
    npc.facing = std::clamp(s.value("facing", 2.f), 0.f, 3.f);
    npc.awarenessRadius = std::clamp(s.value("awareness_radius", 96.f), 0.f, 10000.f);
    npc.greetingRadius = std::clamp(s.value("greeting_radius", 64.f), 0.f, 10000.f);
    npc.dialogRadius = std::clamp(s.value("dialog_radius", 42.f), 0.f, 10000.f);
}
inline void Apply(Player& player, const NpcDefinition& def)
{
    if (!def.identity.name.empty()) player.givenName = def.identity.name;
    player.familyName = def.identity.surname;
    player.migrateLegacyIdentity();
    player.personality = def.personality;
    player.relationshipStates = def.relationshipStates;
    const auto& s = def.initialState;
    auto set = [&](const char* key, float& value) { if (s.contains(key) && s[key].is_number()) value = std::clamp(s[key].get<float>(), 0.f, 100.f); };
    auto& c = player.stats.condition;
    set("hp", c.health); set("stamina", c.stamina); set("nutrition", c.nutrition); set("hydration", c.hydration);
    set("fatigue", c.fatigue); set("morale", c.morale); set("hygiene", c.hygiene); set("stress", c.stress);
    set("wetness", c.wetness); set("pain", c.pain); set("disease_load", c.diseaseLoad); set("body_temperature", c.bodyTemperature);
    for (auto [key, dest] : {std::pair{"poisoned", &c.poisoned}, std::pair{"injured", &c.injured}, std::pair{"fracture", &c.fracture},
                           std::pair{"bleeding", &c.bleeding}, std::pair{"treated_wound", &c.treatedWound}})
        if (s.contains(key) && s[key].is_boolean()) *dest = s[key].get<bool>();
}
inline float TrustInPlayer(const NpcInstance& npc, float fallback)
{
    const auto it = npc.relationshipStates.find("player");
    if (it != npc.relationshipStates.end() && it->is_object() && it->contains("trust") && (*it)["trust"].is_number())
        return std::clamp((*it)["trust"].get<float>(), -100.f, 100.f);
    return fallback;
}
}
