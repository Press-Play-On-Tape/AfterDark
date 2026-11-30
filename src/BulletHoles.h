#pragma once

// Bullet holes left in building walls by missed shots. The newest replaces the
// oldest once there are Constants::MaxBulletHoles of them.

#include <Arduino.h>
#include <Arduboy2.h> // Point
#include "Enums.h"

struct BulletHoles {

	Point holes[Constants::MaxBulletHoles]; // zoom units
	uint8_t numberOfHoles;                  // how many of holes[] are in use
	uint8_t holeIdx;                        // where the next hole goes

	void clear() {
		numberOfHoles = 0;
		holeIdx = 0;
	}

	void add(Point z) {
		holes[holeIdx] = z;
		holeIdx = (holeIdx + 1) % Constants::MaxBulletHoles;
		if (numberOfHoles < Constants::MaxBulletHoles)
			numberOfHoles++;
	}

};
