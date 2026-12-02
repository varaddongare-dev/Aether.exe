#include "HorrorEngine.hpp"
#include "raymath.h"
#include "rlgl.h"
#include <vector>
#include <string>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <algorithm>
GameAssets fileSystemPaths;

// Diverse building model tracking (loaded from multiple assets)
static std::vector<Model> buildingModels;
static std::vector<bool> buildingModelsLoaded;
static std::vector<float> buildingBaseHeights;
static std::vector<float> buildingGroundOffsets;
static std::vector<float> buildingBaseWidths;
static std::vector<float> buildingBaseDepths;

// Diverse pedestrian model tracking (loaded from multiple assets)
static std::vector<Model> pedestrianModels;
static std::vector<bool> pedestrianModelsLoaded;
static std::vector<float> pedestrianBaseHeights;
static std::vector<float> pedestrianGroundOffsets;

// Diverse vehicle model tracking (loaded from multiple assets)
static std::vector<Model> vehicleModels;
static std::vector<bool> vehicleModelsLoaded;
static std::vector<float> vehicleBaseHeights;
static std::vector<float> vehicleGroundOffsets;

static const char* BUILDING_MODEL_PATHS[] = {
    "assets/models/Building.glb",
    "assets/models/Skyscraper.glb",
    "assets/models/Apartment building.glb",
    "assets/models/Town House.glb",
    "assets/models/Large Building.glb",
    "assets/models/Hotel Building.glb",
    "assets/models/Hospital.glb",
    "assets/models/Bar.glb",
    "assets/models/House with driveway.glb"
};
static const int TOTAL_BUILDING_MODEL_TYPES = (int)(sizeof(BUILDING_MODEL_PATHS) / sizeof(BUILDING_MODEL_PATHS[0]));

static const char* PEDESTRIAN_MODEL_PATHS[] = {
    "assets/models/Business Man.glb",
    "assets/models/Man.glb",
    "assets/models/Woman.glb",
    "assets/models/Worker.glb",
    "assets/models/Punk.glb",
    "assets/models/Suit.glb",
    "assets/models/Casual Character.glb"
};
static const int TOTAL_PEDESTRIAN_MODEL_TYPES = (int)(sizeof(PEDESTRIAN_MODEL_PATHS) / sizeof(PEDESTRIAN_MODEL_PATHS[0]));

static const char* VEHICLE_MODEL_PATHS[] = {
    "assets/models/Car.glb",
    "assets/models/Police Car.glb",
    "assets/models/SUV.glb",
    "assets/models/Convertible.glb",
    "assets/models/Nissan GTR.glb",
    "assets/models/Mitsubishi L200.glb"
};
static const int TOTAL_VEHICLE_MODEL_TYPES = (int)(sizeof(VEHICLE_MODEL_PATHS) / sizeof(VEHICLE_MODEL_PATHS[0]));

struct PropResource {
    const char* path;
    float roadsideHeight; // metres, or zero for a scattered industrial prop
};

static const PropResource PROP_RESOURCES[] = {
    { "assets/models/glTF/Props/Prop_Crate3.gltf", 0 },
    { "assets/models/glTF/Props/Prop_Crate4.gltf", 0 },
    { "assets/models/glTF/Props/Prop_Barrel_Large.gltf", 0 },
    { "assets/models/glTF/Props/Prop_Chest.gltf", 0 },
    { "assets/models/Street Light.glb", 5.0f },
    { "assets/models/Stop sign.glb", 2.4f },
    { "assets/models/Traffic light.glb", 4.0f },
    { "assets/models/Bus stop sign.glb", 2.8f },
    { "assets/models/Bike Warning Road Sign.glb", 2.4f }
};
static const int TOTAL_PROP_MODEL_TYPES = sizeof(PROP_RESOURCES) / sizeof(PROP_RESOURCES[0]);

static Sound bgDrone;
static Sound ghostWarning;

// Abyss ambient music stream (gameplay only)
static Music abyssMusic;
static bool abyssMusicLoaded = false;

// Detective clue interaction state
static std::string detectiveClueMessage;
static float clueMessageTimer = 0.0f;
static std::string pedestrianDialogueMessage;
static float pedestrianDialogueTimer = 0.0f;
static bool dialogueActive = false;
static int dialogueSelection = 0;
static int activePedestrianIndex = -1;
static int investigationProgress = 0;
static int cluesCollected = 0;

// Killer AI targeting state (-1 = player, >=0 = pedestrian index)
static int killerTargetPedestrian = -1;
static bool killerTargetingPlayer = false;
static bool killerForcePlayerTarget = false;



// Kenney skyboxes: individual .png textures applied to a GenMeshCube boundary.
// All 5 extracted PNGs in assets/ are preloaded so weather can switch in real time.
static Texture2D skyboxTextures[5];
static bool skyboxTexLoaded[5] = { false, false, false, false, false };
static Model skyboxModel;
static bool skyboxLoaded = false;
static float skyRotationAngle = 0.0f;
static const float SKYBOX_SCALE = 400.0f;
static const float SKYBOX_ROTATION_SPEED = 3.0f; // degrees per second around Y-axis

// --- Real-time weather ---
// Order matches the 5 extracted skybox PNGs: DAY, MORNING, NIGHT, SPACE, ALIEN.
// Each preset is a visual filter: sky tint + background colour + rotation speed.
// Texture filtering (anisotropic) is applied once at load; colour filters lerp smoothly.
enum { WEATHER_DAY = 0, WEATHER_MORNING = 1, WEATHER_NIGHT = 2, WEATHER_SPACE = 3, WEATHER_ALIEN = 4, WEATHER_COUNT = 5 };
struct WeatherPreset { const char* name; Color tint; Color background; float rotSpeed; };
static const WeatherPreset WEATHER_PRESETS[WEATHER_COUNT] = {
    { "DAY",     { 255, 255, 255, 255 }, { 110, 170, 220, 255 }, 3.0f },
    { "MORNING", { 255, 220, 180, 255 }, { 140, 160, 190, 255 }, 3.0f },
    { "NIGHT",   { 200, 210, 255, 255 }, { 6, 10, 8, 255 },       3.0f },
    { "SPACE",   { 210, 210, 255, 255 }, { 2, 4, 12, 255 },      1.5f },
    { "ALIEN",   { 190, 255, 190, 255 }, { 10, 30, 20, 255 },    2.0f }
};
static int currentWeather = WEATHER_NIGHT;
static float weatherTimer = 0.0f;
static const float WEATHER_AUTO_INTERVAL = 30.0f; // seconds before auto-shift
static Color skyTint = { 200, 210, 255, 255 };
static Color skyTintTarget = { 200, 210, 255, 255 };
static Color sceneBackground = { 6, 10, 8, 255 };
static Color sceneBackgroundTarget = { 6, 10, 8, 255 };

// --- GLOBAL WEATHER MANAGER (affects entire 3D world) ---
GlobalWeatherManager gWeather;

struct WeatherParticle {
    Vector3 position;
    float speed;
    float size;
    float drift;
    float life;
};
static std::vector<WeatherParticle> weatherParticles;
static const int MAX_WEATHER_PARTICLES = 220;
static Vector3 lastWeatherCameraPos = { 0.0f, 0.0f, 0.0f };

static void ApplyWeatherPreset(WeatherState state) {
    gWeather.state = state;
    switch (state) {
        case WeatherState::CLEAR:
            gWeather.targetFogDensity = 0.002f;
            gWeather.targetRainIntensity = 0.0f;
            gWeather.targetSnowIntensity = 0.0f;
            gWeather.targetAmbientStrength = 1.0f;
            gWeather.targetAmbientTint = (Color){255, 255, 255, 255};
            break;
        case WeatherState::RAIN:
            gWeather.targetFogDensity = 0.018f;
            gWeather.targetRainIntensity = 1.0f;
            gWeather.targetSnowIntensity = 0.0f;
            gWeather.targetAmbientStrength = 0.72f;
            gWeather.targetAmbientTint = (Color){150, 170, 210, 255};
            break;
        case WeatherState::FOG:
            gWeather.targetFogDensity = 0.045f;
            gWeather.targetRainIntensity = 0.0f;
            gWeather.targetSnowIntensity = 0.0f;
            gWeather.targetAmbientStrength = 0.82f;
            gWeather.targetAmbientTint = (Color){190, 210, 210, 255};
            break;
        case WeatherState::SNOW:
            gWeather.targetFogDensity = 0.022f;
            gWeather.targetRainIntensity = 0.0f;
            gWeather.targetSnowIntensity = 1.0f;
            gWeather.targetAmbientStrength = 0.9f;
            gWeather.targetAmbientTint = (Color){220, 235, 255, 255};
            break;
    }
}

void SetWeatherState(WeatherState state) {
    ApplyWeatherPreset(state);
    // Sync sky/background preset for immediate unified visual response
    int skyPreset = WEATHER_NIGHT;
    if (state == WeatherState::CLEAR) skyPreset = WEATHER_DAY;
    else if (state == WeatherState::RAIN) skyPreset = WEATHER_NIGHT;
    else if (state == WeatherState::FOG) skyPreset = WEATHER_MORNING;
    else if (state == WeatherState::SNOW) skyPreset = WEATHER_SPACE;
    if (skyPreset >= 0 && skyPreset < WEATHER_COUNT) {
        currentWeather = skyPreset;
        skyTintTarget = WEATHER_PRESETS[skyPreset].tint;
        sceneBackgroundTarget = WEATHER_PRESETS[skyPreset].background;
        if (skyboxLoaded && skyboxTexLoaded[skyPreset]) {
            SetMaterialTexture(&skyboxModel.materials[0], MATERIAL_MAP_DIFFUSE, skyboxTextures[skyPreset]);
        }
    }
    weatherTimer = 0.0f;
}

void CycleWeatherState() {
    int next = ((int)gWeather.state + 1) % 4;
    SetWeatherState((WeatherState)next);
}

static const char* SkyboxPathForWeather(int w) {
    switch (w) {
        case WEATHER_DAY:     return fileSystemPaths.skyboxDayPath;
        case WEATHER_MORNING: return fileSystemPaths.skyboxMorningPath;
        case WEATHER_SPACE:   return fileSystemPaths.skyboxSpacePath;
        case WEATHER_ALIEN:   return fileSystemPaths.skyboxAlienPath;
        default:              return fileSystemPaths.skyboxNightPath;
    }
}

static void SetWeather(int w) {
    if (w < 0 || w >= WEATHER_COUNT) return;
    // Map legacy sky presets to global weather states for unified full-world atmosphere
    WeatherState mapped = WeatherState::CLEAR;
    if (w == WEATHER_DAY) mapped = WeatherState::CLEAR;
    else if (w == WEATHER_MORNING) mapped = WeatherState::FOG;
    else if (w == WEATHER_NIGHT) mapped = WeatherState::RAIN;
    else if (w == WEATHER_SPACE) mapped = WeatherState::SNOW;
    else if (w == WEATHER_ALIEN) mapped = WeatherState::FOG;
    SetWeatherState(mapped);
    // Preserve selected sky texture/preset visuals
    currentWeather = w;
    weatherTimer = 0.0f;
    skyTintTarget = WEATHER_PRESETS[w].tint;
    sceneBackgroundTarget = WEATHER_PRESETS[w].background;
    if (skyboxLoaded && skyboxTexLoaded[w]) {
        SetMaterialTexture(&skyboxModel.materials[0], MATERIAL_MAP_DIFFUSE, skyboxTextures[w]);
    }
}

// --- Forest GLB trees (multiple types, perfectly placed) ---
// 0=Pine Tree Model.glb, 1=Pine Tree Autumn.glb, 2=Tree.glb (Oak).
// Base heights/offsets are measured from GetModelBoundingBox at load so any
// loader baked scale/rotation is normalised: scale = desiredHeight / baseHeight.
static Model treeModels[3];
static bool treeModelsLoaded[3] = { false, false, false };
static float treeBaseHeights[3] = { 10.0f, 3.3f, 7.3f }; // fallback if bbox fails
static float treeGroundOffsets[3] = { 0.0f, 0.0f, 0.0f };

