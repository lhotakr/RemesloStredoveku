#pragma once
#include "QuestDefinition.h"
#include <SDL.h>
#include <unordered_map>

#include <random>
#include <string>
#include <vector>
#include "imgui.h"

#include "terrain/TerrainTileset.h"
#include "terrain/TerrainRenderer.h"
#include "terrain/TileMap.h"
#include "terrain/ObjectCatalog.h"
#include "CharacterManager.h"
#include "game/CinematicScene.h"
#include "game/Campaign.h"
#include <memory>
#include "game/sequence/SequenceDefinition.h"
#include "game/sequence/SequenceMarkers.h"
#include "game/sequence/SequenceManager.h"
#include "audio/AudioManager.h"

struct NpcSpawn
{
    nlohmann::json sourceData = nlohmann::json::object();
    std::string id;
    std::string typeId;

    std::string name;
    std::string surname;
    std::string greeting;

    std::string scriptId;
    std::string characterId;

    int tileX = 0;
    int tileY = 0;

    int hp = 100;
    int mood = 50;
};

struct EditorNpcType
{
    std::string typeId;
    std::string name;
    std::string characterId;
    std::string defaultScriptId;
    int defaultHP = 100;
    int defaultMood = 50;
};

struct EditorDialogChoice
{
    std::string text;
    std::string next;
    std::string style;
    int npcMoodDelta = 0;
    std::string setFlag;
    std::vector<std::string> setFlags;

    std::string requireFlag;
    std::vector<std::string> requireFlags;
    std::string forbidFlag;
    std::vector<std::string> forbidFlags;
    int requireMoodMin = 0;
    bool closeDialog = false;
    std::string setNpcScript;
    std::string setNpcGreeting;
};

struct EditorDialogNode
{
    std::string id;
    std::string speaker;
    std::string text;
    std::string requireFlag;
    std::vector<std::string> requireFlags;
    std::string forbidFlag;
    std::vector<std::string> forbidFlags;
    std::vector<EditorDialogChoice> choices;
};

struct EditorDialogDef
{
    std::string dialogId;
    std::string startNode;
    std::vector<EditorDialogNode> nodes;
};

struct EditorNpcZone
{
    std::string id;
    int minX = 0;
    int minY = 0;
    int maxX = 0;
    int maxY = 0;
};

struct EditorNpcPhaseEntry
{
    std::string phase;
    std::string zoneId;
};

struct EditorNpcSchedule
{
    std::string npcId;

    std::vector<EditorNpcPhaseEntry> spring;
    std::vector<EditorNpcPhaseEntry> summer;
    std::vector<EditorNpcPhaseEntry> autumn;
    std::vector<EditorNpcPhaseEntry> winter;

    std::vector<EditorNpcPhaseEntry> sunday;
    std::vector<EditorNpcPhaseEntry> feastDefault;
};


struct EditorForageArchetype
{
    std::string id;
    std::string category; // mushroom / herb

    std::string displayUnknown;
    std::string displayPartial;

    std::string genericMapSprite;
    std::string detailPlaceholderSprite;
    std::string herbariumPlaceholderSprite;

    float mapScale = 0.35f;
    float weight = 0.05f;
    float volume = 0.10f;
    int maxStack = 64;

    std::vector<std::string> examinationSlots;
};

struct EditorForageSpecies
{
    EditorForageSpecies() = default;
    EditorForageSpecies(const EditorForageSpecies&) = default;
    EditorForageSpecies& operator=(const EditorForageSpecies&) = default;
    EditorForageSpecies(EditorForageSpecies&&) noexcept = default;
    EditorForageSpecies& operator=(EditorForageSpecies&&) noexcept = default;

    std::string id;
    std::string archetypeId;

    std::string trueName;
    std::vector<std::string> folkNames;

    std::string detailSprite;
    std::string inventorySprite;
    std::string herbariumSprite;

    int difficulty = 25;
    std::string description;

    std::unordered_map<std::string, std::vector<std::string>> traits;

    std::string edibility;       // edible / unknown_safe / poisonous
    std::string medicinalValue;  // none / wound_basic / tea / calming
    int toxicityLevel = 0;
    float weight = 0.0f;
    float volume = 0.0f;
    int maxStack = 64;

