#include "GameUI.hpp"
#include "SystemOS.hpp"
#include "HorrorEngine.hpp"
#include "MysteryDatabase.hpp"
#include "raylib.h"
#include <fstream>
#include <ctime>
#include <chrono>
#include <cstdio>
#include <iostream>

#include <csignal>
#include <exception>
#include <cstring>
#include "Standalone.hpp"

#ifdef _WIN32
extern "C" __declspec(dllimport) int __stdcall AllocConsole(void);
#endif

extern MysteryDatabase storyDB;

// Post-processing shader
static Shader postProcessShader;
static RenderTexture2D sceneTarget{};
static bool usePostProcess = true;
static bool shaderLoaded = false;
static const char* shaderLoadStage = "QUEUED";
// Intentionally slow: the shader loader bar takes this long to fill 0%->100%.
// All stage thresholds (25%/50%/75%) and the boot exit are derived from it,
// so increasing this value slows the whole loading sequence proportionally.
static const float SHADER_LOAD_DURATION = 12.0f; // seconds

// --- Robust real-time file-logging system ---
// std::unitbuf forces flush on every write so crash state is always captured
static std::ofstream crashLogFile("crash.log", std::ios::out | std::ios::trunc);

static void WriteCrashReason(const char* reason) {
    if (crashLogFile.is_open()) {
        crashLogFile << "[FATAL] " << (reason ? reason : "unknown crash reason") << std::endl;
        crashLogFile.flush();
    }
    if (reason) {
        std::fputs("\n[FATAL] ", stderr);
        std::fputs(reason, stderr);
        std::fputs("\n", stderr);
        std::fflush(stderr);
    }
}

static void SignalCrashHandler(int sig) {
    const char* name = "Unknown signal";
    switch (sig) {
        case SIGABRT: name = "SIGABRT (abort)"; break;
        case SIGFPE:  name = "SIGFPE (floating-point exception)"; break;
        case SIGILL:  name = "SIGILL (illegal instruction)"; break;
        case SIGSEGV: name = "SIGSEGV (segmentation fault / access violation)"; break;
#ifdef SIGTERM
        case SIGTERM: name = "SIGTERM"; break;
#endif
        default: break;
    }
    WriteCrashReason(name);
    std::_Exit(128 + (sig > 0 ? sig : 0));
}

static void TerminateCrashHandler() {
    const char* msg = "std::terminate called (unhandled exception or fatal runtime error)";
    try {
        if (std::current_exception()) {
            try { std::rethrow_exception(std::current_exception()); }
            catch (const std::exception& e) { WriteCrashReason(e.what()); std::_Exit(134); }
            catch (...) { /* fall through */ }
        }
    } catch (...) {
        // ignore secondary failures in crash path
    }
    WriteCrashReason(msg);
    std::_Exit(134);
}

static void InstallCrashHandlers() {
    std::set_terminate(TerminateCrashHandler);
    std::signal(SIGABRT, SignalCrashHandler);
    std::signal(SIGFPE,  SignalCrashHandler);
    std::signal(SIGILL,  SignalCrashHandler);
    std::signal(SIGSEGV, SignalCrashHandler);
#ifdef SIGTERM
    std::signal(SIGTERM, SignalCrashHandler);
#endif
}

static void CustomLogHandler(int logLevel, const char *text, va_list args) {
    // Get current time timestamp
    auto now = std::chrono::system_clock::now();
    auto time_t_now = std::chrono::system_clock::to_time_t(now);
    std::string timestamp = std::string(ctime(&time_t_now));
    // Remove trailing newline from ctime if present
    if (!timestamp.empty() && timestamp.back() == '\n') timestamp.pop_back();
    
    // Build formatted message from variadic args
    va_list copyArgs;
    va_copy(copyArgs, args);
    char formattedText[2048];
    vsnprintf(formattedText, sizeof(formattedText), text, copyArgs);
    va_end(copyArgs);
    
    // Write to crash.log with level prefix and timestamp
    // unitbuf ensures this flushes immediately to disk
    if (crashLogFile.is_open()) {
        crashLogFile << "[" << timestamp << "] [";
        switch (logLevel) {
            case LOG_ERROR:   crashLogFile << "ERROR"; break;
            case LOG_WARNING: crashLogFile << "WARNING"; break;
            case LOG_INFO:    crashLogFile << "INFO"; break;
            default:          crashLogFile << "INFO"; break;
        }
        crashLogFile << "]: " << formattedText << std::endl;
    }
    // Also output to console for debugging (non-blocking, no main thread lock)
    std::fprintf(stderr, "%s\n", formattedText);
}