// --- First-person gun (Scifi Pistol.glb) ---
// Loaded once in Initialize3DViewport, drawn inside BeginMode3D locked to
// the camera (bottom-right viewmodel), unloaded in UnloadEngineAudio.
// The GLB uses a baked 100x scale + -90deg X rotation, so we normalise via
// GetModelBoundingBox: scale the longest dimension to ~0.45m and map that
// axis onto the camera forward vector when building the transform matrix.
static Model gunModel;
static bool gunLoaded = false;
static float gunScale = 1.0f;
static int gunLongestAxis = 2; // 0=X, 1=Y, 2=Z (measured at load)

static std::vector<ForestTree> worldForestMatrix;static const int TOTAL_TREES = 450;
static const float MAP_BOUNDS = 150.0f;
static const int TOTAL_BUILDINGS = 25;
static const int TOTAL_PEDESTRIANS = 60;

static StalkerEntity simulationAnomalies;

extern MysteryDatabase storyDB;

// Entity pools for buildings and pedestrians
static std::vector<BuildingEntity> worldBuildings;
static std::vector<PedestrianEntity> worldPedestrians;

struct VehicleEntity {
    Vector3 position;
    int modelIndex;
    float rotation;
    float speed;
    int axis; // 0 = move along X, 1 = move along Z
};
static std::vector<VehicleEntity> worldVehicles;

// Industrial prop models (OBJ) scattered along sidewalks/alleyways
static std::vector<Model> propModels;
static std::vector<bool> propModelsLoaded;
static std::vector<float> propGroundOffsets;
static std::vector<float> propBaseHeights;

struct PropEntity {
    Vector3 position;
    int modelIndex;
    float rotation;
    float scale;
};
static std::vector<PropEntity> worldProps;

static float RandomizeSpawnThreshold() {
    return 300.0f + static_cast<float>(rand() % 1201);
}

// --- First-person player camera/movement state (GAMEPLAY only) ---
static float playerYaw = 0.0f;   // radians, yaw around world Y
static float playerPitch = 0.0f; // radians, clamped
static bool playerStateInitialized = false;
static std::vector<BoundingBox> buildingColliders;

static void RebuildBuildingColliders() {
    buildingColliders.clear();
    buildingColliders.reserve(worldBuildings.size());
    for (const auto& building : worldBuildings) {
        if (building.modelIndex < 0 || building.modelIndex >= (int)buildingModels.size()) continue;
        if (building.modelIndex >= (int)buildingModelsLoaded.size() || !buildingModelsLoaded[building.modelIndex]) continue;
        BoundingBox bb = GetModelBoundingBox(buildingModels[building.modelIndex]);
        float refHeight = 15.0f;
        float scaleFac = refHeight / building.scaleHeight;
        float yScale = scaleFac * 0.8f;
        float minX = building.position.x + bb.min.x * scaleFac;
        float maxX = building.position.x + bb.max.x * scaleFac;
        float minZ = building.position.z + bb.min.z * scaleFac;
        float maxZ = building.position.z + bb.max.z * scaleFac;
        float minY = building.position.y + bb.min.y * yScale;
        float maxY = building.position.y + bb.max.y * yScale;
        if (minX > maxX) std::swap(minX, maxX);
        if (minZ > maxZ) std::swap(minZ, maxZ);
        if (minY > maxY) std::swap(minY, maxY);
        buildingColliders.push_back({ (Vector3){ minX, minY, minZ }, (Vector3){ maxX, maxY, maxZ } });
    }
}

static bool CollidesWithBuildingsAABB(Vector3 pos, float radius) {
    for (const auto& box : buildingColliders) {
        if (pos.x + radius > box.min.x && pos.x - radius < box.max.x &&
            pos.z + radius > box.min.z && pos.z - radius < box.max.z &&
            pos.y >= box.min.y - 0.1f && pos.y <= box.max.y + 2.0f) {
            return true;
        }
    }
    return false;
}

