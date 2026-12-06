#include "SystemOS.hpp"
#include "BuildInfo.hpp"
#include "raylib.h"
#include <cstdio>
#include <cstring>
#include <string>
#include <filesystem>
extern "C" __declspec(dllimport) int __stdcall MoveFileExW(const wchar_t*,const wchar_t*,unsigned long);
#include "GameUI.hpp"

// Build mode flag (mirrors HorrorEngine.hpp; kept local to avoid header cycles).
#ifndef DEV_BUILD
#define DEV_BUILD 1
#endif

// Where the graphics config (resolution editor) is persisted.
// Relative to the working folder, i.e. next to Aether.exe (run from root).
static std::filesystem::path ConfigPath() {
    return std::filesystem::path(GetApplicationDirectory()) / "config.txt";
}
static bool configSaveFailed=false;
// Timestamp of the last successful save, for a brief "CONFIG SAVED" toast.
static float g_configSavedAt = -10.0f;

void PlayMenuClick() {
    static Sound clickSound;
    static bool audioInitialized = false;

    if (!audioInitialized) {
        Wave wave = LoadWave("assets/audio/click.wav");
        if (wave.frameCount > 0) {
            clickSound = LoadSoundFromWave(wave);
            UnloadWave(wave);
            audioInitialized = true;
        }
    }
    if (audioInitialized) PlaySound(clickSound);
}

// Persist every field the resolution editor can change. Called only when
// the player activates SAVE (never per-frame), so disk I/O is negligible.
bool SaveGameConfig(const GameConfig& config) {
    int resInt = 1; // default 1024x768
    switch (config.selectedRes) {
        case GameConfig::ResolutionMode::RES_640x480:  resInt = 0; break;
        case GameConfig::ResolutionMode::RES_1024x768: resInt = 1; break;
        case GameConfig::ResolutionMode::RES_1280x720: resInt = 2; break;
        case GameConfig::ResolutionMode::RES_1920x1080: resInt = 3; break;
    }
    int winInt = 0; // default WINDOWED
    switch (config.windowMode) {
        case GameConfig::WindowMode::WINDOWED:   winInt = 0; break;
        case GameConfig::WindowMode::FULLSCREEN: winInt = 1; break;
        case GameConfig::WindowMode::BORDERLESS: winInt = 2; break;
    }
    const auto destination=ConfigPath();
    auto temporary=destination; temporary += ".tmp";
    FILE* f = _wfopen(temporary.c_str(), L"w");
    if (!f) {configSaveFailed=true; return false;}
    fprintf(f, "resolution=%d\n", resInt);
    fprintf(f, "fpsCap=%d\n", config.fpsCap);
    fprintf(f, "vSync=%d\n", config.vSync ? 1 : 0);
    fprintf(f, "retroCRTFilter=%d\n", config.retroCRTFilter ? 1 : 0);
    fprintf(f, "audioStaticNoise=%d\n", config.audioStaticNoise ? 1 : 0);
    fprintf(f, "difficulty=%d\n", static_cast<int>(config.selectedDifficulty));
    fprintf(f, "subtitles=%d\n", config.subtitles ? 1 : 0);
    fprintf(f, "audioVolumeMenu=%d\n", config.audioVolumeMenu);
    fprintf(f, "audioVolumeChase=%d\n", config.audioVolumeChase);
    fprintf(f, "audioVolumeSfx=%d\n", config.audioVolumeSfx);
    fprintf(f, "windowMode=%d\n", winInt);
    bool written=fflush(f)==0 && !ferror(f);
    if(fclose(f)!=0) written=false;
    if(written) written=MoveFileExW(temporary.c_str(),destination.c_str(),0x1|0x8)!=0;
    configSaveFailed=!written;
    if(written) g_configSavedAt=GetTime();
    return written;
}

