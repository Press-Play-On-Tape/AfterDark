// AfterDark - rendering: frame-buffer fill primitives and all drawing.
// Arduino appends this tab after AfterDark.ino, so it can use everything defined there.

// ---------------------------------------------------------------------------
// Fill primitives
// ---------------------------------------------------------------------------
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

void patFill(int16_t x, int16_t y, int16_t w, int16_t h, FillPattern pat, FillOperation op) { // default op declared in AfterDark.ino
	int16_t x1 = x + w, y1 = y + h;
	if (x < 0)
		x = 0;
	if (y < 0)
		y = 0;
	if (x1 > WIDTH)
		x1 = WIDTH;
	if (y1 > HEIGHT)
		y1 = HEIGHT;
	if (x >= x1 || y >= y1)
		return;
	uint8_t pv[4]; // every pattern repeats every 4 columns
	for (uint8_t i = 0; i < 4; i++)
		pv[i] = patByte(pat, i);
	uint8_t* buf = arduboy.getBuffer();
	uint8_t n = x1 - x;
	for (uint8_t page = y >> 3; page <= (uint8_t)((y1 - 1) >> 3); page++) {
		uint8_t top = page * 8;
		uint8_t mask = 0xFF;
		if (y > top)
			mask &= 0xFF << (y - top);
		if (y1 < top + 8)
			mask &= 0xFF >> (top + 8 - y1);
		uint8_t* p = buf + page * WIDTH + x;
		uint8_t ph = x & 3;
		if (op == FillOperation::Lighten)
			for (uint8_t i = 0; i < n; i++, p++)
				*p |= pv[(ph + i) & 3] & mask;
		else if (op == FillOperation::Darken)
			for (uint8_t i = 0; i < n; i++, p++)
				*p &= pv[(ph + i) & 3] | ~mask;
		else
			for (uint8_t i = 0; i < n; i++, p++)
				*p = (*p & ~mask) | (pv[(ph + i) & 3] & mask);
	}
}

// Byte-wise white lines / rectangle outline (Arduboy2's draw one pixel at a time)
inline void hlineW(int16_t x, int16_t y, int16_t w) {
	patFill(x, y, w, 1, FillPattern::SolidWhite);
}

inline void vlineW(int16_t x, int16_t y, int16_t h) {
	patFill(x, y, 1, h, FillPattern::SolidWhite);
}

void rectW(int16_t x, int16_t y, int16_t w, int16_t h) {
	if (x >= WIDTH || y >= HEIGHT || x + w <= 0 || y + h <= 0)
		return;
	hlineW(x, y, w);
	hlineW(x, y + h - 1, w);
	vlineW(x, y, h);
	vlineW(x + w - 1, y, h);
}

// patFill in world coordinates using the current zoom
void wFill(int16_t wx, int16_t wy, int16_t ww, int16_t wh, FillPattern pat, FillOperation op = FillOperation::Replace) {
	patFill(TX(wx), TY(wy), ww * zoom, wh * zoom, pat, op);
}

// ---------------------------------------------------------------------------
// Drawing
// ---------------------------------------------------------------------------
// Muzzle glint of a hostile aiming at you: a small star (images/glint_9x8.png)
// centred on (x, y), in white, or in black over a lit window
void drawGlint(int16_t x, int16_t y, uint8_t c) {
	if (c == WHITE)
		Sprites::drawSelfMasked(x - 4, y - 3, Images::GLINT, 0);
	else
		Sprites::drawErase(x - 4, y - 3, Images::GLINT, 0);
}

// Which frame of Images::WINDOW_BIG / Images::WINDOW_SMALL to show for window i; occ gets its occupant
uint8_t windowFrame(uint8_t i, const Target** occ) {
	uint8_t st = static_cast<uint8_t>(winState[i]); // empty-window frame
	*occ = 0;
	for (uint8_t k = 0; k < Constants::MaxTargets; k++) {
		const Target& t = tg[k];
		if (t.kind == TargetKind::None || t.win != i)
			continue;
		*occ = &t;
		bool lit = winState[i] == WindowState::Lit;
		if (t.state == TargetState::Dead && t.headless) // headshot: stands headless a moment, then drops out of sight
			return t.t < Constants::HeadshotFrames ? (lit ? Constants::WindowFrameLitPerson : Constants::WindowFramePerson) + winFrame(t) : st;
		if (t.state == TargetState::Dead)
			return (t.t > 26 && (t.t & 2)) ? st : Constants::WindowFrameSlumped + lit;
		if (zoom == 1 && t.state == TargetState::Aiming && (t.t & 8))
			return st; // blinking = danger
		return (lit ? Constants::WindowFrameLitPerson : Constants::WindowFramePerson) + winFrame(t);
	}
	return st;
}

