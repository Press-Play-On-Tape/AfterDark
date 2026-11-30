#pragma once

// The player: the aim and the scope (with its sway and your breath), the rifle,
// your lives and your score.
//
// Self-contained: buttons and frame count come straight from Arduboy2 (they are
// static), sound from utils/Sound.h, and the sketch tells updateAim() whether the
// aim is over someone.

#include <Arduino.h>
#include <Arduboy2.h> // Point
#include "Enums.h"
#include "utils/Sound.h"

struct Player {

	Point aim;           // in zoom units (world * ScopeZoom)
	Point view;          // aim + sway: where the scope actually points
	bool scoped;         // looking through the scope
	bool holdingBreath;  // A held in the scope this frame
	uint8_t ampQ;        // scope sway (>> 3 gives the swing in pixels)
	uint8_t phase;       // where the sway is in its cycle
	uint8_t moveHeld;    // frames a direction has been held
	uint8_t aHeld;       // frames A has been held in the scope; 255 = ignore this press (it scoped in, or you gasped)
	uint8_t breath;      // frames of held breath left
	uint8_t accX;        // fractional aim movement, 1/8 zoom units
	uint8_t accY;
	uint8_t ammo;        // rounds left in the magazine
	uint8_t cycleTimer;  // frames until the next round is chambered (0 = ready to fire)
	uint8_t reloadTimer; // frames left reloading (0 = not reloading)
	uint8_t hearts;      // lives left
	uint16_t score;

	void newGame() {
		score = 0;
		hearts = Constants::MaxHearts;
	}

	// At the start of each area: a full magazine, scope down, aiming mid-screen
	void startLevel() {
		ammo = Constants::MagazineSize;
		reloadTimer = 0;
		cycleTimer = 0;
		aim.x = 64 * Constants::ScopeZoom;
		aim.y = 30 * Constants::ScopeZoom;
		scoped = false;
		ampQ = Constants::SwayStartQ;
		breath = Constants::BreathFrames;
	}

	// A: a tap scopes in; in the scope a tap scopes out, and holding it holds your breath
	void updateScope() {

		if (Arduboy2Base::justPressed(A_BUTTON)) {

			if (scoped) {
				aHeld = 0;
			}
			else {
				scoped = true;
				aHeld = 255; // releasing this press mustn't scope straight out again
				snd(Hz(800), 2);
			}

		}

		holdingBreath = false;

		if (scoped && Arduboy2Base::pressed(A_BUTTON) && aHeld != 255) {
			if (aHeld < 254)
				aHeld++;
			holdingBreath = aHeld > Constants::BreathTapFrames;
		}

		if (Arduboy2Base::justReleased(A_BUTTON) && scoped && aHeld <= Constants::BreathTapFrames) {
			scoped = false;
			snd(Hz(500), 2);
		}

		// held breath steadies the scope, but only for so long: then you gasp, and have to
		// let go and get your breath back
		if (holdingBreath) {

			if (!--breath) {
				ampQ = Constants::SwayGaspQ;
				aHeld = 255;
				snd(Hz(220), 8); // gasp
			}

		}
		else if (breath < Constants::BreathFrames && (Arduboy2Base::frameCount & 1)) {
			breath++;
		}

	}

