#include "util.h"
#include <iostream>
#include <cstring>
using namespace std;
// Primitive helper utilities, clamping, and screen control

// Keeps a number inside [minVal, maxVal]
int clampInt(int val, int minVal, int maxVal) {
    if (val < minVal) return minVal;
    if (val > maxVal) return maxVal;
    return val;
}

// Removes spaces, tabs and line endings from both ends of a string (in place)
void trimWhitespace(char* str) {
    if (str == nullptr) return;

    // cut the end
    int len = (int)strlen(str);
    while (len > 0 && (str[len - 1] == ' '  || str[len - 1] == '\t' ||
                       str[len - 1] == '\r' || str[len - 1] == '\n')) {
        str[len - 1] = '\0';
        len--;
    }

    // cut the start
    int start = 0;
    while (str[start] == ' ' || str[start] == '\t') {
        start++;
    }
    if (start > 0) {
        memmove(str, str + start, strlen(str + start) + 1);
    }
}

// True if both strings have exactly the same text (null-safe)
bool stringEquals(const char* a, const char* b) {
    if (a == nullptr || b == nullptr) return false;
    return strcmp(a, b) == 0;
}

// Prints a title between two lines
void printHeader(const char* title) {
    std::cout << "\n===========================================\n";
    std::cout << " " << (title != nullptr ? title : "") << "\n";
    std::cout << "===========================================\n";
}

// Clears the terminal (works on Linux, macOS and modern Windows terminals)
void clearScreen() {
    std::cout << "\033[2J\033[H";
}
