#include "simulator.h"
#include "physics.h"
#include "switches.h"
#include "logger.h"
#include "viewer_iface.h"
#include "util.h"
#include "level.h"

#include <iostream>
#include <cstdio>
#include <cstring>
#include <filesystem>

// Modular simulation loop using primitive variables

// ---------------------------------------------------------------------------
// Constants and small private helpers
// ---------------------------------------------------------------------------

static const char* SAVE_FILE    = "out/savegame.txt";
static const char* SUMMARY_FILE = "out/game_summary.txt";

// Extra link types (besides the wall types in state.h) used while moving
static const char LINK_STAIR = 'S';
static const char LINK_LIFT1 = '1';
static const char LINK_LIFT2 = '2';

static const int EMERGENCY_TRIPS_FROM_CARD = 3;

static bool roomInRange(int floorNo, int roomNo) {
    return floorNo >= 1 && floorNo <= NUM_FLOORS && roomNo >= 1 && roomNo <= ROOMS_PER_FLOOR;
}

// Returns the position of a symbol inside one room, or -1 if it is not there.
static int findEntity(const char room[MAX_ENTITIES_PER_ROOM], int count, char symbol) {
    for (int i = 0; i < count; i++) {
        if (room[i] == symbol) return i;
    }
    return -1;
}

// Removes the entity at 'index' and shifts the others left.
static void removeEntityAt(char room[MAX_ENTITIES_PER_ROOM], int& count, int index) {
    for (int i = index; i < count - 1; i++) {
        room[i] = room[i + 1];
    }
    room[count - 1] = ENT_NONE;
    count--;
}

// Accepts "2 3" or "F2-R3" (any letter case).
static bool parseRoom(const char* text, int& floorNo, int& roomNo) {
    if (sscanf(text, "%d %d", &floorNo, &roomNo) == 2) return true;
    if (sscanf(text, " %*[Ff]%d-%*[Rr]%d", &floorNo, &roomNo) == 2) return true;
    return false;
}

// Splits "command rest of line" into two strings (cmd is made lower case).
static void splitCommand(char* line, char*& cmd, char*& rest) {
    int i = 0;
    while (line[i] == ' ' || line[i] == '\t') i++;
    cmd = line + i;
    while (line[i] != '\0' && line[i] != ' ' && line[i] != '\t') {
        if (line[i] >= 'A' && line[i] <= 'Z') line[i] = (char)(line[i] - 'A' + 'a');
        i++;
    }
    if (line[i] != '\0') {
        line[i] = '\0';
        i++;
    }
    while (line[i] == ' ' || line[i] == '\t') i++;
    rest = line + i;
}

// Works out what kind of link joins two rooms (or CONN_NONE if they are not joined).
static char findLink(int fromF, int fromR, int toF, int toR,
                     const char links[NUM_FLOORS][ROOMS_PER_FLOOR - 1]) {
    // Same floor: neighbouring rooms use the connector read from building.txt
    if (fromF == toF) {
        if (toR == fromR + 1) return links[fromF - 1][fromR - 1];
        if (toR == fromR - 1) return links[fromF - 1][toR - 1];
        return CONN_NONE;
    }

    int low  = (fromF < toF) ? fromF : toF;
    int high = (fromF < toF) ? toF : fromF;

    // Staircases are in R1: F1-F2, F2-F3 and F4-F5
    if (fromR == 1 && toR == 1 && high == low + 1 && low != 3) return LINK_STAIR;

    // Lift 1: Floors 1 and 2, rooms R2 or R3
    if (low == 1 && high == 2 && (fromR == 2 || fromR == 3) && (toR == 2 || toR == 3)) {
        return LINK_LIFT1;
    }

    // Lift 2: Floors 2, 4 and 5, room R4 only
    if (fromR == 4 && toR == 4 &&
        (fromF == 2 || fromF == 4 || fromF == 5) && (toF == 2 || toF == 4 || toF == 5)) {
        return LINK_LIFT2;
    }

    return CONN_NONE;
}

