#ifndef SYSTEM_OS_HPP
#define SYSTEM_OS_HPP

#include <string>
#include <vector>

enum EngineState {
    STATE_BOOT_SEQUENCE,
    STATE_MAIN_MENU,
    STATE_OPTIONS_MENU,
    STATE_GRAPHICS_CONFIG,
    STATE_GAMEPLAY,
    STATE_PAUSED,
    STATE_EXIT,
    STATE_CREDITS
};

struct GameConfig {
    enum Difficulty { EASY, MEDIUM, HARD };
    Difficulty selectedDifficulty = EASY;
    bool hasCompletedGameOnce = false;

    bool subtitles = false;
    int audioVolumeMenu = 50;      // 0..100 percentage
    int audioVolumeChase = 50;     // 0..100 percentage
    int audioVolumeSfx = 50;       // 0..100 percentage

    int fpsCap = 60;              
    bool vSync = true;            
    bool retroCRTFilter = true;   
    bool audioStaticNoise = true; 
    bool borderlessMode = false;

    enum class WindowMode { WINDOWED, FULLSCREEN, BORDERLESS };
    WindowMode windowMode = WindowMode::WINDOWED;

    
    enum class ResolutionMode { RES_640x480, RES_1024x768, RES_1280x720, RES_1920x1080 };
    ResolutionMode selectedRes = ResolutionMode::RES_1024x768; 
};

inline int GetTargetWidth(GameConfig::ResolutionMode res) {
    if (res == GameConfig::ResolutionMode::RES_640x480) return 640;
    if (res == GameConfig::ResolutionMode::RES_1280x720) return 1280;
    if (res == GameConfig::ResolutionMode::RES_1920x1080) return 1920;
    return 1024; 
}

inline int GetTargetHeight(GameConfig::ResolutionMode res) {
    if (res == GameConfig::ResolutionMode::RES_640x480) return 480;
    if (res == GameConfig::ResolutionMode::RES_1280x720) return 720;
    if (res == GameConfig::ResolutionMode::RES_1920x1080) return 1080;
    return 768; 
}

void PlayMenuClick();
void ToggleWindowMode(GameConfig::WindowMode mode);
bool SaveGameConfig(const GameConfig& config);
void LoadGameConfig(GameConfig& config);
void UpdateMenuState(EngineState& currentState, GameConfig& config, int& hoveredOption);
void RenderInEngineMenus(EngineState currentState, const GameConfig& config, int hoveredOption, int screenW, int screenH);

struct OptionsMenuItem {
    std::string label;
    std::string value;
    bool isToggle;
    int valueIndex;
};

std::string getResolutionString(GameConfig::ResolutionMode res);
void RenderOptionsMenu(EngineState currentState, const GameConfig& config, int hoveredOption, int screenW, int screenH, const OptionsMenuItem items[], int itemCount);

#endif 