int main(int argc,char** argv) {
    if (!PrepareStandaloneAssets()) return 2;
    bool smokeTest=argc>1 && strcmp(argv[1],"--smoke-test")==0;
    // Install crash handlers as early as possible so fatal crashes are recorded.
    if (crashLogFile.is_open()) crashLogFile.setf(std::ios::unitbuf);
    InstallCrashHandlers();

#ifdef _WIN32
    // Attach a companion console for live debug output during freezes/crashes.
    // Best-effort: failures must not crash the game.
    if (false && AllocConsole()) {
        FILE* consoleOut = std::freopen("CONOUT$", "w", stdout);
        FILE* consoleErr = std::freopen("CONOUT$", "w", stderr);
        if (consoleOut && consoleErr) {
            std::cout.setf(std::ios::unitbuf);
            std::cerr.setf(std::ios::unitbuf);
            std::cout << "[DEBUG] Win32 console attached. Live state tracing enabled." << std::endl;
        }
    }
#endif

    // Initialization Order: create the window immediately (before heavy loading/parsing)
    // so Windows does not mark the app as Not Responding with a white canvas.
    InitWindow(1024, 768, "AETHER // RECOVERY_UNIT_0x4FF");
    if (!IsWindowReady()) {
        return 1;
    }

    LoadReadableFont();
    SetExitKey(KEY_NULL);
    SetTraceLogLevel(LOG_NONE);
    // Register custom log handler so all Raylib internal logs go to crash.log
    SetTraceLogCallback(CustomLogHandler);

    // --- GAME LORE & NARRATIVE CONTEXT ---
    TraceLog(LOG_INFO, "========================================");
    TraceLog(LOG_INFO, "  AETHER - DATA RECOVERY OPERATIVE INIT");
    TraceLog(LOG_INFO, "  ========================================");
    TraceLog(LOG_INFO, "");
    TraceLog(LOG_INFO, "  You are a rogue data recovery operative jacked into AETHER,");
    TraceLog(LOG_INFO, "  an experimental corporate server network that crashed and");
    TraceLog(LOG_INFO, "  mutated into a nocturnal, synthetic 'city-in-a-forest' wasteland.");
    TraceLog(LOG_INFO, "  Your objective: extract corrupted files from research sites");
    TraceLog(LOG_INFO, "  while avoiding digital anomalies and automated defense drones");
    TraceLog(LOG_INFO, "  before connection stability hits zero.");
    TraceLog(LOG_INFO, "");
    TraceLog(LOG_INFO, "  Loading modules...");

    GameConfig systemConfig;
    LoadGameConfig(systemConfig); // restore saved resolution/editor choices

    int currentWidth = GetTargetWidth(systemConfig.selectedRes);
    int currentHeight = GetTargetHeight(systemConfig.selectedRes);
    SetWindowSize(currentWidth, currentHeight);

    if (systemConfig.vSync) SetConfigFlags(FLAG_VSYNC_HINT);
    // Re-apply a saved non-windowed mode after window creation/config load.
    if (systemConfig.windowMode == GameConfig::WindowMode::FULLSCREEN) {
        ToggleFullscreen();
    }
    else if (systemConfig.windowMode == GameConfig::WindowMode::BORDERLESS) {
        ToggleBorderlessWindowed();
    }

    InitAudioDevice();
    if (!IsAudioDeviceReady()) {
        TraceLog(LOG_ERROR, "Failed to initialize audio device!");
        UnloadReadableFont(); CloseWindow();
        return 1;
    }

    // --- EARLY AUDIO: play menu song immediately on startup ---
    // Use LoadMusicStream() for continuous playback; keep UpdateMusicStream()
    // in the main loop to prevent buffer starvation (per requirements).
    static Music menuMusic = LoadMusicStream(fileSystemPaths.menuSongPath);
    PlayMusicStream(menuMusic);
    SetMusicVolume(menuMusic, systemConfig.audioVolumeMenu / 100.0f);

    // Post-processing shader is loaded in stages during the boot sequence
    // (see STATE_BOOT_SEQUENCE below) so the loading bar can show its progress.
    // It is guaranteed to be loaded before leaving the boot screen.

    EngineState activeState = STATE_BOOT_SEQUENCE;
    int menuHoverIndex = 0;
    float bootTimer = 0.0f;
    float shaderLoadProgress = 0.0f; // 0.0..1.0, drives the boot loading bar
    int shaderLoadStageIndex = 0;    // 0=queued 1=loaded 2=uniforms bound 3=verified

    PlayerVitalMetrics trackingVitals;
    Camera3D playerFPSCamera = { 0 };

    // Track if the forest grid world has been spawned yet
    bool forestWorldSpawned = false;

    SetTargetFPS(systemConfig.fpsCap > 0 ? systemConfig.fpsCap : 60);

    if(smokeTest) {
        SetTargetFPS(60);
        for(int cycle=0;cycle<6;++cycle) {
            Initialize3DViewport(playerFPSCamera);
            for(int frame=0;frame<180;++frame) {
                int view=frame/30;
                if(frame==0) SetWindowSize(1280,720);
                if(frame==60) SetWindowSize(640,480);
                if(frame==120) SetWindowSize(1280,720);
                ExecuteGameplayFrame(playerFPSCamera,trackingVitals,systemConfig);
                PrepareValidationView(playerFPSCamera,view);
                BeginDrawing(); ClearBackground(BLACK);
                Render3DWorld(playerFPSCamera,trackingVitals);
                if(view==5) { ClearBackground({8,14,24,255}); RenderInEngineMenus(STATE_MAIN_MENU,systemConfig,0,GetScreenWidth(),GetScreenHeight()); }
                else Draw2DHeadsUpDisplay(trackingVitals,GetScreenWidth(),GetScreenHeight());
                EndDrawing();
                if(cycle==0 && frame%30==20) TakeScreenshot(TextFormat("validation-%d.png",view));
            }
            UnloadEngineAudio();
        }
        UnloadMusicStream(menuMusic); CloseAudioDevice(); UnloadReadableFont(); CloseWindow(); return 0;
    }
    while (activeState != STATE_EXIT && !WindowShouldClose()) {
        // Stream update isolation: menu music only outside gameplay
        if (activeState != STATE_GAMEPLAY) {
            UpdateMusicStream(menuMusic);
        }

        int checkWidth = GetTargetWidth(systemConfig.selectedRes);
        int checkHeight = GetTargetHeight(systemConfig.selectedRes);
        if (checkWidth != currentWidth || checkHeight != currentHeight) {
            currentWidth = checkWidth;
            currentHeight = checkHeight;
            SetWindowSize(currentWidth, currentHeight);
            // Reinitialize viewport on resize
            if (activeState == STATE_GAMEPLAY && forestWorldSpawned) {
                playerFPSCamera = { 0 };
            }
        }

        // --- TICK PROCESS CONTROLS (INPUT INTERCEPTION) ---
#if DEV_BUILD
        if(IsKeyPressed(KEY_ESCAPE)) { SaveGameConfig(systemConfig); break; }
#endif
        // Demo Escape navigates back; explicit Exit always quits.
        if (IsKeyPressed(KEY_ESCAPE) && !storyDB.isHackingActive) {
            activeState = STATE_MAIN_MENU;
            EnableCursor();
            menuHoverIndex = 0;
            if (forestWorldSpawned) {
                UnloadEngineAudio();
                forestWorldSpawned = false;
                PlayMusicStream(menuMusic);
                SetMusicVolume(menuMusic, systemConfig.audioVolumeMenu / 100.0f);
            }
            // Do NOT break - just transition state, let the main loop handle it
            // break;  // Removed: this was exiting the entire while loop
        }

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
            case STATE_BOOT_SEQUENCE: {
                // Clamp frame time so a hitch/lag spike can't make the bar jump ahead
                float bootFrameTime = GetFrameTime();
                if (bootFrameTime > 0.05f) bootFrameTime = 0.05f;
                bootTimer += bootFrameTime;
                // Loading bar fills slowly over SHADER_LOAD_DURATION seconds
                shaderLoadProgress = bootTimer / SHADER_LOAD_DURATION;
                if (shaderLoadProgress > 1.0f) shaderLoadProgress = 1.0f;

                // Advance one real loading stage each time the bar crosses a
                // threshold, so each step runs exactly once:
                //   25% load+compile -> 50% bind uniforms -> 75% verify on GPU
                if (!shaderLoaded && shaderLoadStageIndex == 0 && shaderLoadProgress >= 0.25f) {
                    shaderLoadStage = "COMPILING SHADER...";
                    postProcessShader = LoadShader(nullptr, "postprocess.frag");
                    shaderLoadStageIndex = 1;
                }
                else if (!shaderLoaded && shaderLoadStageIndex == 1 && shaderLoadProgress >= 0.50f) {
                    shaderLoadStage = "BINDING UNIFORMS...";
                    float exposureVal = 1.15f;
                    SetShaderValue(postProcessShader, GetShaderLocation(postProcessShader, "exposure"), &exposureVal, SHADER_UNIFORM_FLOAT);
                    shaderLoadStageIndex = 2;
                }
                else if (!shaderLoaded && shaderLoadStageIndex == 2 && shaderLoadProgress >= 0.75f) {
                    if (IsShaderValid(postProcessShader)) {
                        shaderLoadStage = "SHADER READY";
                    }
                    else {
                        // Fall back gracefully: run without post-processing
                        shaderLoadStage = "SHADER FAILED - POST FX OFF";
                        usePostProcess = false;
                    }
                    shaderLoaded = true;
                }
                if (shaderLoadProgress < 0.25f) shaderLoadStage = "LOADING SHADER FILE...";

                // Never leave boot before the shader has finished loading
                if ((bootTimer > SHADER_LOAD_DURATION && shaderLoaded) || (IsKeyPressed(KEY_ENTER) && shaderLoaded)) {
                    std::cout << "[STATE] Before transition: BOOT_SEQUENCE -> MAIN_MENU" << std::endl;
                    TraceLog(LOG_INFO, "[STATE] Switching to STATE_MAIN_MENU");
                    activeState = STATE_MAIN_MENU;
                    EnableCursor();
                    std::cout << "[STATE] After transition: now in MAIN_MENU" << std::endl;
                }
                break;
            }

            case STATE_MAIN_MENU: {
                // Guaranteed STATE_MENU frame rendering inside the state-machine case block.
                // Input handling and audio updates remain non-blocking every frame.
                EngineState beforeMenuState = activeState;
                UpdateMenuState(activeState, systemConfig, menuHoverIndex);

                if (activeState == STATE_OPTIONS_MENU && beforeMenuState != STATE_OPTIONS_MENU) {
                    std::cout << "[STATE] Before transition: MAIN_MENU -> OPTIONS_MENU" << std::endl;
                    std::cout << "[STATE] After transition: now in OPTIONS_MENU (non-blocking)" << std::endl;
                }
                // Only bootstrap the 3D world arrays when the player explicitly selects Play!
                if (activeState == STATE_GAMEPLAY && !forestWorldSpawned) {
                    std::cout << "[STATE] Before transition: MAIN_MENU -> GAMEPLAY" << std::endl;
                    TraceLog(LOG_INFO, "[STATE-BREADCRUMB] Switching to STATE_GAMEPLAY, initializing 3D viewport");
                    StopMusicStream(menuMusic);
                    trackingVitals = {};
                    Initialize3DViewport(playerFPSCamera);
                    forestWorldSpawned = true;
                    DisableCursor();
                    std::cout << "[STATE] After transition: now in GAMEPLAY" << std::endl;
                }

                // Render the main menu frame immediately in this case to prevent white/unresponsive windows.
                if (activeState == STATE_MAIN_MENU) {
                    BeginDrawing();
                    ClearBackground(BLACK);
                    ReadableText("AETHER // MAIN MENU", 100, 100, 20, RAYWHITE);
                    RenderInEngineMenus(activeState, systemConfig, menuHoverIndex, currentWidth, currentHeight);
                    EndDrawing();
                    TraceLog(LOG_INFO, "[MENU] Rendering frame...");
                    continue; // Skip generic draw pipeline for this frame (already rendered).
                }
                break;
            }

            case STATE_OPTIONS_MENU: {
                // Options menu is a standard, non-blocking per-frame branch:
                // handle input once, draw once (below), and return to the main loop.
                UpdateMusicStream(menuMusic); // keep audio stream alive every options frame

                // Save button UI/logic: click or press S to save current options and return to main menu.
                // Mouse is polled every frame in 2D screen-space (Options UI is rendered after any 3D blocks).
                {
                    int boxW = (currentWidth > 1280) ? 800 : 600;
                    int boxH = (currentHeight > 720) ? 450 : 340;
                    int boxX = (currentWidth - boxW) / 2;
                    int boxY = (currentHeight - boxH) / 2;
                    Rectangle saveButton = {
                        (float)(boxX + boxW - 220),
                        (float)(boxY + boxH - 70),
                        180.0f,
                        36.0f
                    };
                    Vector2 mousePos = GetMousePosition();
                    bool mouseOverSave = CheckCollisionPointRec(mousePos, saveButton);
                    if ((mouseOverSave && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) || IsKeyPressed(KEY_S)) {
                        std::cout << "[STATE] Before transition: OPTIONS_MENU -> MAIN_MENU (Save)" << std::endl;
                        SaveGameConfig(systemConfig);
                        SetMusicVolume(menuMusic, systemConfig.audioVolumeMenu / 100.0f);
                        PlayMenuClick();
                        std::cout << "[OPTIONS] Saved & applied: audioVolumeMenu=" << systemConfig.audioVolumeMenu
                                  << ", subtitles=" << (systemConfig.subtitles ? "ON" : "OFF")
                                  << ", difficulty=" << (systemConfig.selectedDifficulty == GameConfig::EASY ? "EASY"
                                                        : (systemConfig.selectedDifficulty == GameConfig::MEDIUM ? "MEDIUM" : "HARD"))
                                  << std::endl;
                        activeState = STATE_MAIN_MENU;
                        menuHoverIndex = 0;
                        std::cout << "[STATE] After transition: now in MAIN_MENU" << std::endl;
                        break;
                    }
                }

                // Single-pass input/update for options; no local blocking loops.
                UpdateMenuState(activeState, systemConfig, menuHoverIndex);
                if (activeState == STATE_MAIN_MENU) {
                    std::cout << "[STATE] After transition: OPTIONS_MENU returned to MAIN_MENU" << std::endl;
                }
                break;
            }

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
                // ESC from gameplay safely returns to main menu
                if (IsKeyPressed(KEY_ESCAPE)) {
                    activeState = STATE_MAIN_MENU;
                    menuHoverIndex = 0;
                    if (forestWorldSpawned) {
                        UnloadEngineAudio();
                        forestWorldSpawned = false;
                        PlayMusicStream(menuMusic);
                        SetMusicVolume(menuMusic, systemConfig.audioVolumeMenu / 100.0f);
                    }
                    DisableCursor();
                    break;
                }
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
                    }
                    else if (menuHoverIndex == 1) {
                        // Return to main menu and reset the run instance
                        UnloadEngineAudio();
                        forestWorldSpawned = false;
                        PlayMusicStream(menuMusic);
                        SetMusicVolume(menuMusic, systemConfig.audioVolumeMenu / 100.0f);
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
            // Draw subtle grid background for boot sequence
            for (int i = 0; i < currentWidth; i += 50) DrawLine(i, 0, i, currentHeight, (Color){ 0, 20, 0, 10 });
            for (int j = 0; j < currentHeight; j += 50) DrawLine(0, j, currentWidth, j, (Color){ 0, 20, 0, 10 });
            ReadableText(">> INITIALIZING AETHER_OS V.06...", 80, currentHeight / 2 - 40, 16, GREEN);
            if (bootTimer > 1.0f) ReadableText(">> CORE MODULES READY FOR SECURE DEPLOYMENT... [OK]", 80, currentHeight / 2 - 10, 14, LIME);
            if (shaderLoaded) ReadableText("[ PRESS ENTER TO ACCREDIT THREAD HOOKS ]", 80, currentHeight / 2 + 40, 12, WHITE);

            // --- SHADER LOADING BAR ---
            {
                int barW = currentWidth - 160; if (barW > 520) barW = 520; if (barW < 200) barW = 200;
                int barH = 18;
                int barX = (currentWidth - barW) / 2;
                int barY = currentHeight / 2 + 80;
                int percent = (int)(shaderLoadProgress * 100.0f);
                ReadableText("LOADING SHADER: POSTPROCESS.FRAG", barX, barY - 22, 12, LIME);
                ReadableText(shaderLoadStage, barX, barY + barH + 8, 11, WHITE);
                DrawRectangle(barX, barY, barW, barH, (Color){ 0, 30, 0, 255 });
                DrawRectangle(barX, barY, (int)(barW * shaderLoadProgress), barH, LIME);
                DrawRectangleLines(barX, barY, barW, barH, GREEN);
                char percentText[8];
                // Format percent without pulling in <cstdio> formatting helpers
                percentText[0] = (char)('0' + (percent / 100));
                percentText[1] = (char)('0' + ((percent / 10) % 10));
                percentText[2] = (char)('0' + (percent % 10));
                percentText[3] = '%'; percentText[4] = '\0';
                ReadableText(percentText, barX + barW + 10, barY + 2, 12, LIME);
            }
        }
        else if (activeState == STATE_MAIN_MENU || activeState == STATE_GRAPHICS_CONFIG || activeState == STATE_OPTIONS_MENU) {
            if (activeState == STATE_MAIN_MENU) {
                // Main menu (STATE_MENU): ensure high-contrast background and visible UI every frame.
                ClearBackground(BLACK);
                TraceLog(LOG_INFO, "[MENU] Rendering frame...");
            } else {
                // Keep dark terminal-style background for options/graphics screens.
                ClearBackground({ 10, 14, 12, 255 });
            }

            // Render wide-angle minimalist cyberpunk terminal workspace background
            // Vector wireframe grid perspectives (high-contrast on dark background)
            int timerInt = (int)(bootTimer * 30);
            for (int i = 0; i < currentWidth; i += 50) DrawLine(i, 0, i, currentHeight, (Color){ 0, 60, 0, 40 });
            for (int j = 0; j < currentHeight; j += 50) DrawLine(0, j, currentWidth, j, (Color){ 0, 60, 0, 40 });
            // Faint, glowing code matrix lines
            for (int i = 0; i < currentWidth; i += 30) {
                unsigned char hue = (unsigned char)(timerInt % 256);
                DrawLineV({ (float)i, 0 }, { (float)i, (float)currentHeight }, (Color){ 0, (unsigned char)(80 + hue / 4), 0, 35 });
            }
            for (int j = 0; j < currentHeight; j += 30) {
                unsigned char hue = (unsigned char)(timerInt % 256);
                DrawLineV({ 0, (float)j }, { (float)currentWidth, (float)j }, (Color){ 0, (unsigned char)(80 + hue / 4), 0, 35 });
            }

            // Render menu/UI in 2D screen space using Raylib default DrawText font.
            RenderInEngineMenus(activeState, systemConfig, menuHoverIndex, currentWidth, currentHeight);
        }
        else if (activeState == STATE_GAMEPLAY || activeState == STATE_PAUSED) {
            if (usePostProcess && (sceneTarget.texture.width != currentWidth || sceneTarget.texture.height != currentHeight)) {
                if (sceneTarget.id) UnloadRenderTexture(sceneTarget);
                sceneTarget = LoadRenderTexture(currentWidth, currentHeight);
                if (!IsRenderTextureValid(sceneTarget)) usePostProcess = false;
            }
            if (usePostProcess) BeginTextureMode(sceneTarget);
            Render3DWorld(playerFPSCamera, trackingVitals);
            if (usePostProcess) {
                EndTextureMode();
                BeginShaderMode(postProcessShader);
                DrawTextureRec(sceneTarget.texture, { 0, 0, (float)currentWidth, -(float)currentHeight }, { 0, 0 }, WHITE);
                EndShaderMode();
            }
            if (activeState == STATE_GAMEPLAY) Draw2DHeadsUpDisplay(trackingVitals, currentWidth, currentHeight);
            else RenderInEngineMenus(activeState, systemConfig, menuHoverIndex, currentWidth, currentHeight);
        }
        else if (activeState == STATE_CREDITS) {
            DrawEndCredits(currentWidth, currentHeight);
        }
        if(activeState!=STATE_GAMEPLAY) SetGameplayAudioActive(false);
        EndDrawing();
    }

    SaveGameConfig(systemConfig);
    if (sceneTarget.id) UnloadRenderTexture(sceneTarget);

    // Cleanup shader (only if it was actually loaded during boot)
    if (shaderLoaded && IsShaderValid(postProcessShader)) {
        UnloadShader(postProcessShader);
    }

    if (forestWorldSpawned) {
        UnloadEngineAudio();
    }
    UnloadMusicStream(menuMusic);
    CloseAudioDevice();
    UnloadReadableFont(); CloseWindow();

    return 0;
}