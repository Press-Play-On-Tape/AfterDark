#pragma once

// A bit of debris, dust or glass thrown up by a shot

#include <Arduino.h>

class Particle {
  	
	public:

		int16_t x, y;  // position in zoom units * 4
		int8_t vx, vy; // velocity in the same units per frame
		uint8_t t;     // frames left to live (0 = free slot)
		
};