void Initialize3DViewport(Camera3D& firstPersonCamera) {
    DisableCursor();

    firstPersonCamera.position = (Vector3){ 0.0f, 2.0f, 0.0f };
    firstPersonCamera.target = (Vector3){ 0.0f, 2.0f, 1.0f };
    firstPersonCamera.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    firstPersonCamera.fovy = 65.0f;
    firstPersonCamera.projection = CAMERA_PERSPECTIVE;

    playerYaw = 0.0f;
    playerPitch = 0.0f;
    playerStateInitialized = true;

    storyDB.InitializeStoryData();
    TraceLog(LOG_INFO, "[SPAWN] Story database initialized");

    bgDrone = LoadSound(fileSystemPaths.ambiencePath);
    TraceLog(LOG_INFO, "[AUDIO] Menu music loaded and playing");
    ghostWarning = LoadSound(fileSystemPaths.glitchPath);
    PlaySound(bgDrone);

    // Abyss ambient stream (gameplay only): load once, play continuously
    if (abyssMusicLoaded) {
        UnloadMusicStream(abyssMusic);
        abyssMusicLoaded = false;
    }
    abyssMusic = LoadMusicStream("assets/audio/Abyss Sound.mp3");
    if (abyssMusic.stream.buffer != nullptr) {
        PlayMusicStream(abyssMusic);
        SetMusicVolume(abyssMusic, 0.6f);
        abyssMusicLoaded = true;
        TraceLog(LOG_INFO, "[AUDIO] Abyss ambient stream loaded and playing");
    } else {
        TraceLog(LOG_WARNING, "[AUDIO] Abyss ambient stream failed to load");
    }

    // Initialize global weather manager and precipitation state
    ApplyWeatherPreset(WeatherState::RAIN);
    weatherParticles.clear();
    lastWeatherCameraPos = firstPersonCamera.position;

    // --- KENNEY SKYBOXES: preload all 5 extracted PNGs for real-time weather ---
    // Smooth loading: load once in init, verify GPU id, fall back gracefully.
    if (skyboxLoaded) {
        UnloadModel(skyboxModel);
        skyboxLoaded = false;
    }
    for (int i = 0; i < WEATHER_COUNT; i++) {
        if (skyboxTexLoaded[i]) {
            UnloadTexture(skyboxTextures[i]);
            skyboxTexLoaded[i] = false;
        }
    }
    {
        Mesh skyMesh = GenMeshCube(1.0f, 1.0f, 1.0f);
        skyboxModel = LoadModelFromMesh(skyMesh);
        for (int i = 0; i < WEATHER_COUNT; i++) {
            skyboxTextures[i] = LoadTexture(SkyboxPathForWeather(i));
            if (skyboxTextures[i].id > 0) {
                // Tested filter: anisotropic 8x keeps 4096x2048 panoramas sharp
                // at grazing angles; trilinear is the safe fallback for old GPUs.
                SetTextureFilter(skyboxTextures[i], TEXTURE_FILTER_ANISOTROPIC_8X);
                SetTextureWrap(skyboxTextures[i], TEXTURE_WRAP_CLAMP);
                skyboxTexLoaded[i] = true;
            }
        }
        // Pick current weather, else first available, else keep unloaded (no crash).
        int activeSky = -1;
        if (skyboxTexLoaded[currentWeather]) activeSky = currentWeather;
        else {
            for (int i = 0; i < WEATHER_COUNT; i++) {
                if (skyboxTexLoaded[i]) { activeSky = i; break; }
            }
        }
        if (activeSky >= 0) {
            SetMaterialTexture(&skyboxModel.materials[0], MATERIAL_MAP_DIFFUSE, skyboxTextures[activeSky]);
            skyboxLoaded = true;
        }
        skyRotationAngle = 0.0f;
        skyTint = WEATHER_PRESETS[currentWeather].tint;
        skyTintTarget = WEATHER_PRESETS[currentWeather].tint;
        sceneBackground = WEATHER_PRESETS[currentWeather].background;
        sceneBackgroundTarget = WEATHER_PRESETS[currentWeather].background;
        weatherTimer = 0.0f;
    }

    // --- FOREST TREES: load all 3 GLBs, verify and measure each one ---
    // Smooth loading: fall back to cylinder trunks if a GLB is missing/corrupt.
    for (int i = 0; i < 3; i++) {
        if (treeModelsLoaded[i]) {
            UnloadModel(treeModels[i]);
            treeModelsLoaded[i] = false;
        }
    }
    {
        const char* treePaths[3] = { fileSystemPaths.treePinePath, fileSystemPaths.treeAutumnPath, fileSystemPaths.treeOakPath };
        for (int i = 0; i < 3; i++) {
            treeModels[i] = LoadModel(treePaths[i]);
            if (treeModels[i].meshCount > 0) {
                // Guard against empty meshes (0 triangles) taking down the frame.
                int tris = 0;
                for (int m = 0; m < treeModels[i].meshCount; m++) tris += treeModels[i].meshes[m].triangleCount;
                if (tris > 0) {
                    BoundingBox bb = GetModelBoundingBox(treeModels[i]);
                    float h = bb.max.y - bb.min.y;
                    if (h > 0.01f) {
                        treeBaseHeights[i] = h;
                        treeGroundOffsets[i] = -bb.min.y;
                    }
                    treeModelsLoaded[i] = true;
                }
            }
        }
    }

    // --- CITY BUILDINGS: load diverse building GLBs, verify and measure each one ---
    // Safe resource handling: unload any previously loaded models before (re)loading.
    for (size_t i = 0; i < buildingModels.size(); i++) {
        if (i < buildingModelsLoaded.size() && buildingModelsLoaded[i]) {
            UnloadModel(buildingModels[i]);
        }
    }
    buildingModels.clear();
    buildingModelsLoaded.clear();
    buildingBaseHeights.clear();
    buildingGroundOffsets.clear();
    buildingBaseWidths.clear();
    buildingBaseDepths.clear();
    worldBuildings.clear();
    buildingGroundOffsets.clear();
    buildingModels.resize(TOTAL_BUILDING_MODEL_TYPES);
    buildingModelsLoaded.assign(TOTAL_BUILDING_MODEL_TYPES, false);
    buildingBaseHeights.assign(TOTAL_BUILDING_MODEL_TYPES, 12.0f);
    buildingGroundOffsets.assign(TOTAL_BUILDING_MODEL_TYPES, 0.0f);
    buildingBaseWidths.assign(TOTAL_BUILDING_MODEL_TYPES, 12.0f);
    buildingBaseDepths.assign(TOTAL_BUILDING_MODEL_TYPES, 12.0f);
    {
        for (int i = 0; i < TOTAL_BUILDING_MODEL_TYPES; i++) {
            const char* pathM = BUILDING_MODEL_PATHS[i];
            buildingModels[i] = LoadModel(pathM);
            if (buildingModels[i].meshCount > 0) {
                int tris = 0;
                for (int m = 0; m < buildingModels[i].meshCount; m++) tris += buildingModels[i].meshes[m].triangleCount;
                if (tris > 0) {
                    BoundingBox bb = GetModelBoundingBox(buildingModels[i]);
                    float h = bb.max.y - bb.min.y;
                    if (h > 0.01f) {
                        buildingBaseHeights[i] = h;
                        buildingGroundOffsets[i] = -bb.min.y;
                        buildingBaseWidths[i] = bb.max.x - bb.min.x;
                        buildingBaseDepths[i] = bb.max.z - bb.min.z;
                        buildingModelsLoaded[i] = true;
                    } else {
                        TraceLog(LOG_ERROR, "BUILDING MODEL %s loaded but has invalid bounding box height!", pathM);
                    }
                } else {
                    TraceLog(LOG_ERROR, "BUILDING MODEL %s loaded but has zero triangles!", pathM);
                }
            } else {
                TraceLog(LOG_ERROR, "BUILDING MODEL %s FAILED TO LOAD!", pathM);
            }
        }
    }

    // --- PEDESTRIAN GLB MODELS: load diverse character models, verify and measure each one ---
    // Safe resource handling: unload any previously loaded models before (re)loading.
    for (size_t i = 0; i < pedestrianModels.size(); i++) {
        if (i < pedestrianModelsLoaded.size() && pedestrianModelsLoaded[i]) {
            UnloadModel(pedestrianModels[i]);
        }
    }
    pedestrianModels.clear();
    pedestrianModelsLoaded.clear();
    pedestrianBaseHeights.clear();
    pedestrianGroundOffsets.clear();
    worldPedestrians.clear();
    pedestrianGroundOffsets.clear();
    pedestrianModels.resize(TOTAL_PEDESTRIAN_MODEL_TYPES);
    pedestrianModelsLoaded.assign(TOTAL_PEDESTRIAN_MODEL_TYPES, false);
    pedestrianBaseHeights.assign(TOTAL_PEDESTRIAN_MODEL_TYPES, 1.8f);
    pedestrianGroundOffsets.assign(TOTAL_PEDESTRIAN_MODEL_TYPES, 0.0f);
    {
        for (int i = 0; i < TOTAL_PEDESTRIAN_MODEL_TYPES; i++) {
            const char* pathM = PEDESTRIAN_MODEL_PATHS[i];
            pedestrianModels[i] = LoadModel(pathM);
            if (pedestrianModels[i].meshCount > 0) {
                int tris = 0;
                for (int m = 0; m < pedestrianModels[i].meshCount; m++) tris += pedestrianModels[i].meshes[m].triangleCount;
                if (tris > 0) {
                    BoundingBox bb = GetModelBoundingBox(pedestrianModels[i]);
                    float h = bb.max.y - bb.min.y;
                    if (h > 0.01f) {
                        pedestrianBaseHeights[i] = h;
                        pedestrianGroundOffsets[i] = -bb.min.y;
                        pedestrianModelsLoaded[i] = true;
                    } else {
                        TraceLog(LOG_ERROR, "PEDESTRIAN MODEL %s loaded but has invalid bounding box height!", pathM);
                    }
                } else {
                    TraceLog(LOG_ERROR, "PEDESTRIAN MODEL %s loaded but has zero triangles!", pathM);
                }
            } else {
                TraceLog(LOG_ERROR, "PEDESTRIAN MODEL %s FAILED TO LOAD!", pathM);
            }
        }
    }

    // --- VEHICLE GLB MODELS: load diverse vehicle models, verify and measure each one ---
    // Safe resource handling: unload any previously loaded models before (re)loading.
    for (size_t i = 0; i < vehicleModels.size(); i++) {
        if (i < vehicleModelsLoaded.size() && vehicleModelsLoaded[i]) {
            UnloadModel(vehicleModels[i]);
        }
    }
    vehicleModels.clear();
    vehicleModelsLoaded.clear();
    vehicleBaseHeights.clear();
    vehicleGroundOffsets.clear();
    worldVehicles.clear();
    vehicleModels.resize(TOTAL_VEHICLE_MODEL_TYPES);
    vehicleModelsLoaded.assign(TOTAL_VEHICLE_MODEL_TYPES, false);
    vehicleBaseHeights.assign(TOTAL_VEHICLE_MODEL_TYPES, 1.5f);
    vehicleGroundOffsets.assign(TOTAL_VEHICLE_MODEL_TYPES, 0.0f);
    {
        for (int i = 0; i < TOTAL_VEHICLE_MODEL_TYPES; i++) {
            const char* pathM = VEHICLE_MODEL_PATHS[i];
            vehicleModels[i] = LoadModel(pathM);
            if (vehicleModels[i].meshCount > 0) {
                int tris = 0;
                for (int m = 0; m < vehicleModels[i].meshCount; m++) tris += vehicleModels[i].meshes[m].triangleCount;
                if (tris > 0) {
                    BoundingBox bb = GetModelBoundingBox(vehicleModels[i]);
                    float h = bb.max.y - bb.min.y;
                    if (h > 0.01f) {
                        vehicleBaseHeights[i] = h;
                        vehicleGroundOffsets[i] = -bb.min.y;
                        vehicleModelsLoaded[i] = true;
                    } else {
                        TraceLog(LOG_ERROR, "VEHICLE MODEL %s loaded but has invalid bounding box height!", pathM);
                    }
                } else {
                    TraceLog(LOG_ERROR, "VEHICLE MODEL %s loaded but has zero triangles!", pathM);
                }
            } else {
                TraceLog(LOG_ERROR, "VEHICLE MODEL %s FAILED TO LOAD!", pathM);
            }
        }
    }

    // --- INDUSTRIAL PROPS: load distinct OBJ models, verify and measure each one ---
    for (size_t i = 0; i < propModels.size(); i++) {
        if (i < propModelsLoaded.size() && propModelsLoaded[i]) UnloadModel(propModels[i]);
    }
    propModels.clear();
    propModelsLoaded.clear();
    propGroundOffsets.clear();
    propBaseHeights.clear();
    propModels.resize(TOTAL_PROP_MODEL_TYPES);
    propModelsLoaded.assign(TOTAL_PROP_MODEL_TYPES, false);
    propGroundOffsets.assign(TOTAL_PROP_MODEL_TYPES, 0.0f);
    propBaseHeights.assign(TOTAL_PROP_MODEL_TYPES, 1.0f);
    {
        for (int i = 0; i < TOTAL_PROP_MODEL_TYPES; i++) {
            const char* pathM = PROP_RESOURCES[i].path;
            if (!FileExists(pathM)) continue;
            propModels[i] = LoadModel(pathM);
            if (propModels[i].meshCount > 0) {
                int tris = 0;
                for (int m = 0; m < propModels[i].meshCount; m++) tris += propModels[i].meshes[m].triangleCount;
                if (tris > 0) {
                    BoundingBox bb = GetModelBoundingBox(propModels[i]);
                    float h = bb.max.y - bb.min.y;
                    if (h > 0.01f) {
                        propBaseHeights[i] = h;
                        propGroundOffsets[i] = -bb.min.y;
                        propModelsLoaded[i] = true;
                    }
                }
            }
        }
    }

    // --- BUILDING SPAWNING LOOP: orderly grid layout with proper height scaling ---
    worldBuildings.clear();
    {
        std::vector<int> validBuildingTypes;
        for (int t = 0; t < (int)buildingModelsLoaded.size(); t++) {
            if (buildingModelsLoaded[t]) validBuildingTypes.push_back(t);
        }

        // Bounding-box cell snapping: use actual model dimensions as grid step
        float maxBldDim = 0.0f;
        for (int t : validBuildingTypes) {
            if (t >= 0 && t < (int)buildingBaseWidths.size()) maxBldDim = std::max(maxBldDim, buildingBaseWidths[t]);
            if (t >= 0 && t < (int)buildingBaseDepths.size()) maxBldDim = std::max(maxBldDim, buildingBaseDepths[t]);
        }
        if (maxBldDim < 2.0f) maxBldDim = 20.0f;
        const float GRID_SPACING = maxBldDim + 2.0f; // flush side-by-side with small gap
        const float GRID_START = -MAP_BOUNDS + 25.0f;
        int buildingCount = 0;

        if (!validBuildingTypes.empty()) {
            int gridCols = (int)((2.0f * MAP_BOUNDS) / GRID_SPACING) + 1;
            int gridRows = (int)((2.0f * MAP_BOUNDS) / GRID_SPACING) + 1;

        for (int row = 0; row < gridRows; row++) {
            for (int col = 0; col < gridCols; col++) {
                if (buildingCount >= TOTAL_BUILDINGS) break;

                // Deterministic grid position: column * spacing, row * spacing
                float bx = col * GRID_SPACING;
                float bz = row * GRID_SPACING;

                // Keep buildings away from the central console area
                if (sqrtf(bx * bx + bz * bz) < 12.0f) continue;

                // Deterministic building type selection: cycle through available types
                int validType = validBuildingTypes[buildingCount % validBuildingTypes.size()];
                float bh = buildingBaseHeights[validType];

                // Normalize building height: compute scale factor so height is realistic
                // rather than towering disproportionately. Scale = targetHeight / baseHeight.
                // This naturally reduces the scale factor for tall buildings.
                float normScale = 15.0f / bh;

                // Deterministic rotation based on grid position
                float rot = (float)(buildingCount * 15); // 15 degrees per building

                worldBuildings.push_back({ (Vector3){ bx, 0.0f, bz }, bh, validType, rot });
                buildingCount++;
            }
            if (buildingCount >= TOTAL_BUILDINGS) break;
        }
        }

        if (worldBuildings.empty()) {
            TraceLog(LOG_WARNING, "[SPAWN] No valid building models loaded; world will render without building meshes.");
        } else {            TraceLog(LOG_INFO, "[SPAWN] Placed %d buildings on orderly grid (spacing %.1f)", buildingCount, GRID_SPACING);
        }
        RebuildBuildingColliders();
    }

    // --- PROP SCATTERING: place props along sidewalks, building corners, alleyways ---
    worldProps.clear();
    {
        std::vector<int> validProps;
        std::vector<int> roadsideProps;
        for (int m = 0; m < TOTAL_PROP_MODEL_TYPES; ++m) {
            if (!propModelsLoaded[m]) continue;
            if (PROP_RESOURCES[m].roadsideHeight > 0) roadsideProps.push_back(m);
            else validProps.push_back(m);
        }

        // Place fixtures just outside the two-metre-wide roads near intersections.
        size_t fixture = 0;
        for (float z = -MAP_BOUNDS + 10; z < MAP_BOUNDS && !roadsideProps.empty(); z += 40) {
            for (float x = -MAP_BOUNDS + 10; x < MAP_BOUNDS; x += 40) {
                Vector3 corner = { x + 2.5f, 0, z + 2.5f };
                if (Vector3Length(corner) < 12 || CollidesWithBuildingsAABB(corner, 1.0f)) continue;
                int index = roadsideProps[fixture++ % roadsideProps.size()];
                float scale = PROP_RESOURCES[index].roadsideHeight / propBaseHeights[index];
                worldProps.push_back({ corner, index, 180.0f, scale });
            }
        }
        if (!validProps.empty()) {
            const float GRID_SPACING = 20.0f;
            const int TOTAL_PROPS = 60;
            int placed = 0, attempts = 0;
            while (placed < TOTAL_PROPS && attempts < TOTAL_PROPS * 30) {
                attempts++;
                // sidewalk/alley positions: near building corners and lanes
                float x = ((float)rand() / RAND_MAX) * (MAP_BOUNDS * 2) - MAP_BOUNDS;
                float z = ((float)rand() / RAND_MAX) * (MAP_BOUNDS * 2) - MAP_BOUNDS;
                // avoid roads (center of lanes) and center console
                float mx = fmodf(x + MAP_BOUNDS, GRID_SPACING);
                if (mx < 0) mx += GRID_SPACING;
                float mz = fmodf(z + MAP_BOUNDS, GRID_SPACING);
                if (mz < 0) mz += GRID_SPACING;
                bool onRoad = (fabsf(mx - GRID_SPACING * 0.5f) < 2.5f) || (fabsf(mz - GRID_SPACING * 0.5f) < 2.5f);
                if (onRoad) continue;
                if (sqrtf(x * x + z * z) < 12.0f) continue;
                int pm = validProps[rand() % validProps.size()];
                float sc = 1.0f;
                if (pm >= 0 && pm < (int)propBaseHeights.size() && propBaseHeights[pm] > 0.01f) sc = 1.0f; // keep natural size
                float rot = (float)(rand() % 360);
                worldProps.push_back({ (Vector3){ x, 0.0f, z }, pm, rot, sc });
                placed++;
            }
            TraceLog(LOG_INFO, "[SPAWN] Placed %d props", placed);
        }
    }

    // --- PEDESTRIAN SPAWNING LOOP: place diverse pedestrian entities across the nocturnal terrain ---

    worldPedestrians.clear();
    {
        std::vector<int> validPedestrianTypes;
        for (int m = 0; m < (int)pedestrianModelsLoaded.size(); m++) {
            if (pedestrianModelsLoaded[m]) validPedestrianTypes.push_back(m);
        }

        const float SPAWN_BOUND = MAP_BOUNDS - 5.0f; // margin so pedestrians stay in bounds
        int attempts = 0;
        while ((int)worldPedestrians.size() < TOTAL_PEDESTRIANS && attempts < TOTAL_PEDESTRIANS * 40) {
            attempts++;
            float px = ((float)GetRandomValue(-1000, 1000) / 1000.0f) * SPAWN_BOUND;
            float pz = ((float)GetRandomValue(-1000, 1000) / 1000.0f) * SPAWN_BOUND;

            // Keep pedestrians away from centre console
            if (sqrtf(px * px + pz * pz) < 10.0f) continue;
            if (validPedestrianTypes.empty()) break;

            // Varied pedestrian models via modulo randomization over available loaded types
            int modelPick = GetRandomValue(0, (int)validPedestrianTypes.size() - 1);
            int validModel = validPedestrianTypes[modelPick % (int)validPedestrianTypes.size()];

            float speed = 0.8f + ((float)GetRandomValue(0, 120) / 100.0f); // units per second
            float wanderInterval = 2.0f + ((float)GetRandomValue(0, 300) / 100.0f);
            Vector3 initialTarget = {
                px + ((float)GetRandomValue(-2000, 2000) / 100.0f),
                0.0f,
                pz + ((float)GetRandomValue(-2000, 2000) / 100.0f)
            };

            // Bind a loaded .glb model and atmospheric dialogue lines to this pedestrian
            Vector3 pedVelocity = { 0.0f, 0.0f, 0.0f };
            std::vector<DialogueOption> pedOptions = {
                { "[1] Seen anything unusual around the streets tonight?", "Just shadows moving fast near the corner buildings. Keep your head down, detective." },
                { "[2] Know anything about marks or carvings near the trees?", "Some carved symbols on the bark... the killer leaves messages there. Check the trees." },
                { "[3] Have you heard any rumors about this killer, Aether?", "They say he stalks people alone in the fog. Doesn't touch cops, but regular folks vanish." },
                { "[4] Is the police department sending patrols out tonight?", "Radio is dead static. We're completely on our own out here." }
            };
            worldPedestrians.push_back({ (Vector3){ px, 0.0f, pz }, pedVelocity, pedOptions, true, true, 0.0f, initialTarget, wanderInterval, speed, validModel });
        }

        if (worldPedestrians.empty()) {
            TraceLog(LOG_WARNING, "[SPAWN] No valid pedestrian models loaded; world will render without pedestrian meshes.");
        } else {
            TraceLog(LOG_INFO, "[SPAWN] Placed %d pedestrians (%d model types available)", (int)worldPedestrians.size(), (int)validPedestrianTypes.size());
        }
    }

    // --- VEHICLE SPAWNING: place vehicles along street lanes between building grid blocks ---
    worldVehicles.clear();
    {
        std::vector<int> validVehicleTypes;
        for (int m = 0; m < (int)vehicleModelsLoaded.size(); m++) {
            if (vehicleModelsLoaded[m]) validVehicleTypes.push_back(m);
        }
        if (!validVehicleTypes.empty()) {
            const float GRID_SPACING = 20.0f;
            const float LANE_OFFSET = GRID_SPACING * 0.5f; // middle of street between blocks
            int gridCols = (int)((2.0f * MAP_BOUNDS) / GRID_SPACING);
            int gridRows = (int)((2.0f * MAP_BOUNDS) / GRID_SPACING);
            const int TOTAL_VEHICLES = 24;
            int placed = 0;
            int attempts = 0;
            while (placed < TOTAL_VEHICLES && attempts < TOTAL_VEHICLES * 20) {
                attempts++;
                int axis = (rand() % 2);
                int col = rand() % (gridCols > 0 ? gridCols : 1);
                int row = rand() % (gridRows > 0 ? gridRows : 1);
                float x, z;
                if (axis == 0) {
                    // horizontal lane: z on a street row, x along it
                    x = -MAP_BOUNDS + (float)col * GRID_SPACING + LANE_OFFSET;
                    z = -MAP_BOUNDS + (float)row * GRID_SPACING;
                } else {
                    x = -MAP_BOUNDS + (float)col * GRID_SPACING;
                    z = -MAP_BOUNDS + (float)row * GRID_SPACING + LANE_OFFSET;
                }
                // keep away from center console
                if (sqrtf(x * x + z * z) < 12.0f) continue;
                int modelPick = validVehicleTypes[rand() % validVehicleTypes.size()];
                float speed = 4.0f + ((float)(rand() % 400) / 100.0f);
                float rot = (axis == 0) ? 0.0f : 90.0f;
                worldVehicles.push_back({ (Vector3){ x, 0.0f, z }, modelPick, rot, speed, axis });
                placed++;
            }
            TraceLog(LOG_INFO, "[SPAWN] Placed %d vehicles (%d model types available)", placed, (int)validVehicleTypes.size());
        } else {
            TraceLog(LOG_WARNING, "[SPAWN] No valid vehicle models loaded; world will render without vehicle meshes.");
        }
    }

    simulationAnomalies.isChasing = false;

    // FIRST-PERSON GUN: load once, verify, measure for viewmodel scale ---
    // Spec path is assets/gun.glb; the actual asset in assets/ is
    // assets/Scifi Pistol.glb, so try the real file first and fall back.
    // Smooth loading: only mark loaded when meshes have triangles.
    if (gunLoaded) {
        UnloadModel(gunModel);
        gunLoaded = false;
    }
    {
        gunModel = LoadModel(fileSystemPaths.gunPath);
        int gunTris = 0;
        if (gunModel.meshCount > 0) {
            for (int m = 0; m < gunModel.meshCount; m++) gunTris += gunModel.meshes[m].triangleCount;
        }
        if (gunTris <= 0) {
            gunModel = LoadModel(fileSystemPaths.gunFallbackPath);
            gunTris = 0;
            if (gunModel.meshCount > 0) {
                for (int m = 0; m < gunModel.meshCount; m++) gunTris += gunModel.meshes[m].triangleCount;
            }
        }
        if (gunTris > 0) {
            BoundingBox bb = GetModelBoundingBox(gunModel);
            float dx = bb.max.x - bb.min.x;
            float dy = bb.max.y - bb.min.y;
            float dz = bb.max.z - bb.min.z;
            float longest = dx;
            if (dy > longest) longest = dy;
            if (dz > longest) longest = dz;
            // Normalise to a hand-sized viewmodel (~0.45m long) and clamp
            // so a degenerate bbox can never blow the scale up to an extreme
            // (a scale of 100+ would stretch a giant spike across the screen).
            gunScale = (longest > 0.01f) ? (0.45f / longest) : 0.05f;
            if (gunScale < 0.01f) gunScale = 0.01f;
            if (gunScale > 5.0f) gunScale = 5.0f;
            if (dx >= dz && dx >= dy) gunLongestAxis = 0;
            else if (dy > dz) gunLongestAxis = 1;
            else gunLongestAxis = 2;
            gunLoaded = true;
        }
    }

    worldForestMatrix.clear();
    // Perfect placement: guaranteed count, no overlap, keep centre + clues clear.
    {
        const float SPAWN_BOUND = MAP_BOUNDS - 2.0f; // margin so canopies stay in bounds
        const float MIN_CLEAR = 8.0f;                // spawn clear around centre console
        const float MIN_SEP = 3.5f;                  // min tree-to-tree distance (XZ)
        const float CLUE_CLEAR = 4.0f;               // keep regular trees off clue spots
        int attempts = 0;
        while ((int)worldForestMatrix.size() < TOTAL_TREES && attempts < TOTAL_TREES * 40) {
            attempts++;
            float tx = ((float)rand() / RAND_MAX) * (SPAWN_BOUND * 2) - SPAWN_BOUND;
            float tz = ((float)rand() / RAND_MAX) * (SPAWN_BOUND * 2) - SPAWN_BOUND;
            if (sqrtf(tx * tx + tz * tz) < MIN_CLEAR) continue;
            bool nearClue = false;
            for (const auto& clue : storyDB.GetArchives()) {
                float dx = tx - clue.worldPosition.x;
                float dz = tz - clue.worldPosition.z;
                if (sqrtf(dx * dx + dz * dz) < CLUE_CLEAR) { nearClue = true; break; }
            }
            if (nearClue) continue;
            bool tooClose = false;
            for (const auto& placed : worldForestMatrix) {
                float dx = tx - placed.position.x;
                float dz = tz - placed.position.z;
                if (sqrtf(dx * dx + dz * dz) < MIN_SEP) { tooClose = true; break; }
            }
            if (tooClose) continue;
            float th = 6.0f + ((float)rand() / RAND_MAX) * 8.0f; // 6-14m desired height
            int type = rand() % 3;
            float rot = ((float)rand() / RAND_MAX) * 360.0f;
            float sc = th / treeBaseHeights[type];
            worldForestMatrix.push_back({ (Vector3){ tx, 0.0f, tz }, th, -1, false, type, rot, sc });
        }
    }

    // Link clues to tree positions
    const auto& clues = storyDB.GetArchives();
    for (size_t i = 0; i < clues.size(); i++) {
        if (i < worldForestMatrix.size()) {
            worldForestMatrix[i].position = clues[i].worldPosition;
            worldForestMatrix[i].linkedClueIndex = (int)i;
        }
    }

    simulationAnomalies.isChasing = false;
    simulationAnomalies.triggerJumpscareEffect = false;
    simulationAnomalies.jumpscareIntensityTimer = 0.0f;
    simulationAnomalies.nextSpawnThreshold = RandomizeSpawnThreshold();
    simulationAnomalies.spawnTimer = 0.0f;
    simulationAnomalies.isPatrolling = false;
    simulationAnomalies.wanderTarget = (Vector3){ 0.0f, 0.0f, 0.0f };
    simulationAnomalies.wanderTimer = 0.0f;
}

