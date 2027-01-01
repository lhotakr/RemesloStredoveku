#include "game/sequence/SequenceManager.h"
#include "game/sequence/SequenceActions.h"
#include "game/sequence/SequenceTimeline.h"
#include "game/sequence/SequenceAudio.h"
#include "game/sequence/SequenceMarkers.h"
#include "ui/DirectionArrow.h"
#include "audio/AudioManager.h"
#include <SDL_mixer.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <unordered_set>

namespace
{
void Require(bool value, const char* message)
{
    if (!value)
    {
        std::cerr << "FAIL: " << message << '\n';
        std::exit(1);
    }
}

const std::filesystem::path Root = REMESLO_PROJECT_ROOT;

nlohmann::json ReadJson(const std::filesystem::path& path)
{
    std::ifstream input(path);
    Require(input.good(), "fixture exists");
    return nlohmann::json::parse(input);
}

struct Context : sequence::ISequenceContext
{
    std::unordered_set<std::string> flags;
    std::unordered_map<std::string, sequence::Vec2> actors, markers, mapMarkers;
    std::vector<std::string> scenes, destinations;
    std::vector<std::string> subtitles;
    std::vector<std::string> modes;
    std::vector<float> walkPositions;
    std::vector<std::string> audio;
    float sfxDuration = 0.0f;
    float sfxVolume = 1.0f;
    std::vector<nlohmann::json> pickups;
    std::vector<float> duckLevels;
    std::unordered_map<std::string, bool> visibility;
    std::string map, text, sceneId;
    std::vector<float> musicLevels;
    bool control = true;
    bool walkHeld = true;
    bool destinationReached = true;
    bool dateShown = false;
    bool completedAfterTitle = false;
    sequence::Vec2 campRest;
    float fade = 0.0f;