// Load the saved config once at startup. Missing/invalid files leave defaults.
void LoadGameConfig(GameConfig& config) {
    FILE* f = _wfopen(ConfigPath().c_str(), L"r");
    if (!f) return;
    char line[64];
    while (fgets(line, sizeof(line), f)) {
        char key[32];
        int n = 0;
        if (sscanf(line, "%31[^=]=%d", key, &n) != 2) continue;
        if (strcmp(key, "resolution") == 0) {
            if (n == 0) config.selectedRes = GameConfig::ResolutionMode::RES_640x480;
            else if (n == 1) config.selectedRes = GameConfig::ResolutionMode::RES_1024x768;
            else if (n == 2) config.selectedRes = GameConfig::ResolutionMode::RES_1280x720;
            else if (n == 3) config.selectedRes = GameConfig::ResolutionMode::RES_1920x1080;
        }
        else if (strcmp(key, "fpsCap") == 0) { if (n == 0 || n == 30 || n == 60 || n == 120) config.fpsCap = n; }
        else if (strcmp(key, "vSync") == 0) { config.vSync = (n != 0); }
        else if (strcmp(key, "retroCRTFilter") == 0) { config.retroCRTFilter = (n != 0); }
        else if (strcmp(key, "audioStaticNoise") == 0) { config.audioStaticNoise = (n != 0); }
        else if (strcmp(key, "difficulty") == 0) { if(n>=0 && n<=2) config.selectedDifficulty=static_cast<GameConfig::Difficulty>(n); }
        else if (strcmp(key, "windowMode") == 0) {
            if (n == 0) config.windowMode = GameConfig::WindowMode::WINDOWED;
            else if (n == 1) config.windowMode = GameConfig::WindowMode::FULLSCREEN;
            else if (n == 2) config.windowMode = GameConfig::WindowMode::BORDERLESS;
        }
        else if (strcmp(key, "subtitles") == 0) { config.subtitles = (n != 0); }
        else if (strcmp(key, "audioVolumeMenu") == 0) { config.audioVolumeMenu = (n<0 ? 0 : (n>100 ? 100:n)); }
        else if (strcmp(key, "audioVolumeChase") == 0) { config.audioVolumeChase = (n<0 ? 0 : (n>100 ? 100:n)); }
        else if (strcmp(key, "audioVolumeSfx") == 0) { config.audioVolumeSfx = (n<0 ? 0 : (n>100 ? 100:n)); }
    }
    fclose(f);
}

