#include "switches.h"
#include "util.h"
#include "physics.h"
#include<cstring>
// Door lock mechanics, lifts, and cabinet verification without structures

 
// The secret cabinet code (digits found in F3-R2, F4-R3 and F5-R1)
static const char* SECRET_CODE = "427";
 
// ---------------------------------------------------------------------------
// Lift 1: joins Floor 1 and Floor 2 and always works.
// ---------------------------------------------------------------------------
bool canUseLift1(int fromFloor, int toFloor) {
    return (fromFloor == 1 && toFloor == 2) || (fromFloor == 2 && toFloor == 1);
}
 
// ---------------------------------------------------------------------------
// Lift 2: stops only at Floors 2, 4 and 5 (it skips Floor 3).
// It works when it has been repaired (fuse installed + lift pass), or while the
// player still has emergency trips left from the Emergency Access Card.
// ---------------------------------------------------------------------------
static bool isLift2Floor(int floorNo) {
    return floorNo == 2 || floorNo == 4 || floorNo == 5;
}
 
bool canUseLift2(int fromFloor, int toFloor, bool lift2Operational, int emergencyTripsLeft) {
    if (!isLift2Floor(fromFloor) || !isLift2Floor(toFloor)) return false;
    if (fromFloor == toFloor) return false;
    return lift2Operational || emergencyTripsLeft > 0;
}
 
// ---------------------------------------------------------------------------
// Locked door between F3-R1 and F3-R2: the Master Key must be in the inventory.
// ---------------------------------------------------------------------------
bool unlockFloor3Door(const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount) {
    return hasItem(inventory, inventoryCount, ENT_MASTER_KEY);
}
 
// ---------------------------------------------------------------------------
// Insert the Fuse into the Control Panel (the caller checks the player is in F3-R4).
// The fuse is used up, the objective is marked and the score is increased.
// ---------------------------------------------------------------------------
bool installFuseControlPanel(char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                             bool objectives[NUM_OBJECTIVES], int& score) {
    if (objectives[OBJ_FUSE_INSTALLED]) return false;               // already installed
    if (!hasItem(inventory, inventoryCount, ENT_FUSE)) return false; // no fuse to insert
 
    removeItem(inventory, inventoryCount, ENT_FUSE);
    objectives[OBJ_FUSE_INSTALLED] = true;
    applyScoreDelta(score, SCORE_INSTALL_FUSE);
    return true;
}
 
// ---------------------------------------------------------------------------
// The code is correct only if it is "427" AND all three clue digits were found.
// ---------------------------------------------------------------------------
bool verifyCabinetCode(const char* enteredCode, const bool objectives[NUM_OBJECTIVES]) {
    if (enteredCode == nullptr) return false;
 
    bool allCluesFound = objectives[OBJ_CLUE_4] && objectives[OBJ_CLUE_2] && objectives[OBJ_CLUE_7];
    if (!allCluesFound) return false;
 
    return strcmp(enteredCode, SECRET_CODE) == 0;
}
 
