#ifndef HORROR_ENGINE_HPP
#define HORROR_ENGINE_HPP

#include "raylib.h"
#include "SystemOS.hpp"
#include "MysteryDatabase.hpp"

struct GameAssets {
    const char* ambiencePath = "assets/ambience.wav";
    const char* clickPath    = "assets/click.wav";
    const char* extractPath  = "assets/extract.wav";
    const char* glitchPath   = "assets/glitch.wav";
};

struct PlayerVitalMetrics {
    float sanity = 100.0f;
    float globalCorruption = 0.0f;
    bool gameWon = false;
}; 

struct ForestTree {
    Vector3 position;
    float scaleHeight;
    int linkedClueIndex; 
}; 

struct StalkerEntity {
    Vector3 position;
    bool isChasing;
    float spawnTimer;        
    float nextSpawnThreshold; 
    bool triggerJumpscareEffect;
    float jumpscareIntensityTimer;
}; 

void Initialize3DViewport(Camera3D& firstPersonCamera);
void ExecuteGameplayFrame(Camera3D& firstPersonCamera, PlayerVitalMetrics& vitals, const GameConfig& config);
void Render3DWorld(const Camera3D& firstPersonCamera, const PlayerVitalMetrics& vitals);
void Draw2DHeadsUpDisplay(const PlayerVitalMetrics& vitals, int screenW, int screenH);
void DrawEndCredits(int screenW, int screenH);
void UnloadEngineAudio();

#endif // HORROR_ENGINE_HPP