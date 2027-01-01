#include "game/NpcCatalog.h"
#include "game/NpcAuthoring.h"
#include "CharacterManager.h"
#include <SDL_image.h>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string(__func__) + ": " + #x); } while (false)
namespace fs = std::filesystem;
using nlohmann::json;
using npccatalog::Catalog;
namespace
{
void Write(const fs::path& path, const json& value)
{
    fs::create_directories(path.parent_path());
    std::ofstream out(path); out << value.dump(2) << '\n'; CHECK(out.good());
}
json Read(const fs::path& path) { std::ifstream in(path); return json::parse(in); }
struct Fixture
{
    fs::path root = fs::temp_directory_path() / ("remeslo-npcs-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Fixture()
    {
        fs::create_directories(root / "assets/characters");
        fs::copy_file(fs::path(REMESLO_PROJECT_ROOT) / "assets/characters/Character_1.png", root / "assets/characters/Character_1.png");
        auto source = Read(fs::path(REMESLO_PROJECT_ROOT) / "assets/characters/Character_1.json");
        source["extension"] = {{"metadata", 73}};
        Write(root / "assets/characters/Character_1.json", source);
        auto a = npccatalog::DefaultActor(); a["npc_id"] = "anna"; a["character_id"] = "Character_1_char_01";
        a["relationships"]["friends"] = {"benes"};
        a["relationship_states"]["benes"] = {{"trust", 24}, {"status", "soused"}};
        a["extension"] = {"unknown", false, 42};
        auto b = a; b["npc_id"] = "benes"; b["relationships"] = json::object(); b["relationship_states"] = json::object();
        Write(root / "data/npcs/NpcDefinitions.json", {{"version", 7}, {"npcs", json::array({a,b})}});
        Write(root / "data/npcs/NpcTypes.json", {{"types", json::array({{{"type_id", "farmer"}, {"character_id", "Character_1_char_01"}}})}});
        Write(root / "data/npcs/schedules.json", {{"schedules", json::array({{{"npc_id", "benes"}, {"sunday_schedule", json::array({{{"phase", "morning"}, {"zone", "chapel"}, {"future", true}}})}}})}});
        Write(root / "data/maps/village.npcs.json", {{"metadata", 19}, {"npcs", json::array({{{"id", "spawn_01"}, {"npc_id", "benes"}, {"type_id", "farmer"}, {"extension", json::array({1,2})}}})}});
    }
    ~Fixture() { std::error_code ec; fs::remove_all(root, ec); }
};
void ProjectData()
{
    Catalog catalog; std::string error;
    if (!catalog.load(REMESLO_PROJECT_ROOT, error)) throw std::runtime_error(error);
    CHECK(catalog.actorIds().size() == 11); CHECK(catalog.characterIds().size() == 52);
    CHECK(catalog.actor(-1)["character_id"] == "patrik");
    CHECK(catalog.character("patrik") && catalog.character("patrik_s_batohem"));
    CHECK(catalog.character("matej") && catalog.character("matej_s_batohem"));
    CHECK(catalog.validate(error));
    CHECK(!catalog.dirty()); CHECK(!catalog.warnings().empty());
    CHECK(catalog.actor(-1)["npc_id"] == "player");
    CHECK(catalog.actor(-1)["identity"]["name"] == "Karel");
    CHECK(catalog.actor(-1)["identity"]["surname"] == "Fischer");
}
void RoundTripAndReferences()
{
    Fixture fixture; Catalog catalog; std::string error;
    CHECK(catalog.load(fixture.root, error)); CHECK(!catalog.dirty());
    const auto original = catalog.actor(0);
    const auto copy = catalog.addActor(0);
    CHECK(catalog.actor(copy)["npc_id"] == "anna_copy"); CHECK(catalog.actor(0) == original);
    CHECK(catalog.actor(copy)["extension"] == original["extension"]);
    CHECK(!catalog.renameActor(copy, "player", error)); CHECK(!catalog.renameActor(copy, "benes", error));
    CHECK(catalog.renameActor(1, "benes_kovar", error));
    CHECK(catalog.actor(0)["relationships"]["friends"][0] == "benes_kovar");
    CHECK(catalog.actor(0)["relationship_states"]["benes_kovar"]["trust"] == 24);
    CHECK(catalog.maps[0].data["npcs"][0]["npc_id"] == "benes_kovar");
    CHECK(catalog.schedules.data["schedules"][0]["npc_id"] == "benes");
    const auto animationBefore = *catalog.character("Character_1_char_01");
    const auto own = catalog.cloneCharacter("Character_1_char_01"); CHECK(!own.empty());
    catalog.character(own)->at("animations")["walk_down"]["fps"] = 17;
    CHECK(*catalog.character("Character_1_char_01") == animationBefore);
    catalog.actor(-1)["identity"]["name"] = "Hrdina";
    catalog.actor(-1)["character_id"] = own;
    catalog.actor(-1)["initial_state"] = {{"hp", 62}, {"bleeding", true}};
    catalog.actor(-1)["personality"] = {{"empathy", 81}};
    catalog.actor(-1)["relationship_states"] = {{"anna", {{"trust", -12}}}};
    CHECK(catalog.save(error)); CHECK(!catalog.dirty());
    Catalog reloaded; CHECK(reloaded.load(fixture.root, error));
    CHECK(reloaded.definitions.data == catalog.definitions.data);
    CHECK(reloaded.maps[0].data == catalog.maps[0].data);
    CHECK(reloaded.sheets[0].data == catalog.sheets[0].data);
    CHECK(reloaded.schedules.data == catalog.schedules.data);
    CHECK(reloaded.sheets[0].data["extension"]["metadata"] == 73);
    CHECK(reloaded.maps[0].data["metadata"] == 19);
    CHECK(reloaded.definitions.data["version"] == 7);
    NpcDefinitionRegistry registry;
    CHECK(registry.loadFromFile((fixture.root / "data/npcs/NpcDefinitions.json").string(), &error));
    const auto* hero = registry.findByNpcId("player"); CHECK(hero); CHECK(hero->identity.name == "Hrdina");
    Player player; npcauthoring::Apply(player, *hero);
    CHECK(player.stats.condition.health == 62); CHECK(player.stats.condition.bleeding);
    CHECK(player.personality["empathy"] == 81); CHECK(player.relationshipStates["anna"]["trust"] == -12);
    for (const auto& entry : fs::recursive_directory_iterator(fixture.root))
        CHECK(entry.path().extension() != ".tmp" && entry.path().extension() != ".bak");
}
void ValidationAndConflict()
{
    Fixture fixture; Catalog catalog; std::string error; CHECK(catalog.load(fixture.root, error));
    const auto original = catalog.actor(0);
    for (const auto& bad : {json{{"personality", {{"empathy", 101}}}}, json{{"initial_state", {{"can_move", "yes"}}}},
            json{{"relationship_states", {{"anna", {{"trust", 10}}}}}}, json{{"relationship_states", {{"player", {{"fear", -1}}}}}}})
    {
        auto value = original; value.update(bad); catalog.actor(0) = value; CHECK(!catalog.validate(error));
    }
    catalog.actor(0) = original;
    auto* character = catalog.character("Character_1_char_01");
    const auto anim = (*character)["animations"]["idle_down"];
    (*character)["animations"]["idle_down"]["frames"][0]["x"] = 100000;
    CHECK(!catalog.save(error));
    (*character)["animations"]["idle_down"] = anim;
    catalog.actor(0)["identity"]["name"] = "Upraveno";
    const auto path = fixture.root / "data/npcs/NpcDefinitions.json";
    auto external = Read(path); external["outside"] = true; Write(path, external);
    CHECK(!catalog.save(error)); CHECK(Read(path) == external); CHECK(catalog.dirty());
    Write(path, {{"npcs", "invalid"}}); CHECK(!catalog.load(fixture.root, error));
    CHECK(catalog.actor(0)["identity"]["name"] == "Upraveno");
}
void RuntimePrecedence()
{
    Player hero;
    CHECK(hero.fullName() == "Karel Fischer");
    NpcDefinition legacyPlayer;
    legacyPlayer.identity.name = "Patrik";
    legacyPlayer.identity.surname = "N\uFFFDmec";
    npcauthoring::Apply(hero, legacyPlayer);
    CHECK(hero.fullName() == "Karel Fischer");

    NpcDefinition def; def.identity.name = "Anna"; def.scriptId = "anna_intro"; def.characterId = "Character_1_char_01";
    def.initialState = {{"hp", 71}, {"mood", 36}, {"can_move", false}, {"can_talk", false}, {"move_speed", 18}, {"dialog_radius", 22}};
    def.personality = {{"patience", 72}}; def.relationshipStates = {{"player", {{"trust", -23}}}};
    NpcInstance npc; npc.scriptId = "type_script"; npc.characterId = "type_character";
    npcauthoring::Apply(npc, def);
    CHECK(npc.name == "Anna"); CHECK(npc.scriptId == "anna_intro"); CHECK(npc.characterId == def.characterId);
    CHECK(npc.hp == 71 && npc.mood == 36); CHECK(!npc.canMove && !npc.canTalk); CHECK(npc.dialogRadius == 22);
    CHECK(npc.personality["patience"] == 72); CHECK(npcauthoring::TrustInPlayer(npc, 50) == -23);
    npc.name = "Pojmenovaná na mapě"; npc.hp = 91; npc.scriptId = "spawn_script";
    npc.spawnOverrides = {{"name", npc.name}, {"hp", 91}, {"script_id", "spawn_script"}, {"character_id", ""}};
    npcauthoring::Apply(npc, def);
    CHECK(npc.name == "Pojmenovaná na mapě" && npc.hp == 91 && npc.scriptId == "spawn_script");
    CHECK(npc.characterId == def.characterId);
    CHECK(npcauthoring::TrustInPlayer(NpcInstance{}, 37) == 37);
}
void PatrikAnimations()
{
    auto* surface = SDL_CreateRGBSurfaceWithFormat(0, 256, 256, 32, SDL_PIXELFORMAT_RGBA32); CHECK(surface);
    auto* renderer = SDL_CreateSoftwareRenderer(surface); CHECK(renderer);
    CharacterManager chars; CHECK(chars.init(renderer, std::string(REMESLO_PROJECT_ROOT) + "/assets/characters"));
    for (const auto* id : {"patrik", "patrik_s_batohem"})
    {
        const auto* character = chars.getCharacter(id); CHECK(character);
        CHECK(chars.getTextureForCharacter(id));
        CHECK(character->sheetW <= 4096 && character->sheetH <= 4096);
        CHECK(character->anchor && character->anchor->x == 64 && character->anchor->y == 110);
        for (const auto* direction : {"down", "up", "left", "right"})
            for (const std::string action : {"idle", "walk", "run", "wave", "pickup", "interact", "use",
                                             "sit_down", "sit_idle", "lie_down", "get_up", "death", "breathe"})
            {
                const auto& animation = character->animations.at(action + "_" + direction);
                const bool sixFrames = action == "pickup" || action == "use" || action == "sit_down" || action == "sit_idle";
                CHECK(animation.frames.size() == (sixFrames ? 6 : 8));
                for (const auto& frame : animation.frames)
                {
                    CHECK(frame.w == 128 && frame.h == 112);
                    CHECK(frame.x >= 0 && frame.y >= 0);
                    CHECK(frame.x + frame.w <= character->sheetW && frame.y + frame.h <= character->sheetH);
                    const auto destination = character->frameDestination(frame, 128.0f, 128.0f, 4, 8);
                    CHECK(destination.x == 60 && destination.y == 10);
                }
            }
    }

    for (const auto* id : {"matej", "matej_s_batohem"})
    {
        const auto* character = chars.getCharacter(id); CHECK(character);
        CHECK(chars.getTextureForCharacter(id));
        CHECK(character->anchor && character->anchor->x == 64 && character->anchor->y == 110);
        for (const auto* direction : {"down", "up", "left", "right"})
        {
            const auto suffix = std::string("_") + direction;
            CHECK(character->animations.at("walk" + suffix).fps == 12);
            CHECK(character->animations.at("run" + suffix).fps == 15);
            CHECK(character->animations.at("sit_idle" + suffix).loop);
            CHECK(!character->animations.at("use" + suffix).loop);
            CHECK(character->animations.at("get_up" + suffix).frames.size() == 8);
        }
    }

    Player runner;
    CHECK(runner.selectCharacter("patrik", chars));
    runner.setPosition(128, 128);
    runner.vx = 90;
    runner.update(.19f, chars);
    CHECK(runner.currentAnim == "walk_right" && runner.currentFrame == 2);
    const float progress = runner.animTime / runner.animFrameDuration;
    runner.vx = 0;
    runner.vy = -90;
    runner.update(0, chars);
    CHECK(runner.currentAnim == "walk_up" && runner.currentFrame == 2);
    CHECK(std::abs(runner.animTime / runner.animFrameDuration - progress) < .0001f);
    runner.vy = -135;
    runner.isSprinting = true;
    runner.update(0, chars);
    CHECK(runner.currentAnim == "run_up" && runner.currentFrame == 2);
    CHECK(std::abs(runner.animTime / runner.animFrameDuration - progress) < .0001f);
    runner.vy = -67.5f;
    runner.update(.05f, chars);
    const float slowerProgress = runner.animTime / runner.animFrameDuration;
    CHECK(runner.currentFrame == 2 && std::abs(slowerProgress - progress - .375f) < .0001f);
    runner.inventory.equipped.back = {"backpack_modern_medium", 1};
    runner.update(0, chars);
    CHECK(runner.characterId == "patrik_s_batohem" && runner.currentFrame == 2);
    CHECK(runner.x == 128 && runner.y == 128);
    CHECK(std::abs(runner.animTime / runner.animFrameDuration - slowerProgress) < .0001f);
    runner.vy = 0;
    runner.update(0, chars);
    CHECK(!runner.isMoving && runner.currentAnim == "idle_up" && runner.currentFrame == 0 && runner.animTime == 0);

    Player player; CHECK(player.selectCharacter("patrik", chars));
    struct Move { float vx, vy; const char* direction; };
    for (const auto& move : {Move{0,1,"down"}, Move{0,-1,"up"}, Move{-1,0,"left"}, Move{1,0,"right"}})
    {
        player.vx = move.vx; player.vy = move.vy; player.isSprinting = false;
        player.update(0, chars); CHECK(player.currentAnim == std::string("walk_") + move.direction);
        player.isSprinting = true;
        player.update(0, chars); CHECK(player.currentAnim == std::string("run_") + move.direction);
        player.vx = player.vy = 0;
        player.update(0, chars); CHECK(player.currentAnim == std::string("idle_") + move.direction);
    }
    CHECK(player.playAnimation("wave", chars));
    player.update(.26f, chars); CHECK(player.currentFrame == 2);
    player.inventory.equipped.back.itemId = "backpack_modern_medium"; player.inventory.equipped.back.count = 1;
    player.update(0, chars);
    CHECK(player.characterId == "patrik_s_batohem" && player.currentAnim == "wave_right" && player.currentFrame == 2);
    player.inventory.equipped.back.clear(); player.update(0, chars);
    CHECK(player.characterId == "patrik" && player.currentFrame == 2);
    player.update(1, chars); CHECK(player.animationOverride.empty() && player.currentAnim == "idle_right");

    for (const auto* action : {"pickup", "interact", "use"})
    {
        CHECK(player.playAnimation(action, chars)); CHECK(player.movementLocked(chars));
        player.vx = 10; player.update(.13f, chars);
        CHECK(player.vx == 0 && player.currentFrame == 1);
        player.update(1, chars); CHECK(!player.movementLocked(chars)); CHECK(player.currentAnim == "idle_right");
    }
    CHECK(player.playAnimation("sit_down", chars)); player.update(1, chars);
    CHECK(player.currentAnim == "sit_down_right" && player.currentFrame == 5 && player.movementLocked(chars));
    CHECK(player.playAnimation("sit_idle", chars)); player.update(2, chars);
    CHECK(player.currentAnim == "sit_idle_right" && player.movementLocked(chars));
    CHECK(player.playAnimation("lie_down_left", chars)); player.update(3, chars);
    CHECK(player.currentAnim == "lie_down_left" && player.currentFrame == 7 && player.movementLocked(chars));
    CHECK(player.playAnimation("auto", chars)); player.update(0, chars); CHECK(!player.movementLocked(chars));
    CHECK(player.playAnimation("walk_left", chars)); player.update(.3f, chars);
    CHECK(player.currentAnim == "walk_left" && player.currentFrame == 3);
    CHECK(!player.playAnimation("unknown", chars)); CHECK(player.currentAnim == "walk_left");
    player.stopAnimation();
    player.stats.condition.health = 0; player.update(2, chars);
    CHECK(player.currentAnim == "death_right" && player.currentFrame == 7 && player.movementLocked(chars));
    player.update(2, chars); CHECK(player.currentFrame == 7);

    CHECK(player.selectCharacter("Character_2_char_05", chars));
    player.stats.condition.health = 100; player.inventory.equipped.back.itemId = "backpack_modern_medium";
    player.inventory.equipped.back.count = 1; player.isSprinting = true; player.vx = 1;
    player.update(.01f, chars);
    CHECK(player.characterId == "Character_2_char_05" && player.currentAnim == "walk_right");
    CHECK(!player.playAnimation("pickup", chars));
    chars.shutdown(); SDL_DestroyRenderer(renderer); SDL_FreeSurface(surface);
}
void InvalidCharacterAssets()
{
    Fixture fixture;
    const auto folder = fixture.root / "assets/characters";
    const auto path = folder / "Character_1.json";
    const auto original = Read(path);
    auto* surface = SDL_CreateRGBSurfaceWithFormat(0, 64, 64, 32, SDL_PIXELFORMAT_RGBA32); CHECK(surface);
    auto* renderer = SDL_CreateSoftwareRenderer(surface); CHECK(renderer);
    CharacterManager chars;
    auto reject = [&](const json& data, const std::string& message)
    {
        Write(path, data);
        CHECK(!chars.init(renderer, folder.string()));
        CHECK(chars.lastError().find(message) != std::string::npos);
        CHECK(chars.characterIds().empty());
    };

    auto data = original;
    data["characters"][1]["animations"]["walk_up"]["frames"][0]["x"] = 576;
    reject(data, "walk_up / frame 1");
    data = original;
    data["characters"][1]["animations"]["walk_up"]["frames"] = json::array();
    reject(data, "'frames' must be a non-empty array");
    data = original;
    data["characters"][1]["animations"].erase("walk_up");
    reject(data, "missing directional animation walk_up");
    data = original;
    data["characters"][1]["anchor"] = {{"x", 0.5}, {"y", 0}};
    reject(data, "x must be a non-negative integer");
    data = original;
    data["characters"][1]["sheet"] = "lfs.png";
    std::ofstream(folder / "lfs.png") << "version https://git-lfs.github.com/spec/v1\n";
    reject(data, "git lfs pull");
    Write(path, original);
    CHECK(chars.init(renderer, folder.string()));

    chars.shutdown(); SDL_DestroyRenderer(renderer); SDL_FreeSurface(surface);
}
void RuntimeAnimations()
{
    Fixture fixture; Catalog catalog; std::string error; CHECK(catalog.load(fixture.root, error));
    auto* ch = catalog.character("Character_1_char_01");
    auto& animations = (*ch)["animations"];
    const auto frame = animations["idle_down"]["frames"][0];
    const json threeFrames = {{"fps", 10}, {"loop", true}, {"frames", json::array({frame,frame,frame})}};
    animations["idle_down"] = threeFrames;
    animations["walk_right"] = threeFrames;
    animations["walk_up"] = {{"fps", 10}, {"loop", true}, {"frames", json::array({frame,frame,frame,frame,frame})}};
    CHECK(catalog.save(error));
    auto* surface = SDL_CreateRGBSurfaceWithFormat(0, 64, 128, 32, SDL_PIXELFORMAT_RGBA32); CHECK(surface);
    auto* renderer = SDL_CreateSoftwareRenderer(surface); CHECK(renderer);
    CharacterManager chars; CHECK(chars.init(renderer, (fixture.root / "assets/characters").string()));
    Player player; CHECK(player.selectCharacter("Character_1_char_01", chars));
    player.update(.11f, chars); CHECK(player.currentFrame == 1); player.update(.2f, chars); CHECK(player.currentFrame == 0);
    player.vx = 1; player.update(.01f, chars); CHECK(player.currentAnim == "walk_right" && player.currentFrame == 0);
    player.vx = 0; player.update(.01f, chars); CHECK(player.currentAnim == "idle_right" && player.currentFrame == 0);
    player.vx = 90;
    player.update(.225f, chars);
    CHECK(player.currentFrame == 2);
    player.vx = 0;
    player.vy = -90;
    player.update(0, chars);
    CHECK(player.currentAnim == "walk_up" && player.currentFrame == 3);
    CHECK(std::abs(player.animTime / player.animFrameDuration - .75f) < .0001f);
    chars.shutdown();
    // Solid-color atlas makes the actual NPC renderer's FPS/loop/idle behavior observable.
    auto* atlas = SDL_CreateRGBSurfaceWithFormat(0, 48, 16, 32, SDL_PIXELFORMAT_RGBA32); CHECK(atlas);
    json frames = json::array();
    for (int i = 0; i < 3; ++i)
    {
        SDL_Rect rect{i * 16, 0, 16, 16};
        SDL_FillRect(atlas, &rect, SDL_MapRGBA(atlas->format, i == 0 ? 255 : 0, i == 1 ? 255 : 0, i == 2 ? 255 : 0, 255));
        frames.push_back({{"x", i * 16}, {"y", 0}, {"w", 16}, {"h", 16}});
    }
    CHECK(IMG_SavePNG(atlas, (fixture.root / "assets/characters/test.png").string().c_str()) == 0);
    SDL_FreeSurface(atlas);
    Write(fixture.root / "assets/characters/test.json", {{"characters", json::array({{{"id", "test"}, {"sheet", "test.png"}, {"anchor", {{"x", 3}, {"y", 12}}},
        {"animations", {{"idle_down", {{"fps", 10}, {"loop", false}, {"frames", frames}}}}}}})}});
    CHECK(chars.init(renderer, (fixture.root / "assets/characters").string()));
    NpcManager npcs; NpcInstance npc; npc.id = "test"; npc.characterId = "test";
    npc.x = npc.targetX = 32; npc.y = npc.targetY = 64;
    npcs.npcs().push_back(npc);
    auto color = [&](int expected)
    {
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255); SDL_RenderClear(renderer);
        npcs.render(renderer, 0, 0, chars); SDL_RenderPresent(renderer);
        Uint32 pixel; SDL_Rect point{43, 66, 1, 1};
        CHECK(SDL_RenderReadPixels(renderer, &point, SDL_PIXELFORMAT_RGBA32, &pixel, sizeof pixel) == 0);
        Uint8 r,g,b,a; SDL_GetRGBA(pixel, surface->format, &r,&g,&b,&a);
        CHECK((expected == 0 && r == 255) || (expected == 1 && g == 255) || (expected == 2 && b == 255));
    };
    npcs.stepMovement(.11f); color(1); npcs.stepMovement(.5f); color(2); npcs.stepMovement(.5f); color(2);
    player.vx = player.vy = 0;
    CHECK(player.selectCharacter("test", chars)); player.update(.11f, chars); CHECK(player.currentFrame == 1);
    player.update(.5f, chars); CHECK(player.currentFrame == 2); player.update(.5f, chars); CHECK(player.currentFrame == 2);
    auto& instance = npcs.npcs()[0]; instance.canMove = false; instance.targetX = 100;
    npcs.stepMovement(1); CHECK(instance.x == 32);
    instance.awarenessRadius = 25; instance.dialogRadius = 22; instance.greetingRadius = 0;
    AudioManager audio;
    npcs.updateReactions(53, 64, audio, 0); CHECK(instance.playerNearby && instance.playerInDialogRange);
    npcs.updateReactions(55, 64, audio, 0); CHECK(instance.playerNearby && !instance.playerInDialogRange);
    instance.canTalk = false; npcs.updateReactions(53, 64, audio, 0); CHECK(!instance.playerInDialogRange);
    npcs.updateReactions(60, 64, audio, 0); CHECK(!instance.playerNearby);
    chars.shutdown(); SDL_DestroyRenderer(renderer); SDL_FreeSurface(surface);
}
}
int main()
{
    try
    {
        CHECK(SDL_Init(SDL_INIT_TIMER) == 0); CHECK((IMG_Init(IMG_INIT_PNG) & IMG_INIT_PNG) != 0);
        ProjectData(); RoundTripAndReferences(); ValidationAndConflict(); RuntimePrecedence(); RuntimeAnimations(); PatrikAnimations(); InvalidCharacterAssets();
        IMG_Quit(); SDL_Quit(); std::cout << "NPC catalog, references, authoring and animation tests passed.\n"; return 0;
    }
    catch (const std::exception& ex) { std::cerr << ex.what() << '\n'; return 1; }
}
