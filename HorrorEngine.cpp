#include "HorrorEngine.hpp"
#include "raymath.h" // Added for explicit vector math helpers
#include <vector>
#include <cmath>
#include <cstdlib>

static GameAssets fileSystemPaths;
static Sound bgDrone;
static Sound ghostWarning;

static std::vector<ForestTree> worldForestMatrix;
static const int TOTAL_TREES = 450;
static const float MAP_BOUNDS = 150.0f; 

static StalkerEntity simulationAnomalies;
extern MysteryDatabase storyDB;

static float RandomizeSpawnThreshold() {
    return 300.0f + static_cast<float>(rand() % 1201);
}

void Initialize3DViewport(Camera3D& firstPersonCamera) {
    DisableCursor();

    firstPersonCamera.position = (Vector3){ 0.0f, 1.8f, 0.0f }; 
    firstPersonCamera.target   = (Vector3){ 0.0f, 1.8f, 1.0f };
    firstPersonCamera.up       = (Vector3){ 0.0f, 1.0f, 0.0f };
    firstPersonCamera.fovy     = 65.0f;
    firstPersonCamera.projection = CAMERA_PERSPECTIVE;

    storyDB.InitializeStoryData();

    bgDrone      = LoadSound(fileSystemPaths.ambiencePath);
    ghostWarning = LoadSound(fileSystemPaths.glitchPath);
    PlaySound(bgDrone);

    worldForestMatrix.clear();
    for (int i = 0; i < TOTAL_TREES; i++) {
        float tx = ((float)rand() / RAND_MAX) * (MAP_BOUNDS * 2) - MAP_BOUNDS;
        float tz = ((float)rand() / RAND_MAX) * (MAP_BOUNDS * 2) - MAP_BOUNDS;
        
        if (sqrt(tx*tx + tz*tz) < 8.0f) continue;

        float th = 6.0f + ((float)rand() / RAND_MAX) * 8.0f;
        worldForestMatrix.push_back({ (Vector3){ tx, 0.0f, tz }, th, -1 });
    }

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
}

void ExecuteGameplayFrame(Camera3D& firstPersonCamera, PlayerVitalMetrics& vitals, const GameConfig& config) {
    // If the hacking terminal overlay is open, freeze movement entirely
    if (storyDB.isHackingActive) {
        storyDB.UpdateEmbeddedTerminal(vitals.gameWon);
        return;
    }

    // --- CLEAN FIRST PERSON CAMERA LOOK UPDATE ---
    // Update camera orientation natively BEFORE manual position adjustments
    UpdateCamera(&firstPersonCamera, CAMERA_FIRST_PERSON);

    // --- FIXED MOVEMENT VECTORS ---
    // Calculate forward vector along the flat XZ ground plane so looking down doesn't break movement
    Vector3 forward = Vector3Subtract(firstPersonCamera.target, firstPersonCamera.position);
    forward.y = 0.0f; 
    forward = Vector3Normalize(forward);

    // Calculate proper right vector based on the ground forward vector
    Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, firstPersonCamera.up));
    float moveSpeed = 0.15f;

    // Apply clean vector transformations to both position AND target to maintain alignment
    if (IsKeyDown(KEY_W)) {
        firstPersonCamera.position = Vector3Add(firstPersonCamera.position, Vector3Scale(forward, moveSpeed));
        firstPersonCamera.target = Vector3Add(firstPersonCamera.target, Vector3Scale(forward, moveSpeed));
    }
    if (IsKeyDown(KEY_S)) {
        firstPersonCamera.position = Vector3Subtract(firstPersonCamera.position, Vector3Scale(forward, moveSpeed));
        firstPersonCamera.target = Vector3Subtract(firstPersonCamera.target, Vector3Scale(forward, moveSpeed));
    }
    if (IsKeyDown(KEY_A)) {
        firstPersonCamera.position = Vector3Subtract(firstPersonCamera.position, Vector3Scale(right, moveSpeed));
        firstPersonCamera.target = Vector3Subtract(firstPersonCamera.target, Vector3Scale(right, moveSpeed));
    }
    if (IsKeyDown(KEY_D)) {
        firstPersonCamera.position = Vector3Add(firstPersonCamera.position, Vector3Scale(right, moveSpeed));
        firstPersonCamera.target = Vector3Add(firstPersonCamera.target, Vector3Scale(right, moveSpeed));
    }

    // Clamp camera field within the massive wilderness border walls
    if (firstPersonCamera.position.x > MAP_BOUNDS) firstPersonCamera.position.x = MAP_BOUNDS;
    if (firstPersonCamera.position.x < -MAP_BOUNDS) firstPersonCamera.position.x = -MAP_BOUNDS;
    if (firstPersonCamera.position.z > MAP_BOUNDS) firstPersonCamera.position.z = MAP_BOUNDS;
    if (firstPersonCamera.position.z < -MAP_BOUNDS) firstPersonCamera.position.z = -MAP_BOUNDS;

    // Check tree clue distance sensors
    storyDB.EvaluateProximityScanner(firstPersonCamera.position);

    // --- ENEMY MATRIX LOGIC ---
    if (!simulationAnomalies.isChasing && !simulationAnomalies.triggerJumpscareEffect) {
        simulationAnomalies.spawnTimer += GetFrameTime();
        if (simulationAnomalies.spawnTimer >= simulationAnomalies.nextSpawnThreshold) {
            simulationAnomalies.isChasing = true;
            simulationAnomalies.position = (Vector3){ firstPersonCamera.position.x - 15.0f, 0.0f, firstPersonCamera.position.z - 15.0f };
            PlaySound(ghostWarning);
        }
    }

    if (simulationAnomalies.isChasing) {
        float dx = firstPersonCamera.position.x - simulationAnomalies.position.x;
        float dz = firstPersonCamera.position.z - simulationAnomalies.position.z;
        float distToPlayer = sqrt(dx*dx + dz*dz);

        if (distToPlayer > 1.0f) {
            simulationAnomalies.position.x += (dx / distToPlayer) * 0.08f;
            simulationAnomalies.position.z += (dz / distToPlayer) * 0.08f;
        } else {
            simulationAnomalies.isChasing = false;
            simulationAnomalies.triggerJumpscareEffect = true;
            simulationAnomalies.jumpscareIntensityTimer = 2.5f; 
            vitals.sanity -= 35.0f; 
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
        }
    }

    // Interactive Core Console Breach activation at center coordinate (0,0)
    if (sqrt(firstPersonCamera.position.x * firstPersonCamera.position.x + firstPersonCamera.position.z * firstPersonCamera.position.z) < 4.0f) {
        if (IsKeyPressed(KEY_E)) {
            storyDB.isHackingActive = true;
            EnableCursor();
        }
    }
}