    void sequenceLog(const std::string&) override {}
    bool hasStoryFlag(const std::string& flag) const override { return flags.contains(flag); }
    void setStoryFlag(const std::string& flag) override
    {
        flags.insert(flag);
        if (flag == "intro_completed") completedAfterTitle = dateShown;
    }
    bool loadScene(const std::string& id) override
    {
        const auto scene = ReadJson(Root / "assets/sequences/scenes" / (id + ".json"));
        sceneId = id;
        scenes.push_back(id);
        actors.clear();
        markers.clear();
        for (const auto& marker : scene.at("markers"))
            markers[marker.at("id")] = {marker.at("x"), marker.at("y")};
        for (const auto& actor : scene.at("actors"))
            actors[actor.at("id")] = markers.at(actor.at("marker"));
        for (const auto& prop : scene.at("props"))
            if (auto marker = markers.find(prop.value("marker", "")); marker != markers.end())
                actors[prop.at("id")] = marker->second;
        if (scene.contains("interior"))
        {
            const auto interior = ReadJson(Root / "data/interiors" / (scene.at("interior").get<std::string>() + ".json"));
            for (const auto& sprite : interior.at("sprites"))
                actors[sprite.at("id")] = {sprite.at("x"), sprite.at("y")};
        }
        control = false;
        return true;
    }
    bool resolveMarker(const std::string& id, sequence::Vec2& out) const override
    {
        const auto it = markers.find(id);
        if (it != markers.end())
            out = it->second;
        else if (const auto marker = mapMarkers.find(id); marker != mapMarkers.end())
            out = marker->second;
        else
            return false;
        return true;
    }
    bool spawnActor(const sequence::ActorSpawnDef& actor) override
    {
        if (actor.kind == "npc")
        {
            auto path = Root / "data/maps" / map;
            const auto npcs = ReadJson(path.replace_extension(".npcs.json")).at("npcs");
            const auto& id = actor.ref.empty() ? actor.actor : actor.ref;
            Require(std::any_of(npcs.begin(), npcs.end(), [&](const auto& npc) { return npc.at("id") == id; }),
                "sequence NPC exists on the current map");
        }
        actors[actor.actor] = actor.position;
        return true;
    }
    void removeActor(const std::string& id) override { actors.erase(id); }
    void setActorVisible(const std::string& id, bool visible) override
    {
        visibility[id] = visible;
        if (sceneId == "intro_karel_title" && id == "datum" && visible) dateShown = true;
    }
    bool getActorPosition(const std::string& id, sequence::Vec2& out) const override
    {
        const auto it = actors.find(id);
        if (it == actors.end()) return false;
        out = it->second;
        return true;
    }
    bool setActorPosition(const std::string& id, sequence::Vec2 pos) override
    {
        actors[id] = pos;
        if (id == "patrik") walkPositions.push_back(pos.x);
        if (id == "karel" && sceneId == "intro_houska_camp") campRest = pos;
        return true;
    }
    void setActorAnimation(const std::string&, const std::string&) override {}
    void faceActor(const std::string&, const std::string&) override {}
    void setCameraPosition(sequence::Vec2) override {}
    void setCameraFollow(const std::string&) override {}
    void setCameraShake(float, float, float) override {}
    void setFadeAlpha(float alpha) override { fade = alpha; }
    void setFlashAlpha(float) override {}
    sequence::TextStyle textStyle;
    void showSequenceText(const std::string& value, float, const sequence::TextStyle& style) override
    {
        text = value;
        textStyle = style;
        subtitles.push_back(value);
    }
    void hideSequenceText() override { text.clear(); }
    void playMusic(const std::string& id, int, int) override { audio.push_back(id); }
    void stopMusic(int) override {}
    void playSfx(const std::string& id) override { audio.push_back(id); }
    void playSfx(const std::string& id, float volume, float durationSeconds) override
    {
        playSfx(id);
        sfxVolume = volume;
        sfxDuration = durationSeconds;
    }
    void playVoice(const std::string& id) override { audio.push_back(id); }
    void setSequenceMusicVolume(float volume, float) override { musicLevels.push_back(volume); }
    void duckSequenceMusic(float volume, float, float, float) override { duckLevels.push_back(volume); }
    bool pickupSequenceItem(const std::string& item, int count, const std::string& prop, const std::string& flag) override
    {
        Require(actors.contains(prop), "pickup refers to an existing scene or interior object");
        pickups.push_back({{"item", item}, {"count", count}, {"prop", prop}, {"once_flag", flag},
            {"x", actors.at("karel").x}, {"y", actors.at("karel").y}});
        setActorVisible(prop, false);
        return true;
    }
    void setTimeOfDay(const std::string&) override {}
    void setWeather(const nlohmann::json&) override {}
    bool loadMapForSequence(const std::string& id, const std::string&) override
    {
        map = id;
        auto path = Root / "data/maps" / id;
        path.replace_extension(".sequence_markers.json");
        mapMarkers.clear();
        const auto root = ReadJson(path);
        for (const auto& marker : root.at("markers"))
            mapMarkers[marker.at("id")] = {marker.at("x"), marker.at("y")};
        return true;
    }
    void teleportPlayer(sequence::Vec2 pos) override { actors["player"] = pos; }
    void enablePlayerControl(bool enabled) override { control = enabled; }
    bool sequenceWalkHeld() const override { return walkHeld; }
    bool sequenceHasReached(const std::string& marker, float) override
    {
        if (!destinationReached) return false;
        destinations.push_back(marker);
        teleportPlayer(mapMarkers.at(marker));
        return true;
    }
    void startDialog(const std::string&) override {}
    void changeRendererMode(const std::string& mode) override { modes.push_back(mode); }
};

void TestPreviewSnapshotAndControls()
{
    auto loaded = sequence::SequenceFromJson(nlohmann::json::parse(R"({
        "id":"unsaved_preview", "start":"start", "nodes":[
            {"id":"start", "next":"finish", "actions":[{"type":"wait", "duration":0.2}]},
            {"id":"finish", "actions":[{"type":"set_flag", "flag":"original"}]}
        ]
    })"), "test");
    Require(loaded.ok, "preview script parses");
    Context context;
    sequence::SequenceManager manager;
    Require(manager.startDefinition(loaded.sequence, context), "unsaved script starts");
    loaded.sequence.nodes.clear();
    manager.setPaused(true);
    manager.update(1.0f);
    Require(manager.status().elapsed == 0.0f && context.flags.empty(), "pause freezes execution");
    manager.setPaused(false);
    for (int frame = 0; frame < 20 && manager.isRunning(); ++frame)
        manager.update(0.1f);
    Require(context.flags.contains("original") && manager.status().completed, "preview owns an independent snapshot");

    context.flags.clear();
    Require(manager.startAtNode("unsaved_preview", "finish", context), "start from selected node");
    manager.stepAction();
    Require(context.flags.contains("original"), "step executes an action");
    manager.stop();
    Require(!manager.isRunning(), "stop ends playback");
    Require(manager.loadDirectory(Root / "assets/sequences"), "sequence directory loads");
    Require(manager.start("intro_houska", context), "intro starts before reload");
    Require(manager.reload() && !manager.isRunning(), "reload releases the running definition safely");
}

void TestSequenceTextStyles()
{
    const std::string line = "Radek: Tak pánové, platí to? Já můžu vyrazit až odpoledne. A jestli mě zase potáhnete třicet kilometrů, beru si s sebou advokáta.";
    const auto text = line + "\n" + line;
    const auto source = nlohmann::json{
        {"id", "text_styles"}, {"start", "start"}, {"nodes", {{{"id", "start"}, {"actions", {
            {{"type", "show_text"}, {"text", text}, {"x", 0.75}, {"y", 0.25},
             {"wrap_width", 0.42}, {"font", "junicode"}, {"font_size", 48}},
            {{"type", "wait"}, {"duration", 0.1}},
            {{"type", "show_text"}, {"text", "Original style"}}
        }}}}}
    };
    const auto loaded = sequence::SequenceFromJson(source, "caption test");
    Require(loaded.ok, "styled multiline caption parses");
    const auto restored = sequence::SequenceFromJson(sequence::SequenceToJson(loaded.sequence), "saved caption");
    Require(restored.ok, "styled multiline caption reloads");

    sequence::SequenceManager manager;
    Context context;
    Require(manager.startDefinition(restored.sequence, context), "styled multiline caption plays");
    manager.update(0.0f);
    Require(context.text == text, "sequence retains the entire multiline Czech caption");
    const auto style = context.textStyle;
    Require(style.x == 0.75f && style.y == 0.25f && style.wrapWidth == 0.42f, "caption positioning reaches the renderer");
    Require(style.font == "junicode" && style.fontSize == 48.0f, "caption font reaches the renderer");
    for (int frame = 0; frame < 10 && context.subtitles.size() < 2; ++frame) manager.update(0.05f);
    const sequence::TextStyle defaults;
    Require(context.text == "Original style" && context.textStyle.font == defaults.font &&
        context.textStyle.x == defaults.x && context.textStyle.y == defaults.y &&
        context.textStyle.fontSize == defaults.fontSize, "older captions keep the default style");
}

void TestSkipCurrentLine()
{
    auto script = sequence::SequenceFromJson(nlohmann::json::parse(R"({
        "id":"dialogue","start":"call","nodes":[{"id":"call","actions":[
            {"type":"play_voice","id":"first"}, {"type":"show_text","text":"First"},
            {"type":"wait","duration":8}, {"type":"hide_text"},
            {"type":"play_voice","id":"second"}, {"type":"show_text","text":"Second"},
            {"type":"wait","duration":5}, {"type":"hide_text"},
            {"type":"wait","duration":2},
            {"type":"parallel","actions":[
                {"type":"move_actor","actor":"matej","x":10,"duration":3},
                {"type":"show_text","text":"Walking"}]},
            {"type":"show_text","text":"Arrived"}, {"type":"wait","duration":3}
        ]}]})"), "dialogue");
    Context context;
    context.actors["matej"] = {0, 0};
    sequence::SequenceManager manager;
    Require(script.ok && manager.startDefinition(script.sequence, context), "dialogue starts");
    manager.update(0);
    manager.setPaused(true);
    Require(!manager.skipCurrentLine(), "paused dialogue stays put");
    manager.setPaused(false);
    Require(manager.skipCurrentLine() && !manager.skipCurrentLine(), "a skip consumes only the active wait");
    manager.update(0);
    Require(context.text == "Second" && context.audio == std::vector<std::string>{"first", "second"} &&
        manager.status().nodeId == "call" && manager.status().actionElapsed == 0, "next voice and subtitle start together");
    manager.update(1);
    Require(context.text == "Second" && manager.skipCurrentLine(), "next line keeps its own duration");
    manager.update(0);
    Require(context.text.empty() && manager.skipCurrentLine(), "a silent wait can also be skipped");
    manager.update(0);
    Require(context.text == "Walking" && manager.skipCurrentLine(), "an NPC can speak while walking");
    manager.update(0);
    Require(context.text == "Arrived" && context.actors.at("matej").x == 10,
        "skipping an NPC line finishes its accompanying motion");
    Require(manager.skipCurrentLine(), "last line can be skipped");
    manager.update(0);
    Require(manager.status().completed && !manager.skipCurrentLine(), "finished dialogue ignores further skips");
}

void TestDirectionArrow()
{
    const auto place = [](float dx, float dy) {
        return sequenceui::PlaceDirectionArrow({200, 150}, dx, dy, 28, 400, 300);
    };
    Require(!place(0, 0) && !place(28, 0), "arrow hides inside and on the arrival radius");
    const auto up = place(0, -100);
    const auto right = place(1000, 0);
    const auto down = place(0, 100);
    const auto left = place(-30, 0);
    Require(up && right && down && left, "arrow is visible for near and offscreen destinations");
    Require(up->bounds.y == 74 && right->bounds.x == 234 && down->bounds.y == 184 && left->bounds.x == 124,
        "42px arrow orbits at a fixed 55px radius");
    Require(std::abs(up->degrees) < 0.01 && std::abs(right->degrees - 90) < 0.01 &&
        std::abs(down->degrees - 180) < 0.01 && std::abs(left->degrees + 90) < 0.01,
        "arrow rotates clockwise from up in screen coordinates");
    const auto edge = sequenceui::PlaceDirectionArrow({20, 15}, -100, -100, 28, 400, 300);
    Require(edge && edge->bounds.x == 0 && edge->bounds.y == 0, "arrow stays visible at a corner");
}

void TestIntroHandoff(bool skipLines)
{
    auto loaded = sequence::LoadSequenceFromFile((Root / "assets/sequences/intro_houska.json").string());
    Require(loaded.ok, "intro parses");
    Context context;
    sequence::SequenceManager manager;
    Require(manager.startDefinition(loaded.sequence, context), "intro starts");
    manager.update(0.0f);
    Require(!context.control && context.sceneId == "intro_karel_call", "intro starts with the group call and movement locked");
    auto advance = [&]() {
        if (skipLines) manager.skipCurrentLine();
        manager.update(0.05f);
    };
    auto advanceTo = [&](const std::string& node, const std::string& action)
    {
        for (int frame = 0; frame < 9500 && manager.isRunning(); ++frame)
        {
            const auto status = manager.status();
            if (status.nodeId == node && status.actionIndex >= 0 &&
                loaded.sequence.findNode(node)->actions.at(status.actionIndex).type == action)
                return;
            advance();
        }
        Require(false, "intro reaches the requested interactive action");
    };
    context.walkHeld = false;
    advanceTo("03_camp_search", "move_actor");
    Require(!manager.nextPlayerDestination(), "scripted camp walk has no map destination");
    Require(!manager.skipCurrentLine(), "space cannot skip player-driven walking");
    const float startX = context.actors.at("karel").x;
    manager.update(1.0f);
    Require(context.actors.at("karel").x == startX && context.control, "forest walk waits for movement input");
    context.walkHeld = true;
    context.destinationReached = false;
    advanceTo("06_time_jump", "wait_for_player");
    const auto exit = manager.nextPlayerDestination();
    Require(exit && exit->marker == "forest_exit" && exit->radius == 28, "guide uses the forest exit trigger");
    Require(!manager.skipCurrentLine(), "space cannot bypass a map destination");
    manager.update(1.0f);
    const auto spawn = context.mapMarkers.at("forest_morning_spawn");
    Require(context.actors.at("player").x == spawn.x && context.control && !context.dateShown &&
        !context.flags.contains("intro_completed"), "player wakes at the forest marker and controls the exit before the date reveal");
    context.destinationReached = true;
    advance();
    Require(!context.control && !manager.nextPlayerDestination(), "encounter clears the forest guide");
    advanceTo("07_matej_walk", "parallel");
    const auto bend = manager.nextPlayerDestination();
    Require(context.control && bend && bend->marker == "matej_path_bend" && bend->radius == 45,
        "guide points to the bend as Matej starts walking");
    context.destinationReached = false;
    advanceTo("07_matej_walk", "wait_for_player");
    context.destinationReached = true;
    advance();
    const auto shelter = manager.nextPlayerDestination();
    Require(shelter && shelter->marker == "shelter_handoff" && shelter->radius == 32,
        "guide switches to the player's handoff marker after the bend");
    for (int frame = 0; frame < 9500 && manager.isRunning(); ++frame)
        advance();
    Require(manager.status().completed && !manager.isRunning(), "intro finishes within its expected duration");
    Require(!manager.nextPlayerDestination(), "finished intro has no guide");
    Require(context.flags.contains("intro_completed") && context.completedAfterTitle, "date title precedes the completion flag");
    Require(context.map == "blatce.rvm" && context.modes.back() == "2d", "intro enters the campaign map");
    Require(context.control && context.text.empty() && std::abs(context.fade) < 0.001f, "intro hands over controls with a clear screen");
    Require(context.musicLevels == std::vector<float>{0.55f, 0.2f, 0.06f}, "intro soundtrack, forest and storm use their authored volumes");
    Require(context.scenes == std::vector<std::string>{"intro_karel_call", "houska_intro_2d", "Houska_first_view",
        "intro_houska_camp", "intro_matej_shelter", "intro_karel_title"}, "intro scene order");
    Require(context.destinations == std::vector<std::string>{"forest_exit", "matej_path_bend", "shelter_handoff"}, "intro has three playable 2D destinations");
    Require(std::any_of(context.subtitles.begin(), context.subtitles.end(), [](const std::string& s)
        { return s.find("Karel. Karel Fischer") != std::string::npos; }), "Karel introduces himself to Matej");
    Require(context.pickups.size() == 1 && context.pickups[0]["item"] == "artifact_hoe" &&
        context.pickups[0]["count"] == 1 && context.pickups[0]["once_flag"] == "intro_houska_hoe_picked_up" &&
        context.pickups[0]["prop"] == "floor_decoration_1" && !context.visibility.at("floor_decoration_1"),
        "intro requests one story hoe and hides its floor object");
    const auto handoff = context.mapMarkers.at("shelter_handoff");
    const auto player = context.actors.at("player");
    Require(player.x == handoff.x && player.y == handoff.y, "player starts the campaign near the shelter");
    const auto camp = ReadJson(Root / "assets/sequences/scenes/intro_houska_camp.json");
    for (const auto& marker : camp.at("markers"))
    {
        if (marker.at("id") == "camp_rest")
            Require(std::abs(context.campRest.x - marker.at("x").get<float>()) < 0.001f,
                "Karel reaches his resting position after setting up camp");
        if (marker.at("id") == "hoe_inspect")
            Require(context.pickups[0]["x"] == marker.at("x") && context.pickups[0]["y"] == marker.at("y"),
                "Karel picks up the hoe while standing at the inspection point");
    }
}

void TestTimelineEditing()
{
    auto loaded = sequence::SequenceFromJson(nlohmann::json::parse(R"({
        "id":"timeline", "start":"start", "nodes":[{"id":"start", "actions":[
            {"type":"wait", "start_delay":1, "duration":2},
            {"type":"parallel", "actions":[
                {"type":"move_actor", "actor":"patrik", "x":10, "duration":4},
                {"type":"play_voice", "id":"voice.wav", "label":"Karel odpovídá", "startDelay":1, "blocking":false},
                {"type":"wait", "startDelay":10, "duration":10, "blocking":false}
            ]},
            {"type":"show_text", "text":"Hello", "duration":20},
            {"type":"wait", "duration":1}
        ]}]})"), "timeline test");
    Require(loaded.ok, "timeline fixture parses");
    auto& node = loaded.sequence.nodes.front();
    auto clips = sequence::BuildTimeline(node);
    Require(clips.size() == 7 && clips[1].start == 3 && clips[1].duration == 4,
        "parallel timeline accounts for blocking children and start delays");
    Require(clips[3].start == 4 && clips.back().start == 7,
        "audio child has its own start and text display does not block the timeline");
    Require(!sequence::FindTimelineAction(node, {1, 99}), "stale timeline selection is rejected");
    sequence::SetActionDelay(node.actions[0], 0);
    sequence::SetActionDuration(node.actions[0], 3);
    const auto saved = sequence::SequenceToJson(loaded.sequence);
    const auto roundTrip = sequence::SequenceFromJson(saved, "round trip");
    Require(roundTrip.ok && roundTrip.sequence.nodes[0].actions[0].startDelay == 0 &&
        roundTrip.sequence.nodes[0].actions[0].duration == 3, "cleared delay and resized duration survive save and reload");
    Require(!saved["nodes"][0]["actions"][0].contains("start_delay"), "obsolete delay alias cannot restore a removed delay");
    auto voice = roundTrip.sequence.nodes[0].actions[1].children[1];
    Require(sequence::ActionDisplayName(voice) == "play voice: Karel odpovídá" &&
        sequence::ActionDisplayName(voice, true) == sequence::ActionDisplayName(voice) &&
        voice.type == "play_voice" && voice.data["id"] == "voice.wav",
        "a nested action keeps its editor label without changing its type or audio file");
    voice.data.erase("label");
    Require(sequence::ActionDisplayName(voice) == "play_voice" &&
        sequence::ActionDisplayName(voice, true) == "play_voice voice.wav", "clearing the label restores default names");

    sequence::ActionDef audio;
    audio.type = "play_sfx";
    audio.data = {{"type", "play_sfx"}, {"id", "new.wav"}, {"volume", 0.4f}};
    sequence::SetActionDuration(audio, 5.5f);
    const auto path = sequence::InsertTimedAction(node, audio, 4);
    Require(path.size() == 2 && path[0] == 1, "audio inserted during movement joins its parallel group");
    auto* inserted = sequence::FindTimelineAction(node, path);
    Require(inserted && inserted->startDelay == 1 && !inserted->blocking, "inserted audio preserves its start time");
    clips = sequence::BuildTimeline(node);
    Require(clips[5].path == path && clips[5].duration == 5.5f && clips.back().start == 7,
        "a timed effect spans the timeline without moving later actions");
    const auto edited = sequence::SequenceFromJson(sequence::SequenceToJson(loaded.sequence), "edited audio");
    Require(edited.ok, "edited audio reloads");
    Context context;
    context.actors["patrik"] = {0, 0};
    sequence::SequenceManager manager;
    Require(manager.startDefinition(edited.sequence, context), "edited timeline starts in runtime");
    for (int i = 0; i < 420; ++i) manager.update(0.01f);
    Require(std::find(context.audio.begin(), context.audio.end(), "new.wav") != context.audio.end(),
        "inserted audio executes at the chosen time during movement");
    Require(context.actors["patrik"].x > 0 && context.actors["patrik"].x < 10, "audio does not interrupt movement");
    Require(context.sfxDuration == 5.5f && context.sfxVolume == 0.4f, "runtime forwards the saved effect duration and volume");
    sequence::SetActionDuration(audio, 0);
    Require(audio.duration == 0 && audio.data["duration"] == 0, "a timed sound can return to one-shot playback");

    sequence::NodeDef simple;
    sequence::ActionDef wait;
    wait.type = "wait";
    sequence::SetActionDelay(wait, 2);
    sequence::SetActionDuration(wait, 4);
    simple.actions.push_back(wait);
    auto result = sequence::InsertTimedAction(simple, audio, 1);
    Require(result == std::vector<int>{0} && sequence::BuildTimeline(simple).back().start == 2,
        "inserting in a delay preserves the next clip's original start");
    result = sequence::InsertTimedAction(simple, audio, 3);
    Require(result.size() == 2 && sequence::BuildTimeline(simple).back().start == 3,
        "inserting during a sequential action wraps it without cutting it");
    result = sequence::InsertTimedAction(simple, audio, 9);
    const auto tail = sequence::BuildTimeline(simple).back();
    Require(tail.start == 9, "audio can be inserted beyond the last action");

    auto nested = sequence::SequenceFromJson(nlohmann::json::parse(R"({"id":"nested","start":"start","nodes":[
        {"id":"start","actions":[{"type":"parallel","actions":[{"type":"parallel","actions":[
            {"type":"wait","duration":1},{"type":"play_voice","id":"nested.wav"}]}]}]}]})"), "nested test");
    Context nestedContext;
    Require(manager.startDefinition(nested.sequence, nestedContext), "nested parallel timeline starts");
    manager.update(0);
    Require(nestedContext.audio == std::vector<std::string>{"nested.wav"} && manager.isRunning(),
        "nested parallel clips execute and preserve blocking siblings");
    nested.sequence.nodes[0].actions[0].children.clear();
    const auto emptyGroup = sequence::SequenceFromJson(sequence::SequenceToJson(nested.sequence), "empty group");
    Require(emptyGroup.ok && emptyGroup.sequence.nodes[0].actions[0].children.empty(),
        "deleting the last parallel clip does not restore its original JSON on save");

