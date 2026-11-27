#include "viewer_iface.h"
#include "util.h"

// Terminal UI and dashboard rendering using primitive parameters
#include "viewer_iface.h"
#include "util.h"
#include "level.h"

#include <iostream>

// Terminal UI and dashboard rendering using primitive parameters

// Names of the 20 rooms, from the project document
static const char* ROOM_NAMES[NUM_FLOORS][ROOMS_PER_FLOOR] = {
    { "Entrance Lobby",      "Reception",          "Waiting Area",     "Utility Room"      },
    { "Lounge",              "Archive",            "Lab",              "Meeting Room"      },
    { "Stairwell Annex",     "Security Vestibule", "Animal Room",      "Control Room"      },
    { "First Aid Station",   "Medical Room",       "Maintenance Corridor", "Office"        },
    { "Security Room",       "Train Boarding Platform", "Storage Room", "Observation Deck" }
};

// Prints a bar such as [##########..........] for a value out of a maximum.
static void printBar(int value, int maxValue) {
    const int BAR_WIDTH = 20;
    int filled = 0;
    if (maxValue > 0) filled = (value * BAR_WIDTH) / maxValue;
    if (filled < 0) filled = 0;
    if (filled > BAR_WIDTH) filled = BAR_WIDTH;

    std::cout << "[";
    for (int i = 0; i < BAR_WIDTH; i++) {
        std::cout << (i < filled ? '#' : '.');
    }
    std::cout << "]";
}

// Prints one line of the objectives checklist.
static void printGoal(const char* text, bool done) {
    std::cout << "  [" << (done ? 'X' : ' ') << "] " << text << "\n";
}

// ---------------------------------------------------------------------------
// Status dashboard: location, resources, score and inventory
// ---------------------------------------------------------------------------
void renderDashboard(int floorNow, int roomNow, int energyLeft, int timeLeft, int points,
                     const char bag[MAX_INVENTORY_CAPACITY], int bagCount,
                     int tripsLeft) {
    std::cout << "\n===========================================\n";

    std::cout << " Location : F" << floorNow << "-R" << roomNow;
    if (floorNow >= 1 && floorNow <= NUM_FLOORS && roomNow >= 1 && roomNow <= ROOMS_PER_FLOOR) {
        std::cout << " (" << ROOM_NAMES[floorNow - 1][roomNow - 1] << ")";
    }
    std::cout << "\n";

    std::cout << " Energy   : " << energyLeft << "/" << MAX_ENERGY << " ";
    printBar(energyLeft, MAX_ENERGY);
    std::cout << "\n";

    std::cout << " Time     : " << timeLeft << "/" << MAX_TIME << " ";
    printBar(timeLeft, MAX_TIME);
    std::cout << "\n";

    std::cout << " Score    : " << points << "\n";

    std::cout << " Lift 2 emergency trips left: " << tripsLeft << "\n";

    std::cout << " Inventory (" << bagCount << "/" << MAX_INVENTORY_CAPACITY << "): ";
    if (bagCount == 0) {
        std::cout << "empty";
    } else {
        for (int i = 0; i < bagCount; i++) {
            if (i > 0) std::cout << ", ";
            std::cout << getEntityName(bag[i]) << " [" << bag[i] << "]";
        }
    }
    std::cout << "\n===========================================\n";
}

// ---------------------------------------------------------------------------
// What the player finds after searching a room
// ---------------------------------------------------------------------------
void renderRoomDetails(int floorNo, int roomNo,
                       const char roomItems[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                       int itemCount) {
    if (floorNo < 1 || floorNo > NUM_FLOORS || roomNo < 1 || roomNo > ROOMS_PER_FLOOR) {
        std::cout << "Unknown room.\n";
        return;
    }

    std::cout << "\nYou search F" << floorNo << "-R" << roomNo
              << " (" << ROOM_NAMES[floorNo - 1][roomNo - 1] << ").\n";

    if (itemCount <= 0) {
        std::cout << "  There is nothing here.\n";
        return;
    }

    std::cout << "  You can see:\n";
    for (int i = 0; i < itemCount && i < MAX_ENTITIES_PER_ROOM; i++) {
        char sym = roomItems[floorNo - 1][roomNo - 1][i];
        std::cout << "   " << sym << "  " << getEntityName(sym) << "\n";
    }
}

// ---------------------------------------------------------------------------
// Simple map of the building. The player's room is shown as [YOU].
// ---------------------------------------------------------------------------
void renderAsciiBuilding(int floorNow, int roomNow) {
    std::cout << "\n          THE LAST TRAIN - BUILDING MAP\n\n";

    for (int f = NUM_FLOORS; f >= 1; f--) {
        std::cout << "   Floor " << f << "  ";
        for (int r = 1; r <= ROOMS_PER_FLOOR; r++) {
            if (f == floorNow && r == roomNow) {
                std::cout << "[ YOU ] ";
            } else {
                std::cout << "[F" << f << "-R" << r << "] ";
            }
        }
        std::cout << "\n";
    }

    std::cout << "\n   Stairs : F1-R1 <-> F2-R1 <-> F3-R1,  F4-R1 <-> F5-R1\n"
              << "   Lift 1 : floors 1-2 (rooms R2/R3)\n"
              << "   Lift 2 : floors 2, 4, 5 (room R4)\n";
}

// ---------------------------------------------------------------------------
// Checklist of everything the player has achieved so far
// ---------------------------------------------------------------------------
void renderObjectivesChecklist(const bool goals[NUM_OBJECTIVES]) {
    std::cout << "\n--- OBJECTIVES ---\n";
    printGoal("Master Key collected",        goals[OBJ_MASTER_KEY]);
    printGoal("Clue digit 4 found",          goals[OBJ_CLUE_4]);
    printGoal("Clue digit 2 found",          goals[OBJ_CLUE_2]);
    printGoal("Clue digit 7 found",          goals[OBJ_CLUE_7]);
    printGoal("Cabinet unlocked",            goals[OBJ_CABINET_UNLOCKED]);
    printGoal("Train Key acquired",          goals[OBJ_TRAIN_KEY]);
    printGoal("Fuse installed",              goals[OBJ_FUSE_INSTALLED]);
    printGoal("Lift Pass collected",         goals[OBJ_LIFT_PASS]);
    printGoal("Passenger rescued",           goals[OBJ_PASSENGER_RESCUED]);
    printGoal("Cat secured",                 goals[OBJ_CAT_SECURED]);
    printGoal("Train prepared and boarded",  goals[OBJ_TRAIN_PREPARED]);
    printGoal("MISSION VICTORY",             goals[OBJ_MISSION_WON]);
}
