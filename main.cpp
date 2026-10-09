#include "SystemOS.hpp"
#include "HorrorEngine.hpp"
#include "MysteryDatabase.hpp"
#include "raylib.h"

// Global instantiation for the engine data systems
MysteryDatabase storyDB; 

int main() {
    GameConfig systemConfig;
    
    int currentWidth  = GetTargetWidth(systemConfig.selectedRes);
    int currentHeight = GetTargetHeight(systemConfig.selectedRes);

    InitWindow(currentWidth, currentHeight, "AETHER // RECOVERY_UNIT_0x4FF");
    InitAudioDevice(); 

    EngineState activeState = STATE_BOOT_SEQUENCE;
    int menuHoverIndex = 0;
    float bootTimer = 0.0f;

    PlayerVitalMetrics trackingVitals;
    Camera3D playerFPSCamera = { 0 };

    // Track if the forest grid world has been spawned yet
    bool forestWorldSpawned = false;

    SetTargetFPS(60);

    while (!WindowShouldClose()) {
        int checkWidth  = GetTargetWidth(systemConfig.selectedRes);
        int checkHeight = GetTargetHeight(systemConfig.selectedRes);
        if (checkWidth != currentWidth || checkHeight != currentHeight) {
            currentWidth = checkWidth;
            currentHeight = checkHeight;
            SetWindowSize(currentWidth, currentHeight);
        }

        // --- TICK PROCESS CONTROLS (INPUT INTERCEPTION) ---
        // Capture Pause key directly here at the absolute top of the frame loop
        if (activeState == STATE_GAMEPLAY && !storyDB.isHackingActive && IsKeyPressed(KEY_P)) {
            activeState = STATE_PAUSED;
            menuHoverIndex = 0;
            EnableCursor(); 
        }
        else if (activeState == STATE_PAUSED && IsKeyPressed(KEY_P)) {
            activeState = STATE_GAMEPLAY;
            DisableCursor(); 
        }

        switch (activeState) {
            case STATE_BOOT_SEQUENCE:
                bootTimer += GetFrameTime();
                if (bootTimer > 3.0f || IsKeyPressed(KEY_ENTER)) {
                    activeState = STATE_MAIN_MENU;
                    EnableCursor(); 
                }
                break;

            case STATE_MAIN_MENU:
            case STATE_GRAPHICS_CONFIG:
                UpdateMenuState(activeState, systemConfig, menuHoverIndex);
                // CRITICAL FIX: Only bootstrap the 3D world arrays when the player explicitly selects option 1 to start the run!
                if (activeState == STATE_GAMEPLAY && !forestWorldSpawned) {
                    Initialize3DViewport(playerFPSCamera);
                    forestWorldSpawned = true;
                    DisableCursor(); 
                }
                break;

            case STATE_GAMEPLAY:
                if (!trackingVitals.gameWon && trackingVitals.globalCorruption < 100.0f && trackingVitals.sanity > 0.0f) {
                    ExecuteGameplayFrame(playerFPSCamera, trackingVitals, systemConfig);
                }
                if (trackingVitals.gameWon) {
                    activeState = STATE_CREDITS;
                    EnableCursor();
                }
                break;

            case STATE_PAUSED:
                // Simple pause menu navigation logic paths
                if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
                    menuHoverIndex = (menuHoverIndex + 1) % 2;
                    PlayMenuClick();
                }
                if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
                    menuHoverIndex = (menuHoverIndex - 1 + 2) % 2;
                    PlayMenuClick();
                }

                if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
                    PlayMenuClick();
                    if (menuHoverIndex == 0) {
                        activeState = STATE_GAMEPLAY;
                        DisableCursor();
                    } else if (menuHoverIndex == 1) {
                        // Purge the run instance and return safely to main deck console options
                        UnloadEngineAudio();
                        forestWorldSpawned = false;
                        activeState = STATE_MAIN_MENU;
                        menuHoverIndex = 0;
                        EnableCursor();
                    }
                }
                break;

            case STATE_CREDITS:
                break;
        }

        // --- DRAW PIPELINE LAYER TRANSITIONS ---
        BeginDrawing();
            if (activeState == STATE_BOOT_SEQUENCE) {
                ClearBackground(BLACK);
                DrawText(">> INITIALIZING AETHER_OS V.06...", 80, currentHeight / 2 - 40, 16, GREEN);
                if (bootTimer > 1.0f) DrawText(">> CORE MODULES READY FOR SECURE DEPLOYMENT... [OK]", 80, currentHeight / 2 - 10, 14, LIME);
                if (bootTimer > 2.0f) DrawText("[ PRESS ENTER TO ACCREDIT THREAD HOOKS ]", 80, currentHeight / 2 + 40, 12, WHITE);
            } 
            else if (activeState == STATE_MAIN_MENU || activeState == STATE_GRAPHICS_CONFIG) {
                // FIXED: Clear screen with flat clean background. Do NOT render the 3D grid lines layout until the run starts!
                ClearBackground((Color){ 10, 14, 12, 255 });
                RenderInEngineMenus(activeState, systemConfig, menuHoverIndex, currentWidth, currentHeight);
            } 
            else if (activeState == STATE_GAMEPLAY) {
                Render3DWorld(playerFPSCamera, trackingVitals);
                Draw2DHeadsUpDisplay(trackingVitals, currentWidth, currentHeight);
            } 
            else if (activeState == STATE_PAUSED) {
                // Keep the gameplay snapshot environment locked underneath the bright pause panel
                Render3DWorld(playerFPSCamera, trackingVitals);
                RenderInEngineMenus(activeState, systemConfig, menuHoverIndex, currentWidth, currentHeight);
            } 
            else if (activeState == STATE_CREDITS) {
                DrawEndCredits(currentWidth, currentHeight);
            }
        EndDrawing();
    }

    if (forestWorldSpawned) {
        UnloadEngineAudio();
    }
    CloseAudioDevice(); 
    CloseWindow();
    
    return 0;
}