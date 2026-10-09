#include "SystemOS.hpp"
#include "raylib.h"

void PlayMenuClick() {
    static Sound clickSound;
    static bool audioInitialized = false;
 
    if (!audioInitialized) {
        Wave wave = LoadWave("assets/click.wav");
        if (wave.frameCount > 0) {
            clickSound = LoadSoundFromWave(wave);
            UnloadWave(wave);
            audioInitialized = true;
        }
    }
    if (audioInitialized) PlaySound(clickSound);
}

void UpdateMenuState(EngineState& currentState, GameConfig& config, int& hoveredOption) {
    
    int maxOptions = (currentState == STATE_MAIN_MENU) ? 4 : 7;

    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
        hoveredOption = (hoveredOption + 1) % maxOptions;
        PlayMenuClick();
    }
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
        hoveredOption = (hoveredOption - 1 + maxOptions) % maxOptions;
        PlayMenuClick();
    }

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
        PlayMenuClick();
        
        if (currentState == STATE_MAIN_MENU) {
            if (hoveredOption == 0) currentState = STATE_GAMEPLAY;
            else if (hoveredOption == 1) {
                config.selectedDifficulty = (config.selectedDifficulty == GameConfig::EASY) ? GameConfig::HARD : GameConfig::EASY;
            }
            else if (hoveredOption == 2) { hoveredOption = 0; currentState = STATE_GRAPHICS_CONFIG; }
            else if (hoveredOption == 3) CloseWindow();
        }
        else if (currentState == STATE_GRAPHICS_CONFIG) {
            if (hoveredOption == 0) {
                if (config.selectedRes == GameConfig::ResolutionMode::RES_640x480) config.selectedRes = GameConfig::ResolutionMode::RES_1024x768;
                else if (config.selectedRes == GameConfig::ResolutionMode::RES_1024x768) config.selectedRes = GameConfig::ResolutionMode::RES_1280x720;
                else if (config.selectedRes == GameConfig::ResolutionMode::RES_1280x720) config.selectedRes = GameConfig::ResolutionMode::RES_1920x1080;
                else config.selectedRes = GameConfig::ResolutionMode::RES_640x480;
            }
            else if (hoveredOption == 1) {
                if (config.fpsCap == 30) config.fpsCap = 60;
                else if (config.fpsCap == 60) config.fpsCap = 120;
                else if (config.fpsCap == 120) config.fpsCap = 0; 
                else config.fpsCap = 30;
                SetTargetFPS(config.fpsCap > 0 ? config.fpsCap : 60);
            }
            else if (hoveredOption == 2) config.vSync = !config.vSync;
            else if (hoveredOption == 3) config.retroCRTFilter = !config.retroCRTFilter;
            else if (hoveredOption == 4) config.audioStaticNoise = !config.audioStaticNoise;
            else if (hoveredOption == 5) {
                config.borderlessMode = !config.borderlessMode;
                ToggleBorderlessWindowed(); 
            }
            // Now index 6 is fully reachable by pushing DOWN or S!
            else if (hoveredOption == 6) { 
                hoveredOption = 2; // Resets hover highlight back to the settings row on main menu
                currentState = STATE_MAIN_MENU; 
            }
        }
    }
}