	// D-pad: move the aim, then work out the scope's sway around it.
	// aimOverPerson: the aim is over someone (overPerson()), so gliding slows down
	void updateAim(bool aimOverPerson) {

		int8_t dx = 0;
		int8_t dy = 0;

		if (Arduboy2Base::pressed(LEFT_BUTTON)) 		dx = -1;
		if (Arduboy2Base::pressed(RIGHT_BUTTON))		dx = 1;
		if (Arduboy2Base::pressed(UP_BUTTON))			dy = -1;
		if (Arduboy2Base::pressed(DOWN_BUTTON))			dy = 1;

		// Aim movement, like key repeat with acceleration:
		//  - a tap moves exactly one pixel (one scope pixel when zoomed in)
		//  - holding pauses briefly, then glides, speeding up to a cap
		//  - pressing a new direction restarts this, so corrections stay fine
		const uint8_t tapStep = scoped ? 1 : Constants::ScopeZoom; // zoom units
		const uint8_t holdDelay = scoped ? 6 : 5;                  // frames before gliding
		const uint8_t vStart = scoped ? 4 : 8;                     // glide speed, 1/8 zoom units per frame...
		const uint8_t vRamp = scoped ? 1 : 2;                      // ...gaining this much each frame...
		const uint8_t vMax = scoped ? 16 : 26;                     // ...up to this (2 and 3.25 zoom units)

		if (Arduboy2Base::justPressed(LEFT_BUTTON) || Arduboy2Base::justPressed(RIGHT_BUTTON) ||
		    Arduboy2Base::justPressed(UP_BUTTON) || Arduboy2Base::justPressed(DOWN_BUTTON)) {

			moveHeld = 0;
			accX = 0;
			accY = 0;

		}

		int16_t mx = 0;
		int16_t my = 0;

		if (dx || dy) {

			if (moveHeld == 0) {

				mx = dx * tapStep;
				my = dy * tapStep;

			}
			else if (moveHeld >= holdDelay) {

				uint8_t v = min(vStart + (moveHeld - holdDelay) * vRamp, (int)vMax);
				if (aimOverPerson) {
					v = max(v * Constants::AimFrictionPercent / 100, (int)Constants::AimFrictionMinSpeed); // the aim drags over a person, so it's easy to stop on them
				}

				if (dx) {
					accX += v;
					mx = dx * (accX >> 3);
					accX &= 7;
				}
				
				if (dy) {
					accY += v;
					my = dy * (accY >> 3);
					accY &= 7;
				}

			}

			if (moveHeld < 255) {
				moveHeld++;
			}

		}
		else {
			moveHeld = 0;
		}

		aim.x = constrain(aim.x + mx, 0, 127 * Constants::ScopeZoom + 2);
		aim.y = constrain(aim.y + my, 0, Constants::StreetY * Constants::ScopeZoom + 2);

		// scope sway: grows while moving, settles when still
		if (dx || dy) {
			
			if (ampQ < Constants::SwayMoveQ) {
				ampQ += 2;
			}

		}
		else {

			// settles three times as fast with your breath held...
			uint8_t settle = holdingBreath ? 1 + (Arduboy2Base::frameCount & 1) : (Arduboy2Base::frameCount & 1);
			ampQ = ampQ > Constants::SwayRestQ + settle ? ampQ - settle : Constants::SwayRestQ;

		}

		if ((Arduboy2Base::frameCount % (holdingBreath ? 6 : 3)) == 0) {
			phase++; // ...and drifts at half speed, but never stops completely
		}

		uint8_t amp = ampQ >> 3;
		int16_t sx = ((int8_t)pgm_read_byte(&Constants::SwaySine[phase & 31]) * amp) >> 4;
		int16_t sy = ((int8_t)pgm_read_byte(&Constants::SwaySine[(phase * 2 + 8) & 31]) * amp) >> 4;
		view.x = aim.x + sx;
		view.y = aim.y + sy;

	}

	// The rifle: working the bolt after a shot, and reloading an empty magazine
	void updateRifle() {

		if (cycleTimer) {
	
			cycleTimer--;
			if (cycleTimer == 12) {
				snd(Hz(900), 2);
			}

		}

		if (reloadTimer) {

			reloadTimer--;

			if (reloadTimer == 50 || reloadTimer == 1) {
				snd(Hz(700), 2);
			}

			if (!reloadTimer) {
				ammo = Constants::MagazineSize;
			}

		}
		
	}

	void incHearts() {

		if (hearts < Constants::MaxHearts) {
			hearts++;
		}

	}

	void decHearts() {

		if (hearts) {
			hearts--;
		}

	}

};