// Where a headshot victim's head was (screen pixels): a puff at first, then just the
// background - black, or white in a lit window
void drawHeadGone(int16_t x, int16_t y, uint8_t w, uint8_t h, bool lit, uint16_t t) {
	patFill(x, y, w, h, t < Constants::HeadshotPuffFrames ? FillPattern::Dither50Percent : (lit ? FillPattern::SolidWhite : FillPattern::SolidBlack));
}

// Street-level people (people in windows are part of the window frames)
void drawTarget(const Target& t) {
	if (t.state == TargetState::Dead && t.t > 26 && (t.t & 2))
		return;
	int16_t wx = t.x4 >> 2;
	int16_t sink = t.state == TargetState::Dead ? t.t / 2 : 0; // slumps into the street (re-covered below)
	bool walk = t.state == TargetState::Active && ((t.x4 >> 3) & 1);

	if (zoom == 1) {
		if (t.state == TargetState::Aiming && (t.t & 8))
			return; // blinking = danger
		int16_t x = TX(wx - 1) - 1, y = TY(t.y) + sink / Constants::ScopeZoom - 1;
		if (t.state == TargetState::Aiming) {
			// rifle raised, facing the way he was walking: 0/1 standing left/right, 2/3 kneeling
			uint8_t af = (t.crouch ? 2 : 0) + (t.dir > 0 ? 1 : 0);
			Sprites::drawExternalMask(x - 3, y, Images::PEOPLE_SMALL_AIM, Images::PEOPLE_SMALL_AIM_MASK, af, af);
		}
		else {
			Sprites::drawExternalMask(x, y, Images::PEOPLE_SMALL_STREET, Images::PEOPLE_SMALL_STREET_MASK, walk, walk); // 0 stand, 1 walk
		}
	}
	else {
		int16_t x = TX(wx) - 5, y = TY(t.y) + sink;
		uint8_t f = streetFrame(t);
		Sprites::drawExternalMask(x - 1, y - 1, Images::PEOPLE_STREET, Images::PEOPLE_STREET_MASK, f, f);
		if (t.headless)
			drawHeadGone(x + 2, y - 1, 9, 8, false, t.t); // sheet columns 3..11, rows 0..7: leaves the neck
		if (t.state == TargetState::Aiming && (t.t & 8))
			drawGlint(x + 6, y + (t.crouch ? 15 : 9), WHITE);
	}
}

// The passing car: even frames drive left, odd frames drive right, and each pair is one
// step of the wheels turning (4 steps), advanced by the distance driven. The sheets
// store the body once per direction plus a strip with the wheels (see png2sprites.py)
void drawCar() {
	if (!carDir)
		return;

	bool big = zoom > 1;
	uint8_t right = carDir > 0, f = (((right ? carX4 : -carX4) >> Constants::CarWheelShift) & 3) * 2 + right; // frames play in sheet order either way
	int16_t wx = (carX4 >> 2) - Constants::CarWidth / 2;
	// sheets have a 1px outline border; the car is drawn one more pixel up (-2, not -1)
	int16_t x = TX(wx) - 1, y = TY(Constants::StreetY - Constants::CarHeight) - 2;
	if (big) {
		Sprites::drawExternalMask(x, y, Images::CAR_BIG, Images::CAR_BIG_MASK, right, right);
		Sprites::drawExternalMask(x + Images::CAR_BIG_ANIM_X, y + Images::CAR_BIG_ANIM_Y, Images::CAR_BIG_ANIM, Images::CAR_BIG_ANIM_MASK, f, f);
	}
	else {
		Sprites::drawExternalMask(x, y, Images::CAR_SMALL, Images::CAR_SMALL_MASK, right, right);
		Sprites::drawExternalMask(x + Images::CAR_SMALL_ANIM_X, y + Images::CAR_SMALL_ANIM_Y, Images::CAR_SMALL_ANIM, Images::CAR_SMALL_ANIM_MASK, f, f);
	}
}