void UpdateWeatherSystem(float dt, Vector3 cameraPos);

void ExecuteGameplayFrame(Camera3D& firstPersonCamera, PlayerVitalMetrics& vitals, const GameConfig& config) {
    // Abyss ambient stream update (gameplay only)
    if (abyssMusicLoaded) {
        UpdateMusicStream(abyssMusic);
    }

    // If the hacking terminal overlay is open, freeze movement entirely
    if (storyDB.isHackingActive) {
        storyDB.UpdateEmbeddedTerminal(vitals.gameWon);
        return;
    }

    // --- PEDESTRIAN DIALOGUE STATE MACHINE ---
    {
        const float INTERACTION_RADIUS = 3.0f;
        if (dialogueActive && activePedestrianIndex >= 0 && activePedestrianIndex < (int)worldPedestrians.size()) {
            float dx = firstPersonCamera.position.x - worldPedestrians[activePedestrianIndex].position.x;
            float dz = firstPersonCamera.position.z - worldPedestrians[activePedestrianIndex].position.z;
            if (sqrtf(dx * dx + dz * dz) > INTERACTION_RADIUS) {
                dialogueActive = false;
                activePedestrianIndex = -1;
                dialogueSelection = 0;
                pedestrianDialogueMessage.clear();
            }
        }

        if (!dialogueActive) {
            for (size_t i = 0; i < worldPedestrians.size(); i++) {
                if (!worldPedestrians[i].isAlive) continue;
                float dx = firstPersonCamera.position.x - worldPedestrians[i].position.x;
                float dz = firstPersonCamera.position.z - worldPedestrians[i].position.z;
                if (sqrtf(dx * dx + dz * dz) < INTERACTION_RADIUS && IsKeyPressed(KEY_E)) {
                    dialogueActive = true;
                    activePedestrianIndex = (int)i;
                    dialogueSelection = 0;
                    pedestrianDialogueMessage.clear();
                    break;
                }
            }
        } else {
            if (IsKeyPressed(KEY_ONE) || IsKeyPressed(KEY_KP_1)) dialogueSelection = 1;
            else if (IsKeyPressed(KEY_TWO) || IsKeyPressed(KEY_KP_2)) dialogueSelection = 2;
            else if (IsKeyPressed(KEY_THREE) || IsKeyPressed(KEY_KP_3)) dialogueSelection = 3;
            else if (IsKeyPressed(KEY_FOUR) || IsKeyPressed(KEY_KP_4)) dialogueSelection = 4;
            if (IsKeyPressed(KEY_SPACE)) {
                dialogueActive = false;
                activePedestrianIndex = -1;
                dialogueSelection = 0;
                pedestrianDialogueMessage.clear();
            }
        }
    }
    if (dialogueActive) {
        // freeze movement while dialogue open
        return;
    }

    // --- UNIFIED WEATHER TRIGGER/RESPONSE (affects whole 3D world in real-time) ---
    {
        bool weatherChanged = false;
        int nextWeather = currentWeather;
        if (IsKeyPressed(KEY_F)) { nextWeather = (currentWeather + 1) % WEATHER_COUNT; weatherChanged = true; }
        else if (IsKeyPressed(KEY_ONE))   { nextWeather = WEATHER_DAY;     weatherChanged = true; }
        else if (IsKeyPressed(KEY_TWO))   { nextWeather = WEATHER_MORNING; weatherChanged = true; }
        else if (IsKeyPressed(KEY_THREE)) { nextWeather = WEATHER_NIGHT;   weatherChanged = true; }
        else if (IsKeyPressed(KEY_FOUR))  { nextWeather = WEATHER_SPACE;   weatherChanged = true; }
        else if (IsKeyPressed(KEY_FIVE))  { nextWeather = WEATHER_ALIEN;   weatherChanged = true; }
        weatherTimer += GetFrameTime();
        if (weatherTimer >= WEATHER_AUTO_INTERVAL) { nextWeather = (currentWeather + 1) % WEATHER_COUNT; weatherChanged = true; }
        if (weatherChanged) SetWeather(nextWeather); // updates global weather manager + sky immediately
        UpdateWeatherSystem(GetFrameTime(), firstPersonCamera.position);
    }

    // --- FIRST-PERSON CAMERA: smooth mouse-look (custom Euler) + frame-rate independent WASD movement ---
    // State isolation: this function is only invoked during STATE_GAMEPLAY from main.cpp.
    const float dt = GetFrameTime();
    const float mouseSensitivity = 0.0035f;
    const float moveSpeed = 6.0f; // units per second
    const float playerRadius = 0.45f;
    const float maxPitch = 89.0f * DEG2RAD;

    if (!playerStateInitialized) {
        playerYaw = 0.0f;
        playerPitch = 0.0f;
        playerStateInitialized = true;
    }

    Vector2 mouseDelta = GetMouseDelta();
    playerYaw -= mouseDelta.x * mouseSensitivity;
    playerPitch -= mouseDelta.y * mouseSensitivity;
    if (playerPitch > maxPitch) playerPitch = maxPitch;
    if (playerPitch < -maxPitch) playerPitch = -maxPitch;

    Vector3 lookDir = {
        cosf(playerPitch) * sinf(playerYaw),
        sinf(playerPitch),
        cosf(playerPitch) * cosf(playerYaw)
    };
    lookDir = Vector3Normalize(lookDir);

    Vector3 forward = { lookDir.x, 0.0f, lookDir.z };
    if (Vector3Length(forward) > 0.0001f) forward = Vector3Normalize(forward);
    else forward = (Vector3){ 0.0f, 0.0f, 1.0f };
    Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, firstPersonCamera.up));

    Vector3 moveDelta = { 0.0f, 0.0f, 0.0f };
    if (IsKeyDown(KEY_W)) moveDelta = Vector3Add(moveDelta, forward);
    if (IsKeyDown(KEY_S)) moveDelta = Vector3Subtract(moveDelta, forward);
    if (IsKeyDown(KEY_D)) moveDelta = Vector3Add(moveDelta, right);
    if (IsKeyDown(KEY_A)) moveDelta = Vector3Subtract(moveDelta, right);
    if (Vector3Length(moveDelta) > 0.0001f) {
        moveDelta = Vector3Scale(Vector3Normalize(moveDelta), moveSpeed * dt);
    }

    // AABB building collision: resolve per-axis to allow sliding along walls/footprints.
    Vector3 nextPos = firstPersonCamera.position;
    nextPos.x += moveDelta.x;
    if (CollidesWithBuildingsAABB(nextPos, playerRadius)) nextPos.x = firstPersonCamera.position.x;
    nextPos.z += moveDelta.z;
    if (CollidesWithBuildingsAABB(nextPos, playerRadius)) nextPos.z = firstPersonCamera.position.z;

    // Clamp camera within wilderness border
    if (nextPos.x > MAP_BOUNDS) nextPos.x = MAP_BOUNDS;
    if (nextPos.x < -MAP_BOUNDS) nextPos.x = -MAP_BOUNDS;
    if (nextPos.z > MAP_BOUNDS) nextPos.z = MAP_BOUNDS;
    if (nextPos.z < -MAP_BOUNDS) nextPos.z = -MAP_BOUNDS;

    nextPos.y = 2.0f; // eye-level height
    firstPersonCamera.position = nextPos;
    firstPersonCamera.target = Vector3Add(firstPersonCamera.position, lookDir);

    // Check tree clue distance sensors
    storyDB.EvaluateProximityScanner(firstPersonCamera.position);

    // --- TREE-BASED CLUE INTERACTION ---
    // Proximity detection between player camera and rendered tree models.
    // Discovery trigger (KEY_E) is handled by storyDB::EvaluateProximityScanner;
    // here we sync per-tree state, update the cluesCollected counter, and
    // surface an atmospheric on-screen notification.
    {
        const float CLUE_RANGE = 3.5f;
        for (auto& tree : worldForestMatrix) {
            if (tree.linkedClueIndex < 0) continue;
            int idx = tree.linkedClueIndex;
            if (idx < 0 || idx >= (int)storyDB.GetArchives().size()) continue;
            float dx = firstPersonCamera.position.x - tree.position.x;
            float dz = firstPersonCamera.position.z - tree.position.z;
            float dist = sqrtf(dx * dx + dz * dz);
            // Interaction trigger on KEY_E within radius (discovery resolved by storyDB)
            if (dist < CLUE_RANGE && IsKeyPressed(KEY_E) && !tree.clueDiscovered) {
                // storyDB::EvaluateProximityScanner handles the actual archive unlock
            }
            // newly discovered clue?
            if (!tree.clueDiscovered && storyDB.GetArchives()[idx].isDiscovered) {
                tree.clueDiscovered = true;
                cluesCollected++;
                investigationProgress = cluesCollected;
                detectiveClueMessage = "CLUE DISCOVERED: " + std::string(storyDB.GetArchives()[idx].textLogContent).substr(0, 48);
                clueMessageTimer = 5.0f;
                killerForcePlayerTarget = true;
            }
            // proximity hint (subtle) handled by storyDB HUD; nothing extra here
            (void)dist; (void)CLUE_RANGE;
        }
        if (clueMessageTimer > 0.0f) clueMessageTimer -= GetFrameTime();
        else detectiveClueMessage.clear();
    }



    // --- ENEMY / STALKER LOGIC ---
    // --- PEDESTRIAN AI / STALKER WANDER & PATROL LOGIC ---
    // Basic wandering AI: randomly change direction over time,
    // react to player proximity to trigger tension/chase.
    if (!simulationAnomalies.isChasing && !simulationAnomalies.triggerJumpscareEffect) {
        simulationAnomalies.spawnTimer += GetFrameTime();
        // Patrol/wander: change target every 3-6 seconds
        simulationAnomalies.wanderTimer += GetFrameTime();
        if (simulationAnomalies.wanderTimer >= 3.0f + static_cast<float>(rand()) / RAND_MAX * 3.0f) {
            simulationAnomalies.wanderTarget = (Vector3){
                ((float)rand() / RAND_MAX - 0.5f) * 20.0f,
                0.0f,
                ((float)rand() / RAND_MAX - 0.5f) * 20.0f
            };
            simulationAnomalies.wanderTimer = 0.0f;
        }// Move toward wander target at slow speed
        if (simulationAnomalies.isPatrolling) {
            float dx = simulationAnomalies.wanderTarget.x - simulationAnomalies.position.x;
            float dz = simulationAnomalies.wanderTarget.z - simulationAnomalies.position.z;
            float distToTarget = sqrtf(dx * dx + dz * dz);
            if (distToTarget > 0.5f) {
                simulationAnomalies.position.x += (dx / distToTarget) * 0.02f;
                simulationAnomalies.position.z += (dz / distToTarget) * 0.02f;
            }
        }
        // Player too close -> shift killer focus to player
        float dxToPlayer = firstPersonCamera.position.x - simulationAnomalies.position.x;
        float dzToPlayer = firstPersonCamera.position.z - simulationAnomalies.position.z;
        float distToPlayer = sqrtf(dxToPlayer * dxToPlayer + dzToPlayer * dzToPlayer);
        if (distToPlayer < 8.0f) {
            killerForcePlayerTarget = true;
        }
        // Auto-start hunting after spawn (targets NPCs first)
        if (simulationAnomalies.spawnTimer >= simulationAnomalies.nextSpawnThreshold) {
            simulationAnomalies.isChasing = true;
            simulationAnomalies.isPatrolling = true;
            // spawn at a random edge, not directly on player
            float edge = MAP_BOUNDS - 5.0f;
            simulationAnomalies.position = (Vector3){ (rand() % 2 ? edge : -edge), 0.0f, (rand() % 2 ? edge : -edge) };
            PlaySound(ghostWarning);
        }
    }

    // --- PEDESTRIAN AI TICK: smooth wandering with delta time and boundary wrapping ---
    // Basic wandering AI: randomly change direction over time, move smoothly per frame,
    // and redirect/wrap at bounds instead of instant position snapping.
    for (auto& ped : worldPedestrians) {
        if (!ped.isAlive) continue;
        if (!ped.isWandering) continue;
        if (ped.modelIndex < 0 || ped.modelIndex >= (int)pedestrianModelsLoaded.size() || !pedestrianModelsLoaded[ped.modelIndex]) continue;

        const float dt = GetFrameTime();

        // Change wander target at random intervals (path redirection over time)
        ped.wanderTimer += dt;
        if (ped.wanderTimer >= ped.wanderInterval) {
            ped.wanderTarget = (Vector3){
                ((float)GetRandomValue(-140, 140)),
                0.0f,
                ((float)GetRandomValue(-140, 140))
            };
            ped.wanderTimer = 0.0f;
            ped.wanderInterval = 2.0f + ((float)GetRandomValue(0, 300) / 100.0f);
        }

        // Move toward wander target smoothly using delta time (no teleporting)
        float dx = ped.wanderTarget.x - ped.position.x;
        float dz = ped.wanderTarget.z - ped.position.z;
        float distToTarget = sqrtf(dx * dx + dz * dz);
        if (distToTarget > 0.5f) {
            ped.velocity.x = (dx / distToTarget) * ped.speed;
            ped.velocity.z = (dz / distToTarget) * ped.speed;
            ped.position.x += ped.velocity.x * dt;
            ped.position.z += ped.velocity.z * dt;
        } else {
            ped.velocity.x = 0.0f;
            ped.velocity.z = 0.0f;
            // Reached target: pick a new direction smoothly
            ped.wanderTarget = (Vector3){
                ((float)GetRandomValue(-140, 140)),
                0.0f,
                ((float)GetRandomValue(-140, 140))
            };
            ped.wanderInterval = 1.5f + ((float)GetRandomValue(0, 250) / 100.0f);
            ped.wanderTimer = 0.0f;
        }

        // Smooth boundary wrapping / path redirection (no instant snapping/teleport jumps)
        const float bound = MAP_BOUNDS - 2.0f;
        if (ped.position.x > bound) {
            ped.position.x = -bound;
            ped.wanderTarget.x = ped.position.x + (float)GetRandomValue(5, 30);
        } else if (ped.position.x < -bound) {
            ped.position.x = bound;
            ped.wanderTarget.x = ped.position.x - (float)GetRandomValue(5, 30);
        }
        if (ped.position.z > bound) {
            ped.position.z = -bound;
            ped.wanderTarget.z = ped.position.z + (float)GetRandomValue(5, 30);
        } else if (ped.position.z < -bound) {
            ped.position.z = bound;
            ped.wanderTarget.z = ped.position.z - (float)GetRandomValue(5, 30);
        }

        // Keep pedestrians on the ground plane (no sinking below ground)
        if (ped.position.y < 0.0f) ped.position.y = 0.0f;

        // Check player proximity to trigger tension
        float dxToPlayer = firstPersonCamera.position.x - ped.position.x;
        float dzToPlayer = firstPersonCamera.position.z - ped.position.z;
        float distToPlayer = sqrtf(dxToPlayer * dxToPlayer + dzToPlayer * dzToPlayer);
        if (distToPlayer < 15.0f) {
            ped.isWandering = false;
            // Could trigger stalker chase later
        }
    }

    // --- VEHICLE MOVEMENT UPDATE: simple lane-following with boundary wrapping ---
    {
        const float bound = MAP_BOUNDS - 2.0f;
        const float dt = GetFrameTime();
        for (auto& v : worldVehicles) {
            if (v.modelIndex < 0 || v.modelIndex >= (int)vehicleModelsLoaded.size() || !vehicleModelsLoaded[v.modelIndex]) continue;
            // Align movement with the car's forward-facing local axis
            if (v.axis == 0) {
                // vertical street lane: drive along Z
                v.position.z += v.speed * dt;
                if (v.position.z > bound) v.position.z = -bound;
                if (v.position.z < -bound) v.position.z = bound;
            } else {
                // horizontal street lane: drive along X
                v.position.x += v.speed * dt;
                if (v.position.x > bound) v.position.x = -bound;
                if (v.position.x < -bound) v.position.x = bound;
            }
            if (v.position.y < 0.0f) v.position.y = 0.0f;
        }
    }

    if (simulationAnomalies.isChasing) {
        // Determine target: player if forced/close, else nearest alive pedestrian
        bool targetPlayer = killerForcePlayerTarget;
        killerForcePlayerTarget = false;
        int targetPed = -1;
        if (!targetPlayer) {
            float bestDist = 1e9f;
            for (size_t i = 0; i < worldPedestrians.size(); i++) {
                if (!worldPedestrians[i].isAlive) continue;
                float dx = worldPedestrians[i].position.x - simulationAnomalies.position.x;
                float dz = worldPedestrians[i].position.z - simulationAnomalies.position.z;
                float d = sqrtf(dx * dx + dz * dz);
                if (d < bestDist) { bestDist = d; targetPed = (int)i; }
            }
            if (targetPed < 0) targetPlayer = true; // no NPCs left -> hunt player
        }

        float tx, tz;
        if (targetPlayer) {
            tx = firstPersonCamera.position.x;
            tz = firstPersonCamera.position.z;
            killerTargetingPlayer = true;
        } else {
            tx = worldPedestrians[targetPed].position.x;
            tz = worldPedestrians[targetPed].position.z;
            killerTargetingPlayer = false;
            killerTargetPedestrian = targetPed;
        }

        float dx = tx - simulationAnomalies.position.x;
        float dz = tz - simulationAnomalies.position.z;
        float dist = sqrtf(dx * dx + dz * dz);
        if (dist > 1.0f) {
            float speed = targetPlayer ? 0.08f : 0.06f;
            simulationAnomalies.position.x += (dx / dist) * speed;
            simulationAnomalies.position.z += (dz / dist) * speed;
        } else {
            if (targetPlayer) {
                simulationAnomalies.isChasing = false;
                simulationAnomalies.triggerJumpscareEffect = true;
                simulationAnomalies.jumpscareIntensityTimer = 2.5f;
                vitals.sanity -= 35.0f;
            } else {
                // Attack pedestrian
                if (targetPed >= 0 && targetPed < (int)worldPedestrians.size()) {
                    worldPedestrians[targetPed].isAlive = false;
                    worldPedestrians[targetPed].isWandering = false;
                }
            }
        }
    }

    if (simulationAnomalies.triggerJumpscareEffect) {
        simulationAnomalies.jumpscareIntensityTimer -= GetFrameTime();
        vitals.globalCorruption = 85.0f;

        if (simulationAnomalies.jumpscareIntensityTimer <= 0.0f) {
            simulationAnomalies.triggerJumpscareEffect = false;
            vitals.globalCorruption = 0.0f;
            simulationAnomalies.spawnTimer = 0.0f;
            simulationAnomalies.nextSpawnThreshold = RandomizeSpawnThreshold();
            simulationAnomalies.isPatrolling = true;
        }
    }    // Interactive Core Console Breach at center coordinate (0,0)
    if (sqrt(firstPersonCamera.position.x * firstPersonCamera.position.x + firstPersonCamera.position.z * firstPersonCamera.position.z) < 4.0f) {
        if (IsKeyPressed(KEY_E)) {
            storyDB.isHackingActive = true;
            EnableCursor();
        }
    }
}