    std::vector<std::string> effectsOnEat;
    std::vector<std::string> effectsOnUse;
    std::vector<std::string> season;
};

struct EditorForageSpawn
{
    std::string id;
    int tileX = 0;
    int tileY = 0;

    std::string archetypeId;
    std::vector<std::string> speciesPool;

    std::string genericMapSpriteOverride;
    float mapScaleOverride = 0.0f; // 0 = inherit archetype mapScale

    std::vector<std::string> seasonMask;

    int respawnDays = 0;
    bool gatherOnce = false;
    int quantityMin = 1;
    int quantityMax = 1;
    int rarity = 50;

    bool requiresExamination = true;
};

struct EditorUndoState
{
    TileMap map{ 64, 64, 32 };
    std::vector<NpcSpawn> npcSpawns;
    std::vector<EditorNpcZone> npcZones;
    std::vector<EditorNpcSchedule> npcSchedules;
    std::vector<EditorForageSpawn> forageSpawns;
    std::vector<sequence::SequenceDefinition> sequences;
    std::vector<sequence::SequenceMarker> sequenceMarkers;
    sequence::MapMarkerSets sequenceMapDrafts;
    std::vector<sequence::SequenceMarker> sequenceSceneMarkers;
    std::unordered_map<std::string, ImVec2> sequenceGraphLayout;
    nlohmann::json sequenceSceneDocument;
    std::unordered_map<std::string, nlohmann::json> sequenceSceneDrafts;
    std::string editingSceneId, editingSceneOwner;
    int selectedSequenceMarkerIndex = -1;
    int selectedSequenceEntityIndex = -1;
    int sequenceSelectionKind = 0;
    int selectedNpcSpawnIndex = -1;
    int selectedNpcZoneIndex = -1;
    int selectedNpcScheduleIndex = -1;
    int selectedForageSpawnIndex = -1;
    int selectedSequenceIndex = -1;
    int selectedSequenceNodeIndex = -1;
    int selectedSequenceActionIndex = -1;
    std::vector<int> sequenceTimelineSelection;
    std::string label;
};

using EditorQuestDef = quest::Definition;

class Editor
{
public:
    bool init(SDL_Window* window, SDL_Renderer* renderer);
    void shutdown();

    void handleEvent(const SDL_Event& e);
    void update(float dt);
    void render();
    void openSequenceEditor();
    bool isSequenceEditorOpen() const { return m_sequenceEditorOpen; }
    bool consumeSceneEditorRequest(std::string& interiorId);
    void refreshSequenceScenePreview();

    void sequenceEditorPreviewLog(const std::string& message);
    bool sequenceEditorPreviewHasFlag(const std::string& flag) const;
    void sequenceEditorPreviewSetFlag(const std::string& flag);
    bool sequenceEditorPreviewLoadScene(const std::string& sceneId);
    bool sequenceEditorPreviewResolveMarker(const std::string& markerId, sequence::Vec2& out) const;
    bool sequenceEditorPreviewSpawnActor(const sequence::ActorSpawnDef& def);
    void sequenceEditorPreviewRemoveActor(const std::string& actorId);
    void sequenceEditorPreviewSetActorVisible(const std::string& actorId, bool visible);
    bool sequenceEditorPreviewGetActorPosition(const std::string& actorId, sequence::Vec2& out) const;
    bool sequenceEditorPreviewSetActorPosition(const std::string& actorId, sequence::Vec2 pos);
    void sequenceEditorPreviewSetActorAnimation(const std::string& actorId, const std::string& animationId);
    void sequenceEditorPreviewFaceActor(const std::string& actorId, const std::string& directionOrTarget);
    void sequenceEditorPreviewSetCameraPosition(sequence::Vec2 pos);
    void sequenceEditorPreviewSetCameraFollow(const std::string& actorId, const sequence::CameraFollowSettings& settings = {});
    void sequenceEditorPreviewSetCameraShake(float intensity, float duration, float frequency);
    void sequenceEditorPreviewSetFadeAlpha(float alpha);
    void sequenceEditorPreviewSetFlashAlpha(float alpha);
    void sequenceEditorPreviewShowText(const std::string& text, float duration);
    void sequenceEditorPreviewHideText();
    void sequenceEditorPreviewSetTimeOfDay(const std::string& value);
    void sequenceEditorPreviewSetWeather(const nlohmann::json& data);
    bool sequenceEditorPreviewLoadMap(const std::string& mapIdOrPath, const std::string& spawnId);
    void sequenceEditorPreviewTeleportPlayer(sequence::Vec2 pos);
    void sequenceEditorPreviewEnablePlayerControl(bool enabled);
    void sequenceEditorPreviewChangeRendererMode(const std::string& mode);

private:
    struct EditorGraphNodePosition
    {
        float x = 0.0f;
        float y = 0.0f;
    };

