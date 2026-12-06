#include "MysteryDatabase.hpp"
#include <cmath>
#include <algorithm>
#include <cstdlib>
#include "GameUI.hpp"

MysteryDatabase::MysteryDatabase()
    : archives(), currentHUDMessage(), extractionSound{},
      targetSecretFrequency(0), currentGuessAttempt(0),
      minigameInitialized(false), terminalStatusMessage(),
      hasSavedGame(false), saveGameTimestamp(0.0f) {
}

// Single global instance referenced as `extern MysteryDatabase storyDB;`
// in main.cpp and HorrorEngine.cpp. It was previously declared extern
// everywhere but never defined, which made linking Aether.exe fail.
MysteryDatabase storyDB;

void MysteryDatabase::InitializeStoryData() {
    currentHUDMessage = "SCANNER ACTIVE: Traverse the forest to locate data clusters.";

    extractionSound = LoadSound("assets/audio/extract.wav");

    targetSecretFrequency = 27 + 2*(rand()%32);
    dynamicTries = 5;
    playerInputBuffer.clear();
    isHackingActive = false;
    minigameInitialized = false;
    terminalStatusMessage = "MAINFRAME INITIALIZED: Awaiting sensor inputs...";

    phase=1; routeDecoded=false; for(bool& heard:testimony) heard=false;
    archives.clear();

    // Fill data clusters at forest tree coordinates
    NarrativeClue clueAlpha;
    clueAlpha.forensicTag = "LOG_DATA_ALPHA";
    clueAlpha.itemDisplayName = "Victim ledger";
    clueAlpha.textLogContent = "Outer-block arrows repeat every third tree. His route is deliberate. Code ABOVE 25.";
    clueAlpha.worldPosition = (Vector3){ -110.0f, 0.0f, -100.0f };
    clueAlpha.isDiscovered = false;

    NarrativeClue clueBeta;
    clueBeta.forensicTag = "LOG_DATA_BETA";
    clueBeta.itemDisplayName = "Witness statement";
    clueBeta.textLogContent = "Paired notches match the warning: follow the ODD marks, not the radio.";
    clueBeta.worldPosition = (Vector3){ 20.0f, 0.0f, 0.0f };
    clueBeta.isDiscovered = false;

    NarrativeClue clueGamma;
    clueGamma.forensicTag = "LOG_DATA_GAMMA";
    clueGamma.itemDisplayName = "Aether's confession";
    clueGamma.textLogContent = "Mirror marks are a decoy. Trust the inward notch. Route code lies between " + std::to_string(targetSecretFrequency-1) + " and " + std::to_string(targetSecretFrequency+1) + ".";
    clueGamma.worldPosition = (Vector3){ 40.0f, 0.0f, 20.0f };
    clueGamma.isDiscovered = false;

    archives.push_back(clueAlpha);
    archives.push_back(clueBeta);
    archives.push_back(clueGamma);
    archives.push_back({"LAST_LIGHT","Last light route","The inward arrows converge at the north crossing (0, 100). Decode at the console, then intercept before dawn.",{0,0,100},false});
}

bool MysteryDatabase::AllEvidenceSecured() const {
    for (const auto& clue : archives) {
        if (!clue.isDiscovered) return false;
    }
    return true;
}

void MysteryDatabase::EvaluateProximityScanner(Vector3 playerPos) {
    currentHUDMessage = "Search the marked evidence sites. E to examine.";
    if (AllEvidenceSecured()) {
        currentHUDMessage = "ALL FOREST CLUES SECURED. Terminal lock opened. Press [E] to crack system frequency.";
    }

    for (auto& clue : archives) {
        int act=(int)(&clue-archives.data());
        if(act>=phase) continue;
        if (!clue.isDiscovered) {
            float dist = sqrt(pow(playerPos.x - clue.worldPosition.x, 2) + pow(playerPos.z - clue.worldPosition.z, 2));

            if (dist < 3.0f) {
                currentHUDMessage = "Bark markings found. Cross-check a witness in this act, then press E.";
                if (IsKeyPressed(KEY_E) && !isHackingActive && (act==0 || testimony[act])) {
                    clue.isDiscovered = true;
                    PlaySound(extractionSound);
                }
            }
        }
    }
}

