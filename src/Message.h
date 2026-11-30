#pragma once

// The message box at the top of the screen ("HEADSHOT!", "YOU ARE HIT!" ...),
// shown for a number of frames. Drawn by drawMsg() in AfterDark_Render.ino.

#include <Arduino.h>

struct Message {

	const __FlashStringHelper* text; // the message, in flash: F("...")
	uint8_t timer;                   // frames left to show it (0 = none)

	void show(const __FlashStringHelper* m, uint8_t frames) {
		text = m;
		timer = frames;
	}

	// once a frame, after drawing
	void update() {

		if (this->timer) {
			this->timer--;
		}

	}

};