    void renderMainToolbar();
    void renderBrushPanel();
    void renderBrushPanelContents();
    void renderSelectedObjectPreview();
    void renderSelectedCompositePreview();
    int selectedBrushObjectIndex() const;
    void renderBrushGhost(const TerrainRenderer::View& view);
    void renderForageGhost(const TerrainRenderer::View& view);
    void renderNpcInspector();
    void renderNpcInspectorContents();
    void renderDialogEditor();
    void renderDialogEditorContents();
    void renderDialogNodeEditor(EditorDialogDef& dlg);
    void renderDialogPreviewWindow();
    void renderEditorWorkspace();
    void renderMapIoPopup();
    void renderQuestEditorContents();
    void renderQuestNodeEditor();
    void renderNpcScheduleEditorContents();
    void renderNpcZoneEditorContents();
    void renderForageDefinitionEditorContents();
    void renderForageSpawnEditorContents();
    void renderSequenceEditorContents();

    void toggleFullscreen();
    void newMap();
    void newMap(int width, int height);
    void rebuildCompositeGroups();
    void applySelectedCharacterToBrush();

    gameobj::ObjectCatalog m_objCatalog;
    std::unordered_map<std::string, SDL_Texture*> m_objAtlases;

    bool m_paintObjects = false;
    int  m_selectedObjIndex = 0;
	int  m_selectedCastleObj = 0;
    bool m_drawObjColliders = false;

    uint8_t  m_objBrushVar = 0;
    uint16_t m_objBrushHP = 100;
    bool     m_objRandomizeVar = false;
    bool     m_objGhost = true;
    char     m_objFilter[128] = "";
    bool     m_showOnlyTechObjects = false;

    char m_mapPathBuf[260] = "data/maps/test.rvm";
    char m_mapFileNameBuf[128] = "test.rvm";
    int  m_newMapWidth = 128;
    int  m_newMapHeight = 128;

    enum class MapIoPopupMode
    {
        None,
        NewMap,
        LoadMap,
        SaveAs
    };

    MapIoPopupMode m_mapIoPopupMode = MapIoPopupMode::None;
    std::string m_projectRoot;
    std::string m_mapsDir;
    std::string m_mapPath;
    std::string m_lastIoStatus;

    bool saveMap(const char* path);
    bool loadMap(const char* path);

    std::vector<NpcSpawn> m_npcSpawns;

    char m_npcId[64] = "farmer_01";
    char m_npcTypeId[64] = "farmer";
    char m_npcScriptId[64] = "farmer_intro";
    char m_npcCharacterId[64] = "Character_2_char_01";
    char m_npcName[64] = "";
    char m_npcSurname[64] = "";
    char m_npcGreeting[256] = "";

    int m_npcHP = 100;
    int m_npcMood = 50;

    bool saveNpcsForMap(const std::string& mapPath);
    bool loadNpcsForMap(const std::string& mapPath);
    bool readNpcSpawns(const std::string& mapPath, std::vector<NpcSpawn>& spawns);

    NpcSpawn* findNpcAt(int tileX, int tileY);
    const NpcSpawn* findNpcAt(int tileX, int tileY) const;

    std::vector<EditorNpcType> m_npcTypes;
    int m_selectedNpcTypeIndex = 0;

    bool loadNpcTypes();
    void applySelectedNpcTypeToBrush();

    CharacterManager m_characterManager;
    int m_selectedCharacterIndex = 0;

    int m_selectedNpcSpawnIndex = -1;

    void loadNpcSpawnToBrush(const NpcSpawn& npc);
    void saveBrushToSelectedNpc();
    void deleteSelectedNpc();
    int findNpcSpawnIndexAt(int tileX, int tileY) const;

