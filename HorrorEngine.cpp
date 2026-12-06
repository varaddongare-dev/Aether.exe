#include "HorrorEngine.hpp"
#include "raymath.h"
#include "rlgl.h"
#include <vector>
#include <string>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <algorithm>
#include <cstring>
#include <set>
#include "GameUI.hpp"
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
static Camera3D hudCamera{};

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

static const int TOTAL_PEDESTRIAN_MODEL_TYPES = 7;

static const char* VEHICLE_MODEL_PATHS[] = {
    "assets/models/CAR Model.glb",
    "assets/models/1994 Nissan 180MX.glb",
    "assets/models/2015 Dodge Challenger.glb",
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

static Sound effects[6]{};
static float footstepsClock=0, panicCooldown=0, huntCooldown=0, investigationTime=0, finalTime=0;
static int casualties=0;
static const char* acts[]={"I / The First Bark Carvings","II / Dead Frequencies","III / The Mirror in the Fog","IV / Last Light Before Dawn"};
static bool effectsActive=true;
static void SpatialEffect(int index,Vector3 source,Vector3 listener) {
    if(!effectsActive || !effects[index].frameCount) return;
    float distance=Vector3Distance(source,listener);
    if(distance>65) return;
    SetSoundVolume(effects[index],Clamp(1-distance/65,0,1));
    PlaySound(effects[index]);
}
void SetGameplayAudioActive(bool active) {
    effectsActive=active;
    if(!active) for(auto& sound:effects) if(sound.frameCount) StopSound(sound);
}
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
static const float WEATHER_AUTO_INTERVAL = 240.0f; // seconds before auto-shift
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
static float stamina=100, shotTimer=0, stunTimer=0, attackTimer=0;
static bool exhausted=false;
static int ammo=12, attackVictim=-2;
static bool attackHit=false;
static float reloadTimer=0;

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
    return 35.0f + static_cast<float>(rand() % 26);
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
        float scaleFac = building.scale;
        float yScale = scaleFac;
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

static void PrepareCityGraphics();

void Initialize3DViewport(Camera3D& firstPersonCamera) {
    DisableCursor();
    effectsActive=true; casualties=0; investigationTime=finalTime=0;
    footstepsClock=panicCooldown=huntCooldown=0;
    const char* primary[]={"scream_man.wav","scream_women.wav","killer_scream.wav","gunshot.wav","normal_footsteps.wav","running_footsteps.wav"};
    const char* fallback[]={"man_scream.wav","scream_women.wav","killer_scream.wav","gunshot_scifi.wav","footsteps_normal.wav","running_footsteps.wav"};
    for(int i=0;i<6;++i) {
        std::string path=std::string("assets/audio/")+primary[i];
        if(!FileExists(path.c_str())) path=std::string("assets/audio/")+fallback[i];
        effects[i]=LoadSound(path.c_str());
    }
    exhausted=false; currentWeather=WEATHER_NIGHT;
    stamina=100; ammo=12; shotTimer=stunTimer=attackTimer=reloadTimer=0; attackVictim=-2;
    cluesCollected = investigationProgress = 0;
    clueMessageTimer = 0;
    killerForcePlayerTarget = false;
    dialogueActive = false;

    firstPersonCamera.position = (Vector3){ 2.0f, 1.58f, 3.0f };
    firstPersonCamera.target = (Vector3){ 2.0f, 1.58f, 4.0f };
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

    // Articulated low-poly witnesses share immediate-mode geometry: no per-NPC model/animation allocations.
    pedestrianModels.clear();
    pedestrianModelsLoaded.assign(TOTAL_PEDESTRIAN_MODEL_TYPES,true);
    pedestrianBaseHeights.assign(TOTAL_PEDESTRIAN_MODEL_TYPES,1.8f);
    pedestrianGroundOffsets.assign(TOTAL_PEDESTRIAN_MODEL_TYPES,0.0f);
    worldPedestrians.clear();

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

        // Give each building its own lot between the twenty-metre street axes.
        for (int lot = 0; lot < TOTAL_BUILDINGS && !validBuildingTypes.empty(); ++lot) {
            int type = validBuildingTypes[lot % validBuildingTypes.size()];
            BoundingBox bb = GetModelBoundingBox(buildingModels[type]);
            float width = std::max(buildingBaseWidths[type], buildingBaseDepths[type]);
            float scale = std::min(12.0f / std::max(width, 0.01f), 22.0f / buildingBaseHeights[type]);
            float x = (lot % 5 - 2) * 20.0f + 10.0f - (bb.min.x + bb.max.x) * 0.5f * scale;
            float z = (lot / 5 - 2) * 20.0f - 10.0f - (bb.min.z + bb.max.z) * 0.5f * scale;
            worldBuildings.push_back({ { x, -bb.min.y * scale, z }, scale, type, 0 });
        }
        if (worldBuildings.empty()) {
            TraceLog(LOG_WARNING, "[SPAWN] No valid building models loaded; world will render without building meshes.");
        } else {            TraceLog(LOG_INFO, "[SPAWN] Placed %d buildings on orderly grid (spacing %.1f)", (int)worldBuildings.size(), 20.0f);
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

        // Light the central avenue at pedestrian scale, including the first crossing.
        for (int index : roadsideProps) {
            if (std::string(PROP_RESOURCES[index].path) != "assets/models/Street Light.glb") continue;
            for (int z = -26; z <= 34; z += 20) {
                float x = (z == -6 || z == 34) ? -3.9f : 3.9f;
                worldProps.push_back({ {x, 0, (float)z}, index, x > 0 ? 90.0f : 270.0f,
                                       PROP_RESOURCES[index].roadsideHeight / propBaseHeights[index] });
            }
        }

        // Place remaining fixtures at intersection corners.
        size_t fixture = 0;
        for (float z = -MAP_BOUNDS + 10; z < MAP_BOUNDS && !roadsideProps.empty(); z += 40) {
            for (float x = -MAP_BOUNDS + 10; x < MAP_BOUNDS; x += 40) {
                Vector3 corner = { x + 4.0f, 0, z + 4.0f };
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
            if (CollidesWithBuildingsAABB({px, 0, pz}, 0.5f)) continue;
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
                { "[3] Have you heard any rumors about this killer, Aether?", "Aether is taking revenge on everyone tied to the old case. He will kill anyone who uncovers his deeds." },
                { "[4] Is the police department sending patrols out tonight?", "Recover the three pieces of evidence. Their numbers unlock his trap at the central console. Stop him there." }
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
            gunScale = (longest > 0.01f) ? (0.32f / longest) : 0.05f;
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
            if (fabsf(remainderf(tx, 20.0f)) < 4.5f || fabsf(remainderf(tz, 20.0f)) < 4.5f) continue;
            if (CollidesWithBuildingsAABB({ tx, 0, tz }, 1.0f)) continue;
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
    PrepareCityGraphics();
}

void UpdateWeatherSystem(float dt, Vector3 cameraPos);

void ExecuteGameplayFrame(Camera3D& firstPersonCamera, PlayerVitalMetrics& vitals, const GameConfig& config) {
    hudCamera = firstPersonCamera;
    // Abyss ambient stream update (gameplay only)
    if (abyssMusicLoaded) {
        UpdateMusicStream(abyssMusic);
    }

    // If the hacking terminal overlay is open, freeze movement entirely
    if (storyDB.isHackingActive) {
        SetGameplayAudioActive(false);
        storyDB.UpdateEmbeddedTerminal(vitals.gameWon);
        if (!storyDB.isHackingActive) DisableCursor();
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
            if (IsKeyPressed(KEY_BACKSPACE)) dialogueSelection = 0;
            if (IsKeyPressed(KEY_SPACE)) {
                dialogueActive = false;
                activePedestrianIndex = -1;
                dialogueSelection = 0;
                pedestrianDialogueMessage.clear();
            }
        }
    }
    if (dialogueActive) {
        SetGameplayAudioActive(false);
        if(dialogueSelection>0) storyDB.testimony[storyDB.phase-1]=true;
        worldPedestrians[activePedestrianIndex].gaitTime += std::min(GetFrameTime(),0.05f);
        // freeze movement while dialogue open
        return;
    }

    // --- UNIFIED WEATHER TRIGGER/RESPONSE (affects whole 3D world in real-time) ---
    {
        bool weatherChanged = false;
        int nextWeather = currentWeather;
#if DEV_BUILD
        if(IsKeyPressed(KEY_F)) {nextWeather=currentWeather==WEATHER_NIGHT ? WEATHER_DAY:WEATHER_NIGHT;weatherChanged=true;}
#endif
        weatherTimer += GetFrameTime();
        if (weatherTimer >= (currentWeather==WEATHER_NIGHT ? WEATHER_AUTO_INTERVAL : 90.0f)) { nextWeather = currentWeather==WEATHER_NIGHT ? WEATHER_DAY : WEATHER_NIGHT; weatherChanged = true; }
        if (weatherChanged) SetWeather(nextWeather); // updates global weather manager + sky immediately
        UpdateWeatherSystem(GetFrameTime(), firstPersonCamera.position);
    }

    // --- FIRST-PERSON CAMERA: smooth mouse-look (custom Euler) + frame-rate independent WASD movement ---
    // State isolation: this function is only invoked during STATE_GAMEPLAY from main.cpp.
    SetGameplayAudioActive(true);
    const float dt = std::min(GetFrameTime(),0.05f);
    investigationTime+=dt; panicCooldown=std::max(0.0f,panicCooldown-dt); huntCooldown=std::max(0.0f,huntCooldown-dt);
    int unlocked=std::min(4,1+cluesCollected);
    int pressure=1+(investigationTime>120 || casualties>=2)+(investigationTime>240 || casualties>=5)+(investigationTime>360 || casualties>=9);
    int phase=std::max(storyDB.phase,std::max(unlocked,pressure));
    if(phase!=storyDB.phase) {
        storyDB.phase=phase;
        if(phase==4) SetWeather(WEATHER_NIGHT);
        const char* reports[]={"The arrows repeat. He hunts every third tree.","Two notches mean danger. Trust odd marks; the precinct radio is dead.","Some say east, others west. The mirrored arrows lie: follow the inward notch.","The inward marks meet at the north crossing. Decode the route and intercept before dawn."};
        for(auto& person:worldPedestrians) for(auto& option:person.dialogueOptions) option.response=reports[phase-1];
    }
    if(storyDB.phase>=3) gWeather.targetFogDensity=storyDB.phase==4 ? 0.075f:0.05f;
    if(abyssMusicLoaded) SetMusicVolume(abyssMusic,0.2f+storyDB.phase*0.17f);
    if(storyDB.phase==4) {
        finalTime+=dt;
        if(finalTime>=180 && !vitals.gameWon) vitals.sanity=0;
        if(storyDB.routeDecoded && simulationAnomalies.isChasing && Vector3Distance(firstPersonCamera.position,{0,1.58f,100})<4 && Vector3Distance(simulationAnomalies.position,{0,0,100})<4 && IsKeyPressed(KEY_E)) vitals.gameWon=true;
    }
    const float mouseSensitivity = 0.0035f;
    bool moving=IsKeyDown(KEY_W)||IsKeyDown(KEY_A)||IsKeyDown(KEY_S)||IsKeyDown(KEY_D);
    if(stamina<=1) exhausted=true;
    if(stamina>=25) exhausted=false;
    bool sprint=!exhausted && moving && (IsKeyDown(KEY_LEFT_SHIFT)||IsKeyDown(KEY_RIGHT_SHIFT)) && stamina>1;
    stamina=Clamp(stamina+(sprint ? -22.0f:14.0f)*dt,0,100);
    const float moveSpeed = sprint ? 7.2f : 3.4f; // units per second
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

    nextPos.y = 1.58f; // eye-level height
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



    footstepsClock-=dt;
    if(Vector3LengthSqr(moveDelta)>0.00001f && footstepsClock<=0) {
        int step=sprint ? 5:4;
        if(effects[step].frameCount && !IsSoundPlaying(effects[step])) {SetSoundVolume(effects[step],0.5f);PlaySound(effects[step]);}
        footstepsClock=sprint ? 0.28f:0.48f;
    }
    if(!moving) {if(effects[4].frameCount) StopSound(effects[4]);if(effects[5].frameCount) StopSound(effects[5]);}
    if(effects[sprint ? 4:5].frameCount) StopSound(effects[sprint ? 4:5]);
    shotTimer=std::max(0.0f,shotTimer-dt);
    stunTimer=std::max(0.0f,stunTimer-dt);
    if(reloadTimer>0) {reloadTimer-=dt;if(reloadTimer<=0) ammo=12;}
    if(IsKeyPressed(KEY_R) && ammo<12 && reloadTimer<=0) reloadTimer=1.4f;
    if(IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && shotTimer<=0 && reloadTimer<=0 && ammo>0) {
        --ammo; shotTimer=0.25f; SpatialEffect(3,firstPersonCamera.position,firstPersonCamera.position);
        Ray shot={firstPersonCamera.position,Vector3Normalize(Vector3Subtract(firstPersonCamera.target,firstPersonCamera.position))};
        Vector3 p=simulationAnomalies.position;
        RayCollision hit=GetRayCollisionBox(shot,{{p.x-0.35f,p.y,p.z-0.35f},{p.x+0.35f,p.y+1.85f,p.z+0.35f}});
        bool blocked=false;
        for(const auto& box:buildingColliders) {auto wall=GetRayCollisionBox(shot,box);if(wall.hit && wall.distance<hit.distance) blocked=true;}
        if(simulationAnomalies.isChasing && hit.hit && !blocked) {stunTimer=2.5f;attackTimer=0;attackVictim=-2;}
    }
    if(currentWeather!=WEATHER_NIGHT) {
        simulationAnomalies.isChasing=false; attackTimer=0; attackVictim=-2;
        simulationAnomalies.spawnTimer=0;
    } else if(!simulationAnomalies.isChasing && !simulationAnomalies.triggerJumpscareEffect) {
        simulationAnomalies.spawnTimer+=dt;
        if(simulationAnomalies.spawnTimer>=8) {
            simulationAnomalies.isChasing=true;
            simulationAnomalies.position={-140,0,-140};
            PlaySound(ghostWarning);
        }
    }
    if(attackTimer>0) {
        attackTimer-=dt;
        if(!attackHit && attackTimer<0.48f) {
            attackHit=true;
            Vector3 target=attackVictim<0 ? firstPersonCamera.position:worldPedestrians[attackVictim].position;
            if(hypotf(target.x-simulationAnomalies.position.x,target.z-simulationAnomalies.position.z)<1.65f) {
                if(attackVictim<0) vitals.sanity=std::max(0.0f,vitals.sanity-35);
                else {++casualties; SpatialEffect(worldPedestrians[attackVictim].modelIndex%2,worldPedestrians[attackVictim].position,firstPersonCamera.position);worldPedestrians[attackVictim].isAlive=false;worldPedestrians[attackVictim].isWandering=false;}
            }
        }
    }

    // --- PEDESTRIAN AI TICK: smooth wandering with delta time and boundary wrapping ---
    // Basic wandering AI: randomly change direction over time, move smoothly per frame,
    // and redirect/wrap at bounds instead of instant position snapping.
    for (auto& ped : worldPedestrians) {
        if (!ped.isAlive) continue;
        if (!ped.isWandering) continue;
        if (ped.modelIndex < 0 || ped.modelIndex >= (int)pedestrianModelsLoaded.size() || !pedestrianModelsLoaded[ped.modelIndex]) continue;

        const float dt = std::min(GetFrameTime(), 0.05f);
        Vector3 away = Vector3Subtract(ped.position, simulationAnomalies.position);
        away.y = 0;
        bool wasFleeing=ped.fleeing;
        ped.fleeing = simulationAnomalies.isChasing && Vector3LengthSqr(away) < 22*22;
        if(ped.fleeing && !wasFleeing && panicCooldown<=0) {SpatialEffect(ped.modelIndex%2,ped.position,firstPersonCamera.position);panicCooldown=3;}
        if(!ped.fleeing && ped.activityTimer>0) {
            ped.activityTimer-=dt; ped.velocity={0,0,0}; ped.gaitTime+=dt; continue;
        }
        if(!ped.fleeing && ped.activity>0 && Vector3DistanceSqr(ped.position,ped.wanderTarget)<0.7f) {
            ped.activityTimer=(float)GetRandomValue(8,20); ped.activity=0; ped.velocity={0,0,0}; continue;
        }
        ped.wanderTimer -= dt;
        if (ped.fleeing) ped.wanderTarget = Vector3Add(ped.position, Vector3Scale(Vector3Normalize(away), 15));
        else if (ped.wanderTimer <= 0 || Vector3DistanceSqr(ped.position, ped.wanderTarget) < 1) {
            ped.wanderTarget = {Clamp(ped.position.x + GetRandomValue(-18,18), -145,145), 0,
                                Clamp(ped.position.z + GetRandomValue(-18,18), -145,145)};
            if(!buildingColliders.empty()) {
                const auto& shop=buildingColliders[GetRandomValue(0,(int)buildingColliders.size()-1)];
                Vector3 entrance={(shop.min.x+shop.max.x)*0.5f,0,shop.max.z+1.5f};
                if(!CollidesWithBuildingsAABB(entrance,0.5f)) {ped.wanderTarget=entrance;ped.activity=1;}
            }
            ped.wanderTimer = 35;
        }
        Vector3 direction = Vector3Normalize(Vector3Subtract(ped.wanderTarget, ped.position));
        ped.stamina=Clamp(ped.stamina+(ped.fleeing ? -16.0f:12.0f)*dt,0,100);
        float speed = ped.fleeing ? (ped.stamina>0 ? 5.3f:2.2f) : ped.speed;
        Vector3 old = ped.position;
        Vector3 next = Vector3Add(old, Vector3Scale(direction, speed*dt));
        next.x = Clamp(next.x, -148,148); next.z = Clamp(next.z,-148,148);
        if (!CollidesWithBuildingsAABB(next, 0.4f)) ped.position = next;
        else {
            Vector3 slide = {next.x, 0, old.z};
            if (!CollidesWithBuildingsAABB(slide,0.4f)) ped.position = slide;
            else { slide = {old.x,0,next.z}; if (!CollidesWithBuildingsAABB(slide,0.4f)) ped.position = slide; }
            ped.wanderTimer = 0;
        }
        ped.velocity = dt > 0 ? Vector3Scale(Vector3Subtract(ped.position, old), 1/dt) : Vector3Zero();
        float moving = Vector3Length(ped.velocity);
        if (moving > 0.05f) {
            float desired = atan2f(ped.velocity.x, ped.velocity.z);
            ped.heading += atan2f(sinf(desired-ped.heading), cosf(desired-ped.heading))*std::min(1.0f,dt*10);
        }
        ped.gaitTime += dt * (moving > 0.05f ? moving/(ped.fleeing ? 4.2f : 1.4f) : 1.0f);

        // Check player proximity to trigger tension
        float dxToPlayer = firstPersonCamera.position.x - ped.position.x;
        float dzToPlayer = firstPersonCamera.position.z - ped.position.z;
        float distToPlayer = sqrtf(dxToPlayer * dxToPlayer + dzToPlayer * dzToPlayer);
        if (distToPlayer < 15.0f) {
            // Keep witnesses moving until the player explicitly starts an interview.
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

    if (simulationAnomalies.isChasing && stunTimer<=0 && attackTimer<=0) {
        if(huntCooldown<=0 && Vector3Distance(simulationAnomalies.position,firstPersonCamera.position)<45) {SpatialEffect(2,simulationAnomalies.position,firstPersonCamera.position);huntCooldown=15;}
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
                if(storyDB.phase>=3) {
                    int neighbors=0; for(const auto& other:worldPedestrians) if(other.isAlive && Vector3DistanceSqr(other.position,worldPedestrians[i].position)<100) ++neighbors;
                    d+=neighbors*8;
                }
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

        if(storyDB.routeDecoded) {tx=0;tz=100;}
        float dx = tx - simulationAnomalies.position.x;
        float dz = tz - simulationAnomalies.position.z;
        float dist = sqrtf(dx * dx + dz * dz);
        if (dist > 1.0f) {
            float speed = (targetPlayer ? 4.8f : (4.0f+storyDB.phase*0.22f)) * std::min(GetFrameTime(), 0.05f);
            Vector3 next=simulationAnomalies.position;
            next.x+=(dx/dist)*speed;
            if(!CollidesWithBuildingsAABB(next,0.35f)) simulationAnomalies.position=next;
            next=simulationAnomalies.position; next.z+=(dz/dist)*speed;
            if(!CollidesWithBuildingsAABB(next,0.35f)) simulationAnomalies.position=next;
        } else if(!storyDB.routeDecoded) {
            attackTimer=0.95f; attackHit=false; attackVictim=targetPlayer ? -1:targetPed;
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

// Mesh order in the supplied Road Bits kit: corner, curve, junction, straight, crossing, T.
static Model roadKit{};
static Shader cityShader{};
struct RoadTile { int mesh; Matrix placement; Vector3 center; };
static std::vector<RoadTile> roadTiles;

static void PrepareCityGraphics() {
    roadKit = LoadModel("assets/models/Road Bits.glb");
    if (roadKit.meshCount == 6) {
        for (int i = 0; i < roadKit.materialCount; ++i)
            roadKit.materials[i].maps[MATERIAL_MAP_DIFFUSE].color = {128, 136, 148, 255};
        auto tile = [](int mesh, float x, float z, float width, float length, bool horizontal) {
            BoundingBox bb = GetMeshBoundingBox(roadKit.meshes[mesh]);
            Matrix transform = MatrixTranslate(-(bb.min.x + bb.max.x)*0.5f, -bb.min.y, -(bb.min.z + bb.max.z)*0.5f);
            transform = MatrixMultiply(transform, MatrixScale(width/(bb.max.x-bb.min.x), 0.13f/(bb.max.y-bb.min.y), length/(bb.max.z-bb.min.z)));
            if (horizontal) transform = MatrixMultiply(transform, MatrixRotateY(PI*0.5f));
            roadTiles.push_back({mesh, MatrixMultiply(transform, MatrixTranslate(x, -0.10f, z)), {x, 0, z}});
        };
        for (int z = -140; z <= 140; z += 20) {
            for (int x = -140; x <= 140; x += 20) {
                tile(2, x, z, 7, 7, false);
                int mesh = ((x + z) % 60 == 0) ? 4 : 3;
                if (x < 140) tile(mesh, x + 10, z, 7, 13, true);
                if (z < 140) tile(mesh, x, z + 10, 7, 13, false);
            }
            tile(3, -146.75f, z, 7, 6.5f, true);
            tile(3, 146.75f, z, 7, 6.5f, true);
            tile(3, z, -146.75f, 7, 6.5f, false);
            tile(3, z, 146.75f, 7, 6.5f, false);
        }
    }

    cityShader = LoadShader("city.vert", "city.frag");
    if (!cityShader.id || cityShader.id == rlGetShaderIdDefault()) return;
    auto lightModel = [](Model& model) {
        for (int m = 0; m < model.materialCount; ++m) model.materials[m].shader = cityShader;
    };
    lightModel(roadKit);
    for (auto& model : buildingModels) lightModel(model);
    for (auto& model : pedestrianModels) lightModel(model);
    for (auto& model : vehicleModels) lightModel(model);
    for (auto& model : propModels) lightModel(model);
    for (int i = 0; i < 3; ++i) if (treeModelsLoaded[i]) lightModel(treeModels[i]);

    Vector3 lamps[16];
    int count = 0;
    for (const auto& prop : worldProps) {
        if (std::string(PROP_RESOURCES[prop.modelIndex].path) == "assets/models/Street Light.glb" && count < 16)
            lamps[count++] = Vector3Add(prop.position, {0, 4.6f, 0});
    }
    SetShaderValue(cityShader, GetShaderLocation(cityShader, "lampCount"), &count, SHADER_UNIFORM_INT);
    if (count) SetShaderValueV(cityShader, GetShaderLocation(cityShader, "lamps[0]"), lamps, SHADER_UNIFORM_VEC3, count);
}

static void DrawCityStreets(Vector3 eye) {
    DrawPlane({0, -0.12f, 0}, {MAP_BOUNDS*2, MAP_BOUNDS*2}, WeatherModulate({85, 91, 89, 255}));
    if (roadTiles.empty()) {
        for (int lane = -140; lane <= 140; lane += 20) {
            DrawPlane({(float)lane, -0.05f, 0}, {7, MAP_BOUNDS*2}, DARKGRAY);
            DrawPlane({0, -0.04f, (float)lane}, {MAP_BOUNDS*2, 7}, DARKGRAY);
        }
    }
    for (const auto& tile : roadTiles) {
        if (Vector3DistanceSqr(eye, tile.center) > 120*120) continue;
        DrawMesh(roadKit.meshes[tile.mesh], roadKit.materials[roadKit.meshMaterial[tile.mesh]], tile.placement);
    }
}

// Limb poses are evaluated from distance travelled, using fixed geometry and no heap allocations.
static void DrawArticulatedCharacter(Vector3 position,float heading,float time,bool moving,bool running,int style,bool killer) {
    static const Color coats[]={{57,78,103,255},{133,91,65,255},{95,110,87,255},{56,106,119,255},{105,64,84,255},{48,56,71,255},{148,124,81,255}};
    static const Color skin[]={{193,143,110,255},{126,88,65,255},{222,176,140,255}};
    Color cloth=killer ? Color{32,29,38,255} : coats[style%7];
    Color face=killer ? Color{181,174,161,255} : skin[style%3];
    Color pants={29,36,47,255}, shoes={16,21,27,255};
    float phase=time*(running ? 11.0f : 7.0f);
    float swing=moving ? sinf(phase)*(running ? 0.62f : 0.34f) : 0;
    float bob=moving ? fabsf(sinf(phase))*0.045f : sinf(time*2)*0.009f;
    rlPushMatrix();
    rlTranslatef(position.x,position.y,position.z); rlRotatef(heading*RAD2DEG,0,1,0);
    rlScalef(0.94f,killer ? 0.98f : 0.90f,0.94f);
    auto limb=[](Vector3 a,Vector3 b,float radius,Color color) { DrawCylinderEx(a,b,radius,radius*0.85f,6,color); };
    for(int side=-1;side<=1;side+=2) {
        float stride=swing*side, lift=moving ? std::max(0.0f,sinf(phase+(side<0 ? PI:0)))*(running ? 0.27f:0.12f) : 0;
        Vector3 hip={side*0.115f,0.89f+bob,0};
        Vector3 foot={side*0.115f,0.10f+lift,stride};
        Vector3 knee={side*0.12f,0.49f+bob+lift*0.35f,stride*0.5f+0.12f};
        limb(hip,knee,0.095f,pants); limb(knee,foot,0.078f,pants);
        DrawCube({foot.x,foot.y-0.03f,foot.z+0.06f},0.16f,0.13f,0.29f,shoes);
        Vector3 shoulder={side*0.25f,1.43f+bob,0};
        Vector3 elbow={side*0.29f,1.13f+bob,-stride*0.52f};
        Vector3 hand={side*0.28f,(running ? 1.20f:0.91f)+bob,-stride*0.95f+(running ? 0.2f:0)};
        if(killer && side==1) {
            float thrust=attackTimer>0 ? sinf((1-attackTimer/0.95f)*PI):0;
            elbow={0.29f,1.25f+bob,0.12f}; hand={0.25f,1.25f+bob,0.25f+thrust*0.75f};
            DrawCylinderEx(hand,{hand.x,hand.y,hand.z+0.32f},0.025f,0,4,{190,199,207,255});
        }
        limb(shoulder,elbow,0.076f,cloth); limb(elbow,hand,0.064f,cloth);
        DrawSphereEx(hand,0.065f,4,6,face);
    }
    DrawCube({0,1.18f+bob,0},0.43f,0.59f,0.25f,cloth);
    DrawCube({0,0.9f+bob,0},0.33f,0.19f,0.25f,pants);
    limb({0,1.46f+bob,0},{0,1.57f+bob,0},0.065f,face);
    DrawCube({0,1.66f+bob,0},0.25f,0.30f,0.25f,face);
    DrawCube({0,1.79f+bob,-0.015f},0.27f,0.10f,0.27f,killer ? shoes : Color{46,34,29,255});
    DrawCube({-0.055f,1.68f+bob,0.13f},0.035f,0.025f,0.015f,killer ? RED : shoes);
    DrawCube({0.055f,1.68f+bob,0.13f},0.035f,0.025f,0.015f,killer ? RED : shoes);
    if(killer) {
        DrawCube({0,1.10f+bob,-0.06f},0.49f,0.85f,0.28f,{24,24,31,255});
        DrawCube({0,1.67f+bob,0.145f},0.23f,0.28f,0.04f,{206,201,181,255});
        DrawCube({0,1.69f+bob,0.17f},0.20f,0.045f,0.012f,{29,19,23,255});
        DrawCube({0.04f,1.59f+bob,0.17f},0.018f,0.10f,0.012f,{100,30,34,255});
    }
    // Coat seam and badge distinguish witnesses from the dark-clothed killer.
    DrawCube({0,1.22f+bob,0.13f},0.018f,0.44f,0.012f,{168,171,164,255});
    rlPopMatrix();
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

    if (cityShader.id && cityShader.id != rlGetShaderIdDefault()) {
        Vector3 haze = {0.09f + sceneBackground.r / 400.0f, 0.13f + sceneBackground.g / 400.0f, 0.19f + sceneBackground.b / 400.0f};
        SetShaderValue(cityShader, GetShaderLocation(cityShader, "eye"), &firstPersonCamera.position, SHADER_UNIFORM_VEC3);
        SetShaderValue(cityShader, GetShaderLocation(cityShader, "fogDensity"), &gWeather.fogDensity, SHADER_UNIFORM_FLOAT);
        SetShaderValue(cityShader, GetShaderLocation(cityShader, "rainIntensity"), &gWeather.rainIntensity, SHADER_UNIFORM_FLOAT);
        SetShaderValue(cityShader, GetShaderLocation(cityShader, "haze"), &haze, SHADER_UNIFORM_VEC3);
    }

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
        DrawCityStreets(firstPersonCamera.position);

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
            if (buildingModelsLoaded[building.modelIndex]) {
                DrawModel(buildingModels[building.modelIndex], building.position, building.scale, WeatherModulate(WHITE));
            }
        }

        for(size_t i=0;i<buildingColliders.size();++i) {
            const auto& b=buildingColliders[i];
            Vector3 stall={(b.min.x+b.max.x)*0.5f,0.45f,b.max.z+0.65f};
            if(Vector3DistanceSqr(stall,firstPersonCamera.position)>80*80) continue;
            DrawCube(stall,2.4f,0.9f,0.6f,{84,64,45,255});
            DrawCube({stall.x,2.05f,stall.z},2.8f,0.12f,1.4f,{45,103,93,255});
            for(int j=-1;j<=1;++j) DrawCube({stall.x+j*0.65f,1.0f,stall.z},0.42f,0.2f,0.38f,{155,(unsigned char)(90+j*20),48,255});
        }
        // Articulated walking/running witnesses; distant figures are culled.
        for (const auto& ped : worldPedestrians) {
            if (!ped.isAlive) { if(Vector3DistanceSqr(ped.position,firstPersonCamera.position)<60*60) DrawCube({ped.position.x,0.15f,ped.position.z},0.4f,0.3f,1.5f,{50,58,68,255}); continue; }
            if (Vector3DistanceSqr(ped.position,firstPersonCamera.position)>100*100) continue;
            bool speaking=dialogueActive && activePedestrianIndex>=0 && &ped==&worldPedestrians[activePedestrianIndex];
            DrawArticulatedCharacter(ped.position,ped.heading,ped.gaitTime,
                !speaking && Vector3LengthSqr(ped.velocity)>0.01f,ped.fleeing,ped.modelIndex,false);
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
            Vector3 target=killerTargetingPlayer || killerTargetPedestrian<0 ? firstPersonCamera.position : worldPedestrians[killerTargetPedestrian].position;
            float heading=atan2f(target.x-simulationAnomalies.position.x,target.z-simulationAnomalies.position.z);
            DrawArticulatedCharacter(simulationAnomalies.position,heading,(float)GetTime(),attackTimer<=0 && stunTimer<=0,true,0,true);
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
                Vector3Add(Vector3Add(Vector3Scale(camForward, 0.50f-shotTimer*0.35f), Vector3Scale(camRight, 0.28f)), Vector3Scale(camUp, -0.22f)));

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
                axisX.x * gunScale, axisY.x * gunScale, axisZ.x * gunScale, gunPos.x,
                axisX.y * gunScale, axisY.y * gunScale, axisZ.y * gunScale, gunPos.y,
                axisX.z * gunScale, axisY.z * gunScale, axisZ.z * gunScale, gunPos.z,
                0, 0, 0, 1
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

// Bounded 5 m navigation grid; recomputed at most twice per second.
static void DrawNavigation(const Camera3D& camera,int screenW,int screenH,float scale) {
    constexpr int side=61, count=side*side;
    static int parent[count], queue[count], route[count], routeCount=0;
    static float refresh=0;
    static int lastGoal=-2;
    Vector3 target={0,0,0}; float best=1e9f; int goal=-1;
    for (int i=0;i<(int)storyDB.GetArchives().size();++i) {
        const auto& c=storyDB.GetArchives()[i]; if(c.isDiscovered || i>=storyDB.phase) continue;
        float d=Vector3DistanceSqr(camera.position,c.worldPosition);
        if(d<best) {best=d; target=c.worldPosition; goal=i;}
    }
    if(storyDB.routeDecoded) target={0,0,100};
    auto cell=[](Vector3 p) {return (int)Clamp(roundf((p.z+150)/5),0,60)*side+(int)Clamp(roundf((p.x+150)/5),0,60);};
    auto point=[](int n) {return Vector3{(n%side)*5.0f-150,0,(n/side)*5.0f-150};};
    refresh-=GetFrameTime();
    if(refresh<=0 || goal!=lastGoal) {
        refresh=0.5f; lastGoal=goal; routeCount=0;
        std::fill(parent,parent+count,-1);
        int start=cell(camera.position), end=cell(target), head=0,tail=0;
        queue[tail++]=start; parent[start]=start;
        while(head<tail && parent[end]<0) {
            int cur=queue[head++];
            const int offsets[4]={-1,1,-side,side};
            for(int offset:offsets) {
                int n=cur+offset;
                if(n<0 || n>=count || (abs(offset)==1 && n/side!=cur/side) || parent[n]>=0) continue;
                Vector3 a=point(cur), b=point(n);
                bool blocked=false;
                for(int step=1;step<=5;++step) if(CollidesWithBuildingsAABB(Vector3Lerp(a,b,step/5.0f),0.5f)) {blocked=true;break;}
                if(blocked) continue;
                parent[n]=cur; queue[tail++]=n;
            }
        }
        if(parent[end]>=0) for(int n=end;;n=parent[n]) {route[routeCount++]=n;if(n==start)break;}
    }
    int w=(int)(230*scale), x=screenW-w-(int)(24*scale), y=(int)(24*scale);
    UIPanel({(float)x,(float)y,(float)w,270*scale});
    ReadableText(goal<0 ? "CENTRAL CONSOLE" : "NEAREST EVIDENCE",x+12,y+12,(int)(16*scale),{97,220,204,255});
    float mapSize=190*scale, left=x+20*scale, top=y+42*scale;
    auto map=[&](Vector3 p) {return Vector2{left+(p.x+150)/300*mapSize,top+(p.z+150)/300*mapSize};};
    for(int i=0;i<=6;++i) {
        float t=i*mapSize/6;
        DrawLineV({left+t,top},{left+t,top+mapSize},{34,49,61,255});
        DrawLineV({left,top+t},{left+mapSize,top+t},{34,49,61,255});
    }
    for(const auto& b:buildingColliders) {
        Vector2 a=map(b.min), z=map(b.max);
        DrawRectangleV(a,{z.x-a.x,z.y-a.y},{53,63,74,255});
    }
    for(int i=1;i<routeCount;++i) DrawLineEx(map(point(route[i-1])),map(point(route[i])),2,{97,220,204,200});
    DrawCircleV(map(target),4,{247,193,105,255});
    Vector2 player=map(camera.position); DrawCircleV(player,4,RAYWHITE);
    Vector3 forward=Vector3Normalize(Vector3Subtract(camera.target,camera.position));
    DrawLineEx(player,{player.x+forward.x*12,player.y+forward.z*12},2,RAYWHITE);
    ReadableText("N",x+w-22,y+35,(int)(12*scale),RAYWHITE);
    float direct=hypotf(target.x-camera.position.x,target.z-camera.position.z);
    ReadableText(TextFormat("%.0f m direct / %s",direct,routeCount>0 ? TextFormat("~%d m route",(routeCount-1)*5) : "route blocked"),x+10,y+(int)(237*scale),(int)(13*scale),RAYWHITE);
    ReadableText("GRID 50 m   /   1 unit = 1 m",x+10,y+(int)(254*scale),(int)(11*scale),GRAY);
}

void Draw2DHeadsUpDisplay(const PlayerVitalMetrics& vitals, int screenW, int screenH) {
    const Color accent = {97, 220, 204, 255};
    float scale = std::min(screenW/1280.0f, screenH/800.0f);
    scale = std::max(0.65f, scale);
    int margin = (int)(24*scale), panelW = std::min(screenW-2*margin, (int)(430*scale));
    UIPanel({(float)margin,(float)margin,(float)panelW,132*scale});
    ReadableText("AETHER / THE RECKONING", margin+16, margin+12, (int)(20*scale), accent);
    ReadableText(TextFormat("EVIDENCE  %d / 4     HEALTH  %d", cluesCollected, (int)std::max(0.0f,vitals.sanity)), margin+16, margin+(int)(42*scale), (int)(16*scale), RAYWHITE);
    UIWrap(storyDB.AllEvidenceSecured() ? "Return to the central console. Decode the trap and stop Aether." : "Expose his grudge. Follow bark markings and cross-check witness accounts.", margin+16, margin+66*scale, panelW-32, (int)(16*scale), 2, {185,198,210,255});
    DrawRectangle(margin+16, margin+(int)(112*scale), panelW-32, 3, {44,57,68,255});
    DrawRectangle(margin+16, margin+(int)(112*scale), (panelW-32)*cluesCollected/4, 3, accent);
    DrawNavigation(hudCamera, screenW, screenH, scale);
    ReadableText(acts[storyDB.phase-1],margin,195*scale,18,RAYWHITE);
    ReadableText(TextFormat("Casualties %d / %s",casualties,storyDB.phase==4 ? TextFormat("Dawn in %ds",(int)std::max(0.0f,180-finalTime)):"Interview witnesses to verify bark clues"),margin,220*scale,14,RAYWHITE);
    if(storyDB.routeDecoded) ReadableText("INTERCEPT: North crossing (0,100). E to catch Aether.",margin,245*scale,16,YELLOW);
    ReadableText(TextFormat("STAMINA %d   AMMO %d/12   %s",(int)stamina,ammo,reloadTimer>0 ? "RELOADING":"LMB Fire / R Reload"),margin,screenH-65,16,RAYWHITE);
    DrawCircle(screenW/2,screenH/2,2,shotTimer>0 ? YELLOW:WHITE);
    if(shotTimer>0.18f) DrawCircle(screenW*0.65f,screenH*0.68f,12,{255,203,82,180});
    ReadableText(currentWeather==WEATHER_NIGHT ? "NIGHT / Aether is hunting":"DAY / Aether is hidden",margin,165*scale,16,{230,185,110,255});
    if (!dialogueActive && !storyDB.isHackingActive) {
        const char* hint = "WASD  Move     SHIFT  Run     E  Interact     P  Pause";
        for(const auto& clue:storyDB.GetArchives()) if(!clue.isDiscovered && hypotf(clue.worldPosition.x-hudCamera.position.x,clue.worldPosition.z-hudCamera.position.z)<3) hint="E  Examine evidence";
        if(hypotf(hudCamera.position.x,hudCamera.position.z)<4) hint="E  Open central console";
        for (const auto& ped : worldPedestrians) if (ped.isAlive && Vector3DistanceSqr(ped.position, hudCamera.position) < 13) { hint = "E  Speak to witness"; break; }
        ReadableText(hint, margin, screenH-margin-18, (int)(16*scale), RAYWHITE);
        if (clueMessageTimer > 0) {
            UIPanel({screenW*0.2f,screenH-125*scale,screenW*0.6f,65*scale});
            UIWrap(detectiveClueMessage.c_str(),screenW*0.2f+16,screenH-112*scale,screenW*0.6f-32,(int)(17*scale),2,accent);
        }
    }
    if (dialogueActive && activePedestrianIndex >= 0 && activePedestrianIndex < (int)worldPedestrians.size()) {
        const auto& ped = worldPedestrians[activePedestrianIndex];
        int w = std::min(screenW-2*margin,(int)(940*scale));
        int h = (int)(350*scale), x = (screenW-w)/2, y = screenH-h-margin;
        DrawRectangle(0,0,screenW,screenH,{0,0,0,75});
        UIPanel({(float)x,(float)y,(float)w,(float)h});
        DrawRectangle(x,y,4,h,accent);
        ReadableText(TextFormat("WITNESS %02d",activePedestrianIndex+1),x+22,y+18,(int)(23*scale),RAYWHITE);
        ReadableText("FIELD INTERVIEW / INVESTIGATION PAUSED",x+22,y+(int)(50*scale),(int)(13*scale),accent);
        int body = y+(int)(82*scale);
        if (!dialogueSelection) {
            for (int i=0;i<(int)ped.dialogueOptions.size() && i<4;++i) {
                DrawRectangle(x+18,body+i*(int)(53*scale),w-36,(int)(46*scale),{28,41,53,255});
                UIWrap(ped.dialogueOptions[i].question.c_str(),x+30,body+i*53*scale+9*scale,w-60,(int)(18*scale),2,RAYWHITE);
            }
        } else {
            auto& option = ped.dialogueOptions[dialogueSelection-1];
            UIWrap(option.question.c_str(),x+24,body,w-48,(int)(19*scale),2,accent);
            UIWrap(option.response.c_str(),x+24,body+65*scale,w-48,(int)(22*scale),4,RAYWHITE);
        }
        ReadableText("1-4  Ask question     BACKSPACE  All questions     SPACE  Leave",x+24,y+h-(int)(30*scale),(int)(15*scale),{171,188,201,255});
    }

    if (simulationAnomalies.triggerJumpscareEffect) {
        DrawRectangle(0, 0, screenW, screenH, { 180, 0, 0, 95 });
        int rngY = rand() % (screenH - 100);
        DrawRectangle(0, rngY, screenW, rand() % 60, BLACK);

        DrawRectangle(screenW / 2 - 250, screenH / 2 - 60, 500, 120, BLACK);
        DrawRectangleLines(screenW / 2 - 250, screenH / 2 - 60, 500, 120, RED);
        ReadableText("!! THREAT EXCEPTION PROTOCOL CRITICAL !!", screenW / 2 - 210, screenH / 2 - 30, 18, RED);
        ReadableText("UNAUTHORIZED SYSTEM MODULATION INTERRUPT SPEC DETECTED", screenW / 2 - 230, screenH / 2 + 10, 11, WHITE);
    }

    storyDB.DrawEmbeddedTerminal(screenW, screenH);
}

void DrawEndCredits(int screenW, int screenH) {
    ClearBackground(BLACK);
    static float scrollY = 0.0f;

    if (scrollY <= -1500.0f || scrollY == 0.0f) {
        scrollY = (float)screenH;
    }

    scrollY -= 66.0f*std::min(GetFrameTime(),0.05f);

    int creditFontSize = screenH / 32;
    int rowSpacing = creditFontSize * 1.8f;
    int centerX = screenW / 2;

    // SECTION 1: SYSTEM STATUS DEPLOYMENT
    ReadableText("AETHER // CASE CLOSED", centerX - (creditFontSize * 11), (int)scrollY, creditFontSize + 8, LIME);
    ReadableText("His trap is disabled. His victims are no longer forgotten.", centerX - (creditFontSize * 13), (int)scrollY + (rowSpacing * 1.5f), creditFontSize - 4, GRAY);

    // SECTION 2: THE CREW
    ReadableText("--- DEVELOPMENT TEAM ---", centerX - (creditFontSize * 6), (int)scrollY + (rowSpacing * 4), creditFontSize, LIME);

    ReadableText("LEAD ENGINE ARCHITECT", centerX - (creditFontSize * 6), (int)scrollY + (rowSpacing * 5.5f), creditFontSize - 2, GREEN);
    ReadableText("General_Warwick", centerX - (creditFontSize * 1.5f), (int)scrollY + (rowSpacing * 6.5f), creditFontSize, WHITE);

    ReadableText("NARRATIVE COMPILER & CORE LOGIC", centerX - (creditFontSize * 8.5f), (int)scrollY + (rowSpacing * 8.5f), creditFontSize - 2, GREEN);
    ReadableText("PURE C++", centerX - (creditFontSize * 2.5f), (int)scrollY + (rowSpacing * 9.5f), creditFontSize, WHITE);

    ReadableText("GRAPHICS SUB-SYSTEM PLATFORM", centerX - (creditFontSize * 8.5f), (int)scrollY + (rowSpacing * 11.5f), creditFontSize - 2, GREEN);
    ReadableText("Raylib 6.0 (Open-Source Team)", centerX - (creditFontSize * 7.5f), (int)scrollY + (rowSpacing * 12.5f), creditFontSize, WHITE);

    // SECTION 3: TECH SPECS & SYSTEM COMPLIANCE
    ReadableText("--- HARDWARE & COMPILATION ---", centerX - (creditFontSize * 8), (int)scrollY + (rowSpacing * 15), creditFontSize, LIME);

    ReadableText("TARGET GRAPHICS HARDWARE", centerX - (creditFontSize * 7), (int)scrollY + (rowSpacing * 16.5f), creditFontSize - 2, GRAY);
    ReadableText("NVIDIA GeForce RTX 4050 Laptop GPU", centerX - (creditFontSize * 9), (int)scrollY + (rowSpacing * 17.5f), creditFontSize, WHITE);

    ReadableText("BUILD TOOLCHAIN PIPELINE", centerX - (creditFontSize * 6.5f), (int)scrollY + (rowSpacing * 19.5f), creditFontSize - 2, GRAY);
    ReadableText("MinGW-w64 GCC 15.2.0 Win32 Shell", centerX - (creditFontSize * 8.5f), (int)scrollY + (rowSpacing * 20.5f), creditFontSize, WHITE);

    // SECTION 4: IN-GAME FORENSIC POST-MORTEM
    ReadableText("--- TERMINAL STATUS LOGS ---", centerX - (creditFontSize * 7), (int)scrollY + (rowSpacing * 23.5f), creditFontSize, RED);

    ReadableText("Aether has been stopped.", centerX - (creditFontSize * 12.5f), (int)scrollY + (rowSpacing * 25), creditFontSize - 2, WHITE);
    ReadableText("The evidence exposes his grudge and his crimes.", centerX - (creditFontSize * 11), (int)scrollY + (rowSpacing * 26.2f), creditFontSize - 2, WHITE);
    ReadableText("You survived. The killings end tonight.", centerX - (creditFontSize * 14), (int)scrollY + (rowSpacing * 27.4f), creditFontSize - 2, LIME);

    // SECTION 5: SIGN OFF
    ReadableText("THANK YOU FOR TESTING THE ENGINE ENVIRONMENT", centerX - (creditFontSize * 12), (int)scrollY + (rowSpacing * 31), creditFontSize, GREEN);
    ReadableText("AETHER_OS DISCONNECTED cleanly.", centerX - (creditFontSize * 8.5f), (int)scrollY + (rowSpacing * 33), creditFontSize - 4, GRAY);
}

void UnloadEngineAudio() {
    SetGameplayAudioActive(false);
    for(auto& sound:effects) {if(sound.frameCount) UnloadSound(sound);sound={};}
    // Raylib models own meshes/material maps, but loaded textures need explicit release.
    std::set<unsigned int> textures;
    auto releaseTextures = [&](const Model& model) {
        for (int i=0;i<model.materialCount;++i) if(model.materials[i].maps)
            for(int m=0;m<12;++m) {
                Texture2D t=model.materials[i].maps[m].texture;
                if(t.id && t.id!=rlGetTextureIdDefault() && textures.insert(t.id).second) UnloadTexture(t);
            }
    };
    for(const auto& m:buildingModels) releaseTextures(m);
    for(const auto& m:pedestrianModels) releaseTextures(m);
    for(const auto& m:vehicleModels) releaseTextures(m);
    for(const auto& m:propModels) releaseTextures(m);
    for(int i=0;i<3;++i) if(treeModelsLoaded[i]) releaseTextures(treeModels[i]);
    if(gunLoaded) releaseTextures(gunModel);
    releaseTextures(roadKit);
    roadTiles.clear();
    if (roadKit.meshes || roadKit.materials) UnloadModel(roadKit);
    roadKit = {};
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
        if (pedestrianModels[i].meshes || pedestrianModels[i].materials) UnloadModel(pedestrianModels[i]);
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
    if (cityShader.id && cityShader.id != rlGetShaderIdDefault()) UnloadShader(cityShader);
    cityShader = {};
    storyDB.UnloadDatabaseAssets();
}
void PrepareValidationView(Camera3D& camera,int view) {
    if(worldPedestrians.empty()) return;
    auto& ped=worldPedestrians[0];
    ped.modelIndex=1; ped.position={2,0,9}; ped.heading=PI; ped.velocity={0,0,1.4f}; ped.gaitTime=(float)GetTime();
    camera.position={2,2,5}; camera.target={2,1,9}; hudCamera=camera;
    storyDB.isHackingActive=view==4;
    dialogueActive=view==1 || view==2;
    activePedestrianIndex=0; dialogueSelection=view==2 ? 3 : 0;
    if(view==3) {ped.fleeing=true; ped.velocity={0,0,4.2f};}
}
