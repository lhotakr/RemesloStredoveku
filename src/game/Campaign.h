#pragma once
#include "QuestDefinition.h"
#include <SDL.h>
#include <string>
#include <unordered_map>
#include <array>
#include <optional>

#include "../terrain/TileMap.h"
#include "../terrain/TerrainRenderer.h"
#include "../terrain/TerrainTileset.h"
#include "../terrain/ObjectCatalog.h"
#include "../ImGuiUtils.h"
#include "DialogManager.h"
#include "Player.h"
#include "game/PlayerStats.h"
#include "CharacterManager.h"
#include "NpcManager.h"
#include "GameTime.h"
#include "LiturgicalCalendar.h"
#include "SunCycle.h"
#include "MoonCycle.h"
#include <unordered_set>
#include "../audio/AudioManager.h"
#include "../PlayerInventory.h"
#include "../ItemDef.h"
#include "../ItemTypes.h"
#include "WeatherSystem.h"
#include "../NpcDefinition.h"
#include <terrain/ObjectCatalog.h>

#include "ForageDatabase.h"
#include "ForageSystem.h"
#include "InteriorInteractionEvent.h"
#include "smithing/NailForgingController.h"
#include "smithing/NailSmithing.h"
#include "smithing/SmithingNailAudioController.h"
#include "CinematicScene.h"
#include "sequence/SequenceManager.h"
#include "sequence/SequenceMarkers.h"

#include <nlohmann/json.hpp>

class BuildInteriorEngine;

enum class DayPhase
{
    Dawn,
    Morning,
    Forenoon,
    Noon,
    Afternoon,
    LateDay,
    Evening,
    Night
};

enum class Season
{
    Spring,
    Summer,
    Autumn,
    Winter
};

enum class GameRenderMode
{
    Campaign2D,
    Cinematic25D
};

class Campaign : public sequence::ISequenceContext
{
public:
    bool init(SDL_Window* window, SDL_Renderer* renderer);
    void shutdown();
    bool loadMapLinksForCurrentMap();

    void handleEvent(const SDL_Event& e);
	void update(float dt);
    void render();
    bool handleSharedUiEvent(const SDL_Event& e);
    void updateSharedRuntime(float dt, bool playerMoving = false, bool playerRunning = false);
    void updateInteriorAudio(const BuildInteriorEngine* interior);
    void renderSharedHudOverlay();

    bool loadMap(const std::string& path, const std::string& spawnId);
    bool saveMap(const std::string& path);
    bool consumePendingInteriorTransition(std::string& outInteriorId, std::string& outSpawnId);
    bool sharedUiBlocksMouseLook() const;
    bool handleInteriorInteraction(const InteriorInteractionEvent& event);
    const std::string& currentMapPath() const { return m_currentMapPath; }
    float playerX() const;
    float playerY() const;
    void setPlayerPosition(float x, float y);
    void setLanguage(const std::string& language) { m_language = (language == "en") ? "en" : "cs"; }
    void setMusicVolume(int volume) { m_audioManager.setMusicVolume(volume); }
    const PlayerStats& playerStats() const { return m_player.stats; }
    PlayerStats& playerStats() { return m_player.stats; }
    void setGameDateTime(int day, int month, int year, int hour, int minute);
    nlohmann::json saveRuntimeState() const;
    void loadRuntimeState(const nlohmann::json& state);
    bool startNewGameIntro();
    bool isIntroPlaying() const { return m_newGameIntroActive; }
    void completeIntro();
    bool isIntroCompleted() const;
    bool startSequencePreview(const sequence::SequenceDefinition& definition, const std::string& nodeId, const std::string& sceneId,
        float seekTime = -1.0f, const nlohmann::json& sceneDocument = nlohmann::json(),
        const std::unordered_map<std::string, nlohmann::json>& sceneDocuments = {},
        const sequence::MapMarkerSets& mapMarkers = {});
    void updateSequencePreview(float dt);
    void pauseSequencePreview(bool paused);
    void stepSequencePreview() { m_sequenceManager.stepAction(); }
    sequence::Status sequenceStatus() const { return m_sequenceManager.status(); }
    void renderSequenceText(ImDrawList& draw, ImVec2 position, ImVec2 size) const;