    std::vector<EditorDialogDef> m_dialogDefs;
    int m_selectedDialogIndex = -1;
    int m_selectedDialogNodeIndex = -1;

    bool loadDialogs();
    bool saveDialogs();
    int findDialogIndexById(const std::string& dialogId) const;
    bool dialogIdExists(const std::string& dialogId) const;

    char m_dialogId[64] = "";
    char m_dialogStartNode[64] = "";

    char m_nodeId[64] = "";
    char m_nodeSpeaker[64] = "";
    char m_nodeText[512] = "";
    char m_nodeRequireFlag[64] = "";
    char m_nodeForbidFlag[64] = "";

    char m_choiceRequireFlag[64] = "";
    char m_choiceForbidFlag[64] = "";
    int  m_choiceRequireMoodMin = 0;
    bool m_choiceCloseDialog = false;
    char m_choiceSetNpcScript[64] = "";
    char m_choiceSetNpcGreeting[256] = "";

    std::unordered_map<std::string, EditorGraphNodePosition> m_dialogGraphNodePositions;
    float m_dialogGraphPanX = 32.0f;
    float m_dialogGraphPanY = 48.0f;
    float m_dialogGraphZoom = 1.0f;
    int m_dialogGraphLinkSourceNodeIndex = -1;
    int m_dialogGraphLinkSourceChoiceIndex = -1;
    std::vector<int> m_dialogGraphSelectedNodeIndices;
    int m_dialogGraphContextNodeIndex = -1;
    int m_dialogGraphContextChoiceIndex = -1;
    int m_dialogGraphAltPressedNodeIndex = -1;
    bool m_dialogGraphAltPressedWasSelected = false;
    bool m_dialogGraphAltDraggingSelection = false;

    bool dialogNodeExists(const EditorDialogDef& dlg, const std::string& nodeId) const;
    int findDialogNodeIndexById(const EditorDialogDef& dlg, const std::string& nodeId) const;

    bool dialogIdDuplicate(const std::string& dialogId, int ignoreIndex = -1) const;
    bool nodeIdDuplicate(const EditorDialogDef& dlg, const std::string& nodeId, int ignoreIndex = -1) const;

    int m_previewDialogIndex = -1;
    std::string m_previewNodeId;

    std::vector<EditorNpcZone> m_npcZones;
    std::vector<EditorNpcSchedule> m_npcSchedules;

    int m_selectedNpcZoneIndex = -1;
    int m_selectedNpcScheduleIndex = -1;

    bool loadZonesForMap(const std::string& mapPath);
    bool saveZonesForMap(const std::string& mapPath);

    bool loadNpcSchedules();
    bool saveNpcSchedules();

    EditorNpcSchedule* findScheduleForNpc(const std::string& npcId);
    const EditorNpcSchedule* findScheduleForNpc(const std::string& npcId) const;

    void renderNpcZoneEditor();
    void renderNpcScheduleEditor();

    bool m_showNpcZonesOverlay = true;
    bool m_showOnlySelectedZoneOverlay = false;

    bool m_zonePickMode = false;
    bool m_zonePickHasStart = false;
    int  m_zonePickStartX = 0;
    int  m_zonePickStartY = 0;

    // Undo
    std::vector<EditorUndoState> m_undoStack;
    std::vector<EditorUndoState> m_redoStack;
    static constexpr int kMaxUndoStates = 64;

    bool m_undoGestureActive = false;

    EditorUndoState captureUndoState(const char* label) const;
    void restoreUndoState(EditorUndoState&& state);
    void pushUndoState(const char* label);
    bool canUndo() const;
    bool canRedo() const;
    void undoLastStep();
    void redoLastStep();

    enum class ZoneDragHandle
    {
        None,
        Move,
        MinXMinY,
        MaxXMinY,
        MinXMaxY,
        MaxXMaxY,
        MinX,
        MaxX,
        MinY,
        MaxY
    };

    bool m_zoneResizeActive = false;
    ZoneDragHandle m_zoneDragHandle = ZoneDragHandle::None;

    int m_zoneDragAnchorMouseTileX = 0;
    int m_zoneDragAnchorMouseTileY = 0;

    EditorNpcZone m_zoneDragOriginal;

