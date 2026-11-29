#pragma once

// A person in the city: in a window, walking the street, or lying on a roof

#include <Arduino.h>
#include "Enums.h"

class Target {
  	
	public:
		
		TargetKind kind;
		TargetState state;

		uint8_t win;   // window index; Constants::RoofTargetBase + building on a roof; 255 on the street
		bool crouch;   // street hostile kneeling to fire
		bool faceR;    // rooftop sniper faces right
		bool headless; // killed by a headshot: drawn without a head
		int8_t dir;    // walking speed in 1/4 px per frame (0 = in window)
		int16_t x4;    // world x centre, in 1/4 pixels
		uint8_t y;     // world y top
		uint16_t t;    // frames in the current state
		uint16_t life; // frames before a civilian leaves / a hostile spots you
		
};
