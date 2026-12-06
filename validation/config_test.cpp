#include "../SystemOS.hpp"
#include <filesystem>
#include <cassert>
#include <iostream>
int main(){
 GameConfig a; a.selectedDifficulty=GameConfig::MEDIUM; a.selectedRes=GameConfig::ResolutionMode::RES_1920x1080;
 a.windowMode=GameConfig::WindowMode::FULLSCREEN;a.subtitles=true;a.audioVolumeMenu=70;
 assert(SaveGameConfig(a));
 std::filesystem::current_path(std::filesystem::temp_directory_path());
 GameConfig b;LoadGameConfig(b);
 assert(b.selectedDifficulty==a.selectedDifficulty && b.selectedRes==a.selectedRes && b.windowMode==a.windowMode && b.subtitles && b.audioVolumeMenu==70);
 a.selectedDifficulty=GameConfig::HARD;assert(SaveGameConfig(a));LoadGameConfig(b);assert(b.selectedDifficulty==GameConfig::HARD);
 std::cout<<"Settings round-trip and replacement passed across working directories.\n";
}