    ZoneDragHandle hitTestZoneHandle(int tx, int ty) const;
    void beginZoneDrag(int tx, int ty, ZoneDragHandle handle);
    void updateZoneDrag(int tx, int ty);
    void endZoneDrag();

    enum class EditorTab
    {
        Map,
        NPC,
        Schedules,
        Dialogs,
        Quests,
        Foraging,
        Sequences
    };

    EditorTab m_activeTab = EditorTab::Map;
    bool m_npcPlacementMode = false;
    bool m_foragePlacementMode = false;
    bool m_showBrushGhost = true;
    bool m_renderMapOutsideMapTab = true;
    bool m_editorWorkspaceMaximized = false;
    bool m_selectMapTab = false;
    bool m_selectDialogsTab = false;
    float m_uiFontScale = 0.70f;

private:
    SDL_Window* m_window = nullptr;
    SDL_Renderer* m_renderer = nullptr;

    bool m_running = true;
    bool m_fullscreen = false;

	float m_zoom = 1.0f;
    int m_tileSize = 32;
    float m_objBrushScale = 1.0f;
    int m_camX = 0, m_camY = 0;
    int m_mouseX = 0, m_mouseY = 0;
    bool m_lmbDown = false, m_rmbDown = false;

    uint16_t m_brushTile = 1;
    int m_brushSize = 1;
    bool m_randomizeVariants = true;
    int m_fieldVariant = 0;

    bool m_compositeBrush = false;
    bool m_compositeGhost = true;
    int  m_selectedCompositeGroup = 0;

    bool m_mapDirty = false;

    std::mt19937 m_rng{ std::random_device{}() };

    TileMap m_map{ 64, 64, 32 };

    TerrainTileset m_tileset;
    TerrainRenderer m_terrainRenderer;
    std::vector<TerrainTileset::CompositeGroup> m_compositeGroups;

    bool loadObjectAtlases(std::string* outError = nullptr);
    void destroyObjectAtlases();
    SDL_Texture* textureForObject(const gameobj::ObjectDef& def) const;

    enum class BrushMode
    {
        Terrain,
        NatureObjects,
        TechObjects,
        Castles,
        Houses,
        Decoration,
        NPC,
        Forage
    };

    BrushMode m_brushMode = BrushMode::Terrain;

    enum class TerrainBrushMode
    {
        Simple,
        Composite
    };

    TerrainBrushMode m_terrainBrushMode = TerrainBrushMode::Simple;

    int m_selectedNatureObj = 0;
    int m_selectedTechObj = 0;
    int m_selectedHouseObj = 0;
    int m_selectedDecorationObj = 0;

    std::vector<EditorQuestDef> m_questDefs;
    int m_selectedQuestIndex = -1;

    // quests
    bool loadQuests();
    bool saveQuests();
    void renderQuestEditor();
    void renderQuestGoal(EditorQuestDef& quest);
    void renderQuestDialogueLinks(const EditorQuestDef& quest);
    void selectDialog(int index);
    void selectDialogNode(int index);
    std::string m_questPreviewPath;
    std::vector<NpcSpawn> m_questPreviewNpcs;
    TileMap m_questPreviewMap{1, 1, 32};
    char m_questObjectFilter[96] = "";
    int findQuestIndexById(const std::string& questId) const;
    bool questIdDuplicate(const std::string& questId, int ignoreIndex = -1) const;

    char m_questId[64] = "";
    char m_questTitle[128] = "";
    char m_questDescription[512] = "";
    char m_questStartedFlag[64] = "";
    char m_questReadyFlag[64] = "";
    char m_questDoneFlag[64] = "";

    float m_questGraphPanX = 32.0f;
    float m_questGraphPanY = 42.0f;
    float m_questGraphZoom = 1.0f;

    // sequences
    enum class SequenceEditorSelectionKind
    {
        None,
        Sequence,
        Node,
        Action,
        Marker,
        MapMarker,
        Actor,
        Prop,
        Scene
    };

    struct SequenceGraphNodeLayout
    {
        float x = 0.0f;
        float y = 0.0f;
    };

    struct SequenceValidationIssue
    {
        enum class Severity
        {
            Warning,
            Error
        };

        Severity severity = Severity::Warning;
        std::string message;
        int nodeIndex = -1;
        int actionIndex = -1;
    };