// Updates flags that depend on other flags and checks the win / lose rules.
static void updateProgress(bool goals[NUM_OBJECTIVES], int& points, int energyLeft, int timeLeft) {
    if (goals[OBJ_FUSE_INSTALLED] && goals[OBJ_LIFT_PASS] && !goals[OBJ_LIFT2_ACTIVE]) {
        goals[OBJ_LIFT2_ACTIVE] = true;
        std::cout << ">> Lift 2 is now fully operational!\n";
    }

    if (goals[OBJ_TRAIN_PREPARED] && !goals[OBJ_MISSION_WON]) {
        goals[OBJ_MISSION_WON] = true;
        applyScoreDelta(points, SCORE_MISSION_VICTORY);
        std::cout << ">> MISSION VICTORY! (+" << SCORE_MISSION_VICTORY << " points)\n";
    } else if (!goals[OBJ_MISSION_WON] && (energyLeft <= 0 || timeLeft <= 0)) {
        goals[OBJ_MISSION_FAILED] = true;
    }
}

static void printHelp() {
    std::cout << "\nCommands:\n"
              << "  move <floor> <room>   e.g. 'move 2 1' or 'move F2-R1'\n"
              << "  inspect               search the current room\n"
              << "  collect <symbol>      e.g. 'collect <'\n"
              << "  use <symbol>          e.g. 'use *'  ('use ^' prepares the train in F5-R2)\n"
              << "  unlock <code>         open the cabinet in F5-R1\n"
              << "  map                   show the building\n"
              << "  goals                 show the objectives checklist\n"
              << "  save / load           save or resume your game\n"
              << "  help / quit\n";
}