static Color WeatherModulate(Color base) {
    // Global ambient light tint affects entire 3D world content
    Color t = gWeather.ambientTint;
    float s = gWeather.ambientStrength;
    Color out = {
        (unsigned char)Clamp(base.r * (t.r / 255.0f) * s, 0.0f, 255.0f),
        (unsigned char)Clamp(base.g * (t.g / 255.0f) * s, 0.0f, 255.0f),
        (unsigned char)Clamp(base.b * (t.b / 255.0f) * s, 0.0f, 255.0f),
        base.a
    };
    return out;
}

void UpdateWeatherSystem(float dt, Vector3 cameraPos) {
    // Smoothly interpolate atmospheric targets (immediate response on trigger, continuous convergence)
    float k = dt * 3.0f;
    if (k > 1.0f) k = 1.0f;
    gWeather.fogDensity += (gWeather.targetFogDensity - gWeather.fogDensity) * k;
    gWeather.rainIntensity += (gWeather.targetRainIntensity - gWeather.rainIntensity) * k;
    gWeather.snowIntensity += (gWeather.targetSnowIntensity - gWeather.snowIntensity) * k;
    gWeather.ambientStrength += (gWeather.targetAmbientStrength - gWeather.ambientStrength) * k;
    gWeather.ambientTint = ColorLerp(gWeather.ambientTint, gWeather.targetAmbientTint, k);
    skyTint = ColorLerp(skyTint, skyTintTarget, k);
    sceneBackground = ColorLerp(sceneBackground, sceneBackgroundTarget, k);

    // Lightweight 3D precipitation particles anchored relative to player camera
    int desired = 0;
    if (gWeather.rainIntensity > 0.05f) desired = (int)(MAX_WEATHER_PARTICLES * gWeather.rainIntensity);
    else if (gWeather.snowIntensity > 0.05f) desired = (int)(MAX_WEATHER_PARTICLES * 0.7f * gWeather.snowIntensity);
    while ((int)weatherParticles.size() < desired) {
        WeatherParticle p;
        float rx = ((float)GetRandomValue(-2000, 2000) / 100.0f);
        float rz = ((float)GetRandomValue(-2000, 2000) / 100.0f);
        float ry = ((float)GetRandomValue(0, 1500) / 100.0f);
        p.position = { cameraPos.x + rx, cameraPos.y + 5.0f + ry, cameraPos.z + rz };
        p.speed = (gWeather.rainIntensity > gWeather.snowIntensity) ? (18.0f + GetRandomValue(0, 800) / 100.0f) : (2.0f + GetRandomValue(0, 250) / 100.0f);
        p.size = (gWeather.rainIntensity > gWeather.snowIntensity) ? 0.08f : 0.12f;
        p.drift = ((float)GetRandomValue(-100, 100) / 100.0f);
        p.life = 1.0f;
        weatherParticles.push_back(p);
    }
    if ((int)weatherParticles.size() > desired) weatherParticles.resize(desired);

    for (auto& p : weatherParticles) {
        if (gWeather.rainIntensity >= gWeather.snowIntensity) {
            p.position.y -= p.speed * dt;
            p.position.x += p.drift * dt * 0.5f;
        } else {
            p.position.y -= p.speed * dt;
            p.position.x += (sinf(GetTime() + p.drift) * 0.6f + p.drift * 0.2f) * dt;
            p.position.z += cosf(GetTime() * 0.7f + p.drift) * 0.3f * dt;
        }
        if (p.position.y < cameraPos.y - 1.0f ||
            fabsf(p.position.x - cameraPos.x) > 22.0f ||
            fabsf(p.position.z - cameraPos.z) > 22.0f) {
            float rx = ((float)GetRandomValue(-2000, 2000) / 100.0f);
            float rz = ((float)GetRandomValue(-2000, 2000) / 100.0f);
            p.position = { cameraPos.x + rx, cameraPos.y + 10.0f + ((float)GetRandomValue(0, 600) / 100.0f), cameraPos.z + rz };
        }
    }
    lastWeatherCameraPos = cameraPos;
}