	NpcDefinitionRegistry m_npcDefinitions;

	struct MapLinkDef
	{
		int id = 0;
		std::string targetMap;
		std::string targetLocation;
		std::string targetSpawnId;
	};

	std::vector<MapLinkDef> m_currentMapLinks;
	std::string m_currentMapPath;

private:
    SDL_Window* m_window = nullptr;
    SDL_Renderer* m_renderer = nullptr;
    std::string m_language;

    // world/camera
    int m_camX = 0, m_camY = 0;
    int m_tileSize = 32;

    // map + render
    TileMap m_map = TileMap(64, 64, 32);
    TerrainTileset m_tileset;
    TerrainRenderer m_terrainRenderer;

    // objects
    gameobj::ObjectCatalog m_objCatalog;
	std::unordered_map<std::string, SDL_Texture*> m_objAtlases; // atlas pro ka�d� surface (pro optimalizaci renderu, aby se nemuselo bindovat X r�zn�ch atlas� pro r�zn� objekty na stejn� tile)
    bool m_drawObjColliders = false;

    bool loadObjectAtlases(std::string* outError = nullptr);
    void destroyObjectAtlases();
    SDL_Texture* textureForObject(const gameobj::ObjectDef& def) const;

    // player
    Player m_player;
    CharacterManager m_characterManager;

    // hud + Player needs
    void updatePlayerNeeds(int elapsedGameMinutes);
    void updatePlayerNeeds(int elapsedGameMinutes, bool moving, bool running);
    void renderDebugHud();
	void renderHud();
	bool m_showDebugHud = false;

    // NPCs
    NpcManager m_npcManager;

    // input
    bool m_running = true;

    // console
    bool m_consoleOpen = false;
    char m_consoleInput[256] = "";
    std::vector<std::string> m_consoleLog;
    bool m_godMode = false;

    void renderConsole();
    void executeConsoleCommand(const std::string& cmd);
    void consoleLog(const std::string& text);

    // Debug time skip: unlike "set time", this advances needs/poisoning systems too.
    void debugAdvanceTimeMinutes(int totalMinutes);
    void debugAdvanceClockOnly(int minutes);
    int m_debugSkipHours = 8;

    std::vector<std::string> m_consoleHistory;
    int m_consoleHistoryIndex = -1; // -1 = not browsing, 0.N-1 = browsing history
    bool m_consoleScrollToBottom = false;
    bool m_consoleFocusInput = false;

    static int ConsoleInputCallback(ImGuiInputTextCallbackData* data);

    bool shouldBlockLetterHotkeys() const;

    // Sequences / cutscenes
    void updateSequenceRuntime(float dt);
    void renderSequenceActors();
    void renderIntroArrow(int screenW, int screenH) const;
    void renderSequenceOverlay();
    void loadSequenceMarkersForCurrentMap();
    void clearSequenceActors();

