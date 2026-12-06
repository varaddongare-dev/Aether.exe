#ifndef HORROR_ENGINE_HPP
#define HORROR_ENGINE_HPP

// Build mode flag: 1 = developer mode, 0 = strict demo build.
#ifndef DEV_BUILD
#define DEV_BUILD 1
#endif

#include "raylib.h"
#include <vector>
#include <string>
#include "SystemOS.hpp"
#include "MysteryDatabase.hpp"

struct GameAssets {
    const char* ambiencePath = "assets/audio/ambience.wav";
    const char* clickPath    = "assets/audio/click.wav";
    const char* extractPath  = "assets/audio/extract.wav";
    const char* glitchPath   = "assets/audio/glitch.wav";
    const char* menuSongPath = "assets/audio/Menu sound.wav";
    const char* skyboxPath        = "assets/textures/skybox-night.png";
    const char* skyboxDayPath     = "assets/textures/skybox-day.png";
    const char* skyboxMorningPath = "assets/textures/skybox-morning.png";
    const char* skyboxNightPath   = "assets/textures/skybox-night.png";
    const char* skyboxSpacePath   = "assets/textures/skybox-space.png";
    const char* skyboxAlienPath   = "assets/textures/skybox-alien.png";
    const char* treePinePath   = "assets/models/Pine Tree Model.glb";
    const char* treeAutumnPath = "assets/models/Pine Tree Autumn.glb";
    const char* treeOakPath    = "assets/models/Tree.glb";
    const char* gunPath         = "assets/models/Scifi Pistol.glb";
    const char* gunFallbackPath = "assets/models/gun.glb";
    const char* buildingPath1   = "assets/models/Building.glb";
    const char* buildingPath2   = "assets/models/Skyscraper.glb";
    const char* buildingPath3   = "assets/models/Apartment building.glb";
    const char* pedestrianPath1 = "assets/models/Business Man.glb";
    const char* pedestrianPath2 = "assets/models/Man.glb";
};


enum class WeatherState { CLEAR, RAIN, FOG, SNOW };

struct GlobalWeatherManager {
    WeatherState state = WeatherState::CLEAR;
    float fogDensity = 0.0f;
    float rainIntensity = 0.0f;
    float snowIntensity = 0.0f;
    float ambientStrength = 1.0f;
    Color ambientTint = {255, 255, 255, 255};
    float targetFogDensity = 0.0f;
    float targetRainIntensity = 0.0f;
    float targetSnowIntensity = 0.0f;
    float targetAmbientStrength = 1.0f;
    Color targetAmbientTint = {255, 255, 255, 255};
};

extern GlobalWeatherManager gWeather;

void CycleWeatherState();
void SetWeatherState(WeatherState state);
void UpdateWeatherSystem(float dt, Vector3 cameraPos);
void RenderWeatherParticles(const Camera3D& camera);

struct PlayerVitalMetrics {
    float sanity = 100.0f;
    float globalCorruption = 0.0f;
    bool gameWon = false;
};

struct ForestTree {
    Vector3 position;
    float scaleHeight;    // desired world height in metres
    int linkedClueIndex;
    bool clueDiscovered;  // whether this tree's clue has been collected
    int treeType;         // 0=Pine, 1=Autumn, 2=Oak
    float rotation;       // Y rotation in degrees
    float scale;          // uniform GLB scale to reach scaleHeight
};

struct StalkerEntity {
    Vector3 position;
    bool isChasing;
    float spawnTimer;
    float nextSpawnThreshold;
    bool triggerJumpscareEffect;
    float jumpscareIntensityTimer;
    Vector3 wanderTarget;    // AI wander target for patrol
    float wanderTimer;       // timer for wander pattern changes
    bool isPatrolling;       // whether entity is in patrol mode
};

struct BuildingEntity {
    Vector3 position;
    float scale;
    int modelIndex;   // which building model to draw
    float rotation;
};

struct DialogueOption {
    std::string question;
    std::string response;
};

struct Pedestrian {
    Vector3 position;
    Vector3 velocity;
    std::vector<DialogueOption> dialogueOptions; // 4-choice investigation menu
    bool isWandering;
    bool isAlive;
    float wanderTimer;
    Vector3 wanderTarget;
    float wanderInterval;
    float speed;
    int modelIndex;   // which pedestrian model to draw
    float gaitTime = 0.0f;
    float heading = 0.0f;
    bool fleeing = false;
    float stamina = 100;
    float activityTimer = 0;
    int activity = 0;
};
using PedestrianEntity = Pedestrian;

void Initialize3DViewport(Camera3D& firstPersonCamera);
void ExecuteGameplayFrame(Camera3D& firstPersonCamera, PlayerVitalMetrics& vitals, const GameConfig& config);
void Render3DWorld(const Camera3D& firstPersonCamera, const PlayerVitalMetrics& vitals);
void Draw2DHeadsUpDisplay(const PlayerVitalMetrics& vitals, int screenW, int screenH);
void DrawEndCredits(int screenW, int screenH);
extern GameAssets fileSystemPaths;
void UnloadEngineAudio();
void SetGameplayAudioActive(bool active);
void PrepareValidationView(Camera3D& camera, int view);

#endif // HORROR_ENGINE_HPP