    sequence::NodeDef conversation;
    sequence::ActionDef duck;
    duck.type = "duck_music";
    duck.data = {{"type", "duck_music"}, {"volume", 0.3f}};
    sequence::SetActionDuration(duck, 4.0f);
    conversation.actions.push_back(duck);
    conversation.actions.push_back(audio);
    clips = sequence::BuildTimeline(conversation);
    Require(clips[0].duration == 4.0f && clips[1].start == 0.0f,
        "ducking is resizable on the timeline and does not delay the voice clip");
}

void TestSpatialMarkers()
{
    namespace fs = std::filesystem;
    const auto legacy = sequence::MarkerFromJson({{"id", "old"}, {"x", 3}, {"y", 4}});
    Require(legacy.id == "old" && legacy.z == 0 && legacy.type == "sequence", "legacy XY marker remains a floor point");
    auto camera = sequence::MarkerFromJson({{"id", "shot"}, {"type", "camera"}, {"x", 8}, {"y", 6},
        {"z", 2.4}, {"angle_degrees", 350}, {"pitch", -0.2}});
    const auto temp = fs::temp_directory_path() / ("remeslo-spatial-markers-" + std::to_string(SDL_GetPerformanceCounter()));
    fs::create_directories(temp);
    std::string error;
    const auto map = temp / "fixture.rvm";
    Require(sequence::SaveMarkersForMap(map, {legacy, camera}, &error), "spatial markers save");
    std::vector<sequence::SequenceMarker> markers;
    Require(sequence::LoadMarkersForMap(map, markers, &error) && markers.size() == 2, "spatial markers reload");
    Require(sequence::MarkerToJson(markers[1]) == sequence::MarkerToJson(camera), "camera height and orientation survive disk round trip");
    Require(sequence::UniqueMarkerId(markers, "shot") == "shot_2", "duplicate camera gets a unique ID");
    fs::remove_all(temp);
    auto loaded = sequence::SequenceFromJson(nlohmann::json::parse(R"({"id":"rename","start":"start","nodes":[
        {"id":"start","actions":[{"type":"parallel","actions":[{"type":"camera_move","target_marker":"shot","duration":1},
        {"type":"spawn_actor","actor":"shot","marker":"shot"}]}]}],
        "on_skip":[{"type":"set_camera","marker":"shot"}]})"), "rename markers");
    Require(loaded.ok, "marker references fixture parses");
    sequence::RenameMarkerReferences(loaded.sequence, "shot", "new_shot");
    const auto& actions = loaded.sequence.nodes[0].actions[0].children;
    Require(actions[0].data["target_marker"] == "new_shot" && actions[1].data["marker"] == "new_shot" &&
        actions[1].data["actor"] == "shot", "renaming traverses parallel children without renaming unrelated IDs");
    Require(loaded.sequence.onSkipActions.size() == 1 && loaded.sequence.onSkipActions[0].data["marker"] == "new_shot", "renaming includes skip actions");
    nlohmann::json scene = {{"camera", {{"marker", "shot"}}}, {"actors", {{{"id", "actor"}, {"marker", "shot"}}}}};
    sequence::RenameMarkerReferences(scene, "shot", "new_shot");
    Require(scene["camera"]["marker"] == "new_shot" && scene["actors"][0]["marker"] == "new_shot", "scene camera and actor references follow renames");
}