    void sequenceLog(const std::string& message) override;
    bool hasStoryFlag(const std::string& flag) const override;
    void setStoryFlag(const std::string& flag) override;
    bool loadScene(const std::string& sceneId) override;
    bool resolveMarker(const std::string& markerId, sequence::Vec2& out) const override;
    bool resolveCameraMarker(const std::string& markerId, sequence::CameraPose& out) const override;
    bool getCameraPose(sequence::CameraPose& out) const override;
    void setCameraPose(const sequence::CameraPose& pose) override;
    bool spawnActor(const sequence::ActorSpawnDef& def) override;
    void removeActor(const std::string& actorId) override;
    void setActorVisible(const std::string& actorId, bool visible) override;
    bool getActorPosition(const std::string& actorId, sequence::Vec2& out) const override;
    bool setActorPosition(const std::string& actorId, sequence::Vec2 pos) override;
    void setActorAnimation(const std::string& actorId, const std::string& animationId) override;
    void faceActor(const std::string& actorId, const std::string& directionOrTarget) override;
    void setCameraPosition(sequence::Vec2 pos) override;
    void setCameraFollow(const std::string& actorId) override;
    void setCameraFollow(const std::string& actorId, const sequence::CameraFollowSettings& settings) override;
    void setCameraShake(float intensity, float duration, float frequency) override;
    void setFadeAlpha(float alpha) override;
    void setFlashAlpha(float alpha) override;
    void showSequenceText(const std::string& text, float duration, const sequence::TextStyle& style) override;
    void hideSequenceText() override;
    void playMusic(const std::string& id, int loops, int fadeMs) override;
    void stopMusic(int fadeMs) override;
    void playSfx(const std::string& id) override;
    void playVoice(const std::string& id) override;
    void playSfx(const std::string& id, float volume, float durationSeconds = 0.0f) override;
    void playVoice(const std::string& id, float volume) override;
    void setSequenceMusicVolume(float volume, float fadeSeconds) override;
    void setSequenceSfxVolume(float volume) override;
    void duckSequenceMusic(float volume, float holdSeconds, float fadeOutSeconds, float fadeInSeconds) override;
    void restoreSequenceMusic(float fadeSeconds) override;
    bool pickupSequenceItem(const std::string& item, int count, const std::string& prop, const std::string& onceFlag) override;
    void setTimeOfDay(const std::string& value) override;
    void setWeather(const nlohmann::json& data) override;
    bool loadMapForSequence(const std::string& mapIdOrPath, const std::string& spawnId) override;
    void teleportPlayer(sequence::Vec2 pos) override;
    void enablePlayerControl(bool enabled) override;
    bool sequenceWalkHeld() const override;
    bool sequenceHasReached(const std::string& marker, float radius) override;
    void startDialog(const std::string& npcOrDialogId) override;
    void changeRendererMode(const std::string& mode) override;

    struct SequenceActorRuntime
    {
        std::string id;
        std::string kind;
        std::string ref;
        std::string sprite;
        std::string characterId;
        float x = 0.0f;
        float y = 0.0f;
        bool visible = true;
        float rotation = 0.0f;
        float scale = 1.0f;
        std::string animation;
        float animTime = 0.0f;
    };

    sequence::SequenceManager m_sequenceManager;
    bool m_newGameIntroActive = false;
    bool m_sequencePreviewMode = false;
    std::unordered_map<std::string, nlohmann::json> m_sequencePreviewSceneDocuments;
    sequence::MapMarkerSets m_sequencePreviewMapMarkers;
    bool m_sequencePreviewSeeking = false;
    std::string m_sequenceSeekMusic;
    float m_sequenceSeekMusicStart = 0.0f;
    int m_sequenceSeekMusicLoops = -1;
    CinematicScene m_cinematicScene;
    std::vector<sequence::SequenceMarker> m_sequenceMarkers;
    std::unordered_map<std::string, SequenceActorRuntime> m_sequenceActors;
    std::unordered_map<std::string, std::string> m_sequenceActorAliases;
    bool m_sequencePlayerControlEnabled = true;
    bool m_sequenceCameraOverride = false;
    bool m_sequenceCameraFollow = false;
    std::string m_sequenceCameraActor;
    sequence::Vec2 m_sequenceCameraPos;
    float m_sequenceCameraShakeIntensity = 0.0f;
    float m_sequenceCameraShakeRemaining = 0.0f;
    float m_sequenceFadeAlpha = 0.0f;
    float m_sequenceFlashAlpha = 0.0f;
    std::string m_sequenceText;
    sequence::TextStyle m_sequenceTextStyle;
    float m_sequenceTextRemaining = 0.0f;
    GameRenderMode m_renderMode = GameRenderMode::Campaign2D;

	std::string m_consoleAutocompleteBase;
	std::vector<std::string> m_consoleAutocompleteMatches;
	int m_consoleAutocompleteIndex = -1;