void Render3DWorld(const Camera3D& firstPersonCamera, const PlayerVitalMetrics& vitals) {
    ClearBackground((Color){ 6, 10, 8, 255 });

    BeginMode3D(firstPersonCamera);
        DrawGrid(300, 2.0f);

        DrawCube((Vector3){ 0.0f, 1.0f, 0.0f }, 1.5f, 2.0f, 1.5f, BLACK);
        DrawCubeWires((Vector3){ 0.0f, 1.0f, 0.0f }, 1.5f, 2.0f, 1.5f, LIME); // Fixed: DrawCubeWires

        for (const auto& tree : worldForestMatrix) {
            DrawCylinder(tree.position, 0.4f, 0.4f, tree.scaleHeight, 5, BROWN);
            
            if (tree.linkedClueIndex != -1) {
                Color beaconColor = storyDB.GetArchives()[tree.linkedClueIndex].isDiscovered ? GRAY : LIME;
                DrawCube((Vector3){ tree.position.x, tree.scaleHeight + 0.5f, tree.position.z }, 1.0f, 1.0f, 1.0f, beaconColor); // Fixed: DrawCube
            }
        }

        if (simulationAnomalies.isChasing) {
            DrawCylinder(simulationAnomalies.position, 0.6f, 0.1f, 3.5f, 4, RED);
            DrawCubeWires(simulationAnomalies.position, 1.2f, 3.6f, 1.2f, (Color){ 68, 0, 0, 255 }); // Fixed: Native color struct
        }
    EndMode3D();
}