void RenderWeatherParticles(const Camera3D& camera) {
    (void)camera;
    if (gWeather.rainIntensity > 0.05f) {
        for (const auto& p : weatherParticles) {
            Vector3 end = { p.position.x, p.position.y - 0.35f, p.position.z };
            DrawLine3D(p.position, end, (Color){170, 190, 230, 140});
        }
    } else if (gWeather.snowIntensity > 0.05f) {
        for (const auto& p : weatherParticles) {
            DrawCube(p.position, p.size, p.size, p.size, (Color){240, 245, 255, 200});
        }
    }
}

static void ApplyWeatherUniformsToShader(Shader shader) {
    if (shader.id == 0) return;
    int locFog = GetShaderLocation(shader, "fogDensity");
    int locRain = GetShaderLocation(shader, "rainIntensity");
    int locSnow = GetShaderLocation(shader, "snowIntensity");
    int locAmbS = GetShaderLocation(shader, "ambientStrength");
    int locAmbT = GetShaderLocation(shader, "ambientTint");
    if (locFog != -1) SetShaderValue(shader, locFog, &gWeather.fogDensity, SHADER_UNIFORM_FLOAT);
    if (locRain != -1) SetShaderValue(shader, locRain, &gWeather.rainIntensity, SHADER_UNIFORM_FLOAT);
    if (locSnow != -1) SetShaderValue(shader, locSnow, &gWeather.snowIntensity, SHADER_UNIFORM_FLOAT);
    if (locAmbS != -1) SetShaderValue(shader, locAmbS, &gWeather.ambientStrength, SHADER_UNIFORM_FLOAT);
    if (locAmbT != -1) {
        float tint[3] = { gWeather.ambientTint.r / 255.0f, gWeather.ambientTint.g / 255.0f, gWeather.ambientTint.b / 255.0f };
        SetShaderValue(shader, locAmbT, tint, SHADER_UNIFORM_VEC3);
    }
}

void ApplyWeatherToPostProcessShader(Shader shader) {
    ApplyWeatherUniformsToShader(shader);
}

void ApplyWeatherToWorldShaders() {
    // Propagate weather uniforms across active 3D shaders used by building models, entities, etc.
    for (size_t i = 0; i < buildingModels.size(); i++) {
        if (i >= buildingModelsLoaded.size() || !buildingModelsLoaded[i]) continue;
        for (int m = 0; m < buildingModels[i].materialCount; m++) ApplyWeatherUniformsToShader(buildingModels[i].materials[m].shader);
    }
    for (size_t i = 0; i < pedestrianModels.size(); ++i) {
        if (!pedestrianModelsLoaded[i]) continue;
        for (int m = 0; m < pedestrianModels[i].materialCount; ++m)
            ApplyWeatherUniformsToShader(pedestrianModels[i].materials[m].shader);
    }
    for (size_t i = 0; i < vehicleModels.size(); i++) {
        if (i >= vehicleModelsLoaded.size() || !vehicleModelsLoaded[i]) continue;
        for (int m = 0; m < vehicleModels[i].materialCount; m++) ApplyWeatherUniformsToShader(vehicleModels[i].materials[m].shader);
    }
    for (size_t i = 0; i < propModels.size(); i++) {
        if (i >= propModelsLoaded.size() || !propModelsLoaded[i]) continue;
        for (int m = 0; m < propModels[i].materialCount; m++) ApplyWeatherUniformsToShader(propModels[i].materials[m].shader);
    }
    for (int i = 0; i < 3; i++) {
        if (!treeModelsLoaded[i]) continue;
        for (int m = 0; m < treeModels[i].materialCount; m++) ApplyWeatherUniformsToShader(treeModels[i].materials[m].shader);
    }
    if (gunLoaded) {
        for (int m = 0; m < gunModel.materialCount; m++) ApplyWeatherUniformsToShader(gunModel.materials[m].shader);
    }
    if (skyboxLoaded) {
        for (int m = 0; m < skyboxModel.materialCount; m++) ApplyWeatherUniformsToShader(skyboxModel.materials[m].shader);
    }
}

static bool IsGridCellOccupied(float x, float z) {
    for (const auto& box : buildingColliders) {
        if (x >= box.min.x && x <= box.max.x && z >= box.min.z && z <= box.max.z) return true;
    }
    // road lanes: cells near street centers
    const float GRID_SPACING = 20.0f;
    float mx = fmodf(x + MAP_BOUNDS, GRID_SPACING);
    if (mx < 0) mx += GRID_SPACING;
    float mz = fmodf(z + MAP_BOUNDS, GRID_SPACING);
    if (mz < 0) mz += GRID_SPACING;
    if (fabsf(mx - GRID_SPACING * 0.5f) < 2.0f) return true;
    if (fabsf(mz - GRID_SPACING * 0.5f) < 2.0f) return true;
    return false;
}

