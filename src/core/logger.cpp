#include "logger.h"
#include "util.h"

#include <fstream>
#include <cstring>
#include <cstdio>
#include <cstdlib>

// File persistence for savegame.txt and game_summary.txt using primitive variables

// ---------------------------------------------------------------------------
// Private helpers
// ---------------------------------------------------------------------------

// Removes spaces / tabs / line endings from both ends of a string.
static void cleanText(char* s) {
    int n = (int)strlen(s);
    while (n > 0 && (s[n - 1] == '\r' || s[n - 1] == '\n' || s[n - 1] == ' ' || s[n - 1] == '\t')) {
        s[n - 1] = '\0';
        n--;
    }
    int start = 0;
    while (s[start] == ' ' || s[start] == '\t') start++;
    if (start > 0) memmove(s, s + start, strlen(s + start) + 1);
}

static const char* yesNo(bool value) {
    return value ? "YES" : "NO";
}

// ---------------------------------------------------------------------------
// saveGameStateToFile
// Writes one "KEY: value" line per item. Returns false if the file cannot be written.
// ---------------------------------------------------------------------------
bool saveGameStateToFile(const char* filename,
                         int floorNow, int roomNow,
                         int energyLeft, int timeLeft, int points,
                         const char bag[MAX_INVENTORY_CAPACITY], int bagCount,
                         const bool goals[NUM_OBJECTIVES], int tripsLeft,
                         const char roomItems[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                         const int itemCount[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    if (filename == nullptr) return false;

    std::ofstream out(filename);
    if (!out.is_open()) return false;

    out << "FLOOR: " << floorNow << "\n";
    out << "ROOM: " << roomNow << "\n";
    out << "ENERGY: " << energyLeft << "\n";
    out << "TIME: " << timeLeft << "\n";
    out << "SCORE: " << points << "\n";
    out << "EMERGENCY_TRIPS: " << tripsLeft << "\n";

    out << "INVENTORY: ";
    for (int i = 0; i < bagCount && i < MAX_INVENTORY_CAPACITY; i++) out << bag[i];
    out << "\n";

    out << "OBJECTIVES: ";
    for (int i = 0; i < NUM_OBJECTIVES; i++) out << (goals[i] ? '1' : '0');
    out << "\n";

    // What is still lying in every room
    for (int f = 0; f < NUM_FLOORS; f++) {
        for (int r = 0; r < ROOMS_PER_FLOOR; r++) {
            out << "ROOM_" << (f + 1) << "_" << (r + 1) << ": ";
            for (int e = 0; e < itemCount[f][r] && e < MAX_ENTITIES_PER_ROOM; e++) {
                out << roomItems[f][r][e];
            }
            out << "\n";
        }
    }

    out.close();
    return !out.fail();
}

// ---------------------------------------------------------------------------
// loadGameStateFromFile
// Reads everything into temporary variables first. The real game variables are
// changed only if the whole file is valid, so a damaged save cannot break the game.
// ---------------------------------------------------------------------------
bool loadGameStateFromFile(const char* filename,
                           int& floorNow, int& roomNow,
                           int& energyLeft, int& timeLeft, int& points,
                           char bag[MAX_INVENTORY_CAPACITY], int& bagCount,
                           bool goals[NUM_OBJECTIVES], int& tripsLeft,
                           char roomItems[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                           int itemCount[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    if (filename == nullptr) return false;

    std::ifstream in(filename);
    if (!in.is_open()) return false;

    // Temporary copies
    int tmpFloor = 0, tmpRoom = 0, tmpEnergy = -1, tmpTime = -1, tmpScore = 0, tmpTrips = 0;
    char tmpBag[MAX_INVENTORY_CAPACITY];
    int tmpBagCount = 0;
    bool tmpGoals[NUM_OBJECTIVES] = { false };
    char tmpItems[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM];
    int tmpCounts[NUM_FLOORS][ROOMS_PER_FLOOR] = { { 0 } };
    bool roomSeen[NUM_FLOORS][ROOMS_PER_FLOOR] = { { false } };
    bool goalsSeen = false;

    for (int i = 0; i < MAX_INVENTORY_CAPACITY; i++) tmpBag[i] = ENT_NONE;
    for (int f = 0; f < NUM_FLOORS; f++)
        for (int r = 0; r < ROOMS_PER_FLOOR; r++)
            for (int e = 0; e < MAX_ENTITIES_PER_ROOM; e++) tmpItems[f][r][e] = ENT_NONE;

    char line[MAX_LINE_LEN];
    while (in.getline(line, MAX_LINE_LEN)) {
        char* colon = strchr(line, ':');
        if (colon == nullptr) continue;

        *colon = '\0';
        char* key = line;
        char* value = colon + 1;
        cleanText(key);
        cleanText(value);

        if (strcmp(key, "FLOOR") == 0) {
            tmpFloor = atoi(value);
        } else if (strcmp(key, "ROOM") == 0) {
            tmpRoom = atoi(value);
        } else if (strcmp(key, "ENERGY") == 0) {
            tmpEnergy = atoi(value);
        } else if (strcmp(key, "TIME") == 0) {
            tmpTime = atoi(value);
        } else if (strcmp(key, "SCORE") == 0) {
            tmpScore = atoi(value);
        } else if (strcmp(key, "EMERGENCY_TRIPS") == 0) {
            tmpTrips = atoi(value);
        } else if (strcmp(key, "INVENTORY") == 0) {
            int len = (int)strlen(value);
            if (len > MAX_INVENTORY_CAPACITY) return false;
            for (int i = 0; i < len; i++) tmpBag[i] = value[i];
            tmpBagCount = len;
        } else if (strcmp(key, "OBJECTIVES") == 0) {
            if ((int)strlen(value) != NUM_OBJECTIVES) return false;
            for (int i = 0; i < NUM_OBJECTIVES; i++) tmpGoals[i] = (value[i] == '1');
            goalsSeen = true;
        } else if (strncmp(key, "ROOM_", 5) == 0) {
            int f = 0;
            int r = 0;
            if (sscanf(key, "ROOM_%d_%d", &f, &r) != 2) return false;
            if (f < 1 || f > NUM_FLOORS || r < 1 || r > ROOMS_PER_FLOOR) return false;

            int len = (int)strlen(value);
            if (len > MAX_ENTITIES_PER_ROOM) return false;
            for (int i = 0; i < len; i++) tmpItems[f - 1][r - 1][i] = value[i];
            tmpCounts[f - 1][r - 1] = len;
            roomSeen[f - 1][r - 1] = true;
        }
    }
    in.close();

    // Check that the data makes sense
    if (tmpFloor < 1 || tmpFloor > NUM_FLOORS) return false;
    if (tmpRoom < 1 || tmpRoom > ROOMS_PER_FLOOR) return false;
    if (tmpEnergy < 0 || tmpEnergy > MAX_ENERGY) return false;
    if (tmpTime < 0 || tmpTime > MAX_TIME) return false;
    if (tmpTrips < 0) return false;
    if (!goalsSeen) return false;
    for (int f = 0; f < NUM_FLOORS; f++)
        for (int r = 0; r < ROOMS_PER_FLOOR; r++)
            if (!roomSeen[f][r]) return false;

    // Everything is valid: copy into the real game variables
    floorNow = tmpFloor;
    roomNow = tmpRoom;
    energyLeft = tmpEnergy;
    timeLeft = tmpTime;
    points = tmpScore;
    tripsLeft = tmpTrips;
    bagCount = tmpBagCount;
    for (int i = 0; i < MAX_INVENTORY_CAPACITY; i++) bag[i] = tmpBag[i];
    for (int i = 0; i < NUM_OBJECTIVES; i++) goals[i] = tmpGoals[i];
    for (int f = 0; f < NUM_FLOORS; f++) {
        for (int r = 0; r < ROOMS_PER_FLOOR; r++) {
            itemCount[f][r] = tmpCounts[f][r];
            for (int e = 0; e < MAX_ENTITIES_PER_ROOM; e++) roomItems[f][r][e] = tmpItems[f][r][e];
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// writeGameSummaryReport
// Final report. It has no date or time, so the same game always gives the same file.
// ---------------------------------------------------------------------------
void writeGameSummaryReport(const char* filename,
                            int points, int energyLeft, int timeLeft,
                            const bool goals[NUM_OBJECTIVES], bool victory) {
    if (filename == nullptr) return;

    std::ofstream out(filename);
    if (!out.is_open()) return;

    out << "=========================================\n";
    out << "        THE LAST TRAIN - GAME SUMMARY\n";
    out << "=========================================\n";
    out << "Result           : " << (victory ? "VICTORY" : "DEFEAT") << "\n";
    out << "Final score      : " << points << " / 520\n";
    out << "Energy remaining : " << energyLeft << "\n";
    out << "Time remaining   : " << timeLeft << "\n";
    out << "\n--- Objective checklist ---\n";
    out << "Master Key collected    : " << yesNo(goals[OBJ_MASTER_KEY]) << "\n";
    out << "Clue digit 4 found      : " << yesNo(goals[OBJ_CLUE_4]) << "\n";
    out << "Clue digit 2 found      : " << yesNo(goals[OBJ_CLUE_2]) << "\n";
    out << "Clue digit 7 found      : " << yesNo(goals[OBJ_CLUE_7]) << "\n";
    out << "Cabinet unlocked        : " << yesNo(goals[OBJ_CABINET_UNLOCKED]) << "\n";
    out << "Train Key acquired      : " << yesNo(goals[OBJ_TRAIN_KEY]) << "\n";
    out << "Fuse installed          : " << yesNo(goals[OBJ_FUSE_INSTALLED]) << "\n";
    out << "Lift Pass collected     : " << yesNo(goals[OBJ_LIFT_PASS]) << "\n";
    out << "Passenger rescued       : " << yesNo(goals[OBJ_PASSENGER_RESCUED]) << "\n";
    out << "Cat secured             : " << yesNo(goals[OBJ_CAT_SECURED]) << "\n";
    out << "Train prepared/boarded  : " << yesNo(goals[OBJ_TRAIN_PREPARED]) << "\n";

    // Session audit: how many of the 11 objectives were completed
    int done = 0;
    bool checklist[11] = {
        goals[OBJ_MASTER_KEY], goals[OBJ_CLUE_4], goals[OBJ_CLUE_2], goals[OBJ_CLUE_7],
        goals[OBJ_CABINET_UNLOCKED], goals[OBJ_TRAIN_KEY], goals[OBJ_FUSE_INSTALLED],
        goals[OBJ_LIFT_PASS], goals[OBJ_PASSENGER_RESCUED], goals[OBJ_CAT_SECURED],
        goals[OBJ_TRAIN_PREPARED]
    };
    for (int i = 0; i < 11; i++) {
        if (checklist[i]) done++;
    }
    out << "\n--- Session audit ---\n";
    out << "Objectives completed : " << done << " / 11\n";
    out << "Mission outcome      : "
        << (victory ? "The Passenger, the Cat and you escaped on the last train."
                    : "The mission failed before the train could leave.") << "\n";

    out.close();
}
