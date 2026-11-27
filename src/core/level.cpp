#include "level.h"
#include "util.h"

#include <fstream>
#include <cstring>
#include <cstdlib>

// Modular implementation using primitive arrays for map parsing and verification

// ---------------------------------------------------------------------------
// Private helpers (static = only visible inside this file)
// ---------------------------------------------------------------------------

const int MAX_MAP_LINES = 64;

// Remove trailing '\r', '\n', spaces and tabs (building.txt uses Windows line endings).
static void stripEnd(char* s) {
    int n = (int)strlen(s);
    while (n > 0 && (s[n - 1] == '\r' || s[n - 1] == '\n' ||
                     s[n - 1] == ' '  || s[n - 1] == '\t')) {
        s[n - 1] = '\0';
        n--;
    }
}

// Remove spaces at both ends of a string.
static void trimBoth(char* s) {
    stripEnd(s);
    int start = 0;
    while (s[start] == ' ' || s[start] == '\t') start++;
    if (start > 0) memmove(s, s + start, strlen(s + start) + 1);
}

// Safe character access: columns outside the line count as a blank space.
static char charAt(const char* line, int col) {
    if (col < 0 || col >= (int)strlen(line)) return ' ';
    return line[col];
}

static bool isDigitChar(char c) {
    return c >= '0' && c <= '9';
}

// True if the symbol is one of the objects listed in the map legend.
static bool isKnownEntity(char c) {
    switch (c) {
        case ENT_MASTER_KEY:
        case ENT_ENERGY_PACK:
        case ENT_EMERGENCY_TOOLKIT:
        case ENT_CLUE_4:
        case ENT_FUSE:
        case ENT_CAT:
        case ENT_CONTROL_PANEL:
        case ENT_LIFT_PASS:
        case ENT_PASSENGER:
        case ENT_MEDICAL_KIT:
        case ENT_EMERGENCY_CARD:
        case ENT_CLUE_2:
        case ENT_CLUE_7:
        case ENT_CABINET_TRAIN_KEY:
        case ENT_CAT_CARRIER:
        case ENT_OBSERVATION_TOKEN:
            return true;
        default:
            return false;
    }
}

// True if a connection can be walked through (possibly after unlocking).
static bool isPassable(char conn) {
    return conn == CONN_DOOR || conn == CONN_WINDOW || conn == CONN_LOCKED_DOOR;
}

// Decide the connection type from the characters in the wall column between two rooms.
// prev = character just left of the wall column, cur = character in the wall column.
static char readConnector(char prev, char cur) {
    // "L1" in the map is the Lift 1 shaft (NOT a locked door). It joins floors 1
    // and 2 vertically, so there is no direct horizontal passage between R2 and R3.
    if (prev == 'L' && cur == '1') return CONN_NONE;

    if (cur == CONN_DOOR || cur == CONN_WINDOW ||
        cur == CONN_LOCKED_DOOR || cur == CONN_SOLID_WALL) {
        return cur;
    }
    return CONN_NONE;
}

static bool isYes(const char* value) {
    return strcmp(value, "YES") == 0;
}