	std::vector<std::string> buildConsoleCommandList() const;
	std::vector<std::string> findConsoleMatches(const std::string& prefix) const;
	void resetConsoleAutocomplete();
	int handleConsoleAutocomplete(ImGuiInputTextCallbackData* data);
	int hudStatusColumnIndex(float value01) const;
	int hudStatusFrameAt(int row, int col) const;
    float hudHeat01() const;
    float hudCold01() const;
    bool getHudDayBlendFrames(int& outA, int& outB, float& outT) const;


    // time&date management
    GameTime m_gameTime;
    LiturgicalCalendar m_liturgicalCalendar;
    SunCycle m_sunCycle;

    // moon cycle (for moon phase and brightness, which can affect sky darkness at night)
    MoonCycle m_moonCycle;
    SDL_Texture* m_skyOverlay = nullptr; // rendered on top of everything, tinted based on time of day (e.g. dark at night, reddish during sunrise/sunset)
    float m_skyOverlayScrollX = 0.0f; // for parallax effect
    float m_skyOverlayScrollY = 0.0f;
    float m_cloudTime = 0.0f; // for animating clouds in the sky overlay
    float m_cloudBaseSpeedX = 5.0f; // pixels per second
    float m_cloudBaseSpeedY = 1.5f; // pixels per second
    const char* seasonToString(Season season) const;

    DayPhase getDynamicDayPhase() const;
    Season getSeason() const;
    const char* dayPhaseToString(DayPhase phase) const;

	float computeSkyDarkness() const; // 0 = fully bright, 1 = fully dark
	void updateSkyOverlay(float dt);
	void renderSkyOverlay();
	void renderSharedTimeOverlay();

	// lighting
	SDL_Texture* m_lightMask = nullptr; // for dynamic lighting (e.g. torch light around player)
	SDL_Texture* m_lightSoftTex = nullptr; // for soft circular light (used as a mask when rendering the light mask)
    
	void ensureLightMask(int scrennW, int screenH);
	void renderLightMask(int screenW, int screenH, float darkness);
	void drawLightOnMask(int screenX, int screenY, float radiusPx, Uint8 intensity);

	// fog of war (black mask that hides unexplored areas of the map; revealed areas are "cut out" from the mask, and explored but currently out-of-sight areas are darkened but still visible)
	// WarCraft II style :)
	SDL_Texture* m_fowOverlay = nullptr; // rendered on top of everything, with "holes" cut out for currently visible area, and darkened for explored but currently not visible area
    SDL_Texture* m_fowMask = nullptr;

    std::vector<uint8_t> m_fowVisited;

    void ensureFowMask(int screenW, int screenH);
    void updateFogOfWar();
    void renderFogOfWar(int screenW, int screenH);

	// NPC interaction
    int m_nearNpcIndex = -1;
    bool m_interactPressedLastFrame = false;
	bool m_npcDialogOpen = false;
	int m_dialogNpcIndex = -1;

    void resolvePlayerVsNpcs();
    void updateNearbyNpc();
    void tryInteractWithNpc();
    void tryUseMapLinkUnderPlayer();
    void renderNpcDialog();
    std::string m_pendingInteriorTransitionId;
    std::string m_pendingInteriorTransitionSpawnId;

	// dialogs
    DialogManager m_dialogManager;

    const DialogDefinition* m_activeDialog = nullptr;
    std::string m_activeDialogNodeId;

    std::unordered_set<std::string> m_storyFlags;

    void applyDialogChoiceEffects(const DialogChoice& choice);
    std::string formatChoiceLabel(const DialogChoice& choice) const;
	bool isDialogNodeAvailable(const DialogNode& node) const;
	bool isDialogChoiceAvailable(const DialogChoice& choice) const;

private:
    void ensureCameraOnPlayer(int screenW, int screenH);

    void clampPlayerToMap();
    bool spawnPlayerFromMap();
    bool spawnPlayerFromMapAt(const std::string& spawnId);

    // collisions
	bool wouldPlayerCollideWithObjectsAt(float testX, float testY) const;
	bool wouldPlayerCollideWithTerrainAt(float testX, float testY) const;
	bool wouldPlayerCollideWithNPCsAt(float testX, float testY) const;
    void resolvePlayerVsObjects();