// A missed enemy shot: a tracer streaks from the shooter towards you, then cracks the
// screen with the bullet hole (spreading over its three frames) until it flickers out
void drawMiss() {
	if (!missT)
		return;
	uint8_t e = Constants::MissShotFrames - missT; // frames since the shot
	if (e < Constants::MissTracerFrames) {
		// muzzle flash, then a trail 48 steps long from the muzzle to the hole: the head
		// moves 8 steps a frame and is drawn thicker than the tail behind it
		int16_t sx = TX(missFromX), sy = TY(missFromY);
		if (e < 2)
			drawGlint(sx, sy, WHITE);
		uint8_t head = (e + 1) * 8;
		for (uint8_t k = head > 24 ? head - 24 : 0; k <= head; k++) {
			int16_t x = sx + (missX - sx) * k / 48, y = sy + (missY - sy) * k / 48;
			arduboy.drawPixel(x, y, WHITE);
			if (k + 6 > head) { // the bullet itself
				arduboy.drawPixel(x + 1, y, WHITE);
				arduboy.drawPixel(x, y + 1, WHITE);
				arduboy.drawPixel(x + 1, y + 1, WHITE);
			}
		}
		return;
	}
	if (missT < 24 && (missT & 2))
		return; // flickering out
	e -= Constants::MissTracerFrames;
	patFill(missX - 3, missY - 3, 6, 6, FillPattern::SolidBlack); // the hole itself
	Sprites::drawSelfMasked(missX - 15, missY - 15, Images::BULLET_HOLE, e < 2 ? e : 2);
}

// Prone sniper: frame 0 faces left, 1 faces right
void drawRoofSniper(const Target& t) {
	if (t.state == TargetState::Dead && (t.t & 2))
		return; // hit: flickers out
	bool aiming = t.state == TargetState::Aiming && (t.t & 8);
	if (zoom == 1 && aiming)
		return; // blinking = danger
	uint8_t f = t.faceR;
	// sheets have a 1px outline border; drawn 1px high so the bottom edge sits in the
	// black strip above the roof ledge rather than cutting into the ledge line
	int16_t x = TX(t.x4 >> 2) - 1, y = TY(t.y) - 2;
	bool big = zoom > 1;
	Sprites::drawExternalMask(x, y, big ? Images::PEOPLE_ROOF : Images::PEOPLE_SMALL_ROOF, big ? Images::PEOPLE_ROOF_MASK : Images::PEOPLE_SMALL_ROOF_MASK, f, f);
	if (big && t.headless)
		drawHeadGone(x + (f ? 9 : 12), y, 5, 4, false, t.t); // sheet columns 12..16 (mirrored facing right), rows 0..3
	if (big && aiming)
		drawGlint(t.faceR ? x + 24 : x + 1, y + 4, WHITE); // muzzle
}

void drawCloud(int16_t cx, int16_t cy) {
	// dim whatever is behind (moon, stars), then add a faint texture
	for (uint8_t pass = 0; pass < 2; pass++) {
		FillPattern pat = pass ? FillPattern::Dither12Percent : FillPattern::Dither50Percent;
		FillOperation op = pass ? FillOperation::Lighten : FillOperation::Darken;
		wFill(cx + 7, cy, 6, 1, pat, op);
		wFill(cx + 3, cy + 1, 14, 1, pat, op);
		wFill(cx, cy + 2, 22, 1, pat, op);
		wFill(cx + 2, cy + 3, 17, 1, pat, op);
		wFill(cx + 8, cy + 4, 8, 1, pat, op);
	}
}

// Dithered disc, OR'd on (soft glow)
void glowDisc(int16_t cx, int16_t cy, uint8_t r, FillPattern pat) {
	for (int8_t dy = -r; dy <= (int8_t)r; dy++) {
		uint8_t h = 0;
		while ((h + 1) * (h + 1) + dy * dy <= r * r)
			h++;
		patFill(cx - h, cy + dy, 2 * h + 1, 1, pat, FillOperation::Lighten);
	}
}

