// AfterDark - utilities: the draw transform, random numbers and small game
// helpers. (Sound is in src/utils/Sound.h.)

inline int16_t TX(int16_t wx) {

	return wx * zoom + offset.x;

}

inline int16_t TY(int16_t wy) {

	return wy * zoom + offset.y;

}

// zoom-unit coordinates to screen
inline int16_t ZX(int16_t zx) {

	return (zoom == 1 ? zx / Constants::ScopeZoom : zx) + offset.x;

}

inline int16_t ZY(int16_t zy) {

	return (zoom == 1 ? zy / Constants::ScopeZoom : zy) + offset.y;

}

// Small, fast random numbers (replaces Arduino's 32-bit rnd(), which costs ~300 bytes)
uint16_t rnd16() { // xorshift16

	rngState ^= rngState << 7;
	rngState ^= rngState >> 9;
	rngState ^= rngState << 8;
	return rngState;

}

// 0 .. n-1
int16_t rnd(uint16_t n) {

	return n ? rnd16() % n : 0;

}

// lo .. hi-1
int16_t rnd(int16_t lo, int16_t hi) {

	return lo >= hi ? lo : lo + rnd(hi - lo);

}

// Frame indices into Images::PeopleStreet and the person frames of WINDOW_* (see images/)
uint8_t streetFrame(const Target& t) {

	uint8_t walk = (t.state == TargetState::Active && ((t.x4 >> 3) & 1)) ? 1 : 0;

	switch (t.kind) {
	
		case TargetKind::Hostile:
			return t.state == TargetState::Aiming ? (t.crouch ? 9 : 4) : walk * 2 + (t.dir < 0 ? 1 : 0);
	
		case TargetKind::CivilianMan:
			return 5 + walk;
	
		default:
			return 7 + walk;
	}

}

uint8_t winFrame(const Target& t) {

	if (t.kind == TargetKind::Hostile) {
		return t.state == TargetState::Aiming ? 1 : 0;
	}

	return t.kind == TargetKind::CivilianMan ? 2 : 3;

}

// Reads one bit of a Sprites-format mask (no header)
bool maskBit(const uint8_t* m, uint8_t w, uint8_t h, uint8_t frame, uint8_t c, uint8_t r) {

	return (pgm_read_byte(m + frame * w * (h / 8) + (r >> 3) * w + c) >> (r & 7)) & 1;

}

__attribute__((noinline)) bool onRoof(const Target& t) {

	return (uint8_t)(t.win - Constants::RoofTargetBase) < Constants::MaxBuildings;

}

// Bottom edge (zoom units, exclusive) a target is visible to: window sill or street
int16_t clipZ(const Target& t) {

	if (onRoof(t)) {
		return (t.y + Constants::RoofSniperHeight) * Constants::ScopeZoom;
	}

	return (t.win != 255 ? windows[t.win].y + 6 : Constants::StreetY) * Constants::ScopeZoom;

}

bool winBusy(uint8_t w) {

	for (uint8_t i = 0; i < Constants::MaxTargets; i++) {
	
		if (targets[i].kind != TargetKind::None && targets[i].win == w) {
			return true;
		}
	
	}

	return false;
}

uint8_t litLamps() {

	return (lampOn & 1) + ((lampOn >> 1) & 1) + ((lampOn >> 2) & 1);

}

uint8_t darkness() {

	return Constants::StreetLampCount - litLamps();

} // 0 = fully lit street .. 3 = pitch dark

// Each lamp shot out gives hostiles +30% time to spot you and +25 frames to aim
uint16_t spotTime(uint16_t life) {

	return life + life * darkness() * 3 / 10; // life <= 320, so this fits in 16 bits

}

// Area 1 is gentler: hostiles take an extra half second to fire
uint8_t aimTime() {

	return Constants::HostileAimFrames + darkness() * 25 + (level == 1 ? 30 : 0);

}

void loadHighscore() {

	if (EEPROM.read(Constants::EepromAddress) == Constants::EepromMagic) {
		EEPROM.get(Constants::EepromAddress + 1, hiscore);

	}
	else {
		hiscore = 0;
	}

}

void saveHi() {

	if (player.score > hiscore) {
		hiscore = player.score;
		EEPROM.update(Constants::EepromAddress, Constants::EepromMagic);
		EEPROM.put(Constants::EepromAddress + 1, hiscore);
	}

}

// Is world point (wx, wy) on the passing car?
bool carAt(int16_t wx, int16_t wy) {

	int16_t left = (car.x4 >> 2) - Constants::CarWidth / 2;
	return car.dir && wx >= left && wx < left + Constants::CarWidth && wy >= Constants::StreetY - Constants::CarHeight && wy < Constants::StreetY;
	
}