    AudioManager m_audioManager;
    smithing::SmithingNailAudioController m_smithingNailAudio{m_audioManager};
    struct InteriorLoopAudioState
    {
        int channel = -1;
        std::string path;
        int volume0_128 = 0;
        bool loadAttempted = false;
        bool loaded = false;
    };
    std::unordered_map<std::string, InteriorLoopAudioState> m_interiorLoopAudio;
    int m_nextInteriorLoopChannel = 20;
	
    // items
    std::unordered_map<std::string, ItemDef> m_itemDefs;
    bool loadItemDefs(const std::string& path, std::string* outError = nullptr);

    // inventory ui
    bool m_inventoryOpen = false;
	bool m_inventoryFocus = false;
	SDL_Texture* m_defaultItemIcon = nullptr;

	// pro jednoduchost jen jedna "drzena" item stack promenna pro celej inventar, ktery se zobrazuje jako "drzeny" pri drag&dropu mezi sloty (kdyz se klikne na slot s itemem, tak se ten item "vezme do ruky" a zobrazi se jako drzeny, a source ukazuje na slot, ze ktereho se item vzal, ktery se pri dropu aktualizuje)
    struct InventoryDragState
    {
        bool active = false;
        ItemStack stack;
        ItemStack* source = nullptr;
    };

	// proste struct pro uchovani stavu pri drag&dropu itemu mezi sloty (kdyz je aktivni, tak se stack zobrazuje jako "drzeny" a source ukazuje na slot, ze ktereho se item vzal, ktery se pri dropu aktualizuje)
    InventoryDragState m_dragItem;
    void drawLabeledSlot(const char* label, const char* id, ItemStack& slotRef, float slotSize);
    bool drawItemSlot(
        const char* id,
        ItemStack& slot,
        const std::unordered_map<std::string, ItemDef>& defs,
        float size = 40.0f);

    void renderInventoryUI();
    void renderQuickAccessBar();
    void renderPlayerOverviewUI();
    void renderCraftsUI();
    bool m_playerOverviewOpen = false;
    bool m_playerOverviewFocus = false;
    bool m_craftsOpen = false;
    bool m_craftsFocus = false;

    bool canPlaceItemIntoSlot(
        const ItemStack& movingStack,
        const ItemStack& targetSlot,
        const std::string& slotId,
        const std::unordered_map<std::string, ItemDef>& defs) const;

    bool isEquipmentSlotId(const std::string& slotId) const;

    bool drawContainerSlot(
        const char* id,
        ContainerInventory& container,
        int index,
        const std::unordered_map<std::string, ItemDef>& defs,
        float size);

    std::unordered_map<std::string, SDL_Texture*> m_itemIconCache;
    std::unordered_map<std::string, SDL_Texture*> m_craftIconCache;

    SDL_Texture* getItemIconTexture(const ItemDef& def);
    SDL_Texture* getCraftIconTexture(const std::string& iconPath);
    void unloadItemIcons();
    void unloadCraftIcons();

    struct SmithingMinigameAssets
    {
        bool loadAttempted = false;
        SDL_Texture* forgeBackground = nullptr;
        SDL_Texture* anvilBackground = nullptr;
        SDL_Texture* quenchBackground = nullptr;
        SDL_Texture* testingBackground = nullptr;
        SDL_Texture* nailWorkpieceAtlas = nullptr;
        SDL_Texture* nailDefectAtlas = nullptr;
        SDL_Texture* handsToolsAtlas = nullptr;
        SDL_Texture* effectsAtlas = nullptr;
        SDL_Texture* nailAnimationWorkpieceAtlas = nullptr;
        SDL_Texture* hammerStrikeAtlas = nullptr;
        SDL_Texture* tongsRotateAtlas = nullptr;
        SDL_Texture* nailAnimationEffectsAtlas = nullptr;
    };