// ---------------------------------------------------------------------------
// loadBuildingMap
// Reads building.txt. For every room label "F<floor>-R<room>" it finds:
//   - the connector to the next room on the same line (D / W / L / #)
//   - the objects drawn on the line right below the label
// ---------------------------------------------------------------------------
bool loadBuildingMap(const char* filename,
                     char sideLinks[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                     char roomContents[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                     int contentCount[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    // Start from an empty building
    for (int f = 0; f < NUM_FLOORS; f++) {
        for (int c = 0; c < ROOMS_PER_FLOOR - 1; c++) {
            sideLinks[f][c] = CONN_NONE;
        }
        for (int r = 0; r < ROOMS_PER_FLOOR; r++) {
            contentCount[f][r] = 0;
            for (int e = 0; e < MAX_ENTITIES_PER_ROOM; e++) {
                roomContents[f][r][e] = ENT_NONE;
            }
        }
    }

    std::ifstream file(filename);
    if (!file.is_open()) return false;

    // Read the whole file into a 2D char array
    char lines[MAX_MAP_LINES][MAX_LINE_LEN];
    int lineCount = 0;
    while (lineCount < MAX_MAP_LINES && file.getline(lines[lineCount], MAX_LINE_LEN)) {
        stripEnd(lines[lineCount]);
        lineCount++;
    }
    file.close();

    bool roomFound[NUM_FLOORS][ROOMS_PER_FLOOR] = { { false } };

    for (int i = 0; i < lineCount; i++) {
        const char* line = lines[i];
        const char* below = (i + 1 < lineCount) ? lines[i + 1] : "";
        int len = (int)strlen(line);

        for (int col = 0; col + 4 < len; col++) {
            // Look for a label like F3-R2
            if (line[col] == 'F' && isDigitChar(line[col + 1]) &&
                line[col + 2] == '-' && line[col + 3] == 'R' && isDigitChar(line[col + 4])) {

                int f = line[col + 1] - '1';   // 0-based floor
                int r = line[col + 4] - '1';   // 0-based room

                if (f < 0 || f >= NUM_FLOORS || r < 0 || r >= ROOMS_PER_FLOOR) continue;
                if (roomFound[f][r]) continue;
                roomFound[f][r] = true;

                // Connector to the room on the right: it sits 10 columns after the 'F'
                if (r < ROOMS_PER_FLOOR - 1) {
                    sideLinks[f][r] = readConnector(charAt(line, col + 9),
                                                         charAt(line, col + 10));
                }

                // Objects of this room: the 11 columns of the cell on the line below
                for (int c = col - 1; c <= col + 9; c++) {
                    char ch = charAt(below, c);
                    if (isKnownEntity(ch) && contentCount[f][r] < MAX_ENTITIES_PER_ROOM) {
                        roomContents[f][r][contentCount[f][r]] = ch;
                        contentCount[f][r]++;

                        // The spec says F1-R4 holds TWO Energy Packs, but the map shows one ')'
                        if (ch == ENT_ENERGY_PACK && contentCount[f][r] < MAX_ENTITIES_PER_ROOM) {
                            roomContents[f][r][contentCount[f][r]] = ch;
                            contentCount[f][r]++;
                        }
                    }
                }
            }
        }
    }

    // The map is valid only if all 20 rooms were found
    for (int f = 0; f < NUM_FLOORS; f++) {
        for (int r = 0; r < ROOMS_PER_FLOOR; r++) {
            if (!roomFound[f][r]) return false;
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// loadInitialState
// Reads "KEY: VALUE" lines from initial-state.txt.
// Anything missing keeps the default value from config.h.
// ---------------------------------------------------------------------------
bool loadInitialState(const char* filename,
                      int& floorOut, int& roomOut,
                      int& energyOut, int& timeOut, int& scoreOut,
                      char bag[MAX_INVENTORY_CAPACITY], int& bagCount,
                      bool goalFlags[NUM_OBJECTIVES], int& tripsOut) {
    // Defaults
    floorOut = 1;
    roomOut = 1;
    energyOut = INITIAL_ENERGY;
    timeOut = INITIAL_TIME;
    scoreOut = INITIAL_SCORE;
    bagCount = 0;
    tripsOut = 0;
    for (int i = 0; i < MAX_INVENTORY_CAPACITY; i++) bag[i] = ENT_NONE;
    for (int i = 0; i < NUM_OBJECTIVES; i++) goalFlags[i] = false;

    std::ifstream file(filename);
    if (!file.is_open()) return false;

    char line[MAX_LINE_LEN];
    while (file.getline(line, MAX_LINE_LEN)) {
        stripEnd(line);
        char* colon = strchr(line, ':');
        if (colon == nullptr) continue;          // blank or invalid line

        *colon = '\0';
        char* key = line;
        char* value = colon + 1;
        trimBoth(key);
        trimBoth(value);

        if (strcmp(key, "INITIAL_ENERGY") == 0) {
            energyOut = atoi(value);
        } else if (strcmp(key, "INITIAL_TIME") == 0) {
            timeOut = atoi(value);
        } else if (strcmp(key, "INITIAL_SCORE") == 0) {
            scoreOut = atoi(value);
        } else if (strcmp(key, "START_ROOM") == 0) {
            // "PLAYER_SELECTS" -> the player chooses later. Also accept e.g. "F2-R3".
            if (value[0] == 'F' && isDigitChar(value[1]) && value[2] == '-' &&
                value[3] == 'R' && isDigitChar(value[4])) {
                floorOut = value[1] - '0';
                roomOut = value[4] - '0';
            }
        } else if (strcmp(key, "INITIAL_INVENTORY") == 0) {
            if (strcmp(value, "NONE") != 0) {
                for (int i = 0; value[i] != '\0'; i++) {
                    if (isKnownEntity(value[i]) && bagCount < MAX_INVENTORY_CAPACITY) {
                        bag[bagCount] = value[i];
                        bagCount++;
                    }
                }
            }
        } else if (strcmp(key, "PASSENGER_RESCUED") == 0) {
            goalFlags[OBJ_PASSENGER_RESCUED] = isYes(value);
        } else if (strcmp(key, "CAT_RESCUED") == 0) {
            goalFlags[OBJ_CAT_SECURED] = isYes(value);
        } else if (strcmp(key, "CLUES_COLLECTED") == 0) {
            // "NONE" or a list of digits such as "4 2 7"
            for (int i = 0; value[i] != '\0'; i++) {
                if (value[i] == ENT_CLUE_4) goalFlags[OBJ_CLUE_4] = true;
                if (value[i] == ENT_CLUE_2) goalFlags[OBJ_CLUE_2] = true;
                if (value[i] == ENT_CLUE_7) goalFlags[OBJ_CLUE_7] = true;
            }
        } else if (strcmp(key, "CABINET_UNLOCKED") == 0) {
            goalFlags[OBJ_CABINET_UNLOCKED] = isYes(value);
        } else if (strcmp(key, "TRAIN_KEY_COLLECTED") == 0) {
            goalFlags[OBJ_TRAIN_KEY] = isYes(value);
        } else if (strcmp(key, "FUSE_INSTALLED") == 0) {
            goalFlags[OBJ_FUSE_INSTALLED] = isYes(value);
        } else if (strcmp(key, "LIFT_PASS_COLLECTED") == 0) {
            goalFlags[OBJ_LIFT_PASS] = isYes(value);
        } else if (strcmp(key, "TRAIN_PREPARED") == 0) {
            goalFlags[OBJ_TRAIN_PREPARED] = isYes(value);
        }
        // GAME_STATUS, MAX_ENERGY, MAX_TIME and PLAYER_AT_TRAIN need no action here
    }
    file.close();

    // Keep resources inside their legal range
    if (energyOut > MAX_ENERGY) energyOut = MAX_ENERGY;
    if (energyOut < 0) energyOut = 0;
    if (timeOut > MAX_TIME) timeOut = MAX_TIME;
    if (timeOut < 0) timeOut = 0;

    return true;
}

// ---------------------------------------------------------------------------
// validateStartingRoom
// floor and room are 1-based (1..5 and 1..4). The room must exist and must not
// be sealed off: at least one side must have a door, window or locked door.
// ---------------------------------------------------------------------------
bool validateStartingRoom(int startFloor, int startRoom,
                          const char sideLinks[NUM_FLOORS][ROOMS_PER_FLOOR - 1]) {
    if (startFloor < 1 || startFloor > NUM_FLOORS) return false;
    if (startRoom < 1 || startRoom > ROOMS_PER_FLOOR) return false;

    int f = startFloor - 1;
    int r = startRoom - 1;

    char leftConn = (r > 0) ? sideLinks[f][r - 1] : CONN_NONE;
    char rightConn = (r < ROOMS_PER_FLOOR - 1) ? sideLinks[f][r] : CONN_NONE;

    return isPassable(leftConn) || isPassable(rightConn);
}

// ---------------------------------------------------------------------------
// getEntityName: readable name for a map symbol
// ---------------------------------------------------------------------------
const char* getEntityName(char entitySymbol) {
    switch (entitySymbol) {
        case ENT_MASTER_KEY:         return "Master Key";
        case ENT_ENERGY_PACK:        return "Energy Pack";
        case ENT_EMERGENCY_TOOLKIT:  return "Emergency Toolkit";
        case ENT_CLUE_4:             return "Clue Digit 4";
        case ENT_FUSE:               return "Fuse";
        case ENT_CAT:                return "Stranded Cat";
        case ENT_CONTROL_PANEL:      return "Control Panel";
        case ENT_LIFT_PASS:          return "Lift Pass";
        case ENT_PASSENGER:          return "Stranded Passenger";
        case ENT_MEDICAL_KIT:        return "Medical Kit";
        case ENT_EMERGENCY_CARD:     return "Emergency Access Card";
        case ENT_CLUE_2:             return "Clue Digit 2";
        case ENT_CLUE_7:             return "Clue Digit 7";
        case ENT_CABINET_TRAIN_KEY:  return "Cabinet / Train Key";
        case ENT_CAT_CARRIER:        return "Cat Carrier";
        case ENT_OBSERVATION_TOKEN:  return "Observation Token";
        case ENT_NONE:               return "Nothing";
        default:                     return "Unknown";
    }
}