    std::vector<sequence::SequenceDefinition> m_sequences;
    std::vector<std::string> m_sequencePaths;
    std::vector<sequence::SequenceMarker> m_sequenceMarkers;
    sequence::MapMarkerSets m_sequenceMapDrafts, m_sequenceSavedMapMarkers;
    TileMap m_sequenceMap{1, 1, 32};
    std::string m_sequenceMapPath;
    bool m_sequenceMapView = false, m_sequenceMapFit = false;
    ImVec2 m_sequenceMapCenter{};
    float m_sequenceMapZoom = 1.0f;
    int m_sequenceMapSelection = -1;
    std::vector<sequence::SequenceMarker> m_sequenceSceneMarkers;
    nlohmann::json m_sequenceSceneDocument;
    std::unordered_map<std::string, nlohmann::json> m_sequenceSceneDrafts;
    std::string m_sequenceEditingSceneId, m_sequenceEditingSceneOwner;
    char m_sequenceNewSceneId[96] = "new_scene_2d";
    int m_sequenceDraggingImageLayer = -1;
    bool m_sequenceImageDragProp = true, m_sequenceImageDragUndo = false;
    ImVec2 m_sequenceImageDragOffset;
    nlohmann::json m_sequenceNewSceneBackground = {{"background_image", "assets/modern/Houska_intro.png"}};
    int m_sequenceMarkerTool = 0;
    bool m_sequenceMarkerPlanView = false;
    bool m_sequenceMarkerSnap = false;
    bool m_sequenceMarkerFloorPlacement = true;
    int m_sequenceDraggingMarker = -1;
    bool m_sequenceMarkerDragChanged = false;
    sequence::SequenceMarker m_sequenceMarkerDragStart;
    ImVec2 m_sequenceMarkerDragMouse;
    ImVec2 m_sequenceMarkerDragScreenOffset;
    ImVec4 m_sequenceMarkerPlanBounds;
    int m_sequenceMarkerDragAxis = 0;
    bool m_sequenceMarkerInspectorUndo = false;
    char m_sequenceMarkerFilter[96] = "";
    char m_sequenceCharacterFilter[96] = "";
    char m_sequenceEntityTextureFilter[128] = "";
    std::vector<std::string> m_sequenceEntityTexturePaths;
    std::vector<int> m_sequencePickActionPath;
    int m_sequencePickNodeIndex = -1;
    int m_sequencePickSequenceIndex = -1;
    std::vector<std::string> m_sequenceSceneActors;
    std::vector<std::string> m_sequenceSceneProps;
    std::unordered_map<std::string, SequenceGraphNodeLayout> m_sequenceGraphLayout;
    std::vector<SequenceValidationIssue> m_sequenceValidationIssues;
    std::unordered_map<std::string, bool> m_sequencePreviewFlags;
    nlohmann::json m_sequencePreviewWeather = nlohmann::json::object();
    std::string m_sequencePreviewTimeOfDay;
    std::string m_sequencePreviewText;
    float m_sequencePreviewTextRemaining = 0.0f;
    float m_sequencePreviewFadeAlpha = 0.0f;
    float m_sequencePreviewFlashAlpha = 0.0f;
    std::unique_ptr<Campaign> m_sequencePreviewCampaign;
    SDL_Texture* m_sequencePreviewTexture = nullptr;
    int m_sequencePreviewTextureWidth = 0;
    int m_sequencePreviewTextureHeight = 0;
    int m_selectedSequenceIndex = -1;
    int m_selectedSequenceNodeIndex = -1;
    int m_selectedSequenceActionIndex = -1;
    int m_selectedSequenceMarkerIndex = -1;
    int m_selectedSequenceEntityIndex = -1;
    SequenceEditorSelectionKind m_sequenceSelectionKind = SequenceEditorSelectionKind::None;
    bool m_sequencePickMarkerMode = false;
    int m_sequencePickActionIndex = -1;
    bool m_sequenceEditorOpen = false;
    std::string m_sceneEditorRequestedInterior;
    bool m_sequenceEditorDirty = false;
    bool m_sequenceLayoutDirty = false;
    bool m_sequencePreviewActive = false;
    bool m_sequencePreviewPaused = false;
    bool m_sequencePreviewSceneLoaded = false;
    bool m_sequencePreviewOverlays = true;
    bool m_sequenceFullPreview = false;
    float m_sequencePreviewTimer = 0.0f;
    float m_sequenceGraphPanX = 32.0f;
    float m_sequenceGraphPanY = 32.0f;
    float m_sequenceGraphZoom = 1.0f;
    int m_sequenceDraggingNodeIndex = -1;
    int m_sequenceGraphLinkSource = -1;
    ImVec2 m_sequenceDragOffset{0.0f, 0.0f};
    std::vector<int> m_sequenceTimelineSelection;
    std::vector<int> m_sequenceTimelineDragPath;
    int m_sequenceTimelineNode = -1;
    int m_sequenceTimelineSequence = -1;
    float m_sequenceTimelineZoom = 1.0f;
    float m_sequenceTimelineDragValue = 0.0f;
    float m_sequenceTimelineDragScale = 1.0f;
    bool m_sequenceTimelineResize = false;
    bool m_sequenceTimelineDragChanged = false;
    bool m_sequenceTimelineScrubbing = false;
    bool m_sequenceTimelineSnap = true;
    std::string m_sequenceMotionActor;
    std::string m_sequenceMotionMarker;
    float m_sequenceMotionDuration = 3.0f;
    float m_sequenceMotionDistance = 2.2f;
    bool m_sequenceMotionFollow = true;
    float m_sequenceTimelineCursor = 0.0f;
    float m_sequencePreviewNodeTimer = 0.0f;
    std::string m_sequencePreviewNodeId;
    bool m_sequenceAudioLibraryOpen = false;
    bool m_sequenceAudioReady = false;
    AudioManager m_sequenceAudioPlayer;
    std::vector<std::string> m_sequenceAudioFiles;
    std::string m_sequenceSelectedAudio;
    std::string m_sequenceAudioBrowseDirectory;
    char m_sequenceAudioImportPath[2048] = "";
    char m_sequenceAudioFilter[128] = "";
    int m_sequenceAudioKind = 0;
    float m_sequenceAudioVolume = 1.0f;
    CinematicScene m_sequencePreviewScene;
    char m_sequenceNewId[64] = "new_sequence";
    char m_sequenceMarkerId[64] = "marker";
    char m_sequenceValidationFilter[64] = "";