void Draw2DHeadsUpDisplay(const PlayerVitalMetrics& vitals, int screenW, int screenH) {
    DrawRectangle(10, 10, 420, 75, (Color){ 0, 0, 0, 160 });
    DrawText("AETHER VECTOR TRACKER // ONLINE", 20, 20, 12, LIME);
    DrawText(storyDB.GetHUDMessage().c_str(), 20, 40, 11, WHITE);
    DrawText("TARGET PORT ENGINE LOCATOR: CENTRAL MAIN CONSOLE STATION AT GRID 0,0", 20, 62, 10, GRAY);

    if (simulationAnomalies.triggerJumpscareEffect) {
        DrawRectangle(0, 0, screenW, screenH, (Color){ 180, 0, 0, 95 });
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
    
    // Adjusted bounds to handle a much longer text crawl safely
    if (scrollY <= -1500.0f || scrollY == 0.0f) { 
        scrollY = (float)screenH; 
    }
    
    scrollY -= 1.1f; // Smooth crawling speed

    int creditFontSize = screenH / 32; 
    int rowSpacing = creditFontSize * 1.8f;
    int centerX = screenW / 2;

    // --- SECTION 1: SYSTEM STATUS DEPLOYMENT ---
    DrawText("A E T H E R  //  CORE_DECRYPT_COMPLETE", centerX - (creditFontSize * 11), (int)scrollY, creditFontSize + 8, LIME);
    DrawText("ALL SEGMENTS PURGED FROM VOLATILE RAM VECTORS", centerX - (creditFontSize * 13), (int)scrollY + (rowSpacing * 1.5f), creditFontSize - 4, GRAY);
    
    // --- SECTION 2: THE CREW ---
    DrawText("--- DEVELOPMENT TEAM ---", centerX - (creditFontSize * 6), (int)scrollY + (rowSpacing * 4), creditFontSize, LIME);
    
    DrawText("LEAD ENGINE ARCHITECT", centerX - (creditFontSize * 6), (int)scrollY + (rowSpacing * 5.5f), creditFontSize - 2, GREEN);
    DrawText("General_Warwick", centerX - (creditFontSize * 1.5f), (int)scrollY + (rowSpacing * 6.5f), creditFontSize, WHITE);

    DrawText("NARRATIVE COMPILER & CORE LOGIC", centerX - (creditFontSize * 8.5f), (int)scrollY + (rowSpacing * 8.5f), creditFontSize - 2, GREEN);
    DrawText("PURE C++", centerX - (creditFontSize * 2.5f), (int)scrollY + (rowSpacing * 9.5f), creditFontSize, WHITE);

    DrawText("GRAPHICS SUB-SYSTEM PLATFORM", centerX - (creditFontSize * 8.5f), (int)scrollY + (rowSpacing * 11.5f), creditFontSize - 2, GREEN);
    DrawText("Raylib 6.0 (Open-Source Team)", centerX - (creditFontSize * 7.5f), (int)scrollY + (rowSpacing * 12.5f), creditFontSize, WHITE);

    // --- SECTION 3: TECH SPECS & SYSTEM COMPLIANCE ---
    DrawText("--- HARDWARE & COMPILATION ---", centerX - (creditFontSize * 8), (int)scrollY + (rowSpacing * 15), creditFontSize, LIME);
    
    DrawText("TARGET GRAPHICS HARDWARE", centerX - (creditFontSize * 7), (int)scrollY + (rowSpacing * 16.5f), creditFontSize - 2, GRAY);
    DrawText("NVIDIA GeForce RTX 4050 Laptop GPU", centerX - (creditFontSize * 9), (int)scrollY + (rowSpacing * 17.5f), creditFontSize, WHITE);

    DrawText("BUILD TOOLCHAIN PIPELINE", centerX - (creditFontSize * 6.5f), (int)scrollY + (rowSpacing * 19.5f), creditFontSize - 2, GRAY);
    DrawText("MinGW-w64 GCC 15.2.0 Win32 Shell", centerX - (creditFontSize * 8.5f), (int)scrollY + (rowSpacing * 20.5f), creditFontSize, WHITE);

    // --- SECTION 4: IN-GAME FORENSIC POST-MORTEM (NARRATIVE MORE TEXT) ---
    DrawText("--- TERMINAL STATUS LOGS ---", centerX - (creditFontSize * 7), (int)scrollY + (rowSpacing * 23.5f), creditFontSize, RED);
    
    DrawText("Anomaly threat footprint completely neutralized.", centerX - (creditFontSize * 12.5f), (int)scrollY + (rowSpacing * 25), creditFontSize - 2, WHITE);
    DrawText("Forest memory grids unmapped successfully.", centerX - (creditFontSize * 11), (int)scrollY + (rowSpacing * 26.2f), creditFontSize - 2, WHITE);
    DrawText("The signal has ceased. You survived the link execution.", centerX - (creditFontSize * 14), (int)scrollY + (rowSpacing * 27.4f), creditFontSize - 2, LIME);

    // --- SECTION 5: SIGN OFF ---
    DrawText("THANK YOU FOR TESTING THE ENGINE ENVIRONMENT", centerX - (creditFontSize * 12), (int)scrollY + (rowSpacing * 31), creditFontSize, GREEN);
    DrawText("AETHER_OS DISCONNECTED cleanly.", centerX - (creditFontSize * 8.5f), (int)scrollY + (rowSpacing * 33), creditFontSize - 4, GRAY);
}

void UnloadEngineAudio() {
    UnloadSound(bgDrone);
    UnloadSound(ghostWarning);
    storyDB.UnloadDatabaseAssets();
}