void ToggleWindowMode(GameConfig::WindowMode mode) {
    switch (mode) {
        case GameConfig::WindowMode::WINDOWED:
            ToggleFullscreen();
            ToggleBorderlessWindowed();
            break;
        case GameConfig::WindowMode::FULLSCREEN:
            ToggleFullscreen();
            break;
        case GameConfig::WindowMode::BORDERLESS:
            ToggleBorderlessWindowed();
            break;
    }
}void UpdateMenuState(EngineState& currentState, GameConfig& config, int& hoveredOption) {
    // Menu Option Count & Bounds: main menu has 3 options, options menu has 3 options
    int maxOptions = (currentState == STATE_MAIN_MENU) ? 3 : (currentState == STATE_OPTIONS_MENU) ? 6 : 0;

    // In Options, 'S' is reserved for Save (handled in STATE_OPTIONS_MENU), so use arrows only there.
    bool downPressed = IsKeyPressed(KEY_DOWN) || (currentState != STATE_OPTIONS_MENU && IsKeyPressed(KEY_S));
    bool upPressed = IsKeyPressed(KEY_UP) || (currentState != STATE_OPTIONS_MENU && IsKeyPressed(KEY_W));
    if (downPressed) {
        if (maxOptions > 0) hoveredOption = (hoveredOption + 1) % maxOptions;
        PlayMenuClick();
    }
    if (upPressed) {
        if (maxOptions > 0) hoveredOption = (hoveredOption - 1 + maxOptions) % maxOptions;
        PlayMenuClick();
    }

    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
        PlayMenuClick();

        if (currentState == STATE_MAIN_MENU) {
            // 3 options: Play=0, Options=1, Exit=2
            if (hoveredOption == 0) currentState = STATE_GAMEPLAY;
            else if (hoveredOption == 1) { hoveredOption = 0; currentState = STATE_OPTIONS_MENU; }else if (hoveredOption == 2) { currentState = STATE_EXIT; }
        }
        else if (currentState == STATE_OPTIONS_MENU) {
            if(hoveredOption==3) {
                config.selectedRes=static_cast<GameConfig::ResolutionMode>((static_cast<int>(config.selectedRes)+1)%4);
                SaveGameConfig(config);
            }
            if(hoveredOption==5) { SaveGameConfig(config); currentState=STATE_EXIT; }
            if(hoveredOption==4) {
                ToggleFullscreen();
                config.windowMode=IsWindowFullscreen() ? GameConfig::WindowMode::FULLSCREEN:GameConfig::WindowMode::WINDOWED;
                SaveGameConfig(config);
            }
            // Simplified Options menu: Subtitles=0, Audio=1, Difficulty=2
            if (hoveredOption == 0) {
                // Subtitles toggle
                config.subtitles = !config.subtitles;
            } else if (hoveredOption == 1) {
                // Audio adjustment bar (cycle volume 0-100 in steps of 10)
                config.audioVolumeMenu = (config.audioVolumeMenu + 10) % 101;
            } else if (hoveredOption == 2) {
                // Difficulty selection: Easy -> Medium -> Hard -> Easy
                if (config.selectedDifficulty == GameConfig::HARD) {
                    config.selectedDifficulty = GameConfig::EASY;
                } else {
                    config.selectedDifficulty = static_cast<GameConfig::Difficulty>(config.selectedDifficulty + 1);
                }
            }
            SaveGameConfig(config);
        }
    }
}
// Helper: Get resolution string from enum
std::string getResolutionString(GameConfig::ResolutionMode res) {
    if (res == GameConfig::ResolutionMode::RES_640x480) return "640x480 (PS1 Pixel)";
    if (res == GameConfig::ResolutionMode::RES_1024x768) return "1024x768 (XGA)";
    if (res == GameConfig::ResolutionMode::RES_1280x720) return "1280x720 (HD)";
    if (res == GameConfig::ResolutionMode::RES_1920x1080) return "1920x1080 (FHD)";
    return "1024x768 (XGA)";
}// Options menu: Renders a clean options screen with Subtitles, Audio, Difficulty
void RenderOptionsMenu(EngineState currentState, const GameConfig& config, int hoveredOption, int screenW, int screenH, const OptionsMenuItem items[], int itemCount) {
    // Dark semi-transparent background
    DrawRectangle(0, 0, screenW, screenH, (Color){ 0, 0, 0, 200 });

    // Options box dimensions - simplified to 3 items
    int boxW = 500;
    int boxH = 350;
    int boxX = (screenW - boxW) / 2;
    int boxY = (screenH - boxH) / 2;

    // Draw outer box
    DrawRectangle(boxX, boxY, boxW, boxH, (Color){ 20, 20, 30, 235 });
    DrawRectangleLines(boxX, boxY, boxW, boxH, (Color){ 0, 255, 0, 200 });

    // Title
    int titleFontSize = screenH / 50;
    DrawRectangle(boxX, boxY, boxW, 40, (Color){ 0, 30, 0, 255 });
    DrawRectangleLines(boxX, boxY, boxW, 40, (Color){ 0, 255, 0, 255 });
    ReadableText("OPTIONS", boxX + 20, boxY + 10, titleFontSize, (Color){ 0, 255, 0 });

    // Render each menu item (3 items only)
    int itemHeight = 45;
    int startY = boxY + 60;

    // Simplified Options menu items: Subtitles, Audio, Difficulty
    const char* menuLabels[] = {
        "Subtitles:",
        "Adjust Audio:",
        "Difficulty:"
    };
    const char* menuValues[] = {
        config.subtitles ? "ON" : "OFF",
        std::to_string(config.audioVolumeMenu).c_str(),
        config.selectedDifficulty == GameConfig::EASY ? "EASY" : (config.selectedDifficulty == GameConfig::MEDIUM ? "MEDIUM" : "HARD"),
    };

    for (int i = 0; i < 3; i++) {
        int itemY = startY + (i * itemHeight);

        // Highlight selected option
        if (i == hoveredOption) {
            DrawRectangle(boxX + 20, itemY - 5, boxW - 40, itemHeight - 5, (Color){ 0, 40, 0, 200 });
            DrawRectangleLines(boxX + 20, itemY - 5, boxW - 40, itemHeight - 5, (Color){ 0, 255, 0, 255 });
        }

        // Draw label on the left
        ReadableText(menuLabels[i], boxX + 30, itemY + 5, 12, (Color){ 200, 220, 240 });

        // Draw value on the right
        int valueWidth = ReadableMeasure(menuValues[i], 12);
        ReadableText(menuValues[i], boxX + boxW - 30 - valueWidth, itemY + 5, 12, (Color){ 200, 220, 240 });
    }

    // Instructions at the bottom
    int instrFontSize = screenH / 80;
    ReadableText("ARROW KEYS / W/S: Navigate    ENTER: Select    ESC: Back", boxX + 20, boxY + boxH - 40, instrFontSize, (Color){ 150, 170, 190 });
}

