#pragma once

// Patterned rectangle fills, used for nearly all of AfterDark's drawing.

#include <Arduboy2.h>
#include "../Enums.h" // FillPattern, FillOperation

// Fast patterned rectangle, written straight into the frame buffer a byte
// (8 vertical pixels) at a time. Patterns are anchored to the screen.
uint8_t patByte(FillPattern pat, uint8_t x) {

	switch (pat) {
	
		case FillPattern::SolidWhite:						return 0xFF;
		case FillPattern::Dither50Percent:					return (x & 1) ? 0xAA : 0x55;
		case FillPattern::Dither25Percent:					return (x & 1) ? 0x22 : 0x88;
		case FillPattern::Dither12Percent:					return (x & 1) ? 0 : ((x & 2) ? 0x11 : 0x44);
		default:											return 0;
	}

}

void patFill(int16_t x, int16_t y, int16_t w, int16_t h, FillPattern pat, FillOperation op = FillOperation::Replace) {

	int16_t x1 = x + w;
	int16_t y1 = y + h;

	if (x < 0)					x = 0;
	if (y < 0)					y = 0;
	if (x1 > WIDTH)				x1 = WIDTH;
	if (y1 > HEIGHT)			y1 = HEIGHT;
	if (x >= x1 || y >= y1)		return;

	uint8_t pv[4]; // every pattern repeats every 4 columns
	uint8_t* buf = Arduboy2Base::sBuffer; // the same buffer arduboy.getBuffer() returns
	uint8_t n = x1 - x;

	for (uint8_t i = 0; i < 4; i++) {
		pv[i] = patByte(pat, i);
	}

	for (uint8_t page = y >> 3; page <= (uint8_t)((y1 - 1) >> 3); page++) {

		uint8_t top = page * 8;
		uint8_t mask = 0xFF;
		uint8_t* p = buf + page * WIDTH + x;
		uint8_t ph = x & 3;
	
		if (y > top)			mask &= 0xFF << (y - top);
		if (y1 < top + 8)		mask &= 0xFF >> (top + 8 - y1);

		if (op == FillOperation::Lighten) {

			for (uint8_t i = 0; i < n; i++, p++) {
				*p |= pv[(ph + i) & 3] & mask;
			}

		}
		else if (op == FillOperation::Darken) {

			for (uint8_t i = 0; i < n; i++, p++) {
				*p &= pv[(ph + i) & 3] | ~mask;
			}

		}
		else {

			for (uint8_t i = 0; i < n; i++, p++) {
				*p = (*p & ~mask) | (pv[(ph + i) & 3] & mask);
			}
		
		}
	}

}
