#include "MysteryDatabase.hpp"
#include <cmath>
#include <cstdlib>

void MysteryDatabase::InitializeStoryData() {
    currentHUDMessage = "SCANNER ACTIVE: Traverse the deep forest grid clusters to trace broken data nodes.";
    extractionSound = LoadSound("assets/extract.wav");

    targetSecretFrequency = (rand() % 100) + 1;
    minigameInitialized = false;
    terminalStatusMessage = "MAINFRAME INITIALIZED: Awaiting sensor inputs...";

    archives.clear();
    
    // Explicitly filling every structural string and layout metric field in the correct order
    NarrativeClue clueAlpha;
    clueAlpha.forensicTag = "LOG_DATA_ALPHA";
    clueAlpha.itemDisplayName = "Data Cluster Alpha";
    clueAlpha.textLogContent = "FREQUENCY CORRECTION: Target is ABOVE 25. Core parameters shifting.";
    clueAlpha.worldPosition = (Vector3){ -45.0f, 0.0f, -60.0f };
    clueAlpha.isDiscovered = false;

    NarrativeClue clueBeta;
    clueBeta.forensicTag = "LOG_DATA_BETA";
    clueBeta.itemDisplayName = "Data Cluster Beta";
    clueBeta.textLogContent = "DECRYPTION KEY OFFSET: Target frequency signature is an ODD integer value.";
    clueBeta.worldPosition = (Vector3){ 70.0f, 0.0f, 35.0f };
    clueBeta.isDiscovered = false;

    NarrativeClue clueGamma;
    clueGamma.forensicTag = "LOG_DATA_GAMMA";
    clueGamma.itemDisplayName = "Data Cluster Gamma";
    clueGamma.textLogContent = "FINAL TELEMETRY: The central structural sector node threshold matches raw inputs.";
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
        currentHUDMessage = "ALL FOREST CLUES SECURED. Central terminal lock opened. Press [E] to crack system frequency.";
    }

    for (auto& clue : archives) {
        if (!clue.isDiscovered) {
            float dist = sqrt(pow(playerPos.x - clue.worldPosition.x, 2) + pow(playerPos.z - clue.worldPosition.z, 2));
            
            if (dist < 3.0f) {
                currentHUDMessage = "CLUE DETECTED ON TREE MATRICES. Press [E] to execute data pull.";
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
        terminalStatusMessage = "ACCESS VIOLATION: Secure all 3 data nodes hidden on tree coordinates first!";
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
        } else {
            dynamicTries--;
            if (dynamicTries <= 0) {
                terminalStatusMessage = "CRITICAL FAIL: System lockout. Core target frequency was: " + std::to_string(targetSecretFrequency);
            } else {
                
                std::string directionMessage = (playerGuess < targetSecretFrequency) ? "TOO LOW" : "TOO HIGH";
                
                if (dynamicTries <= 2) {
                    
                    int lowBound = targetSecretFrequency - (rand() % 6 + 2);
                    int highBound = targetSecretFrequency + (rand() % 6 + 2);
                    if (lowBound < 1) lowBound = 1;
                    if (highBound > 100) highBound = 100;
                    
                    terminalStatusMessage = "SIGNAL RE-ANALYSIS: [" + directionMessage + "]. Signal localized tightly between " + std::to_string(lowBound) + " and " + std::to_string(highBound) + "!";
                } else {
                    terminalStatusMessage = "SIGNAL DESYNC: Value [" + std::to_string(playerGuess) + "] is " + directionMessage + ". Modulate spectrum parameters.";
                }
            }
        }
    }
}

void MysteryDatabase::DrawEmbeddedTerminal(int screenW, int screenH) {
    if (!isHackingActive) return;

    DrawRectangle(0, 0, screenW, screenH, (Color){ 5, 12, 8, 235 });

    int boxW = 620;
    int boxH = 380;
    int boxX = (screenW - boxW) / 2;
    int boxY = (screenH - boxH) / 2;

    DrawRectangle(boxX, boxY, boxW, boxH, BLACK);
    DrawRectangleLines(boxX, boxY, boxW, boxH, LIME);
    DrawRectangle(boxX, boxY, boxW, 30, (Color){ 0, 50, 20, 255 });
    DrawText("IN-ENGINE CORE DECRYPTION MODULE v2.0", boxX + 15, boxY + 8, 12, LIME);

   
    DrawText("--- CORE FORENSIC DISK CACHE MAPS ---", boxX + 30, boxY + 50, 11, GREEN);
    int yOff = 75;
    for (const auto& clue : archives) {
        if (clue.isDiscovered) {
            DrawText(clue.textLogContent.c_str(), boxX + 30, boxY + yOff, 11, WHITE);
        } else {
            DrawText("[ LOG SECURED LOCK: LOCATE TARGET POSITION ON SPECIFIC FOREST TREE ]", boxX + 30, boxY + yOff, 11, RAYWHITE);
        }
        yOff += 30;
    }

    DrawLine(boxX + 20, boxY + yOff + 10, boxX + boxW - 20, boxY + yOff + 10, GREEN);

    // Minigame system interactive control prompts
    DrawText(terminalStatusMessage.c_str(), boxX + 30, boxY + 230, 11, LIME);
    DrawText("ENTER FREQUENCY INTERPOLATION VALUE (1-100):", boxX + 30, boxY + 270, 12, WHITE);

    DrawRectangle(boxX + 410, boxY + 265, 150, 24, (Color){ 0, 30, 0, 255 });
    DrawRectangleLines(boxX + 410, boxY + 265, 150, 24, GREEN);
    DrawText(playerInputBuffer.c_str(), boxX + 420, boxY + 270, 13, LIME);

    if (((int)(GetTime() * 3.0f) % 2) == 0) {
        int tw = MeasureText(playerInputBuffer.c_str(), 13);
        DrawText("|", boxX + 420 + tw, boxY + 268, 13, GREEN);
    }

    DrawText(("[ ATTEMPTS MATRIX REMAINING: " + std::to_string(dynamicTries) + " ]").c_str(), boxX + 30, boxY + 310, 12, RED);
    DrawText("Commands: [ENTER] Validate Spec   [ESC] Sever Remote Deck Thread Connection", boxX + 30, boxY + 350, 11, GRAY);
}

void MysteryDatabase::UnloadDatabaseAssets() {
    UnloadSound(extractionSound);
}