    smithing::NailTrainingBatchState m_nailTrainingBatch;
    smithing::NailForgingController m_nailForgingController;
    SmithingMinigameAssets m_smithingAssets;
    std::unordered_set<std::string> m_skillEvidence;
    bool m_nailTrainingUiOpen = false;
    bool m_hasLastNailEvaluation = false;
    smithing::NailEvaluationResult m_lastNailEvaluation;
    std::string m_nailTrainingStation = "stock";
    std::string m_nailLastMessageKey;
    float m_nailStrikePosition = 0.50f;
    float m_nailStrikeForce = 0.55f;
    int m_nailStrikeRotation = 0;
    float m_nailStrikeFlash = 0.0f;
    std::string m_nailVisualStation;
    std::string m_nailPreviousVisualStation;
    float m_nailStationTransition = 1.0f;
    int m_nailVisualWorkpieceFrame = -1;
    int m_nailPreviousWorkpieceFrame = -1;
    bool m_nailVisualWorkpieceUsesAnimationAtlas = false;
    bool m_nailPreviousWorkpieceUsesAnimationAtlas = false;
    float m_nailWorkpieceTransition = 1.0f;
    float m_nailToolSmoothedPosition = 0.50f;
    float m_nailToolImpactPosition = 0.50f;
    bool m_nailStrikeKeyWasDown = false;
    bool m_nailStrikePowerSelecting = false;
    float m_nailStrikePowerPhase = 0.0f;
    bool m_nailForgeInserted = false;
    bool m_nailForgeDragging = false;
    float m_nailForgeZoneX = 0.50f;
    float m_nailForgeZoneY = 0.50f;
    float m_nailForgeHeatAccumulator = 0.0f;
    bool m_nailQuenchActive = false;
    std::string m_lastBenesGuidanceVoiceId;
    float m_benesGuidanceVoiceCooldown = 0.0f;
    int m_nailHammerFrame = 0;
    int m_nailTongsFrame = 0;
    int m_nailEffectFrame = -1;
    std::optional<smithing::NailHammerStrike> m_pendingNailHammerStrike;

    int currentGameMinuteSerial() const;
    void beginBenesNailTraining();
    void openNailTrainingStation(const std::string& stationId);
    void updateSmithingTrainingRuntime(int elapsedGameMinutes, float dt);
    void updateSmithingAudioForAnimationEvents();
    void renderNailTrainingUi();
    void renderNailTrainingDebugPanel();
    bool applyCurrentNailHammerStrike();
    bool ensureSmithingMinigameAssets();
    void destroySmithingMinigameAssets();
    void applyNailEvaluationResult(const smithing::NailEvaluationResult& result);
    void grantSkillEvidence(const std::string& evidenceId);
    int countInventoryItem(const std::string& itemId) const;
    bool hasInventoryItem(const std::string& itemId) const;
    bool consumeInventoryItem(const std::string& itemId, int count = 1);
    bool addInventoryItem(const std::string& itemId, int count = 1, bool preferQuickWorkSlot = false);
    bool issueSmithingTool(const std::string& itemId);
    bool takeNailRodMaterial();
    bool hasActiveNailWorkpieceItem() const;
    void syncActiveNailWorkpieceItem();
    void clearActiveNailWorkpieceItems();
    bool canUseCurrentSmithingStation(std::string* outMessageKey = nullptr) const;
    void quenchActiveNailWorkpiece();

    void renderDraggedItemIcon();

    bool isInspectHeld() const;
    void tryInspectWorld();

    void applyNpcDefinitionsToInstances();

    void updateNearNpc();

    SDL_Cursor* m_defaultCursor = nullptr;
    SDL_Cursor* m_inspectCursor = nullptr;
    void loadInspectCursor();
    void updateInspectCursor();

	// weather
    WeatherSystem m_weatherSystem;
    WeatherDayProfile m_todayWeather;
    WeatherRuntimeState m_runtimeWeather;
    
    int m_cachedWeatherDay = -1;
    int m_cachedWeatherMonth = -1;
    int m_cachedWeatherYear = -1;

	void updateWeather();