    bool loadSequences();
    bool saveSelectedSequence();
    bool saveSequenceAt(int index);
    bool loadSequenceMarkersForMap(const std::string& mapPath);
    bool saveSequenceMarkersForMap(const std::string& mapPath);
    bool openSequenceMap(const std::string& map = {});
    bool saveSequenceWorkspace();
    void renderSequenceMapTools();
    void renderSequenceMapBrowser();
    void renderSequenceMapTerrain(ImVec2 size);
    void renderSequenceMapViewport(ImVec2 pos, ImVec2 size);
    void selectSequenceMapMarker(int index, bool center);
    bool handleSequencePointInput(ImVec2 origin, float zoom, ImVec2 extent);
    void renderSequenceValidation(const sequence::SequenceDefinition& seq) const;
    void renderSequenceActionEditor(sequence::ActionDef& action, int actionIndex);
    sequence::ActionDef* selectedSequenceAction(sequence::NodeDef& node);
    void renderSelectedSequenceText(ImDrawList& draw, ImVec2 position, ImVec2 size);
    void renderSequenceEditorWorkspace();
    void renderSequenceEditorToolbar();
    void renderSequenceBrowser();
    void renderSequenceScenePreview();
    void renderSequenceMarkerTools();
    void renderSequenceMarkerViewport(ImVec2 pos, ImVec2 size);
    void renderSequenceMarkerBrowser();
    void renderSequenceMarkerInspector();
    void renderSequenceEntityBrowser();
    bool isSequenceImageScene() const;
    void renderSequenceSceneSelector();
    void renderSequenceImageSceneInspector();
    void renderSequenceImageTools();
    void renderSequenceImageViewport(ImVec2 pos, ImVec2 size);
    void renderSequenceImageLayerInspector(bool prop, int index);
    void addSequenceImageLayer(const char* type);
    void deleteSequenceEntity(bool prop, int index);
    bool renderSequenceTexturePicker(nlohmann::json& item, const char* key, bool pathField = true);
    std::unordered_map<std::string, nlohmann::json> sequenceSceneDrafts() const;
    void renderSequenceEntityInspector(bool prop, int index);
    void renderSequenceMarkerEntities(const std::string& markerId);
    bool renderSequenceCharacterPicker(nlohmann::json& entity);
    void syncSequenceMarkerScene(bool reload = false);
    nlohmann::json sequencePreviewSceneDocument() const;
    void createSequenceMarker(BuildInteriorEngine::ScenePoint point, bool camera);
    void createSequenceFloorDecoration(BuildInteriorEngine::ScenePoint point);
    void deleteSelectedSequenceMarker();
    bool renameSelectedSequenceMarker(const std::string& id);
    void assignSequenceMarkerToAction(const std::string& id, bool recordUndo = true);
    void renderSequenceNodeGraph();
    void renderSequenceInspector();
    void renderSequenceActionList(sequence::NodeDef& node);
    void renderSequenceTimeline();
    void renderSequenceMotionTools();
    void renderSequenceCameraAction(sequence::ActionDef& action);
    void renderSequenceMotionEasing(nlohmann::json& data);
    void insertSequenceMotion(sequence::ActionDef action);
    void renderSequenceAudioLibrary();
    bool importSequenceAudio(const std::string& path);
    void auditionSequenceAudio(const std::string& path, float volume = 1.0f, float durationSeconds = 0.0f);
    void renderSequenceAudioAction(sequence::ActionDef& action);
    void insertSequenceAudio(const std::string& path, const std::string& type);
    void seekSequencePreview(float time);
    void renderSequenceValidationPanel();
    void handleSequenceEditorShortcuts();
    void deleteSelectedSequenceNode();
    void validateSelectedSequence();
    void resetSequencePreviewState();
    void updateSequencePreview(float dt);
    void pauseSequencePreview(bool paused);
    void stepSequencePreview();
    bool playSelectedSequencePreview(bool fromSelectedNode);
    void stopSequencePreview();
    void restartSequencePreview(bool fromSelectedNode);
    bool loadSelectedSequenceLayout();
    bool saveSelectedSequenceLayout();
    std::string sequenceLayoutPathForId(const std::string& id) const;
    bool loadSequencePreviewSceneForSelection();
    bool loadSequenceSceneMetadata(const std::string& sceneId);
    bool saveSelectedSequenceSceneMetadata();
    std::string selectedSequenceSceneId() const;
    std::vector<std::string> selectedSequenceActorIds() const;
    std::vector<std::string> selectedSequencePropIds() const;
    std::vector<std::string> selectedSequenceMarkerIds() const;
    void markSequenceDirty(const char* undoLabel);
    std::string sequencePathForId(const std::string& id) const;
    int findSequenceIndexById(const std::string& id) const;
    int findSequenceNodeIndexById(const sequence::SequenceDefinition& seq, const std::string& id) const;
    void pushSequenceUndo(const char* label);


