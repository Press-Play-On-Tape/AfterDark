#pragma once

// A building on the skyline (front row or distant), in world pixels

#include <Arduino.h>

class Building {

	public:

		uint8_t x;   // left edge
		uint8_t top; // roof
		uint8_t w;   // width

};
