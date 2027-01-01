#include "game/ItemCatalog.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>

#define CHECK(x) do { if (!(x)) throw std::runtime_error(std::string(__func__) + ": " + #x); } while (false)
namespace fs = std::filesystem;
using json = nlohmann::json;
using itemcatalog::Catalog;
namespace
{
void Write(const fs::path& path, const json& data)
{
    fs::create_directories(path.parent_path());
    std::ofstream out(path);
    out << data.dump(2) << '\n';
    CHECK(out.good());
}
json Read(const fs::path& path) { std::ifstream in(path); return json::parse(in); }

struct Fixture
{
    fs::path root = fs::temp_directory_path() /
        ("remeslo-items-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    Fixture()
    {
        auto base = itemcatalog::DefaultItem();
        base["id"] = "bread";
        base["name"] = "Výchozí chleba";
        base["custom_extension"] = {{"future", json::array({1, "two", false})}};
        Write(root / "assets/data/Items.json", {{"version", 17}, {"items", json::array({base})}});
        Write(root / "data/items/Items.json", {{"items", json::array({
            {{"id", "bread"}, {"weight", 10}},
            {{"id", "legacy_food"}, {"food", true}, {"stackable", true}, {"max_stack", 10}}
        })}});
        for (const char* lang : {"cs", "en"})
            Write(root / "data/localization" / lang / "items.json", {{"language", lang}, {"custom", 42},
                {"items", {{"bread", {{"name", "Přeložený chleba"}, {"description", "Český text č. 1"},
                    {"flavorText", "Příběh"}, {"unknown_translation", true}}}}}});
    }
    ~Fixture() { std::error_code ec; fs::remove_all(root, ec); }
};

void TestProjectAndRuntimeFields()
{
    Catalog project;
    std::string error;
    if (!project.load(REMESLO_PROJECT_ROOT, error)) throw std::runtime_error(error);
    CHECK(!project.dirty());
    for (const auto& source : project.sources)
        for (const auto& item : source.data.at("items")) CHECK(itemcatalog::ValidateItem(item, error));

    auto item = itemcatalog::DefaultItem();
    item.update({{"id", "complete"}, {"name", "Úplný předmět"}, {"description", "Popis"}, {"flavorText", "Příběh"},
        {"spriteId", "assets/smithing/items/hammer.png"}, {"audioNoteSfx", "hammer"}, {"category", "Container"},
        {"weight", 2.5}, {"volume", 3.25}, {"stackable", true}, {"maxStack", 37}, {"equippable", true},
        {"equipSlot", "Back"}, {"beltCompatible", true}, {"preferredBeltSlot", "Utility2"}, {"isContainer", true},
        {"containerWeightCapacity", 12.5}, {"containerVolumeCapacity", 45.0}, {"warmth", 8}, {"rainProtection", 15},
        {"outfitAuthenticity", -12}, {"socialValue", -5}, {"waterCapacity", 3.0}, {"toolPower", 25.0},
        {"quickUsable", true}, {"lockedInInventory", true}});
    CHECK(itemcatalog::ValidateItem(item, error));
    const auto def = itemcatalog::FromJson(item);
    CHECK(def.id == "complete" && def.name == "Úplný předmět");
    CHECK(def.description == "Popis" && def.flavorText == "Příběh");
    CHECK(def.spriteId == "assets/smithing/items/hammer.png" && def.audioNoteSfx == "hammer");
    CHECK(def.category == ItemCategory::Container && def.weight == 2.5f && def.volume == 3.25f);
    CHECK(def.stackable && def.maxStack == 37 && def.equippable && def.equipSlot == EquipSlot::Back);
    CHECK(def.beltCompatible && def.preferredBeltSlot == BeltSlot::Utility2 && def.isContainer);
    CHECK(def.containerWeightCapacity == 12.5f && def.containerVolumeCapacity == 45.0f);
    CHECK(def.warmth == 8 && def.rainProtection == 15 && def.outfitAuthenticity == -12 && def.socialValue == -5);
    CHECK(def.waterCapacity == 3 && def.toolPower == 25 && def.quickUsable && def.lockedInInventory);
    item["stackable"] = false;
    CHECK(itemcatalog::FromJson(item).maxStack == 1);
    CHECK(itemcatalog::FromJson({{"id", "old"}, {"food", true}, {"stackable", true}, {"max_stack", 10}}).maxStack == 10);
    CHECK(itemcatalog::FromJson({{"id", "old"}, {"food", true}}).category == ItemCategory::Food);
    CHECK(itemcatalog::FromJson({{"id", "old"}, {"drink", true}}).category == ItemCategory::Drink);
    CHECK(itemcatalog::FromJson({{"id", "old"}, {"medicine", true}}).category == ItemCategory::Medicine);
    CHECK(itemcatalog::FromJson({{"id", "old"}, {"equipSlot", "ToolHand"}}).equipSlot == EquipSlot::MainHand);
    CHECK(itemcatalog::FromJson({{"id", "old"}, {"preferredBeltSlot", "Food"}}).preferredBeltSlot == BeltSlot::Utility1);
}

void TestCreateCloneRenameAndRoundTrip()
{
    Fixture fixture;
    Catalog catalog;
    std::string error;
    CHECK(catalog.load(fixture.root, error));
    CHECK(catalog.isOverridden(0, "bread"));
    CHECK(!catalog.isOverridden(0, "legacy_food"));
    CHECK(!catalog.isOverridden(1, "bread"));
    const auto original = catalog.sources[1].data;
    const auto fresh = catalog.add(1);
    CHECK(catalog.sources[1].data["items"][fresh]["id"] == "new_item");
    auto prototype = catalog.sources[1].data["items"][0];
    const auto clone = catalog.add(1, &prototype);
    const auto cloneId = catalog.sources[1].data["items"][clone]["id"].get<std::string>();
    CHECK(cloneId == "bread_copy");
    CHECK(catalog.localizations[0].data["items"][cloneId] == catalog.localizations[0].data["items"]["bread"]);
    CHECK(catalog.localizations[1].data["items"][cloneId]["unknown_translation"] == true);
    CHECK(catalog.sources[1].data["items"][clone]["custom_extension"] == prototype["custom_extension"]);
    catalog.add(1, &prototype);
    CHECK(catalog.sources[1].data["items"].back()["id"] == "bread_copy_2");

    auto renamed = catalog.sources[1].data["items"][clone];
    renamed["id"] = "bread_rye";
    renamed["weight"] = 0.75;
    CHECK(catalog.replace(1, clone, renamed, error));
    catalog.localizations[0].data["items"]["bread_rye"]["name"] = "Žitný chléb";
    CHECK(catalog.save(error));
    CHECK(!catalog.dirty());
    CHECK(catalog.sources[1].data["items"][0] == original["items"][0]);
    Catalog reloaded;
    CHECK(reloaded.load(fixture.root, error));
    CHECK(reloaded.sources[1].data == catalog.sources[1].data);
    CHECK(reloaded.sources[1].data["version"] == 17);
    CHECK(reloaded.localizations[0].data["custom"] == 42);
    CHECK(reloaded.localizations[0].data["items"]["bread_rye"]["name"] == "Žitný chléb");
    CHECK(reloaded.localizations[1].data["items"]["bread_rye"]["description"] == "Český text č. 1");
    CHECK(reloaded.sources[0].data["items"][1]["max_stack"] == 10);
    for (const auto& entry : fs::recursive_directory_iterator(fixture.root))
        CHECK(entry.path().extension() != ".tmp" && entry.path().extension() != ".bak");
}

void TestValidationAndWriteConflicts()
{
    Fixture fixture;
    Catalog catalog;
    std::string error;
    CHECK(catalog.load(fixture.root, error));
    const auto index = catalog.add(1);
    const auto valid = catalog.sources[1].data["items"][index];
    for (const auto& invalid : {json{{"id", "bread"}}, json{{"id", ""}}, json{{"id", "   "}},
        json{{"id", "broken"}, {"weight", -1}}, json{{"id", "broken"}, {"maxStack", 0}},
        json{{"id", "broken"}, {"stackable", "yes"}}, json{{"id", "broken"}, {"equipSlot", "Wrong"}}})
    {
        CHECK(!catalog.replace(1, index, invalid, error));
        CHECK(!error.empty());
        CHECK(catalog.sources[1].data["items"][index] == valid);
    }
    const auto file = fixture.root / "assets/data/Items.json";
    auto external = Read(file);
    external["edited_elsewhere"] = true;
    Write(file, external);
    CHECK(!catalog.save(error));
    CHECK(Read(file) == external);
    CHECK(catalog.dirty());
    // A failed reload also leaves the editor's draft intact.
    Write(file, {{"items", "not an array"}});
    CHECK(!catalog.load(fixture.root, error));
    CHECK(catalog.sources[1].data["items"][index] == valid);
}
}

int main()
{
    try
    {
        TestProjectAndRuntimeFields();
        TestCreateCloneRenameAndRoundTrip();
        TestValidationAndWriteConflicts();
        std::cout << "Item catalog tests passed.\n";
        return 0;
    }
    catch (const std::exception& ex) { std::cerr << ex.what() << '\n'; return 1; }
}
