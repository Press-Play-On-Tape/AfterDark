#pragma once

// Sound effects: short beeps on the speaker (BeepPin1), only when sound is on.

#include <Arduboy2.h>
#include <Arduboy2Beep.h>

// Timer count for a tone of f Hz: the same value as BeepPin1::freq() (F_CPU / 8 / 2 = 1MHz
// timer), worked out at compile time - freq() uses float maths and a runtime division
// would pull in 32-bit division code. Always call snd() with Hz(<constant>).
constexpr uint16_t Hz(uint16_t f) {

	return (1000000UL + f / 2) / f - 1;

}

void snd(uint16_t count, uint8_t dur) {

	if (Arduboy2Audio::enabled()) {
		BeepPin1::tone(count, dur);
	}

}