    void applyWeatherDebugOverride();

    struct WeatherDebugOverride
    {
        bool enabled = false;

        bool overrideRain = false;
        bool forcedRain = false;
        float forcedRainIntensity = 0.0f; // 0..1

        bool overrideFog = false;
        bool forcedFog = false;

        bool overrideTemp = false;
        float forcedTemp = 0.0f;

        bool overrideWind = false;
        float forcedWind = 0.0f;

        bool overrideCloudiness = false;
        float forcedCloudiness = 0.0f; // 0..100

        bool overrideGroundWetness = false;
        float forcedGroundWetness = 0.0f; // 0..100
    };

    WeatherDebugOverride m_weatherDebug;
    WeatherDebugOverride m_weatherBeforeIntro;

    void refreshQuestTargets();
    std::unordered_map<std::string, std::vector<quest::Point>> m_questTargets;
    void renderQuestMarkers(int screenW, int screenH) const;
    void renderDirectionArrow(float x, float y, float radius, int screenW, int screenH) const;
	using QuestDef = quest::Definition;
	std::vector<QuestDef> m_questDefs;
	bool m_questJournalOpen = false;

	void renderQuestJournal();
	bool isQuestActive(const QuestDef& q) const;
	bool isQuestReadyToTurnIn(const QuestDef& q) const;
	bool isQuestDone(const QuestDef& q) const;
	bool loadQuestDefs(const std::string& path, std::string* outError = nullptr);
	bool m_questJournalFocus = false;

	bool isPlayerNearObjectTag(const std::string& tag, int radiusPx = 28) const;
	void tryUseQuestTrigger();
	void applyQuestRewardEffects(const std::string& flag);

	struct HudAssets
	{
		SDL_Texture* moonSheet = nullptr;
		SDL_Texture* dayAnimSheet = nullptr;
		SDL_Texture* statusSheet = nullptr;

		std::vector<SDL_Rect> moonFrames;
		std::vector<SDL_Rect> dayFrames;
		std::vector<std::vector<SDL_Rect>> statusFrames; // [status][level]
	};

	struct HudAtlas
	{
		SDL_Texture* texture = nullptr;
		std::vector<SDL_Rect> frames;
		int imageW = 0;
		int imageH = 0;

		int cols = 1;
		int rows = 1;
	};

	// HUD atlas loader

	HudAtlas m_hudMoon;
	HudAtlas m_hudDay;
	HudAtlas m_hudStatus;
	HudAtlas m_hudDirectionArrow;

	float m_dayHudAnimTime = 0.0f;

	bool loadHudAtlas(const std::string& imagePath, const std::string& jsonPath, HudAtlas& outAtlas);
	void destroyHudAtlas(HudAtlas& atlas);
	bool loadHudAssets();
	void destroyHudAssets();

	int hudMoonFrameIndex() const;
	int hudDayFrameIndex() const;
	int hudStatusFrameIndex(float value01, bool invert = false) const;
	int hudDayRowIndex() const;
	int hudDayAnimatedFrameIndex() const;
	void drawHudFrame(const HudAtlas& atlas, int frameIndex, int x, int y, float scale = 1.0f) const;

	class HudRenderer
	{
	public:
		bool load(SDL_Renderer* renderer);
		void render(SDL_Renderer* renderer, const Campaign& campaign, const Player& player);

	private:
		HudAssets m_assets;
	};
	void drawHudFrameAlpha(const HudAtlas& atlas, int frameIndex, int x, int y, float scale, Uint8 alpha) const;

	enum class MoonPhase
	{
		NewMoon = 0,
		WaxingCrescent = 1,
		FirstQuarter = 2,
		WaxingGibbous = 3,
		FullMoon = 4,
		WaningGibbous = 5,
		LastQuarter = 6,
		WaningCrescent = 7
	};

	// foraging :)
	ForageDatabase m_forageDb;
	ForageSystem m_forageSystem;
	PlayerForageKnowledgeState m_forageKnowledge;