    // foraging - herbs & fungi

    std::vector<EditorForageArchetype> m_forageArchetypes;
    std::vector<EditorForageSpecies> m_forageSpecies;
    std::vector<EditorForageSpawn> m_forageSpawns;

    int m_selectedForageArchetypeIndex = -1;
    int m_selectedForageSpeciesIndex = -1;
    int m_selectedForageSpawnIndex = -1;

    // Forage placement brush: when enabled, clicking the map places the selected Species
    // as a concrete spawn; otherwise it places the selected generic Archetype.
    bool m_placeSelectedForageSpecies = true;

    bool loadForageSprites();
    bool loadForageArchetypes();
    bool saveForageArchetypes();
    bool loadForageSpecies();
    bool saveForageSpecies();
    bool loadForageSpawnsForMap(const std::string& mapPath);
    bool saveForageSpawnsForMap(const std::string& mapPath);

    void renderForageDefinitionEditor();
    void renderForageSpawnEditor();

    void applySelectedForageBrushToSpawn(EditorForageSpawn& spawn) const;
    std::string selectedForageBrushLabel() const;
    std::string makeUniqueForageSpawnId() const;

    EditorForageSpawn* findForageSpawnAt(int tileX, int tileY);
    const EditorForageSpawn* findForageSpawnAt(int tileX, int tileY) const;
    int findForageSpawnIndexAt(int tileX, int tileY) const;
};
