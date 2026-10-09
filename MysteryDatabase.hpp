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

public:
    // In-game terminal hacking states
    bool isHackingActive = false;
    std::string playerInputBuffer = "";
    int dynamicTries = 5;
    std::string terminalStatusMessage = "";

    void InitializeStoryData();
    void EvaluateProximityScanner(Vector3 playerPos);
    void UpdateEmbeddedTerminal(bool& gameWonState); // new non-blocking update
    void DrawEmbeddedTerminal(int screenW, int screenH); // New UI renderer
    void UnloadDatabaseAssets();

    const std::vector<NarrativeClue>& GetArchives() const { return archives; }
    std::string GetHUDMessage() const { return currentHUDMessage; }
    bool AllEvidenceSecured() const;
};

#endif // MYSTERY_DATABASE_HPP