void drawLamp(uint8_t lx, bool on) {
	bool big = zoom > 1;
	int16_t x0 = TX(lx - 1), y0 = TY(Constants::StreetY - 14);
	int16_t cx = x0 + (big ? 11 : 4); // lens centre
	int16_t lensY = y0 + (big ? 7 : 3);
	int16_t groundY = TY(Constants::StreetY);
	if (cx + 9 * zoom < 0 || cx - 9 * zoom > 127)
		return; // nothing of it on screen

	if (on) {
		// halo around the lantern
		glowDisc(cx, lensY, 3 * zoom, FillPattern::Dither12Percent);
		glowDisc(cx, lensY, zoom + 1, FillPattern::Dither25Percent);
		// cone of light: brighter near the lamp, fading toward the street
		int16_t top = lensY + 1, len = groundY - top;
		for (int16_t y = max(top, 0); y < min(groundY, (int16_t)Constants::HudTop); y++) {
			int16_t d = y - top;
			int16_t hw2 = zoom + d / 2;
			patFill(cx - hw2, y, 2 * hw2 + 1, 1, d < len / 3 ? FillPattern::Dither25Percent : FillPattern::Dither12Percent, FillOperation::Lighten);
		}
		// pool of light on the pavement: bright centre, soft edges
		patFill(cx - 8 * zoom, groundY - zoom, 16 * zoom + 1, zoom, FillPattern::Dither12Percent, FillOperation::Lighten);
		patFill(cx - 4 * zoom, groundY - zoom, 8 * zoom + 1, zoom, FillPattern::Dither25Percent, FillOperation::Lighten);
		patFill(cx - 2 * zoom, groundY - 1, 4 * zoom + 1, 1, FillPattern::Dither50Percent, FillOperation::Lighten);
	}

	// the lamp itself (frame 0 lit, 1 shot out; mask carries the black outline)
	uint8_t f = on ? 0 : 1;
	Sprites::drawExternalMask(x0 - 1, y0 - 1, big ? Images::LAMP_BIG : Images::LAMP_SMALL, big ? Images::LAMP_BIG_MASK : Images::LAMP_SMALL_MASK, f, f);
}

// One side of a building: frame 0 is the roof corner, frame 1 an 8-row piece of
// wall repeated down to the street (anything below the street is covered later).
void drawBuildingSide(int16_t x, int16_t y, const uint8_t* img, const uint8_t* msk) {
	if (x >= WIDTH || x + (int16_t)pgm_read_byte(img) <= 0)
		return;
	Sprites::drawExternalMask(x, y, img, msk, 0, 0);
	int16_t bottom = min(TY(Constants::StreetY), (int16_t)Constants::HudTop);
	for (y += 8; y < -7; y += 8) {
	} // skip pieces above the screen
	for (; y < bottom; y += 8)
		Sprites::drawExternalMask(x, y, img, msk, 1, 1);
}

// Night sky: stars, moon and drifting clouds
void drawSky() {
	uint16_t fc = arduboy.frameCount;
	uint8_t half = zoom / 2;

	// stars, a few twinkling
	for (uint8_t i = 0; i < Constants::StarCount; i++) {
		if ((((fc >> 3) + i * 7) % 29) == 0)
			continue;
		int16_t sx = TX(starX[i]) + half, sy = TY(starY[i]) + half;
		arduboy.drawPixel(sx, sy, WHITE);
		if (zoom > 1 && (i & 3) == 0) { // brighter stars get a sparkle in the scope
			arduboy.drawPixel(sx - 1, sy, WHITE);
			arduboy.drawPixel(sx + 1, sy, WHITE);
			arduboy.drawPixel(sx, sy - 1, WHITE);
			arduboy.drawPixel(sx, sy + 1, WHITE);
		}
	}

	// drifting clouds: drawn before the moon, so they always pass behind it
	for (uint8_t c = 0; c < 2; c++) {
		int16_t cx = (int16_t)((cloudX[c] + (fc >> 5) * (c + 1)) % 200) - 40;
		drawCloud(cx, c ? 15 : 5);
	}

	// moon: gibbous with a shaded limb and craters, centred on world (112, 7).
	// The small sheet is 13x13 from (106, 1); the big one is 33x33 from (107, 2) at 3x zoom.
	if (zoom > 1)
		Sprites::drawExternalMask(TX(107), TY(2), Images::MOON_BIG, Images::MOON_BIG_MASK, 0, 0);
	else
		Sprites::drawExternalMask(TX(106), TY(1), Images::MOON_SMALL, Images::MOON_SMALL_MASK, 0, 0);
}