// Engine painter: Handles layout coloring and text rendering ONLY
void RenderInEngineMenus(EngineState currentState, const GameConfig& config, int hoveredOption, int screenW, int screenH) {
    // Render the ambient grid pattern safely on the background
    for (int i = 0; i < screenW; i += 40) DrawLine(i, 0, i, screenH, (Color){ 0, 40, 0, 25 });
    for (int j = 0; j < screenH; j += 40) DrawLine(0, j, screenW, j, (Color){ 0, 40, 0, 25 });

    int boxW = (screenW > 1280) ? 800 : 600; 
    int boxH = (screenH > 720) ? 450 : 340;
    int boxX = (screenW - boxW) / 2;
    int boxY = (screenH - boxH) / 2;

    int titleFontSize = screenH / 60;
    int bodyFontSize = screenH / 70;
    int rowSpacing = screenH / 22;

    // Outer backdrop box panels
    DrawRectangle(boxX, boxY, boxW, boxH, (Color){ 5, 5, 7, 250 });
    DrawRectangleLines(boxX, boxY, boxW, boxH, GREEN);

    if (currentState == STATE_MAIN_MENU) {
        DrawRectangle(boxX, boxY, boxW, 35, (Color){ 0, 30, 0, 255 });
        DrawRectangleLines(boxX, boxY, boxW, 35, GREEN);
        DrawText("AETHER // MAIN SYSTEM INTERACTION PANEL", boxX + 15, boxY + 10, 12, LIME);
        
        const char* menuOptions[] = {
            "INITIALIZE FORENSIC DATA EXTRACTION",
            config.selectedDifficulty == GameConfig::EASY ? "THREAT MATRIX: [ ECO PROTOCOL ]" : "THREAT MATRIX: [ HARD OVERRIDE ]",
            "MODULATE DISPLAY ARCHITECTURE SPECS",
            "DISCONNECT RECOVERY THREAD (EXIT)"
        };

        for (int i = 0; i < 4; i++) {
            Color textColor = (i == hoveredOption) ? LIME : WHITE;
            int itemY = boxY + 65 + (i * 45);

            if (i == hoveredOption) {
                DrawRectangle(boxX + 20, itemY - 5, boxW - 40, 26, (Color){ 0, 45, 0, 255 });
                DrawRectangleLines(boxX + 20, itemY - 5, boxW - 40, 26, LIME);
                DrawText("> ", boxX + 35, itemY, 14, LIME);
            }
            DrawText(menuOptions[i], boxX + 55, itemY, 13, textColor);
        }
    }
    else if (currentState == STATE_GRAPHICS_CONFIG) {
        DrawRectangle(boxX, boxY, boxW, 35, (Color){ 0, 30, 0, 255 });
        DrawRectangleLines(boxX, boxY, boxW, 35, GREEN);
        DrawText("SYSTEM HARDWARE LINK SPECIFICATIONS", boxX + 15, boxY + 10, 12, LIME);

        std::string resStr = "1024x768 (4:3)";
        if (config.selectedRes == GameConfig::ResolutionMode::RES_640x480)   resStr = "640x480 (PS1 Pixel)";
        if (config.selectedRes == GameConfig::ResolutionMode::RES_1280x720)  resStr = "1280x720 (HD)";
        if (config.selectedRes == GameConfig::ResolutionMode::RES_1920x1080) resStr = "1920x1080 (FHD)";

        std::string menuOptions[] = {
            "MONITOR SCALE   : " + resStr,
            "REFRESH RATE    : " + (config.fpsCap == 0 ? "UNCAPPED" : std::to_string(config.fpsCap) + " Hz"),
            "FRAME VSYNC     : " + std::string(config.vSync ? "ACTIVE" : "OFF"),
            "SCANLINE SHIELD : " + std::string(config.retroCRTFilter ? "ON" : "OFF"),
            "SIGNAL HUM NOISE: " + std::string(config.audioStaticNoise ? "ON" : "MUTED"),
            "SAVE HARDWARE MATRIX TRACKS AND EXIT"
        };

        for (int i = 0; i < 6; i++) {
            Color textColor = (i == hoveredOption) ? LIME : WHITE;
            int itemY = boxY + 55 + (i * 35);

            if (i == hoveredOption) {
                DrawRectangle(boxX + 20, itemY - 4, boxW - 40, 22, (Color){ 0, 45, 0, 255 });
                DrawRectangleLines(boxX + 20, itemY - 4, boxW - 40, 22, LIME);
                DrawText("> ", boxX + 30, itemY, 12, LIME);
            }
            DrawText(menuOptions[i].c_str(), boxX + 50, itemY, 12, textColor);
        }
    }
    else if (currentState == STATE_PAUSED) {
        DrawRectangle(0, 0, screenW, screenH, (Color){ 25, 5, 5, 195 });

        // Offset backdrop drop-shadow
        DrawRectangle(boxX + 8, boxY + 8, boxW, boxH, (Color){ 10, 0, 0, 120 });
        DrawRectangle(boxX, boxY, boxW, boxH, (Color){ 5, 5, 7, 250 });
        DrawRectangleLines(boxX, boxY, boxW, boxH, RED);
        DrawRectangleLines(boxX - 2, boxY - 2, boxW + 4, boxH + 4, (Color){ 255, 0, 0, 50 }); 

        DrawRectangle(boxX, boxY, boxW, 35, (Color){ 70, 0, 5, 255 });
        DrawRectangleLines(boxX, boxY, boxW, 35, RED);
        DrawText("⚠️  WARNING: INTERRUPT_VECTOR_SUSPENDED  ⚠️", boxX + 25, boxY + 10, 13, WHITE);
        DrawText("CORE SIGNAL TRACKING ENGINE PAUSED // UNCOMMITTED HASH BUFFERS HELD IN RAM", boxX + 30, boxY + 55, 10, RED);

        const char* pauseOptions[] = {
            "[ RE-ENGAGE FORENSIC RECOVERY PROCESS ]",
            "[ ABORT LOCAL CORE INSTANCE AND PURGE DATA ]"
        };

        for (int i = 0; i < 2; i++) {
            Color textColor = (i == hoveredOption) ? LIME : GRAY;
            int itemY = boxY + 105 + (i * 60);

            if (i == hoveredOption) {
                DrawRectangle(boxX + 30, itemY - 8, boxW - 60, 36, (Color){ 20, 25, 20, 255 });
                DrawRectangleLines(boxX + 30, itemY - 8, boxW - 60, 36, LIME);
                DrawText(">>", boxX + 45, itemY, 13, LIME);
                textColor = WHITE;
            }
            DrawText(pauseOptions[i], boxX + 80, itemY, 12, textColor);
        }
        
        DrawLine(boxX + 20, boxY + boxH - 45, boxX + boxW - 20, boxY + boxH - 45, (Color){ 60, 10, 10, 255 });
        DrawText("INTERFACE PROTOCOLS: [W/S] Navigate Selection    [ENTER] Commit Choice    [P] Resume Loop", boxX + 30, boxY + boxH - 30, 10, DARKGRAY);
    }
}