	struct ForageSpriteRuntimeDef
	{
		std::string id;
		std::string image;
		SDL_Rect src{ 0, 0, 0, 0 };
		int pivotX = 0;
		int pivotY = 0;
	};

	std::unordered_map<std::string, ForageSpriteRuntimeDef> m_forageSprites;
	std::unordered_map<std::string, SDL_Texture*> m_forageAtlases;
	std::unordered_map<std::string, float> m_forageArchetypeMapScale;
	std::unordered_map<std::string, float> m_forageSpawnScaleOverride;
	std::unordered_set<std::string> m_depletedForageSpawnIds;
	std::unordered_map<std::string, int> m_forageRespawnAvailableDay;

	struct ForageInventoryStack
	{
		std::string speciesId;
		std::string displayName;
		std::string spriteId;
		int count = 0;
	};

	std::vector<ForageInventoryStack> m_collectedForageItems;
	static constexpr int kForageStackMax = 64;

	bool m_forageWindowOpen = false;
	bool m_forageWindowFocus = false;

	std::string m_activeForageSpawnId;
	int m_activeForageTileX = -1;
	int m_activeForageTileY = -1;
	std::string m_activeForageSpeciesId;
	std::vector<ForageExaminationAnswer> m_activeForageAnswers;
	std::unordered_map<std::string, std::array<char, 160>> m_activeForageTraitText;
	char m_activeForageDescriptionText[768] = "";
	char m_activeForageNameGuess[160] = "";
	ForageExaminationResult m_lastForageExaminationResult{};
	bool m_hasLastForageExaminationResult = false;

	bool loadForagingData();
	bool loadForageSpriteData(std::string* outError = nullptr);
	void destroyForageAtlases();
	SDL_Texture* textureForForageSprite(const ForageSpriteRuntimeDef& sprite) const;
	std::string resolveForageSpriteId(const ForageSpawnDef& spawn) const;
	std::string resolveForageDisplaySpriteId(const ForageSpawnDef& spawn) const;
	float resolveForageMapScale(const ForageSpawnDef& spawn) const;
	bool isForageSpeciesKnown(const std::string& speciesId) const;
	const ForageSpeciesDef* resolveForageSpeciesForSpawn(const ForageSpawnDef& spawn) const;
	bool isForageSpawnAvailable(const ForageSpawnDef& spawn) const;
	std::string forageSpawnRuntimeKey(const ForageSpawnDef& spawn) const;
	int currentForageDaySerial() const;
	void markForageSpawnGathered(const ForageSpawnDef& spawn);
	bool addForageToInventory(const ForageSpeciesDef* species, const ForageArchetypeDef& archetype, int count);
	const ForageSpawnDef* findNearbyForageSpawn(int radiusPx = 42) const;
	void tryInteractWithForage();
	void renderForageSpawns(const TerrainRenderer::View& view);
	void renderForagePrompt();
	void renderForageWindow();

	// Inventory item usage / basic consumption effects.
	bool isInventoryItemUsable(const ItemDef& def, const ItemStack& stack) const;
	bool useInventoryItem(ItemStack& stack);
	bool applyInventoryItemUseEffects(const std::string& itemId, const ItemDef& def, bool& outConsumeOne);
	void refreshInventoryDerivedStats();

	struct ActiveFoodPoisoning
	{
		bool active = false;
		bool fatal = false;
		std::string sourceName;
		float elapsedHours = 0.0f;
		float onsetHours = 0.0f;
		float durationHours = 0.0f;
		float healthDrainPerHour = 0.0f;
		float hydrationDrainPerHour = 0.0f;
		bool onsetLogged = false;
		bool endLogged = false;
		int lastLoggedHour = -1;
		int lastLoggedMilestone = -1;
	};

	ActiveFoodPoisoning m_activeFoodPoisoning;
	void startFoodPoisoning(const std::string& sourceName, bool fatal);
	void updateFoodPoisoning(int elapsedGameMinutes);
	void clearFoodPoisoning(const std::string& reason = std::string());
	std::string activeFoodPoisoningStatusText() const;
};