void MysteryDatabase::UpdateEmbeddedTerminal(bool& gameWonState) {
    if (!isHackingActive) return;

    if (!AllEvidenceSecured()) {
        terminalStatusMessage = "ACCESS VIOLATION: Recover all four bark clues and cross-check witnesses first!";
        if (IsKeyPressed(KEY_ESCAPE)) { isHackingActive = false; }
        return;
    }

    if (dynamicTries <= 0) { dynamicTries = 5; terminalStatusMessage = "Review the evidence and try again."; }
    if (!minigameInitialized) {
        terminalStatusMessage = "DECRYPTION ENGINE: Guess the hidden baseline signature number (1-100).";
        minigameInitialized = true;
    }

    int key = GetCharPressed();
    while (key > 0) {
        if ((key >= '0') && (key <= '9') && (playerInputBuffer.length() < 5)) {
            playerInputBuffer += (char)key;
        }
        key = GetCharPressed();
    }

    if (IsKeyPressed(KEY_BACKSPACE) && !playerInputBuffer.empty()) playerInputBuffer.pop_back();
    if (IsKeyPressed(KEY_ESCAPE)) { isHackingActive = false; playerInputBuffer = ""; }

    if (IsKeyPressed(KEY_ENTER) && !playerInputBuffer.empty()) {
        int playerGuess = std::stoi(playerInputBuffer);
        playerInputBuffer = "";

        if (playerGuess == targetSecretFrequency) {
            routeDecoded = true;
            isHackingActive = false;
        }
        else {
            dynamicTries--;

            if (dynamicTries <= 0) {
                terminalStatusMessage = "CRITICAL FAIL: System lockout. Target frequency was: " + std::to_string(targetSecretFrequency);
            }
            else {
                std::string directionMessage = (playerGuess < targetSecretFrequency) ? "TOO LOW" : "TOO HIGH";

                if (dynamicTries <= 2) {
                    int lowBound = targetSecretFrequency - (rand() % 6 + 2);
                    int highBound = targetSecretFrequency + (rand() % 6 + 2);
                    if (lowBound < 1) lowBound = 1;
                    if (highBound > 100) highBound = 100;

                    terminalStatusMessage = "SIGNAL RE-ANALYSIS: [" + directionMessage + "]. Signal localized between " + std::to_string(lowBound) + " and " + std::to_string(highBound) + "!";
                }
                else {
                    terminalStatusMessage = "SIGNAL DESYNC: Value [" + std::to_string(playerGuess) + "] is " + directionMessage + ". Modulate spectrum parameters.";
                }
            }
        }
    }
}void MysteryDatabase::DrawEmbeddedTerminal(int screenW, int screenH) {
    if (!isHackingActive) return;

    float scale=std::min(screenW/1000.0f,screenH/700.0f);
    int w=(int)(860*scale), h=(int)(570*scale),x=(screenW-w)/2,y=(screenH-h)/2;
    DrawRectangle(0,0,screenW,screenH,{0,0,0,170});
    UIPanel({(float)x,(float)y,(float)w,(float)h});
    Color accent={97,220,204,255};
    ReadableText("CLOSE THE CASE",x+24,y+24,(int)(28*scale),accent);
    ReadableText("Decode Aether's trap to end his killing spree.",x+24,y+(int)(66*scale),(int)(18*scale),RAYWHITE);
    int row=y+(int)(110*scale);
    for(const auto& clue:archives) {
        UIWrap(clue.isDiscovered ? clue.textLogContent.c_str() : "MISSING EVIDENCE - search the marked site",x+24,row,w-48,(int)(19*scale),2,clue.isDiscovered ? RAYWHITE : GRAY);
        row+=(int)(55*scale);
    }
    UIWrap(terminalStatusMessage.c_str(),x+24,y+345*scale,w-48,(int)(18*scale),3,accent);
    ReadableText(TextFormat("CODE: %s_",playerInputBuffer.c_str()),x+24,y+(int)(425*scale),(int)(28*scale),RAYWHITE);
    ReadableText(TextFormat("Attempts: %d",dynamicTries),x+24,y+(int)(455*scale),(int)(17*scale),{247,193,105,255});
    ReadableText("ENTER  Submit     ESC  Back to investigation",x+24,y+h-(int)(40*scale),(int)(18*scale),GRAY);
}


void MysteryDatabase::UnloadDatabaseAssets() {
    UnloadSound(extractionSound);
}