static void DrawCulledGrid() {
    const float step = 2.0f;
    const float extent = MAP_BOUNDS;
    Color gridColor = (Color){ 40, 60, 40, 255 };
    int n = (int)((extent * 2.0f) / step);
    // lines parallel to X (vary z)
    for (int i = 0; i <= n; i++) {
        float z = -extent + i * step;
        for (int j = 0; j < n; j++) {
            float x0 = -extent + j * step;
            float x1 = x0 + step;
            float xm = (x0 + x1) * 0.5f;
            if (IsGridCellOccupied(xm, z)) continue;
            DrawLine3D((Vector3){ x0, 0.0f, z }, (Vector3){ x1, 0.0f, z }, gridColor);
        }
    }
    // lines parallel to Z (vary x)
    for (int i = 0; i <= n; i++) {
        float x = -extent + i * step;
        for (int j = 0; j < n; j++) {
            float z0 = -extent + j * step;
            float z1 = z0 + step;
            float zm = (z0 + z1) * 0.5f;
            if (IsGridCellOccupied(x, zm)) continue;
            DrawLine3D((Vector3){ x, 0.0f, z0 }, (Vector3){ x, 0.0f, z1 }, gridColor);
        }
    }
    // draw road planes to cover floor
    Color roadColor = (Color){ 30, 30, 35, 255 };
    // simpler: draw lanes at street centers
    for (int col = 0; col * 20.0f <= extent * 2; col++) {
        float zc = -extent + col * 20.0f + 10.0f;
        if (zc > extent) break;
        DrawPlane((Vector3){ 0.0f, 0.01f, zc }, (Vector2){ extent * 2.0f, 2.0f }, roadColor);
    }
    for (int row = 0; row * 20.0f <= extent * 2; row++) {
        float xc = -extent + row * 20.0f + 10.0f;
        if (xc > extent) break;
        DrawPlane((Vector3){ xc, 0.01f, 0.0f }, (Vector2){ 2.0f, extent * 2.0f }, roadColor);
    }
}

void Render3DWorld(const Camera3D& firstPersonCamera, const PlayerVitalMetrics& vitals) {
    ClearBackground(WeatherModulate(sceneBackground));

    // --- REAL-TIME SKYBOX ROTATION (frame-rate independent, around Y-axis) ---
    if (skyboxLoaded) {
        float rotSpeed = SKYBOX_ROTATION_SPEED;
        if (currentWeather >= 0 && currentWeather < WEATHER_COUNT) rotSpeed = WEATHER_PRESETS[currentWeather].rotSpeed;
        skyRotationAngle += GetFrameTime() * rotSpeed;
        if (skyRotationAngle >= 360.0f) skyRotationAngle -= 360.0f;
    }

    ApplyWeatherToWorldShaders();

    BeginMode3D(firstPersonCamera);
        // --- SKYBOX RENDER PASS: centered on camera, locked to background ---
        if (skyboxLoaded) {
            rlDisableDepthMask();
            rlDisableDepthTest();
            rlDisableBackfaceCulling();
            DrawModelEx(skyboxModel, firstPersonCamera.position, (Vector3){ 0.0f, 1.0f, 0.0f }, skyRotationAngle, (Vector3){ SKYBOX_SCALE, SKYBOX_SCALE, SKYBOX_SCALE }, WeatherModulate(skyTint));
            rlEnableBackfaceCulling();
            rlEnableDepthTest();
            rlEnableDepthMask();
        }
        DrawCulledGrid();

        DrawCube({ 0.0f, 1.0f, 0.0f }, 1.5f, 2.0f, 1.5f, BLACK);
        DrawCubeWires({ 0.0f, 1.0f, 0.0f }, 1.5f, 2.0f, 1.5f, LIME);

        for (const auto& tree : worldForestMatrix) {
            if (tree.treeType >= 0 && tree.treeType < 3 && treeModelsLoaded[tree.treeType]) {
                Vector3 drawPos = tree.position;
                drawPos.y = treeGroundOffsets[tree.treeType] * tree.scale;
                DrawModelEx(treeModels[tree.treeType], drawPos, (Vector3){ 0.0f, 1.0f, 0.0f }, tree.rotation, (Vector3){ tree.scale, tree.scale, tree.scale }, WeatherModulate(WHITE));
            }
            else {
                // Fallback trunk, correctly centred on the ground (no half-buried mesh).
                DrawCylinder((Vector3){ tree.position.x, tree.scaleHeight * 0.5f, tree.position.z }, 0.4f, 0.4f, tree.scaleHeight, 5, BROWN);
            }if (tree.linkedClueIndex != -1) {
                Color beaconColor = storyDB.GetArchives()[tree.linkedClueIndex].isDiscovered ? GRAY : LIME;
                DrawCube({ tree.position.x, tree.scaleHeight + 0.5f, tree.position.z }, 1.0f, 1.0f, 1.0f, beaconColor);
            }
        }

        // --- CITY BUILDINGS RENDER PASS (diverse models) ---
        for (const auto& building : worldBuildings) {
            if (building.modelIndex < 0 || building.modelIndex >= (int)buildingModels.size()) continue;
            if (building.modelIndex < (int)buildingModelsLoaded.size() && buildingModelsLoaded[building.modelIndex]) {                Vector3 drawPos = building.position;
                // Normalize building height: compute scale from base height so
                // buildings are properly proportioned and realistic rather than towering.
                float refHeight = 15.0f;
                float scaleFac = refHeight / building.scaleHeight;
                float yScale = scaleFac * 0.8f; // 20% reduction on Y component
                // Flush ground placement: lowest point (min.y) sits at Y = 0.0f
                BoundingBox bb = GetModelBoundingBox(buildingModels[building.modelIndex]);
                drawPos.y = -bb.min.y * yScale;
                Vector3 drawScale = { scaleFac, yScale, scaleFac };
                DrawModelEx(buildingModels[building.modelIndex], drawPos, (Vector3){ 0.0f, 1.0f, 0.0f }, building.rotation, drawScale, WeatherModulate(WHITE));
            }
        }

        // --- PEDESTRIAN RENDER PASS (varied character models) ---
        for (const auto& ped : worldPedestrians) {
            if (!ped.isAlive) continue;
            if (ped.modelIndex < 0 || ped.modelIndex >= (int)pedestrianModels.size()) continue;
            if (pedestrianModelsLoaded[ped.modelIndex]) {
                int index = ped.modelIndex;
                float scale = 1.8f / pedestrianBaseHeights[index];
                Vector3 drawPos = ped.position;
                drawPos.y += pedestrianGroundOffsets[index] * scale;
                DrawModelEx(pedestrianModels[index], drawPos, { 0, 1, 0 }, 0,
                            { scale, scale, scale }, WeatherModulate(WHITE));
            }
        }

        // --- VEHICLE RENDER PASS (street simulation) ---
        for (const auto& v : worldVehicles) {
            if (v.modelIndex < 0 || v.modelIndex >= (int)vehicleModels.size()) continue;
            if (v.modelIndex < (int)vehicleModelsLoaded.size() && vehicleModelsLoaded[v.modelIndex]) {
                Vector3 drawPos = v.position;
                int vIdx = v.modelIndex;
                float vGroundOff = (vIdx >= 0 && vIdx < (int)vehicleGroundOffsets.size()) ? vehicleGroundOffsets[vIdx] : 0.0f;
                float vScale = 1.0f;
                if (vIdx >= 0 && vIdx < (int)vehicleBaseHeights.size() && vehicleBaseHeights[vIdx] > 0.01f) {
                    vScale = 1.5f / vehicleBaseHeights[vIdx];
                }
                drawPos.y = vGroundOff * vScale;
                DrawModelEx(vehicleModels[v.modelIndex], drawPos, (Vector3){ 0.0f, 1.0f, 0.0f }, v.rotation, (Vector3){ vScale, vScale, vScale }, WeatherModulate(WHITE));
            }
        }

        // --- PROP RENDER PASS ---
        for (const auto& pr : worldProps) {
            if (pr.modelIndex < 0 || pr.modelIndex >= (int)propModels.size()) continue;
            if (pr.modelIndex < (int)propModelsLoaded.size() && propModelsLoaded[pr.modelIndex]) {
                Vector3 drawPos = pr.position;
                int pIdx = pr.modelIndex;
                float pOff = (pIdx >= 0 && pIdx < (int)propGroundOffsets.size()) ? propGroundOffsets[pIdx] : 0.0f;
                float pScale = pr.scale;
                drawPos.y = pOff * pScale;
                DrawModelEx(propModels[pr.modelIndex], drawPos, (Vector3){ 0.0f, 1.0f, 0.0f }, pr.rotation, (Vector3){ pScale, pScale, pScale }, WeatherModulate(WHITE));
            }
        }

        // Forest Data Cluster Icons: low-poly 3D-style glowing digital node cubes
        // These emit a soft lime-green pulse, isolated on dark background
        for (const auto& clue : storyDB.GetArchives()) {
            if (clue.isDiscovered) {
                // Pulse effect based on time
                float pulse = 0.5f + 0.5f * sinf(GetTime() * 3.0f);
                Color glowColor = (Color){ (unsigned char)(15 * pulse), (unsigned char)(255 * pulse), (unsigned char)(15 * pulse), 255 };
                // Low-poly cube at clue position with glowing outline
                Vector3 clusterPos = clue.worldPosition;
                DrawCube({ clusterPos.x, clusterPos.y + 1.0f, clusterPos.z }, 0.8f, 0.8f, 0.8f, glowColor);
                DrawCubeWires({ clusterPos.x, clusterPos.y + 1.0f, clusterPos.z }, 0.8f, 0.8f, 0.8f, (Color){ 0, 255, 0, 200 });
            }
        }
        if (simulationAnomalies.isChasing) {
            DrawCylinder(simulationAnomalies.position, 0.6f, 0.1f, 3.5f, 4, RED);
            DrawCubeWires(simulationAnomalies.position, 1.2f, 3.6f, 1.2f, { 68, 0, 0, 255 });
        }

        // --- FIRST-PERSON GUN VIEWMODEL ---
        // Transform matrix built from the camera basis so the pistol stays
        // locked to the bottom-right of the screen view. Depth testing stays
        // ON so the gun occludes/occluded correctly against the world.
        if (gunLoaded) {
            Vector3 camForward = Vector3Normalize(Vector3Subtract(firstPersonCamera.target, firstPersonCamera.position));
            Vector3 camRight = Vector3Normalize(Vector3CrossProduct(camForward, firstPersonCamera.up));
            Vector3 camUp = Vector3CrossProduct(camRight, camForward);
            Vector3 gunPos = Vector3Add(firstPersonCamera.position,
                Vector3Add(Vector3Add(Vector3Scale(camForward, 0.50f), Vector3Scale(camRight, 0.28f)), Vector3Scale(camUp, -0.22f)));

            Vector3 axisX, axisY, axisZ;
            if (gunLongestAxis == 0) {
                // Longest dimension is local X: map X onto camera forward.
                axisX = camForward;
                axisY = camUp;
                axisZ = camRight;
            }
            else {
                axisX = camRight;
                axisY = camUp;
                axisZ = Vector3Scale(camForward, -1.0f);
            }// Raylib Matrix is column-major: translation lives in column M[12]/M[13]/M[14]
            // (the 4th/8th/12th init slots with m12/m13/m14 naming).
            // Keep gunPos in the translation column to avoid projective-divide stretch.
            Matrix placement = {
                axisX.x * gunScale, axisY.x * gunScale, axisZ.x * gunScale, 0,
                axisX.y * gunScale, axisY.y * gunScale, axisZ.y * gunScale, 0,
                axisX.z * gunScale, axisY.z * gunScale, axisZ.z * gunScale, 0,
                gunPos.x, gunPos.y, gunPos.z, 1
            };
            // Column-major: translation in right column (indices 12,13,14).
            Matrix gunTransform = MatrixMultiply(gunModel.transform, placement);

            for (int i = 0; i < gunModel.meshCount; i++) {
                int matIdx = (gunModel.meshMaterial != NULL) ? gunModel.meshMaterial[i] : i;
                if (matIdx < 0 || matIdx >= gunModel.materialCount) matIdx = 0;
                DrawMesh(gunModel.meshes[i], gunModel.materials[matIdx], gunTransform);
            }
        }

        // 3D environmental particles (rain/snow) anchored relative to player camera
        RenderWeatherParticles(firstPersonCamera);
    EndMode3D();
}

