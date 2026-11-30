#pragma once

// The car that drives along the street every now and again, from either end

#include <Arduino.h>

struct Car {

	int16_t x4;     // centre, world x in 1/4 pixels
	int8_t dir;     // speed in 1/4 px per frame (+ right, - left); 0 = no car
	uint16_t timer; // frames until the next car

};
