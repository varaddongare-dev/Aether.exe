#include "MysteryDatabase.hpp"
#include <cmath>
#include <cstdlib>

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

    targetSecretFrequency = (rand() % 100) + 1;
    minigameInitialized = false;
    terminalStatusMessage = "MAINFRAME INITIALIZED: Awaiting sensor inputs...";

    archives.clear();

    // Fill data clusters at forest tree coordinates
    NarrativeClue clueAlpha;
    clueAlpha.forensicTag = "LOG_DATA_ALPHA";
    clueAlpha.itemDisplayName = "Data Cluster Alpha";
    clueAlpha.textLogContent = "FREQUENCY CORRECTION: Target is ABOVE 25.";
    clueAlpha.worldPosition = (Vector3){ -45.0f, 0.0f, -60.0f };
    clueAlpha.isDiscovered = false;

    NarrativeClue clueBeta;
    clueBeta.forensicTag = "LOG_DATA_BETA";
    clueBeta.itemDisplayName = "Data Cluster Beta";
    clueBeta.textLogContent = "DECRYPTION KEY OFFSET: Target frequency is an ODD integer.";
    clueBeta.worldPosition = (Vector3){ 70.0f, 0.0f, 35.0f };
    clueBeta.isDiscovered = false;

    NarrativeClue clueGamma;
    clueGamma.forensicTag = "LOG_DATA_GAMMA";
    clueGamma.itemDisplayName = "Data Cluster Gamma";
    clueGamma.textLogContent = "FINAL TELEMETRY: Central structural sector node threshold matches inputs.";
    clueGamma.worldPosition = (Vector3){ -10.0f, 0.0f, 85.0f };
    clueGamma.isDiscovered = false;

    archives.push_back(clueAlpha);
    archives.push_back(clueBeta);
    archives.push_back(clueGamma);
}

bool MysteryDatabase::AllEvidenceSecured() const {
    for (const auto& clue : archives) {
        if (!clue.isDiscovered) return false;
    }
    return true;
}

void MysteryDatabase::EvaluateProximityScanner(Vector3 playerPos) {
    if (AllEvidenceSecured()) {
        currentHUDMessage = "ALL FOREST CLUES SECURED. Terminal lock opened. Press [E] to crack system frequency.";
    }

    for (auto& clue : archives) {
        if (!clue.isDiscovered) {
            float dist = sqrt(pow(playerPos.x - clue.worldPosition.x, 2) + pow(playerPos.z - clue.worldPosition.z, 2));

            if (dist < 3.0f) {
                currentHUDMessage = "CLUE DETECTED on tree matrices. Press [E] to execute data pull.";
                if (IsKeyPressed(KEY_E) && !isHackingActive) {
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
        terminalStatusMessage = "ACCESS VIOLATION: Secure all 3 data nodes on tree coordinates first!";
        if (IsKeyPressed(KEY_ESCAPE)) { isHackingActive = false; }
        return;
    }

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
            gameWonState = true;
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

    // Frosted-glassmorphic overlay with neon lime-green border
    int boxW = 620;
    int boxH = 380;
    int boxX = (screenW - boxW) / 2;
    int boxY = (screenH - boxH) / 2;
    // Frosted glass background with slight blur effect
    DrawRectangle(boxX, boxY, boxW, boxH, (Color){ 10, 20, 15, 180 });    // Neon lime-green border with inner glow
    DrawRectangleLinesEx({ (float)boxX, (float)boxY, (float)boxW, (float)boxH }, 4.0f, (Color){ 0, 255, 0, 255 });    // Inner subtle gradient bar at top
    DrawRectangle(boxX, boxY, boxW, 30, (Color){ 0, 50, 20, 200 });    DrawText("IN-ENGINE CORE DECRYPTION MODULE v2.0", boxX + 15, boxY + 8, 12, (Color){ 0, 255, 0 });
    DrawText("--- CORE FORENSIC DISK CACHE MAPS ---", boxX + 30, boxY + 50, 11, (Color){ 0, 200, 0 });    int yOff = 75;    for (const auto& clue : archives) {        if (clue.isDiscovered) {            DrawText(clue.textLogContent.c_str(), boxX + 30, boxY + yOff, 11, (Color){ 0, 255, 0 });        }        else {            DrawText("[ LOG SECURED LOCK: LOCATE TARGET POSITION ON FOREST TREE ]", boxX + 30, boxY + yOff, 11, (Color){ 100, 255, 100 });        }        yOff += 30;    }    DrawLine(boxX + 20, boxY + yOff + 10, boxX + boxW - 20, boxY + yOff + 10, (Color){ 0, 255, 0 });    // Minigame system interactive control prompts    DrawText(terminalStatusMessage.c_str(), boxX + 30, boxY + 230, 11, (Color){ 0, 255, 0 });
    DrawText("ENTER FREQUENCY VALUE (1-100):", boxX + 30, boxY + 270, 12, WHITE);    // Input field background with glass effect
    DrawRectangle(boxX + 410, boxY + 265, 150, 24, (Color){ 0, 30, 0, 200 });
    DrawRectangleLines(boxX + 410, boxY + 265, 150, 24, (Color){ 0, 255, 0 });
    DrawText(playerInputBuffer.c_str(), boxX + 420, boxY + 270, 13, (Color){ 0, 255, 0 });    // Blinking cursor effect
    if (((int)(GetTime() * 2.0f) % 2) == 0) {        int tw = MeasureText(playerInputBuffer.c_str(), 13);        DrawText("|", boxX + 420 + tw, boxY + 268, 13, (Color){ 0, 255, 0 });    }    DrawText(("[ ATTEMPTS REMAINING: " + std::to_string(dynamicTries) + " ]").c_str(), boxX + 30, boxY + 310, 12, RED);    DrawText("Commands: [ENTER] Validate   [ESC] Sever Remote Deck Thread", boxX + 30, boxY + 350, 11, GRAY);}


void MysteryDatabase::UnloadDatabaseAssets() {
    UnloadSound(extractionSound);
}