// AfterDark - title screen: the 'AFTER DARK' banner, the scope-sweep intro and
// the title menu. Arduino appends this tab after AfterDark_Render.ino, so it can
// use all the drawing helpers.

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------
// Blacks out column x except rows cy - h .. cy + h (h < 0: the whole column)
void maskColumn(int16_t x, int16_t cy, int16_t h) {

	if (x < 0 || x >= WIDTH) return;

	uint8_t* p = arduboy.getBuffer() + x;
	for (uint8_t page = 0; page < HEIGHT / 8; page++, p += WIDTH) {
		*p &= rowMask(page, cy - h, cy + h);
	}

}

// Black screen with a scope view of radius r at (cx, cy): rim and crosshair on top
void drawTitleScope(int16_t cx, int16_t cy, uint8_t r) {

	// the view is radius r - 1, leaving a 1px black ring inside the rim (at r + 1) so the
	// rim stands clear of the letters. Walk outwards from the centre column; the circle's
	// half-height only shrinks.
	int16_t h = r - 1;
	int16_t rr = (r - 1) * (r - 1);

	for (int16_t dx = 0; dx < WIDTH; dx++) {
		
		int16_t lim = rr - dx * dx;
		
		while (h >= 0 && h * h > lim) {
			h--;
		}
		
		maskColumn(cx - dx, cy, h);
		
		if (dx) {
			maskColumn(cx + dx, cy, h);
		}

	}

	// crosshair: four arms of a fixed length running in from the rim, so as the scope
	// pulls back they travel outwards with it (at sweep size they leave a small gap in
	// the middle). White hairlines with a 1px black border, so they show over the letters.
	constexpr uint8_t arm = Constants::TitleScopeRadius - 3;
	int16_t in = r - arm + 1; // distance from the centre to the inner end of each arm
	patFill(cx - r - 1, cy - 1, arm + 2, 3, FillPattern::SolidBlack);
	patFill(cx + in - 1, cy - 1, arm + 2, 3, FillPattern::SolidBlack);
	patFill(cx - 1, cy - r - 1, 3, arm + 2, FillPattern::SolidBlack);
	patFill(cx - 1, cy + in - 1, 3, arm + 2, FillPattern::SolidBlack);
	hlineW(cx - r, cy, arm);
	hlineW(cx + in, cy, arm);
	vlineW(cx, cy - r, arm);
	vlineW(cx, cy + in, arm);

	// rim last, so the arms' borders don't nick it
	arduboy.drawCircle(cx, cy, r + 1, WHITE);
}

// Scope position during the title sweep: one sine cycle over TitleScanFrames -
// centre, out to the right, across to the far left, and back to centre. Blends
// between neighbouring sine entries (1/8 steps) so the slow sweep glides.
int16_t titleScopeX(uint16_t t) {

	uint16_t phase = t * 64 / (Constants::TitleScanFrames / 4); // 0..255 over the sweep
	int16_t a = (int8_t)pgm_read_byte(&Constants::SwaySine[(phase >> 3) & 31]);
	int16_t b = (int8_t)pgm_read_byte(&Constants::SwaySine[((phase >> 3) + 1) & 31]);
	int16_t frac = phase & 7; // signed, so (b - a) * frac stays signed

	return 64 + (a * 8 + (b - a) * frac) * Constants::TitleSweep / 128;

}

// Animation frame of a bullet hole that lands at frame 'start': -1 before then, then
// 0, 1, 2 in quick succession, staying on the last frame
int8_t bulletHoleFrame(uint16_t start) {

	if (stateTimer < start) return -1;

	uint16_t f = (stateTimer - start) / Constants::TitleHoleFrameTime;
	return f < Constants::TitleHoleAnimFrames ? f : Constants::TitleHoleAnimFrames - 1;

}

// Only the hole's white cracks are drawn, so its black square doesn't blank the text
void drawBulletHole(int16_t x, int16_t y, uint16_t start) {

	int8_t f = bulletHoleFrame(start);

	if (f >= 0) {
		Sprites::drawSelfMasked(x, y, Images::BulletHole, f);
	}

}

// The bullet sound: a falling crack, one tone per animation frame as it arrives
void bulletHoleSound(uint16_t start) {

	uint16_t t = stateTimer - start;
	if (t == 0) {
		snd(Hz(1800), 2); // crack
	}
	else if (t == Constants::TitleHoleFrameTime) {
		snd(Hz(600), 3);
	}
	else if (t == Constants::TitleHoleFrameTime * 2) {
		snd(Hz(160), 6); // thud
	}

}

void drawTitle() {

	zoom = 1;
	offset.x = offset.y = 0;
	// the name alone, on black
	Sprites::drawOverwrite(Constants::TitleBannerX, Constants::TitleBannerY, Images::TitleBanner, 0); // opaque: no mask needed

	// intro: the scope sweeps across the name, then pulls back to reveal it all
	if (stateTimer < Constants::TitleIntroFrames) {

		int16_t cx = 64;
		uint8_t r = Constants::TitleScopeRadius;
		
		if (stateTimer < Constants::TitleScanFrames) {
			cx = titleScopeX(stateTimer);
		}
		else {
			r += (stateTimer - Constants::TitleScanFrames) * 2; // grows past the screen corners
		}

		drawTitleScope(cx, Constants::TitleScopeY, r);
		return; // the rest of the title appears once the name is revealed

	}

	// bottom line: the controls, the prompt and the best score take turns, 2 seconds each
	switch ((arduboy.frameCount / 120) % 3) {

		case 0:
			centerText(F("A TO SCOPE  B TO FIRE"), 57);
			break;

		case 1:
			centerText(F("PRESS A"), 57);
			break;

		default: 
			{
				// 'HIGH: ' is 6 characters (24px), then the digits
				int16_t x = 64 - (24 + numDigits(hiscore) * 4 - 1) / 2;
				font3x5.setCursor(x, 57);
				font3x5.print(F("HIGH:"));
				printLeft(hiscore, x + 24, 57);

			}
			break;
	}

	Sprites::drawOverwrite(0, 57, Images::HudSpeaker, arduboy.audio.enabled() ? 0 : 1); // waves / muted

	// two shots hit the screen once the name is revealed: top left, then bottom right
	drawBulletHole(-6, -6, Constants::TitleHole1Frame); // hanging off the corner
	drawBulletHole(WIDTH - 26, HEIGHT - 26, Constants::TitleHole2Frame);
}

// ---------------------------------------------------------------------------
// Update
// ---------------------------------------------------------------------------

void titleScreen() {

	if (arduboy.justPressed(B_BUTTON)) {
		arduboy.audio.toggle();
		arduboy.audio.saveOnOff();
	}

	if (stateTimer < Constants::TitleEndFrame) {
		stateTimer++; // drives the intro animation and the bullet holes after it
		bulletHoleSound(Constants::TitleHole1Frame);
		bulletHoleSound(Constants::TitleHole2Frame);
	}

	if (arduboy.justPressed(A_BUTTON)) {
	
		if (stateTimer < Constants::TitleIntroFrames) {
			stateTimer = Constants::TitleIntroFrames; // skip the intro
		}
		else {
			newGame();
		}

	}

	drawTitle();
}