// ---------------------------------------------------------------------------
// handleMoveCommand
// Returns true if the player moved. Rejected moves cost nothing.
// ---------------------------------------------------------------------------
bool handleMoveCommand(int targetFloor, int targetRoom,
                       int& currentFloor, int& currentRoom,
                       int& energyLeft, int& timeLeft,
                       const char links[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                       const char bag[MAX_INVENTORY_CAPACITY], int bagCount,
                       int& tripsLeft, bool lift2Ready) {
    if (!roomInRange(targetFloor, targetRoom)) {
        std::cout << "That room does not exist (floors 1-" << NUM_FLOORS
                  << ", rooms 1-" << ROOMS_PER_FLOOR << ").\n";
        return false;
    }
    if (targetFloor == currentFloor && targetRoom == currentRoom) {
        std::cout << "You are already in that room.\n";
        return false;
    }

    char link = findLink(currentFloor, currentRoom, targetFloor, targetRoom, links);
    int costE = COST_MOVE_ORDINARY_ENERGY;
    int costT = COST_MOVE_ORDINARY_TIME;

    if (link == CONN_DOOR || link == LINK_STAIR) {
        // ordinary cost
    } else if (link == CONN_WINDOW) {
        costE = COST_MOVE_WINDOW_ENERGY;
        costT = COST_MOVE_WINDOW_TIME;
    } else if (link == CONN_LOCKED_DOOR) {
        if (!unlockFloor3Door(bag, bagCount)) {
            std::cout << "The door is locked. You need the Master Key.\n";
            return false;
        }
    } else if (link == LINK_LIFT1) {
        if (!canUseLift1(currentFloor, targetFloor)) {
            std::cout << "Lift 1 cannot take you there.\n";
            return false;
        }
        costE = COST_MOVE_LIFT_ENERGY;
        costT = COST_MOVE_LIFT_TIME;
    } else if (link == LINK_LIFT2) {
        if (!canUseLift2(currentFloor, targetFloor, lift2Ready, tripsLeft)) {
            std::cout << "Lift 2 is out of order. Install the Fuse, get the Lift Pass,"
                         " or use an Emergency Access Card trip.\n";
            return false;
        }
        if (!lift2Ready) {
            tripsLeft--;
            std::cout << "Emergency trip used. Trips left: " << tripsLeft << "\n";
        }
        costE = COST_MOVE_LIFT_ENERGY;
        costT = COST_MOVE_LIFT_TIME;
    } else if (link == CONN_SOLID_WALL) {
        std::cout << "A solid wall blocks the way.\n";
        return false;
    } else {
        std::cout << "There is no direct path from F" << currentFloor << "-R" << currentRoom
                  << " to F" << targetFloor << "-R" << targetRoom << ".\n";
        return false;
    }

    applyResourceDelta(energyLeft, timeLeft, costE, costT);
    currentFloor = targetFloor;
    currentRoom = targetRoom;
    std::cout << "You move to F" << currentFloor << "-R" << currentRoom
              << " (" << costE << " Energy, " << costT << " Time).\n";
    return true;
}

// ---------------------------------------------------------------------------
// handleInspectCommand
// Searching costs Energy and Time and reveals clue digits (first time = +10).
// ---------------------------------------------------------------------------
bool handleInspectCommand(int currentFloor, int currentRoom,
                          int& energyLeft, int& timeLeft,
                          const char roomItems[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                          int itemCount,
                          bool goals[NUM_OBJECTIVES], int& points) {
    if (!roomInRange(currentFloor, currentRoom)) return false;

    applyResourceDelta(energyLeft, timeLeft, COST_INSPECT_ENERGY, COST_INSPECT_TIME);

    for (int i = 0; i < itemCount; i++) {
        char sym = roomItems[currentFloor - 1][currentRoom - 1][i];
        int flagIndex = -1;
        if (sym == ENT_CLUE_4) flagIndex = OBJ_CLUE_4;
        if (sym == ENT_CLUE_2) flagIndex = OBJ_CLUE_2;
        if (sym == ENT_CLUE_7) flagIndex = OBJ_CLUE_7;

        if (flagIndex >= 0 && !goals[flagIndex]) {
            goals[flagIndex] = true;
            applyScoreDelta(points, SCORE_CLUE_FOUND);
            std::cout << ">> You discovered " << getEntityName(sym)
                      << "! (+" << SCORE_CLUE_FOUND << " points)\n";
        }
    }
    return true;
}

// ---------------------------------------------------------------------------
// handleCollectCommand
// Picks up an item lying in the current room. Rejected pickups cost nothing.
// ---------------------------------------------------------------------------
bool handleCollectCommand(char itemSymbol, int currentFloor, int currentRoom,
                          int& energyLeft, int& timeLeft, int& points,
                          char roomItems[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                          int& itemCount,
                          char bag[MAX_INVENTORY_CAPACITY], int& bagCount,
                          bool goals[NUM_OBJECTIVES]) {
    if (!roomInRange(currentFloor, currentRoom)) return false;

    char* room = roomItems[currentFloor - 1][currentRoom - 1];
    int index = findEntity(room, itemCount, itemSymbol);
    if (index < 0) {
        std::cout << "There is no '" << itemSymbol << "' in this room.\n";
        return false;
    }

    // Things that are used up the moment they are picked up
    if (itemSymbol == ENT_ENERGY_PACK) {
        applyResourceDelta(energyLeft, timeLeft, BONUS_ENERGY_PACK, 0);
        removeEntityAt(room, itemCount, index);
        std::cout << "You use an Energy Pack: +" << BONUS_ENERGY_PACK << " Energy.\n";
        return true;
    }
    if (itemSymbol == ENT_EMERGENCY_TOOLKIT) {
        applyResourceDelta(energyLeft, timeLeft, BONUS_EMERGENCY_TOOLKIT, 0);
        removeEntityAt(room, itemCount, index);
        std::cout << "You use the Emergency Toolkit: +" << BONUS_EMERGENCY_TOOLKIT << " Energy.\n";
        return true;
    }
    if (itemSymbol == ENT_OBSERVATION_TOKEN) {
        applyResourceDelta(energyLeft, timeLeft, 0, BONUS_OBSERVATION_TOKEN);
        removeEntityAt(room, itemCount, index);
        std::cout << "You take the Observation Token: +" << BONUS_OBSERVATION_TOKEN << " Time.\n";
        return true;
    }

    // Things that cannot be carried
    if (itemSymbol == ENT_CLUE_4 || itemSymbol == ENT_CLUE_2 || itemSymbol == ENT_CLUE_7) {
        std::cout << "Clue digits cannot be picked up. Use 'inspect' to discover them.\n";
        return false;
    }
    if (itemSymbol == ENT_PASSENGER || itemSymbol == ENT_CAT ||
        itemSymbol == ENT_CONTROL_PANEL || itemSymbol == ENT_CABINET_TRAIN_KEY) {
        std::cout << "You cannot pick up " << getEntityName(itemSymbol) << ".\n";
        return false;
    }

    // Normal items go into the inventory
    if (bagCount >= MAX_INVENTORY_CAPACITY) {
        std::cout << "Your inventory is full.\n";
        return false;
    }
    if (!addItem(bag, bagCount, itemSymbol)) {
        std::cout << "You cannot carry that.\n";
        return false;
    }
    removeEntityAt(room, itemCount, index);
    applyResourceDelta(energyLeft, timeLeft, COST_ITEM_PICKUP_ENERGY, COST_ITEM_PICKUP_TIME);
    std::cout << "You pick up the " << getEntityName(itemSymbol) << " ("
              << COST_ITEM_PICKUP_ENERGY << " Energy, " << COST_ITEM_PICKUP_TIME << " Time).\n";

    if (itemSymbol == ENT_MASTER_KEY) {
        goals[OBJ_MASTER_KEY] = true;
        applyScoreDelta(points, SCORE_KEY_COLLECT);
    } else if (itemSymbol == ENT_FUSE) {
        goals[OBJ_FUSE_COLLECTED] = true;
    } else if (itemSymbol == ENT_LIFT_PASS) {
        goals[OBJ_LIFT_PASS] = true;
        applyScoreDelta(points, SCORE_LIFT_PASS);
    } else if (itemSymbol == ENT_CAT_CARRIER) {
        goals[OBJ_CAT_CARRIER] = true;
    }
    return true;
}

// ---------------------------------------------------------------------------
// handleUseCommand
// Medical Kit (F4-R1), Fuse (F3-R4), Cat Carrier (F3-R3) and '^' (F5-R2: prepare train).
// ---------------------------------------------------------------------------
bool handleUseCommand(char itemSymbol, int currentFloor, int currentRoom,
                      int& energyLeft, int& timeLeft, int& points,
                      char bag[MAX_INVENTORY_CAPACITY], int& bagCount,
                      bool goals[NUM_OBJECTIVES]) {
    bool done = false;

    if (itemSymbol == ENT_CABINET_TRAIN_KEY) {
        // The Train Key is stored as an objective flag, not as an inventory item.
        if (currentFloor != 5 || currentRoom != 2) {
            std::cout << "The train is prepared in F5-R2 (Train Boarding Platform).\n";
        } else if (!goals[OBJ_TRAIN_KEY]) {
            std::cout << "You do not have the Train Key yet. Unlock the cabinet first.\n";
        } else if (!goals[OBJ_PASSENGER_RESCUED] || !goals[OBJ_CAT_SECURED]) {
            std::cout << "Rescue the Passenger and secure the Cat before leaving!\n";
        } else if (goals[OBJ_TRAIN_PREPARED]) {
            std::cout << "The train is already prepared.\n";
        } else {
            goals[OBJ_TRAIN_PREPARED] = true;
            applyScoreDelta(points, SCORE_PREPARE_TRAIN);
            std::cout << "You start the train and board it! (+" << SCORE_PREPARE_TRAIN << " points)\n";
            done = true;
        }
    } else if (!hasItem(bag, bagCount, itemSymbol)) {
        std::cout << "You do not have '" << itemSymbol << "' in your inventory.\n";
    } else if (itemSymbol == ENT_MEDICAL_KIT) {
        if (currentFloor != 4 || currentRoom != 1) {
            std::cout << "There is nobody to treat here. The Passenger is in F4-R1.\n";
        } else if (goals[OBJ_PASSENGER_RESCUED]) {
            std::cout << "The Passenger is already rescued.\n";
        } else {
            removeItem(bag, bagCount, ENT_MEDICAL_KIT);
            goals[OBJ_PASSENGER_RESCUED] = true;
            applyScoreDelta(points, SCORE_RESCUE_PASSENGER);
            std::cout << "You treat the Passenger. Passenger rescued! (+"
                      << SCORE_RESCUE_PASSENGER << " points)\n";
            done = true;
        }
    } else if (itemSymbol == ENT_FUSE) {
        if (currentFloor != 3 || currentRoom != 4) {
            std::cout << "The Control Panel is in F3-R4.\n";
        } else if (installFuseControlPanel(bag, bagCount, goals, points)) {
            std::cout << "You insert the Fuse into the Control Panel. (+"
                      << SCORE_INSTALL_FUSE << " points)\n";
            done = true;
        } else {
            std::cout << "The Fuse cannot be installed.\n";
        }
    } else if (itemSymbol == ENT_CAT_CARRIER) {
        if (currentFloor != 3 || currentRoom != 3) {
            std::cout << "The Cat is in F3-R3.\n";
        } else if (goals[OBJ_CAT_SECURED]) {
            std::cout << "The Cat is already secured.\n";
        } else {
            removeItem(bag, bagCount, ENT_CAT_CARRIER);
            goals[OBJ_CAT_SECURED] = true;
            applyScoreDelta(points, SCORE_SECURE_CAT);
            std::cout << "You place the Cat in the carrier. Cat secured! (+"
                      << SCORE_SECURE_CAT << " points)\n";
            done = true;
        }
    } else if (itemSymbol == ENT_MASTER_KEY) {
        std::cout << "The Master Key works automatically when you walk through the locked door.\n";
    } else {
        std::cout << "You cannot use the " << getEntityName(itemSymbol) << " like that.\n";
    }

    if (done) {
        applyResourceDelta(energyLeft, timeLeft, COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
    }
    return done;
}

// ---------------------------------------------------------------------------
// handleUnlockCabinetCommand
// Opens the cabinet in F5-R1 with code 427 (all clues needed) and gives the Train Key.
// The caller charges the Energy / Time cost when this returns true.
// ---------------------------------------------------------------------------
bool handleUnlockCabinetCommand(const char* code, int currentFloor, int currentRoom,
                                bool goals[NUM_OBJECTIVES], int& points,
                                char roomItems[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                                int& itemCount) {
    if (currentFloor != 5 || currentRoom != 1) {
        std::cout << "The cabinet is in F5-R1.\n";
        return false;
    }
    if (goals[OBJ_CABINET_UNLOCKED]) {
        std::cout << "The cabinet is already open.\n";
        return false;
    }

    char* room = roomItems[currentFloor - 1][currentRoom - 1];
    int index = findEntity(room, itemCount, ENT_CABINET_TRAIN_KEY);
    if (index < 0) {
        std::cout << "There is no cabinet here.\n";
        return false;
    }
    if (!verifyCabinetCode(code, goals)) {
        std::cout << "Wrong code, or you have not found all three clue digits yet.\n";
        return false;
    }

    goals[OBJ_CABINET_UNLOCKED] = true;
    goals[OBJ_TRAIN_KEY] = true;
    applyScoreDelta(points, SCORE_CABINET_UNLOCK);
    applyScoreDelta(points, SCORE_TRAIN_KEY);
    removeEntityAt(room, itemCount, index);
    std::cout << "Click! The cabinet opens and you take the Train Key. (+"
              << (SCORE_CABINET_UNLOCK + SCORE_TRAIN_KEY) << " points)\n";
    return true;
}

// ---------------------------------------------------------------------------
// checkEndConditions: true when the game is over (won or lost)
// ---------------------------------------------------------------------------
bool checkEndConditions(int energyLeft, int timeLeft, const bool goals[NUM_OBJECTIVES]) {
    if (goals[OBJ_MISSION_WON] || goals[OBJ_MISSION_FAILED]) return true;
    return energyLeft <= 0 || timeLeft <= 0;
}

// ---------------------------------------------------------------------------
// Asks the player where to start (or to load a save). Returns false if input ended.
// ---------------------------------------------------------------------------
static bool chooseStartingRoom(int& floorNow, int& roomNow, int& energyLeft, int& timeLeft,
                               int& points, char bag[MAX_INVENTORY_CAPACITY], int& bagCount,
                               bool goals[NUM_OBJECTIVES], int& tripsLeft,
                               const char links[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                               char roomItems[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                               int itemCount[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    char line[MAX_LINE_LEN];
    while (true) {
        std::cout << "\nChoose your starting room (e.g. '1 1' or 'F1-R1'), or type 'load': ";
        if (!std::cin.getline(line, MAX_LINE_LEN)) return false;

        char* cmd;
        char* rest;
        splitCommand(line, cmd, rest);

        if (strcmp(cmd, "load") == 0) {
            if (loadGameStateFromFile(SAVE_FILE, floorNow, roomNow, energyLeft, timeLeft, points,
                                      bag, bagCount, goals, tripsLeft, roomItems, itemCount)) {
                std::cout << "Game loaded.\n";
                return true;
            }
            std::cout << "Could not load " << SAVE_FILE << ".\n";
            continue;
        }

        int f = 0;
        int r = 0;
        char whole[MAX_LINE_LEN];
        snprintf(whole, MAX_LINE_LEN, "%s %s", cmd, rest);
        if (!parseRoom(whole, f, r)) {
            std::cout << "Please type a floor and a room, for example: 1 1\n";
            continue;
        }
        if (!validateStartingRoom(f, r, links)) {
            std::cout << "F" << f << "-R" << r << " is not a valid starting room.\n";
            continue;
        }
        floorNow = f;
        roomNow = r;
        return true;
    }
}

// ---------------------------------------------------------------------------
// runSimulation: the main game loop
// ---------------------------------------------------------------------------
void runSimulation(int& floorNow, int& roomNow,
                   int& energyLeft, int& timeLeft, int& points,
                   char bag[MAX_INVENTORY_CAPACITY], int& bagCount,
                   bool goals[NUM_OBJECTIVES], int& tripsLeft,
                   char links[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                   char roomItems[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                   int itemCount[NUM_FLOORS][ROOMS_PER_FLOOR]) {
    // Make sure the out/ folder exists for savegame.txt and game_summary.txt
    std::error_code ec;
    std::filesystem::create_directories("out", ec);

    if (!chooseStartingRoom(floorNow, roomNow, energyLeft, timeLeft, points, bag, bagCount,
                            goals, tripsLeft, links, roomItems, itemCount)) {
        std::cout << "\nNo input. Goodbye.\n";
        return;
    }
    printHelp();

    bool quit = false;
    char line[MAX_LINE_LEN];

    while (!checkEndConditions(energyLeft, timeLeft, goals)) {
        renderDashboard(floorNow, roomNow, energyLeft, timeLeft, points, bag, bagCount, tripsLeft);
        std::cout << "\nCommand: ";
        if (!std::cin.getline(line, MAX_LINE_LEN)) {
            quit = true;            // end of input
            break;
        }

        char* cmd;
        char* rest;
        splitCommand(line, cmd, rest);

        if (cmd[0] == '\0') {
            continue;
        } else if (strcmp(cmd, "move") == 0) {
            int f = 0;
            int r = 0;
            if (!parseRoom(rest, f, r)) {
                std::cout << "Usage: move <floor> <room>   (e.g. move 2 1)\n";
            } else {
                handleMoveCommand(f, r, floorNow, roomNow, energyLeft, timeLeft, links,
                                  bag, bagCount, tripsLeft, goals[OBJ_LIFT2_ACTIVE]);
            }
        } else if (strcmp(cmd, "inspect") == 0) {
            if (handleInspectCommand(floorNow, roomNow, energyLeft, timeLeft, roomItems,
                                     itemCount[floorNow - 1][roomNow - 1], goals, points)) {
                renderRoomDetails(floorNow, roomNow, roomItems, itemCount[floorNow - 1][roomNow - 1]);
            }
        } else if (strcmp(cmd, "collect") == 0) {
            if (rest[0] == '\0') {
                std::cout << "Usage: collect <symbol>   (e.g. collect <)\n";
            } else {
                char sym = rest[0];
                bool ok = handleCollectCommand(sym, floorNow, roomNow, energyLeft, timeLeft, points,
                                               roomItems, itemCount[floorNow - 1][roomNow - 1],
                                               bag, bagCount, goals);
                if (ok && sym == ENT_EMERGENCY_CARD) {
                    tripsLeft = EMERGENCY_TRIPS_FROM_CARD;
                    std::cout << "The card allows " << tripsLeft << " emergency trips on Lift 2.\n";
                }
            }
        } else if (strcmp(cmd, "use") == 0) {
            if (rest[0] == '\0') {
                std::cout << "Usage: use <symbol>   (e.g. use *)\n";
            } else {
                handleUseCommand(rest[0], floorNow, roomNow, energyLeft, timeLeft, points,
                                 bag, bagCount, goals);
            }
        } else if (strcmp(cmd, "unlock") == 0) {
            char code[MAX_NAME_LEN] = "";
            if (sscanf(rest, "%31s", code) != 1) {
                std::cout << "Usage: unlock <code>\n";
            } else if (handleUnlockCabinetCommand(code, floorNow, roomNow, goals, points, roomItems,
                                                  itemCount[floorNow - 1][roomNow - 1])) {
                applyResourceDelta(energyLeft, timeLeft, COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
            }
        } else if (strcmp(cmd, "map") == 0) {
            renderAsciiBuilding(floorNow, roomNow);
        } else if (strcmp(cmd, "goals") == 0) {
            renderObjectivesChecklist(goals);
        } else if (strcmp(cmd, "save") == 0) {
            if (saveGameStateToFile(SAVE_FILE, floorNow, roomNow, energyLeft, timeLeft, points,
                                    bag, bagCount, goals, tripsLeft, roomItems, itemCount)) {
                std::cout << "Game saved to " << SAVE_FILE << ".\n";
            } else {
                std::cout << "Could not save the game.\n";
            }
        } else if (strcmp(cmd, "load") == 0) {
            if (loadGameStateFromFile(SAVE_FILE, floorNow, roomNow, energyLeft, timeLeft, points,
                                      bag, bagCount, goals, tripsLeft, roomItems, itemCount)) {
                std::cout << "Game loaded.\n";
            } else {
                std::cout << "Could not load " << SAVE_FILE << ".\n";
            }
        } else if (strcmp(cmd, "help") == 0) {
            printHelp();
        } else if (strcmp(cmd, "quit") == 0) {
            quit = true;
            break;
        } else {
            std::cout << "Unknown command. Type 'help' to see the commands.\n";
        }

        updateProgress(goals, points, energyLeft, timeLeft);
    }

    if (quit) {
        std::cout << "\nYou left the game. Use 'save' next time to keep your progress.\n";
        return;
    }

    // Game finished: show the result and write the summary report
    bool victory = goals[OBJ_MISSION_WON];
    renderDashboard(floorNow, roomNow, energyLeft, timeLeft, points, bag, bagCount, tripsLeft);
    renderObjectivesChecklist(goals);
    std::cout << "\n===========================================\n";
    if (victory) {
        std::cout << " MISSION COMPLETE - YOU ESCAPED ON THE LAST TRAIN!\n";
    } else {
        std::cout << " MISSION FAILED - you ran out of Energy or Time.\n";
    }
    std::cout << " Final score: " << points << "\n";
    std::cout << "===========================================\n";

    writeGameSummaryReport(SUMMARY_FILE, points, energyLeft, timeLeft, goals, victory);
    std::cout << "Summary written to " << SUMMARY_FILE << ".\n";
}
