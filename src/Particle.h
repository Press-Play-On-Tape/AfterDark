#pragma once

// A bit of debris, dust or glass thrown up by a shot

#include <Arduino.h>
#include <Arduboy2.h> // Point

class Particle {
  	
	public:

		Point position; // in zoom units * 4
		int8_t vx;      // velocity in the same units per frame
		int8_t vy;
		uint8_t t;      // frames left to live (0 = free slot)
		
};