void drawScene() {
	uint16_t fc = arduboy.frameCount;
	drawSky();

	// distant skyline (dim)
	for (uint8_t i = 0; i < nback; i++) {
		Building& b = back[i];
		wFill(b.x, b.top, b.w, Constants::StreetY - b.top, FillPattern::Dither12Percent);
		wFill(b.x, b.top, b.w, 1, FillPattern::Dither50Percent);
	}

	// front buildings
	for (uint8_t i = 0; i < nb; i++) {
		Building& b = blds[i];
		// wall, roof ledge, roof edge and the black strip above the ledge...
		int16_t lx = TX(b.x - 1), lw = (b.w + 2) * zoom;
		wFill(b.x, b.top, b.w, Constants::StreetY - b.top, FillPattern::SolidBlack);
		patFill(lx - 1, TY(b.top - 1) - 1, lw + 2, 1, FillPattern::SolidBlack);
		wFill(b.x - 1, b.top - 1, b.w + 2, 1, zoom > 1 ? FillPattern::Dither50Percent : FillPattern::SolidWhite);
		hlineW(lx, TY(b.top - 1), lw);
		hlineW(TX(b.x), TY(b.top), b.w * zoom);
		// ...then the two sides (edge and black surround) from the edge sprites
		if (zoom > 1) {
			drawBuildingSide(lx - 1, TY(b.top - 1) - 1, Images::BUILDING_LEFT_BIG, Images::BUILDING_LEFT_BIG_MASK);
			drawBuildingSide(TX(b.x + b.w) - 6, TY(b.top - 1) - 1, Images::BUILDING_RIGHT_BIG, Images::BUILDING_RIGHT_BIG_MASK);
		}
		else {
			drawBuildingSide(TX(b.x - 2), TY(b.top - 2), Images::BUILDING_LEFT_SMALL, Images::BUILDING_LEFT_SMALL_MASK);
			drawBuildingSide(TX(b.x + b.w - 2), TY(b.top - 2), Images::BUILDING_RIGHT_SMALL, Images::BUILDING_RIGHT_SMALL_MASK);
		}

		bool big = zoom > 1;
		switch (b.w % 3) {
		case 0: { // antenna with blinking beacon (frame 0 on, 1 off); sheets have a 1px outline border
			uint8_t ax = b.x + b.w / 2, f = (fc & 32) ? 0 : 1;
			Sprites::drawExternalMask(TX(ax) - 1 - big, TY(b.top - 8) - 1 + big, big ? Images::ANTENNA_BIG : Images::ANTENNA_SMALL, big ? Images::ANTENNA_BIG_MASK : Images::ANTENNA_SMALL_MASK, f, f);
			break;
		}
		case 1: // water tower
			// sheets have a 1px outline border, hence the -1
			Sprites::drawExternalMask(TX(b.x + 3) - 1, TY(b.top - 9) - 1, big ? Images::WATER_TOWER_BIG : Images::WATER_TOWER_SMALL, big ? Images::WATER_TOWER_BIG_MASK : Images::WATER_TOWER_SMALL_MASK, 0, 0);
			break;
		default: // rooftop vent box
			Sprites::drawExternalMask(TX(b.x + b.w - 8), TY(b.top - 3), big ? Images::VENT_BIG : Images::VENT_SMALL, big ? Images::VENT_BIG_MASK : Images::VENT_SMALL_MASK, 0, 0);
			break;
		}
	}

	// rooftop snipers, lying on the ledge
	for (uint8_t i = 0; i < Constants::MaxTargets; i++)
		if (tg[i].kind != TargetKind::None && onRoof(tg[i]))
			drawRoofSniper(tg[i]);

	// windows: one pre-drawn frame each (empty / lit / blind / occupied / slumped).
	// The big frames stop above the bottom of the frame under the sill, the same in
	// every frame, so that is drawn here: sides and bottom edge, black inside.
	for (uint8_t i = 0; i < nwin; i++) {
		const Target* occ;
		uint8_t f = windowFrame(i, &occ);
		int16_t x = TX(winX[i] - 1), y = TY(winY[i]);
		Sprites::drawOverwrite(x, y, zoom > 1 ? Images::WINDOW_BIG : Images::WINDOW_SMALL, f);
		if (zoom > 1) {
			patFill(x + 3, y + 24, 21, 3, FillPattern::SolidWhite);
			patFill(x + 4, y + 24, 19, 2, FillPattern::SolidBlack);
		}
		if (zoom > 1 && occ && occ->state == TargetState::Dead && occ->headless && occ->t < Constants::HeadshotFrames)
			drawHeadGone(x + 9, y + 3, 9, 7, winState[i] == WindowState::Lit, occ->t); // sheet columns 9..17, rows 3..9: leaves the neck
		if (zoom > 1 && occ && occ->state == TargetState::Aiming && (occ->t & 8))
			drawGlint(x + 13, y + 12, winState[i] == WindowState::Lit ? BLACK : WHITE);
	}

	// street
	int16_t gx0 = max(0, TX(0)), gx1 = min(128, TX(128));
	hlineW(gx0, TY(Constants::StreetY), gx1 - gx0);

	// street lamps
	for (uint8_t i = 0; i < Constants::StreetLampCount; i++)
		drawLamp(pgm_read_byte(&Constants::StreetLampX[i]), lampOn & (1 << i));

	// bullet holes in walls
	for (uint8_t i = 0; i < nhole; i++) {
		int16_t x = ZX(holes[i].x), y = ZY(holes[i].y);
		if (zoom == 1)
			arduboy.drawPixel(x, y, WHITE);
		else {
			arduboy.drawPixel(x - 1, y - 1, WHITE);
			arduboy.drawPixel(x + 1, y - 1, WHITE);
			arduboy.drawPixel(x - 1, y + 1, WHITE);
			arduboy.drawPixel(x + 1, y + 1, WHITE);
			arduboy.drawPixel(x, y, BLACK);
		}
	}

	for (uint8_t i = 0; i < Constants::MaxTargets; i++)
		if (tg[i].kind != TargetKind::None && tg[i].win == 255)
			drawTarget(tg[i]);
	drawCar(); // in front of the people on the street

	// re-cover what street sprites drew past: the street line and below it
	int16_t gy = TY(Constants::StreetY);
	if (gy + 1 < Constants::HudTop)
		patFill(0, gy + 1, 128, Constants::HudTop - gy - 1, FillPattern::SolidBlack);
	hlineW(gx0, gy, gx1 - gx0);

	// debris / dust. In the scope each bit gets a black border, like the sprites, so it
	// shows against lit windows too: all the borders first, then all the white, so one
	// particle's border can't cut into another
	for (uint8_t pass = zoom > 1 ? 0 : 1; pass < 2; pass++) {
		for (uint8_t i = 0; i < Constants::MaxParticles; i++) {
			if (!parts[i].t)
				continue;
			int16_t x = ZX(parts[i].x >> 2), y = ZY(parts[i].y >> 2);
			uint8_t w = (zoom > 1 && parts[i].t > 12) ? 2 : 1; // fresh bits are bigger
			if (pass == 0)
				patFill(x - 1, y - 1, w + 2, 3, FillPattern::SolidBlack);
			else
				patFill(x, y, w, 1, FillPattern::SolidWhite);
		}
	}
}

