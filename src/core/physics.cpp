#include "physics.h"
#include "util.h"
using namespace std;
// Movement validation and resource adjustments without structures
// Link types used besides the wall types from state.h
static const char LINK_STAIR = 'S';
static const char LINK_LIFT1 = '1';
static const char LINK_LIFT2 = '2';
static bool roomExists(int floorNo, int roomNo){
return floorNo >= 1 && floorNo <= NUM_FLOORS && roomNo >= 1 && roomNo <= ROOMS_PER_FLOOR;
}

// is Directly Connected
// Finds how two rooms are linked and stores it in outConnType:
//   'D' door, 'W' window, 'L' locked door, 'S' stairs, '1' Lift 1, '2' Lift 2.
// Returns false (and a wall / no-link type) if the player cannot go there directly.

bool isDirectlyConnected(int fromFloor, int fromRoom, int toFloor, int toRoom,const char sideLinks[NUM_FLOORS][ROOMS_PER_FLOOR - 1],char& outConnType){
outConnType = CONN_NONE;
if (!roomExists(fromFloor, fromRoom) || !roomExists(toFloor, toRoom)) 
return false;
if (fromFloor==toFloor && fromRoom==toRoom) 
return false;

// Same floor: next-door rooms use the connector read from building.txt
if (fromFloor==toFloor){
if (toRoom==fromRoom + 1) 
outConnType=sideLinks[fromFloor - 1][fromRoom - 1];
else if (toRoom==fromRoom - 1) 
outConnType = sideLinks[fromFloor - 1][toRoom - 1];
else 
return false;
return outConnType == CONN_DOOR || outConnType == CONN_WINDOW || outConnType == CONN_LOCKED_DOOR;
}
int low  = (fromFloor < toFloor) ? fromFloor : toFloor;
int high = (fromFloor < toFloor) ? toFloor : fromFloor;

// Stairs in R1: F1-F2, F2-F3 and F4-F5
if (fromRoom == 1 && toRoom == 1 && high == low + 1 && low != 3){ 
outConnType = LINK_STAIR;
return true;
}

// Lift 1: floors 1 and 2, rooms R2 or R3
if (low==1 && high==2 && (fromRoom==2 || fromRoom==3) && (toRoom==2 || toRoom==3)){
outConnType = LINK_LIFT1;
return true;
}

// Lift 2: floors 2, 4 and 5, room R4 (it skips floor 3)
bool fromOk = (fromFloor == 2 || fromFloor == 4 || fromFloor == 5);
bool toOk = (toFloor == 2 || toFloor == 4 || toFloor == 5);
if (fromRoom == 4 && toRoom == 4 && fromOk && toOk) {
outConnType = LINK_LIFT2;
return true;
}
return false;
}

// canTraverse: may the player pass this kind of link right now?
bool canTraverse(int targetFloor, int targetRoom, char connType,const char bag[MAX_INVENTORY_CAPACITY], int bagCount,int tripsLeft, bool lift2Ready){
if (!roomExists(targetFloor, targetRoom)) 
return false;
if (connType==CONN_DOOR || connType==CONN_WINDOW || connType==LINK_STAIR || connType==LINK_LIFT1){
return true;
}
if (connType==CONN_LOCKED_DOOR){
return hasItem(bag, bagCount, ENT_MASTER_KEY);
}
if (connType==LINK_LIFT2){
return lift2Ready || tripsLeft > 0;
}
return false;   // wall or no link
}

// Resources and score

void applyResourceDelta(int& energyLeft, int& timeLeft, int deltaEnergy, int deltaTime){
energyLeft += deltaEnergy;
timeLeft += deltaTime;
if (energyLeft>MAX_ENERGY) 
energyLeft = MAX_ENERGY;
if (energyLeft<0) 
energyLeft = 0;
if (timeLeft>MAX_TIME) 
timeLeft = MAX_TIME;
if (timeLeft < 0) 
timeLeft = 0;
}

void applyScoreDelta(int& points, int deltaScore) {
points += deltaScore;
if (points < 0) 
points = 0;
}


// Inventory helpers

bool hasItem(const char bag[MAX_INVENTORY_CAPACITY], int bagCount, char itemSymbol) {
for (int i = 0; i<bagCount && i<MAX_INVENTORY_CAPACITY; i++) {
if (bag[i] == itemSymbol) return true;
}
return false;
}

bool addItem(char bag[MAX_INVENTORY_CAPACITY], int& bagCount, char itemSymbol) {
if (bagCount < 0 || bagCount >= MAX_INVENTORY_CAPACITY) 
return false;   // full
bag[bagCount] = itemSymbol;
bagCount++;
return true;
}

bool removeItem(char bag[MAX_INVENTORY_CAPACITY], int& bagCount, char itemSymbol) {
for (int i = 0; i < bagCount && i < MAX_INVENTORY_CAPACITY; i++) {
if (bag[i] == itemSymbol) {
for (int j = i; j < bagCount - 1; j++) {
bag[j] = bag[j + 1];          // close the gap
}
bag[bagCount - 1] = ENT_NONE;
bagCount--;
return true;
 }
}
return false;   // item was not in the bag
}
