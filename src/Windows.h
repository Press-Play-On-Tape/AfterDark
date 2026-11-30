#pragma once

// The windows in the front buildings: where each one is and what it shows when
// nobody is in it. Set up by generateCity() in AfterDark.ino.

#include <Arduino.h>
#include "Enums.h"
#include "utils/PointU8.h"

PointU8 windows[Constants::MaxWindows];           // top left of each window, world pixels
WindowState windowsState[Constants::MaxWindows]; // lit, dark or blind down
uint8_t nwin;                                    // how many of the above are in use