// Bits of an 8-row page covered by rows y0..y1 (inclusive)
uint8_t rowMask(uint8_t page, int16_t y0, int16_t y1) {
	int16_t lo = y0 - page * 8, hi = y1 - page * 8;
	if (hi < 0 || lo > 7 || hi < lo)
		return 0;
	if (lo < 0)
		lo = 0;
	if (hi > 7)
		hi = 7;
	return (0xFF << lo) & (0xFF >> (7 - hi));
}

// Rows [ScopeCentreY - h(d), ScopeCentreY - h(d+1) - 1] form the circle's edge in column offset d
// (and mirrored below). h(d+1) is -1 just past the edge so the outermost column is solid.
int8_t chord(const uint8_t* t, uint8_t r, uint8_t d) {
	return d > r ? -1 : pgm_read_byte(&t[d]);
}

void drawScopeOverlay() {
	// One pass per column, a byte (8 rows) at a time: black outside the lens,
	// a dithered vignette inside its edge, then the lens ring and the tube rim.
	uint8_t* buf = arduboy.getBuffer();
	for (uint8_t x = 0; x < WIDTH; x++) {
		uint8_t d = x > Constants::ScopeCentreX ? x - Constants::ScopeCentreX : Constants::ScopeCentreX - x;
		int8_t lens = chord(Constants::ScopeLensHalfWidth, Constants::ScopeRadius, d), rim = chord(Constants::ScopeRimHalfWidth, Constants::ScopeRadius + 3, d);
		int8_t lensIn = chord(Constants::ScopeLensHalfWidth, Constants::ScopeRadius, d + 1), rimIn = chord(Constants::ScopeRimHalfWidth, Constants::ScopeRadius + 3, d + 1);
		uint8_t pat = (x & 1) ? 0xAA : 0x55;
		bool edgeCol = d > Constants::ScopeRadius - 3;
		for (uint8_t page = 0; page < 8; page++) {
			uint8_t* p = buf + page * WIDTH + x;
			uint8_t v = 0;
			if (lens >= 0) {
				uint8_t in = rowMask(page, Constants::ScopeCentreY - lens, Constants::ScopeCentreY + lens);
				uint8_t band = edgeCol ? in : (rowMask(page, Constants::ScopeCentreY - lens, Constants::ScopeCentreY - lens + 2) | rowMask(page, Constants::ScopeCentreY + lens - 2, Constants::ScopeCentreY + lens));
				v = *p & in & (~band | pat);
				v |= rowMask(page, Constants::ScopeCentreY - lens, Constants::ScopeCentreY - lensIn - 1) | rowMask(page, Constants::ScopeCentreY + lensIn + 1, Constants::ScopeCentreY + lens);
			}
			if (rim >= 0)
				v |= rowMask(page, Constants::ScopeCentreY - rim, Constants::ScopeCentreY - rimIn - 1) | rowMask(page, Constants::ScopeCentreY + rimIn + 1, Constants::ScopeCentreY + rim);
			*p = v;
		}
	}

	// lens glare
	for (uint8_t i = 0; i < sizeof(Constants::LensGlareOffsets) / 2; i++)
		arduboy.drawPixel(Constants::ScopeCentreX + (int8_t)pgm_read_byte(&Constants::LensGlareOffsets[i][0]), Constants::ScopeCentreY + (int8_t)pgm_read_byte(&Constants::LensGlareOffsets[i][1]), WHITE);

	// reticle: thick outer posts, thin inner lines, open centre
	patFill(Constants::ScopeCentreX - Constants::ScopeRadius, Constants::ScopeCentreY - 1, Constants::ScopeRadius - 14, 3, FillPattern::SolidWhite);
	patFill(Constants::ScopeCentreX + 15, Constants::ScopeCentreY - 1, Constants::ScopeRadius - 14, 3, FillPattern::SolidWhite);
	patFill(Constants::ScopeCentreX - 1, Constants::ScopeCentreY + 15, 3, Constants::ScopeRadius - 14, FillPattern::SolidWhite);
	hlineW(Constants::ScopeCentreX - 14, Constants::ScopeCentreY, 11);
	hlineW(Constants::ScopeCentreX + 4, Constants::ScopeCentreY, 11);
	vlineW(Constants::ScopeCentreX, Constants::ScopeCentreY - Constants::ScopeRadius, Constants::ScopeRadius - 3);
	vlineW(Constants::ScopeCentreX, Constants::ScopeCentreY + 4, 11);
	arduboy.drawPixel(Constants::ScopeCentreX, Constants::ScopeCentreY, WHITE);
	for (int8_t k = 6; k <= 12; k += 6) { // mil dots
		arduboy.drawPixel(Constants::ScopeCentreX - k, Constants::ScopeCentreY + 2, WHITE);
		arduboy.drawPixel(Constants::ScopeCentreX + k, Constants::ScopeCentreY + 2, WHITE);
		arduboy.drawPixel(Constants::ScopeCentreX - 2, Constants::ScopeCentreY + k, WHITE);
	}
}