void Draw2DHeadsUpDisplay(const PlayerVitalMetrics& vitals, int screenW, int screenH) {
    DrawRectangle(10, 10, 420, 75, { 0, 0, 0, 160 });
    DrawText("AETHER VECTOR TRACKER // ONLINE", 20, 20, 12, LIME);
    DrawText(storyDB.GetHUDMessage().c_str(), 20, 40, 11, WHITE);
    DrawText("TARGET PORT ENGINE LOCATOR: CENTRAL MAIN CONSOLE AT GRID 0,0", 20, 62, 10, GRAY);
    DrawText(("CLUES COLLECTED: " + std::to_string(cluesCollected)).c_str(), 20, 78, 10, LIME);
    if (clueMessageTimer > 0.0f && !detectiveClueMessage.empty()) {
        int tw = MeasureText(detectiveClueMessage.c_str(), 16);
        DrawRectangle(screenW / 2 - tw / 2 - 12, screenH - 120, tw + 24, 36, { 0, 0, 0, 180 });
        DrawText(detectiveClueMessage.c_str(), screenW / 2 - tw / 2, screenH - 112, 16, YELLOW);
    }
    if (dialogueActive && activePedestrianIndex >= 0 && activePedestrianIndex < (int)worldPedestrians.size()) {
        const auto& ped = worldPedestrians[activePedestrianIndex];
        int screenWidth = GetScreenWidth();
        int screenHeight = GetScreenHeight();
        int boxW = 850;
        int boxH = 180;
        int boxX = (int)((screenWidth - boxW) / 2.0f);
        int boxY = screenHeight - boxH - 40;
        DrawRectangle(boxX, boxY, boxW, boxH, Fade(BLACK, 0.85f));
        DrawRectangleLines(boxX, boxY, boxW, boxH, LIME);
        DrawText("INVESTIGATION DIALOGUE", boxX + 12, boxY + 10, 14, LIME);
        if (dialogueSelection == 0) {
            for (size_t i = 0; i < ped.dialogueOptions.size() && i < 4; i++) {
                DrawText(ped.dialogueOptions[i].question.c_str(), boxX + 12, boxY + 40 + (int)i * 32, 12, RAYWHITE);
            }
            DrawText("Press 1-4 to ask. SPACE to close.", boxX + 12, boxY + boxH - 24, 11, GRAY);
        } else {
            int idx = dialogueSelection - 1;
            if (idx >= 0 && idx < (int)ped.dialogueOptions.size()) {
                DrawText(ped.dialogueOptions[idx].question.c_str(), boxX + 12, boxY + 40, 12, YELLOW);
                DrawText(ped.dialogueOptions[idx].response.c_str(), boxX + 12, boxY + 72, 12, RAYWHITE);
            }
            DrawText("Press 1-4 for another question. SPACE to close.", boxX + 12, boxY + boxH - 24, 11, GRAY);
        }
    }

    {
        const char* wname = "CLEAR";
        switch (gWeather.state) {
            case WeatherState::CLEAR: wname = "CLEAR"; break;
            case WeatherState::RAIN:  wname = "RAIN"; break;
            case WeatherState::FOG:   wname = "FOG"; break;
            case WeatherState::SNOW:  wname = "SNOW"; break;
        }
        int boxW = 300;
        int boxH = 50;
        int boxX = screenW - boxW - 10;
        int boxY = 10;
        DrawRectangle(boxX, boxY, boxW, boxH, { 0, 0, 0, 160 });
        DrawRectangleLines(boxX, boxY, boxW, boxH, { 0, 255, 0, 120 });
        std::string line1 = std::string("WEATHER: ") + wname + "  [1-5]";
        DrawText(line1.c_str(), boxX + 10, boxY + 8, 12, LIME);
        DrawText("[F] cycle  auto-shift every 30s", boxX + 10, boxY + 28, 10, GRAY);
    }

    if (simulationAnomalies.triggerJumpscareEffect) {
        DrawRectangle(0, 0, screenW, screenH, { 180, 0, 0, 95 });
        int rngY = rand() % (screenH - 100);
        DrawRectangle(0, rngY, screenW, rand() % 60, BLACK);

        DrawRectangle(screenW / 2 - 250, screenH / 2 - 60, 500, 120, BLACK);
        DrawRectangleLines(screenW / 2 - 250, screenH / 2 - 60, 500, 120, RED);
        DrawText("!! THREAT EXCEPTION PROTOCOL CRITICAL !!", screenW / 2 - 210, screenH / 2 - 30, 18, RED);
        DrawText("UNAUTHORIZED SYSTEM MODULATION INTERRUPT SPEC DETECTED", screenW / 2 - 230, screenH / 2 + 10, 11, WHITE);
    }

    storyDB.DrawEmbeddedTerminal(screenW, screenH);
}

void DrawEndCredits(int screenW, int screenH) {
    ClearBackground(BLACK);
    static float scrollY = 0.0f;

    if (scrollY <= -1500.0f || scrollY == 0.0f) {
        scrollY = (float)screenH;
    }

    scrollY -= 1.1f;

    int creditFontSize = screenH / 32;
    int rowSpacing = creditFontSize * 1.8f;
    int centerX = screenW / 2;

    // SECTION 1: SYSTEM STATUS DEPLOYMENT
    DrawText("A E T H E R // CORE_DECRYPT_COMPLETE", centerX - (creditFontSize * 11), (int)scrollY, creditFontSize + 8, LIME);
    DrawText("ALL SEGMENTS PURGED FROM VOLATILE RAM VECTORS", centerX - (creditFontSize * 13), (int)scrollY + (rowSpacing * 1.5f), creditFontSize - 4, GRAY);

    // SECTION 2: THE CREW
    DrawText("--- DEVELOPMENT TEAM ---", centerX - (creditFontSize * 6), (int)scrollY + (rowSpacing * 4), creditFontSize, LIME);

    DrawText("LEAD ENGINE ARCHITECT", centerX - (creditFontSize * 6), (int)scrollY + (rowSpacing * 5.5f), creditFontSize - 2, GREEN);
    DrawText("General_Warwick", centerX - (creditFontSize * 1.5f), (int)scrollY + (rowSpacing * 6.5f), creditFontSize, WHITE);

    DrawText("NARRATIVE COMPILER & CORE LOGIC", centerX - (creditFontSize * 8.5f), (int)scrollY + (rowSpacing * 8.5f), creditFontSize - 2, GREEN);
    DrawText("PURE C++", centerX - (creditFontSize * 2.5f), (int)scrollY + (rowSpacing * 9.5f), creditFontSize, WHITE);

    DrawText("GRAPHICS SUB-SYSTEM PLATFORM", centerX - (creditFontSize * 8.5f), (int)scrollY + (rowSpacing * 11.5f), creditFontSize - 2, GREEN);
    DrawText("Raylib 6.0 (Open-Source Team)", centerX - (creditFontSize * 7.5f), (int)scrollY + (rowSpacing * 12.5f), creditFontSize, WHITE);

    // SECTION 3: TECH SPECS & SYSTEM COMPLIANCE
    DrawText("--- HARDWARE & COMPILATION ---", centerX - (creditFontSize * 8), (int)scrollY + (rowSpacing * 15), creditFontSize, LIME);

    DrawText("TARGET GRAPHICS HARDWARE", centerX - (creditFontSize * 7), (int)scrollY + (rowSpacing * 16.5f), creditFontSize - 2, GRAY);
    DrawText("NVIDIA GeForce RTX 4050 Laptop GPU", centerX - (creditFontSize * 9), (int)scrollY + (rowSpacing * 17.5f), creditFontSize, WHITE);

    DrawText("BUILD TOOLCHAIN PIPELINE", centerX - (creditFontSize * 6.5f), (int)scrollY + (rowSpacing * 19.5f), creditFontSize - 2, GRAY);
    DrawText("MinGW-w64 GCC 15.2.0 Win32 Shell", centerX - (creditFontSize * 8.5f), (int)scrollY + (rowSpacing * 20.5f), creditFontSize, WHITE);

    // SECTION 4: IN-GAME FORENSIC POST-MORTEM
    DrawText("--- TERMINAL STATUS LOGS ---", centerX - (creditFontSize * 7), (int)scrollY + (rowSpacing * 23.5f), creditFontSize, RED);

    DrawText("Anomaly threat footprint neutralized.", centerX - (creditFontSize * 12.5f), (int)scrollY + (rowSpacing * 25), creditFontSize - 2, WHITE);
    DrawText("Forest memory grids unmapped successfully.", centerX - (creditFontSize * 11), (int)scrollY + (rowSpacing * 26.2f), creditFontSize - 2, WHITE);
    DrawText("The signal has ceased. You survived the link execution.", centerX - (creditFontSize * 14), (int)scrollY + (rowSpacing * 27.4f), creditFontSize - 2, LIME);

    // SECTION 5: SIGN OFF
    DrawText("THANK YOU FOR TESTING THE ENGINE ENVIRONMENT", centerX - (creditFontSize * 12), (int)scrollY + (rowSpacing * 31), creditFontSize, GREEN);
    DrawText("AETHER_OS DISCONNECTED cleanly.", centerX - (creditFontSize * 8.5f), (int)scrollY + (rowSpacing * 33), creditFontSize - 4, GRAY);
}

void UnloadEngineAudio() {
    UnloadSound(bgDrone);
    UnloadSound(ghostWarning);
    if (abyssMusicLoaded) {
        UnloadMusicStream(abyssMusic);
        abyssMusicLoaded = false;
    }
    if (skyboxLoaded) {
        UnloadModel(skyboxModel);
        skyboxLoaded = false;
    }
    for (int i = 0; i < WEATHER_COUNT; i++) {
        if (skyboxTexLoaded[i]) {
            UnloadTexture(skyboxTextures[i]);
            skyboxTexLoaded[i] = false;
        }
    }
    for (int i = 0; i < 3; i++) {
        if (treeModelsLoaded[i]) {
            UnloadModel(treeModels[i]);
            treeModelsLoaded[i] = false;
        }
    }

    // Safe resource handling: unload all dynamically loaded building models
    for (size_t i = 0; i < buildingModels.size(); i++) {
        if (i < buildingModelsLoaded.size() && buildingModelsLoaded[i]) {
            UnloadModel(buildingModels[i]);
            buildingModelsLoaded[i] = false;
        }
    }
    buildingModels.clear();
    buildingModelsLoaded.clear();
    buildingBaseHeights.clear();
    buildingGroundOffsets.clear();
    buildingBaseWidths.clear();
    buildingBaseDepths.clear();
    worldBuildings.clear();

    for (size_t i = 0; i < pedestrianModels.size(); ++i) {
        if (pedestrianModelsLoaded[i]) UnloadModel(pedestrianModels[i]);
    }
    worldPedestrians.clear();
    dialogueActive = false;
    dialogueSelection = 0;
    activePedestrianIndex = -1;
    pedestrianDialogueMessage.clear();
    pedestrianModels.clear();
    pedestrianModelsLoaded.clear();
    pedestrianBaseHeights.clear();
    pedestrianGroundOffsets.clear();

    // Safe resource handling: unload all dynamically loaded vehicle models
    for (size_t i = 0; i < vehicleModels.size(); i++) {
        if (i < vehicleModelsLoaded.size() && vehicleModelsLoaded[i]) {
            UnloadModel(vehicleModels[i]);
            vehicleModelsLoaded[i] = false;
        }
    }
    vehicleModels.clear();
    vehicleModelsLoaded.clear();
    vehicleBaseHeights.clear();
    vehicleGroundOffsets.clear();
    worldVehicles.clear();

    // Safe resource handling: unload all dynamically loaded prop models
    for (size_t i = 0; i < propModels.size(); i++) {
        if (i < propModelsLoaded.size() && propModelsLoaded[i]) {
            UnloadModel(propModels[i]);
            propModelsLoaded[i] = false;
        }
    }
    propModels.clear();
    propModelsLoaded.clear();
    propGroundOffsets.clear();
    propBaseHeights.clear();
    worldProps.clear();

    if (gunLoaded) {
        UnloadModel(gunModel);
        gunLoaded = false;
    }
    storyDB.UnloadDatabaseAssets();
}