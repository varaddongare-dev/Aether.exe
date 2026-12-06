#ifndef MYSTERY_DATABASE_HPP
#define MYSTERY_DATABASE_HPP

#include <string>
#include <vector>
#include "raylib.h"

struct NarrativeClue {
    std::string forensicTag;
    std::string itemDisplayName;
    std::string textLogContent;
    Vector3 worldPosition;
    bool isDiscovered;
};

class MysteryDatabase {
private:
    std::vector<NarrativeClue> archives;
    std::string currentHUDMessage;
    Sound extractionSound;

    int targetSecretFrequency;
    int currentGuessAttempt;
    bool minigameInitialized;
    std::string terminalStatusMessage;

    // Save game state tracking
    bool hasSavedGame;
    float saveGameTimestamp;

public:
    // In-game terminal hacking states
    int phase=1;
    bool testimony[4]={false,false,false,false};
    bool routeDecoded=false;
    bool isHackingActive = false;
    std::string playerInputBuffer = "";
    int dynamicTries = 5;
    std::string terminalStatusMessageDisplay = "";

    MysteryDatabase();

    void InitializeStoryData();
    void EvaluateProximityScanner(Vector3 playerPos);
    void UpdateEmbeddedTerminal(bool& gameWonState); // new non-blocking update
    void DrawEmbeddedTerminal(int screenW, int screenH); // New UI renderer
    void UnloadDatabaseAssets();

    // Save/Load system
    void SaveGame(const char* filename);
    bool LoadGame(const char* filename);
    bool HasSavedGame() const;

    const std::vector<NarrativeClue>& GetArchives() const { return archives; }
    std::string GetHUDMessage() const { return currentHUDMessage; }
    bool AllEvidenceSecured() const;
};

#endif // MYSTERY_DATABASE_HPP