void TestCameraPoses()
{
    struct CameraContext : Context
    {
        sequence::CameraPose pose{{2, 3}, 1, 350, 0};
        sequence::CameraPose target{{6, 7}, 3, 10, 0.2f};
        bool getCameraPose(sequence::CameraPose& out) const override { out = pose; return true; }
        bool resolveCameraMarker(const std::string& id, sequence::CameraPose& out) const override
        { if (id != "shot") return false; out = target; return true; }
        void setCameraPose(const sequence::CameraPose& value) override { pose = value; }
    } context;
    auto loaded = sequence::SequenceFromJson(nlohmann::json::parse(R"({"id":"camera","start":"start","nodes":[
        {"id":"start","actions":[{"type":"camera_move","target_marker":"shot","duration":2,"easing":"linear"}]}]})"), "camera pose");
    Require(loaded.ok, "camera movement parses");
    sequence::SequenceManager manager;
    Require(manager.startDefinition(loaded.sequence, context), "camera pose sequence starts");
    manager.update(0);
    manager.update(1);
    Require(std::abs(context.pose.position.x - 4) < 0.001f && std::abs(context.pose.height - 2) < 0.001f &&
        std::abs(context.pose.pitch - 0.1f) < 0.001f, "camera interpolates position, height and pitch");
    Require(std::abs(context.pose.angleDegrees - 360) < 0.001f, "camera turns over zero by the shortest route");
    manager.update(1);
    Require(std::abs(context.pose.position.x - 6) < 0.001f && std::abs(context.pose.height - 3) < 0.001f, "camera reaches the full spatial target");
    loaded.sequence.nodes[0].actions[0].type = "set_camera";
    loaded.sequence.nodes[0].actions[0].data = {{"type", "set_camera"}, {"marker", "shot"}, {"height", 4}};
    Require(manager.startDefinition(loaded.sequence, context), "set camera starts");
    manager.update(0);
    Require(context.pose.height == 4 && context.pose.angleDegrees == 10, "set_camera applies marker orientation and explicit height override");
    loaded.sequence.nodes[0].actions[0].data = {{"x", 9}, {"y", 8}};
    Require(manager.startDefinition(loaded.sequence, context), "legacy camera coordinates start");
    manager.update(0);
    Require(context.pose.position.x == 9 && context.pose.position.y == 8 && context.pose.height == 4,
        "legacy XY camera actions preserve current height and direction");
}