// Engine painter: Handles layout coloring and text rendering ONLY
void RenderInEngineMenus(EngineState currentState, const GameConfig& config, int hoveredOption, int screenW, int screenH) {
    if(configSaveFailed) ReadableText("Settings could not be saved. Check folder write permission.",20,20,18,RED);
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
    DrawRectangleLines(boxX, boxY, boxW, boxH, GREEN);    if (currentState == STATE_MAIN_MENU) {
        UIPanel({(float)boxX,(float)boxY,(float)boxW,(float)boxH});
        Color accent={97,220,204,255};
        DrawRectangle(boxX,boxY,4,boxH,accent);
        ReadableText("AETHER / THE RECKONING",boxX+28,boxY+20,22,RAYWHITE);
        ReadableText("Build " AETHER_BUILD_VERSION,boxX+28,boxY+48,14,GRAY);
        const char* menuOptions[]={"BEGIN INVESTIGATION","OPTIONS","EXIT"};
        for(int i=0;i<3;++i) {
            int row=boxY+75+i*52;
            DrawRectangle(boxX+24,row,boxW-48,42,i==hoveredOption ? Color{35,65,76,255}:Color{23,33,44,255});
            ReadableText(menuOptions[i],boxX+42,row+12,18,i==hoveredOption ? accent:RAYWHITE);
        }
        UIWrap("A killer driven by revenge. Three clues. Uncover his deeds and end the killings.",boxX+28,boxY+240,boxW-56,16,2,{182,195,207,255});
        ReadableText("W/S or ARROWS   Navigate       ENTER   Select",boxX+28,boxY+boxH-28,13,GRAY);
    }    else if (currentState == STATE_GRAPHICS_CONFIG) {
        DrawRectangle(boxX, boxY, boxW, 35, (Color){ 0, 30, 0, 255 });
        DrawRectangleLines(boxX, boxY, boxW, 35, GREEN);
        ReadableText("SYSTEM HARDWARE LINK SPECIFICATIONS", boxX + 15, boxY + 10, 12, LIME);

        std::string resStr = "1024x768 (4:3)";
        if (config.selectedRes == GameConfig::ResolutionMode::RES_640x480)   resStr = "640x480 (PS1 Pixel)";
        if (config.selectedRes == GameConfig::ResolutionMode::RES_1280x720)  resStr = "1280x720 (HD)";
        if (config.selectedRes == GameConfig::ResolutionMode::RES_1920x1080) resStr = "1920x1080 (FHD)";

        std::string windowModeStr;
        switch (config.windowMode) {
            case GameConfig::WindowMode::WINDOWED: windowModeStr = "WINDOWED"; break;
            case GameConfig::WindowMode::FULLSCREEN: windowModeStr = "FULLSCREEN"; break;
            case GameConfig::WindowMode::BORDERLESS: windowModeStr = "BORDERLESS"; break;
        }

        std::string menuOptions[] = {
            "MONITOR SCALE   : " + resStr,
            "REFRESH RATE    : " + (config.fpsCap == 0 ? "UNCAPPED" : std::to_string(config.fpsCap) + " Hz"),
            "FRAME VSYNC     : " + std::string(config.vSync ? "ACTIVE" : "OFF"),
            "SCANLINE SHIELD : " + std::string(config.retroCRTFilter ? "ON" : "OFF"),
            "SIGNAL HUM NOISE: " + std::string(config.audioStaticNoise ? "ON" : "MUTED"),
            "WINDOW MODE     : " + windowModeStr,
            "SAVE HARDWARE MATRIX TRACKS AND EXIT"
        };

        for (int i = 0; i < 7; i++) {
            Color textColor = (i == hoveredOption) ? LIME : WHITE;
            // Remove invisible hitboxes: align hitbox baseline with text baseline precisely
            int itemY = boxY + 55 + (i * 35);

            if (i == hoveredOption) {
                // Hitbox starts at text baseline for precise click detection, height 20px
                DrawRectangle(boxX + 20, itemY, boxW - 40, 20, (Color){ 0, 45, 0, 255 });
                DrawRectangleLines(boxX + 20, itemY, boxW - 40, 20, LIME);
                ReadableText("> ", boxX + 30, itemY, 12, LIME);
            }
            // Text positioned at same y as hitbox baseline for precise match
            ReadableText(menuOptions[i].c_str(), boxX + 50, itemY, 12, textColor);
        }
    }
    else if (currentState == STATE_OPTIONS_MENU) {
        DrawRectangle(boxX, boxY, boxW, 35, (Color){ 0, 30, 0, 255 });
        DrawRectangleLines(boxX, boxY, boxW, 35, GREEN);
        ReadableText("OPTIONS // SYSTEM PREFERENCES", boxX + 15, boxY + 10, 12, LIME);

        const char* diffStr = "EASY";
        if (config.selectedDifficulty == GameConfig::MEDIUM) diffStr = "MEDIUM";
        else if (config.selectedDifficulty == GameConfig::HARD) diffStr = "HARD";

        std::string menuOptions[] = {
            std::string("SUBTITLES      : ") + (config.subtitles ? "ON" : "OFF"),
            "AUDIO VOLUME   : " + std::to_string(config.audioVolumeMenu) + "%",
            std::string("DIFFICULTY     : ") + diffStr,
            "RESOLUTION    : " + getResolutionString(config.selectedRes),
            std::string("DISPLAY MODE : ")+(config.windowMode==GameConfig::WindowMode::FULLSCREEN ? "FULLSCREEN":"WINDOWED"),
            "EXIT GAME"
        };

        for (int i = 0; i < 6; i++) {
            Color textColor = (i == hoveredOption) ? LIME : WHITE;
            int itemY = boxY + 55 + (i * 31);

            if (i == hoveredOption) {
                DrawRectangle(boxX + 20, itemY - 4, boxW - 40, 24, (Color){ 0, 45, 0, 255 });
                DrawRectangleLines(boxX + 20, itemY - 4, boxW - 40, 24, LIME);
                ReadableText("> ", boxX + 30, itemY, 12, LIME);
            }
            ReadableText(menuOptions[i].c_str(), boxX + 50, itemY, 18, textColor);
        }

        // Visible SAVE & APPLY button (click or press S). Rect must match input handling.
        Rectangle saveButton = {
            (float)(boxX + boxW - 220),
            (float)(boxY + boxH - 70),
            180.0f,
            36.0f
        };
        Vector2 mousePos = GetMousePosition();
        bool hoverSave = CheckCollisionPointRec(mousePos, saveButton);
        DrawRectangleRec(saveButton, hoverSave ? (Color){ 0, 90, 0, 255 } : (Color){ 0, 55, 0, 255 });
        DrawRectangleLinesEx(saveButton, 2.0f, LIME);
        ReadableText("SAVE & APPLY [S]", (int)saveButton.x + 18, (int)saveButton.y + 10, 12, hoverSave ? WHITE : LIME);

        const char* escHint = (DEV_BUILD != 0) ? "ESC: Quit Game (DEV)" : "ESC: Back to Menu (DEMO)";
        ReadableText("ARROWS: Navigate   ENTER/SPACE: Change   S/CLICK: Save",
                 boxX + 30, boxY + boxH - 30, 10, GRAY);
        ReadableText(escHint, boxX + 30, boxY + boxH - 15, 10, (DEV_BUILD != 0) ? GRAY : ORANGE);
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
        ReadableText("⚠️  WARNING: INTERRUPT_VECTOR_SUSPENDED  ⚠️", boxX + 25, boxY + 10, 13, WHITE);
        ReadableText("Take a breath. Resume when you are ready.", boxX + 30, boxY + 55, 10, RED);

        const char* pauseOptions[] = {
            "[ RE-ENGAGE FORENSIC RECOVERY PROCESS ]",
            "[ ABORT LOCAL CORE INSTANCE AND PURGE DATA ]"
        };

        for (int i = 0; i < 2; i++) {
            Color textColor = (i == hoveredOption) ? LIME : GRAY;
            int itemY = boxY + 105 + (i * 60);

            if (i == hoveredOption) {
                // Hitbox aligned with text baseline for precise selection
                DrawRectangle(boxX + 30, itemY, boxW - 60, 30, (Color){ 20, 25, 20, 255 });
                DrawRectangleLines(boxX + 30, itemY, boxW - 60, 30, LIME);
                ReadableText(">>", boxX + 45, itemY, 13, LIME);
                textColor = WHITE;
            }
            ReadableText(pauseOptions[i], boxX + 80, itemY, 12, textColor);
        }

        DrawLine(boxX + 20, boxY + boxH - 45, boxX + boxW - 20, boxY + boxH - 45, (Color){ 60, 10, 10, 255 });
        ReadableText("INTERFACE PROTOCOLS: [W/S] Navigate Selection    [ENTER] Commit Choice    [P] Resume Loop", boxX + 30, boxY + boxH - 30, 10, DARKGRAY);
    }
}