void drawCrosshair() {
	int16_t x = aimX / Constants::ScopeZoom + shX, y = aimY / Constants::ScopeZoom + shY;
	Sprites::drawExternalMask(x - 6, y - 6, Images::CROSSHAIR, Images::CROSSHAIR_MASK, 0, 0); // includes a black halo
}

uint8_t numDigits(uint16_t n) {
	uint8_t d = 1;
	while (n >= 10) {
		n /= 10;
		d++;
	}
	return d;
}

// Text is always Font3x5: 3x5 glyphs on a 4px pitch, drawn one row below the cursor
uint8_t textWidth(const __FlashStringHelper* s) {
	return strlen_P((PGM_P)s) * 4 - 1;
}

void centerText(const __FlashStringHelper* s, int16_t y) {
	font3x5.setCursor(64 - textWidth(s) / 2, y);
	font3x5.print(s);
}

// Prints n so that its last digit ends at column right - 1. Digits are drawn
// right to left straight from n (cheaper than Print's number formatting).
void printRight(uint16_t n, int16_t right, int16_t y) {
	int16_t x = right - 3;
	do {
		font3x5.printChar('0' + n % 10, x, y);
		x -= 4;
		n /= 10;
	} while (n);
}

void printLeft(uint16_t n, int16_t x, int16_t y) {
	printRight(n, x + numDigits(n) * 4 - 1, y);
}