void TestAudioImport()
{
    namespace fs = std::filesystem;
    const auto temp = fs::temp_directory_path() / ("remeslo-sequence-audio-" + std::to_string(SDL_GetPerformanceCounter()));
    fs::create_directories(temp / "source");
    fs::create_directories(temp / "project");
    const auto wav = temp / "source/new voice.WAV";
    // A real, short PCM WAV, so the import exercises the decoder as well as copying.
    auto writeWav = [](const fs::path& file, unsigned samples) {
        std::ofstream output(file, std::ios::binary);
        auto u32 = [&](unsigned value) {
            for (int shift = 0; shift < 32; shift += 8) output.put(static_cast<char>((value >> shift) & 255));
        };
        const unsigned bytes = samples * 2;
        output << "RIFF"; u32(36 + bytes); output << "WAVEfmt "; u32(16);
        const char format[] = {1,0,1,0}; output.write(format, sizeof(format));
        u32(22050); u32(44100);
        const char block[] = {2,0,16,0}; output.write(block, sizeof(block));
        output << "data"; u32(bytes);
        const std::vector<char> silence(bytes, 0);
        output.write(silence.data(), silence.size());
    };
    writeWav(wav, 22050 * 4);
    const auto shortWav = temp / "source/short.wav";
    writeWav(shortWav, 1102);
    SDL_setenv("SDL_AUDIODRIVER", "dummy", 1);
    SDL_setenv("REMESLO_ALLOW_DUMMY_AUDIO", "1", 1);
    AudioManager player;
    player.setMusicVolume(80);
    player.setMusicGain(0.5f);
    Require(player.init(22050, 1, 512), "test audio initializes");
    Require(Mix_VolumeMusic(-1) == 40, "initialization preserves configured music gain");
    std::string asset, error;
    const auto project = temp / "project";
    Require(sequence::ImportAudioFile(wav, project, asset, error), "real WAV imports");
    Require(asset == "assets/audio/sequences/new voice.WAV" && fs::file_size(project / asset) == fs::file_size(wav),
        "import creates a portable project asset and preserves the source");
    Require(sequence::ImportAudioFile(wav, project, asset, error) && asset.find("_2.WAV") != std::string::npos,
        "a filename collision never overwrites an existing asset");
    const auto localAsset = asset;
    Require(sequence::ImportAudioFile(project / asset, project, asset, error) && asset == localAsset,
        "an existing project asset is reused without duplicating it");
    Require(sequence::ListAudioFiles(project).size() == 2, "library discovers nested audio assets");
    const auto invalid = temp / "source/broken.wav";
    std::ofstream(invalid) << "not audio";
    Require(!sequence::ImportAudioFile(invalid, project, asset, error) && !error.empty(), "corrupt audio is rejected before copying");
    Require(sequence::ListAudioFiles(project).size() == 2, "a failed import leaves the library untouched");
    Require(sequence::ResolveAudioPath(localAsset, project) == project / localAsset &&
        sequence::ResolveAudioPath("menu", project) == project / "assets/audio/menu.ogg" &&
        sequence::ResolveAudioPath(wav.string(), project) == wav, "audio paths work for imported assets and legacy names");
    Require(player.loadSfx("imported", (project / localAsset).string()) && player.hasSfx("imported"),
        "imported asset loads for effects and voices");
    player.playSfx("imported", 0, 30);
    Require(Mix_Playing(30), "imported sound actually starts in mixer");
    // SDL_mixer stores a pause timestamp; tick zero is also its unpaused sentinel.
    // Allow the dummy device's clock to advance before checking a paused channel.
    SDL_Delay(2);
    player.pausePlayback(true);
    Require(Mix_Paused(30), "pause freezes sequence audio channels");
    player.pausePlayback(false);
    Require(!Mix_Paused(30), "resume restores sequence audio channels");
    player.stopSfxChannel(30);
    Require(!Mix_Playing(30), "audition can be stopped");
    Require(player.loadSfx("short", shortWav.string()), "short effect loads");
    player.playSfx("short", 0, 27, 128, 0.35f);
    player.playSfx("short", 0, 28, 128, 0.0f);
    player.playSfx("imported", 0, 29, 128, 0.1f);
    player.playSfx("imported", 0, 30);
    SDL_Delay(180);
    Require(Mix_Playing(27) && !Mix_Playing(28), "only a positive duration repeats a short sample");
    Require(!Mix_Playing(29) && Mix_Playing(30), "a time limit cuts a long sample without stopping another instance");
    SDL_Delay(250);
    Require(!Mix_Playing(27), "a repeated sample stops when its duration expires");
    player.stopSfxChannel(30);
    Require(player.playMusic((project / localAsset).string(), -1, 0), "imported music starts");
    player.playSfx("imported", 0, 30);
    player.playVoice("imported");
    Require(Mix_Playing(31), "the voice channel starts");
    player.stopVoice();
    Require(!Mix_Playing(31) && Mix_Playing(30) && Mix_PlayingMusic(), "skipping speech leaves effects and music playing");
    player.stopSfxChannel(30);
    player.setMusicVolume(100);
    player.setMusicGain(0.6f);
    player.duckMusic(0.25f, 1.0f, 0.5f, 0.5f);
    player.update(0.25f);
    Require(Mix_VolumeMusic(-1) == 38, "music fades toward the ducked level");
    player.pausePlayback(true);
    player.update(10.0f);
    Require(Mix_VolumeMusic(-1) == 38, "pause freezes the duck envelope");
    player.pausePlayback(false);
    player.update(0.25f);
    Require(Mix_VolumeMusic(-1) == 15, "duck gain multiplies the sequence and player levels");
    player.setMusicVolume(80);
    player.setMusicGain(0.5f);
    Require(Mix_VolumeMusic(-1) == 10, "changing the base volume preserves active ducking");
    player.update(1.25f);
    Require(Mix_VolumeMusic(-1) == 25, "a frame crossing the hold boundary advances the release correctly");
    player.update(0.25f);
    Require(Mix_VolumeMusic(-1) == 40, "ducking restores the current base volume automatically");
    player.duckMusic(0.1f, 10.0f, 0.0f, 0.5f);
    player.restoreMusic(0.5f);
    player.update(0.5f);
    Require(Mix_VolumeMusic(-1) == 40, "manual restore cancels the outstanding hold");
    player.duckMusic(0.2f, 1.0f, 0.3f, 0.5f);
    player.update(10.0f);
    Require(Mix_VolumeMusic(-1) == 40, "a large simulation step completes ducking and restoration");
    player.setMusicGain(0.0f, 0.5f);
    player.update(0.25f);
    Require(Mix_VolumeMusic(-1) == 20, "base music volume supports gradual changes");
    player.update(0.25f);
    Require(Mix_VolumeMusic(-1) == 0, "music can fade to silence");
    player.resetSequenceMix();
    Require(Mix_VolumeMusic(-1) == 80, "reset preserves the player's music setting");

    player.setSfxVolume(80);
    player.setSfxGain(0.5f);
    player.playSfx("imported", -1, 29, 128);
    player.playSfx("imported", -1, 30, 64);
    Require(Mix_Volume(29, -1) == 40 && Mix_Volume(30, -1) == 20,
        "simultaneous instances of one sound retain separate clip volumes");
    player.setSfxVolume(100);
    Require(Mix_Volume(29, -1) == 50 && Mix_Volume(30, -1) == 25,
        "sound settings update playing channels without losing clip gains");
    player.stopSfxChannel(29);
    player.stopSfxChannel(30);
    player.resetSequenceMix();
    player.seekMusic(1.0, -1);
    player.pausePlayback(true);
    Require(Mix_PausedMusic(), "music stays paused after seeking");
    player.pausePlayback(false);
    Require(!Mix_PausedMusic() && Mix_PlayingMusic(), "music resumes from a scrubbed preview");

    const bool missingAccepted = player.playMusic((temp / "missing.ogg").string(), -1, 0);
    const bool playingAfterMissing = Mix_PlayingMusic() != 0;
    Require(!missingAccepted, "a missing replacement track reports failure");
    Require(playingAfterMissing, "a missing replacement never stops the current soundtrack");
    player.pausePlayback(true);
    Require(!player.playMusic(invalid.string(), -1, 0), "a corrupt replacement track reports failure");
    Require(Mix_PlayingMusic() && Mix_PausedMusic(), "a corrupt replacement preserves playback and its paused state");
    player.pausePlayback(false);
    Require(player.playMusic(wav.string(), -1, 0) && Mix_PlayingMusic(), "a valid replacement still changes the soundtrack");
    Require(player.lastError().empty(), "successful music playback clears an earlier load error");

    struct MusicContext : Context
    {
        AudioManager& player;
        explicit MusicContext(AudioManager& value) : player(value) {}
        bool loadScene(const std::string&) override { return true; }
        void playMusic(const std::string& path, int loops, int fadeMs) override
        {
            Require(player.playMusic(path, loops, fadeMs), "sequence music starts in the mixer");
            audio.push_back(path);
        }
        void stopMusic(int fadeMs) override { player.stopMusic(fadeMs); }
    } context(player);
    auto soundtrack = sequence::SequenceFromJson({{"id", "soundtrack"}, {"start", "first"}, {"nodes", {
        {{"id", "first"}, {"next", "second"}, {"actions", {
            {{"type", "play_music"}, {"id", wav.string()}, {"fade_ms", 0}},
            {{"type", "load_scene"}, {"scene", "first_scene"}},
            {{"type", "wait"}, {"duration", .1}}
        }}},
        {{"id", "second"}, {"next", "third"}, {"actions", {
            {{"type", "load_scene"}, {"scene", "second_scene"}},
            {{"type", "wait"}, {"duration", .1}}
        }}},
        {{"id", "third"}, {"actions", {{{"type", "wait"}, {"duration", .1}}}}}
    }}}, "continuous soundtrack");
    Require(soundtrack.ok, "soundtrack fixture parses");
    sequence::SequenceManager manager;
    Require(manager.startDefinition(soundtrack.sequence, context), "multi-node soundtrack starts");
    for (int frame = 0; frame < 40 && manager.isRunning(); ++frame)
    {
        manager.update(.025f);
        Require(Mix_PlayingMusic() && !Mix_PausedMusic(), "music continues across every node and scene transition");
    }
    Require(manager.status().completed && context.audio.size() == 1, "one music action covers the whole sequence without restarting");
    context.stopMusic(0);
    Require(!Mix_PlayingMusic(), "an explicit music stop still ends playback");
    player.shutdown();
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    fs::remove_all(temp);
}
}

int main(int argc, char** argv)
{
    if (argc == 2 && std::string(argv[1]) == "--audio")
    {
        TestTimelineEditing();
        TestAudioImport();
        std::cout << "Sequence audio and continuous soundtrack tests passed\n";
        return 0;
    }
    TestPreviewSnapshotAndControls();
    TestSequenceTextStyles();
    TestSkipCurrentLine();
    TestDirectionArrow();
    TestIntroHandoff(false);
    TestIntroHandoff(true);
    TestTimelineEditing();
    TestSpatialMarkers();
    TestCameraPoses();
    TestAudioImport();
    std::cout << "Sequence tests passed\n";
}