// A panel row: label on the left, number right-aligned
void panelRow(const __FlashStringHelper* label, uint16_t n, int16_t x, int16_t right, int16_t y) {
	font3x5.setCursor(x, y);
	font3x5.print(label);
	printRight(n, right, y);
}

void drawHUD() {
	patFill(0, Constants::HudTop, 128, HEIGHT - Constants::HudTop, FillPattern::SolidBlack);
	const uint8_t y = Constants::HudTop + 1; // icons occupy rows 59..63; Font3x5 draws one row below its cursor

	for (uint8_t i = 0; i < 3; i++)
		Sprites::drawOverwrite(i * 6, y, Images::HUD_HEART, i < hearts ? 0 : 1);

	if (reloadT) {
		if (reloadT & 8) {
			font3x5.setCursor(20, Constants::HudTop);
			font3x5.print(F("RLD"));
		}
	}
	else {
		for (uint8_t i = 0; i < Constants::MagazineSize; i++)
			Sprites::drawOverwrite(20 + i * 3, y, Images::HUD_BULLET, i < ammo ? 0 : 1);
	}

	// hostiles remaining
	Sprites::drawOverwrite(38, y, Images::HUD_TARGET, 0);
	printLeft(killsNeeded - kills, 44, Constants::HudTop);

	// visibility: an eye (closed when the street is dark) and one bar per lit lamp
	uint8_t lit = litLamps();
	Sprites::drawOverwrite(57, y, Images::HUD_EYE, lit ? 0 : 1);
	Sprites::drawOverwrite(68, y, Images::HUD_BARS, lit);

	printRight(score, 128, Constants::HudTop);
}

void drawMsg() {
	if (!msgT)
		return;
	uint8_t w = textWidth(msg);
	int16_t x = 64 - w / 2;
	// patFill(x - 3, 0, w + 6, 10, FillPattern::SolidBlack);
	// rectW(x - 3, 0, w + 6, 10);
	// patFill(x - 1, 8, w + 2, 1, FillPattern::Dither50Percent);
	patFill(x - 4, 0, w + 8, 10, FillPattern::SolidBlack);
	rectW(x - 3, 0, w + 6, 9);
	font3x5.setCursor(x, 1);
	font3x5.print(msg);
}

void drawPlay() {
	if (shakeT) {
		shX = rnd(-2, 3);
		shY = rnd(-2, 3);
		shakeT--;
	}
	else {
		shX = 0;
		shY = 0;
	}

	if (scoped) {
		zoom = Constants::ScopeZoom;
		offX = Constants::ScopeCentreX - viewX + shX;
		offY = Constants::ScopeCentreY - viewY + shY;
		drawScene();
		drawScopeOverlay();
	}
	else {
		zoom = 1;
		offX = shX;
		offY = shY;
		drawScene();
		drawCrosshair();
	}
	drawMiss(); // on top of everything: it hits your side of the glass
	drawHUD();
	drawMsg();
	if (msgT)
		msgT--;
}

void drawDimmedCity() {
	zoom = 1;
	offX = offY = 0;
	drawScene();
	patFill(0, 0, 128, Constants::HudTop, FillPattern::Dither50Percent, FillOperation::Darken);
}

void drawPanel(int16_t x, int16_t y, int16_t w, int16_t h) {
	patFill(x, y, w, h, FillPattern::SolidBlack);
	rectW(x, y, w, h);
	rectW(x + 2, y + 2, w - 4, h - 4);
	patFill(x + 3, y + h - 4, w - 6, 1, FillPattern::Dither50Percent);
}
