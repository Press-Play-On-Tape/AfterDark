// AfterDark - utilities: sound, the draw transform, random numbers and small
// game helpers. Arduino appends this tab last; AfterDark.ino declares these
// functions so every other tab can use them.

// Timer count for a tone of f Hz: the same value as BeepPin1::freq() (F_CPU / 8 / 2 = 1MHz
// timer), worked out at compile time - freq() uses float maths and a runtime division
// would pull in 32-bit division code. Always call snd() with Hz(<constant>).
constexpr uint16_t Hz(uint16_t f) {
	return (1000000UL + f / 2) / f - 1;
}

void snd(uint16_t count, uint8_t dur) {
	if (arduboy.audio.enabled())
		beep.tone(count, dur);
}

inline int16_t TX(int16_t wx) {
	return wx * zoom + offX;
}

inline int16_t TY(int16_t wy) {
	return wy * zoom + offY;
}

// zoom-unit coordinates to screen
inline int16_t ZX(int16_t zx) {
	return (zoom == 1 ? zx / Constants::ScopeZoom : zx) + offX;
}

inline int16_t ZY(int16_t zy) {
	return (zoom == 1 ? zy / Constants::ScopeZoom : zy) + offY;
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

void showMsg(const __FlashStringHelper* m, uint8_t frames) {
	msg = m;
	msgT = frames;
}

// Frame indices into Images::PEOPLE_STREET and the person frames of WINDOW_* (see images/)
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
	if (t.kind == TargetKind::Hostile)
		return t.state == TargetState::Aiming ? 1 : 0;
	return t.kind == TargetKind::CivilianMan ? 2 : 3;
}

// Reads one bit of a Sprites-format mask (no header)
bool maskBit(const uint8_t* m, uint8_t w, uint8_t h, uint8_t frame, uint8_t c, uint8_t r) {
	return (pgm_read_byte(m + frame * w * (h / 8) + (r >> 3) * w + c) >> (r & 7)) & 1;
}

bool __attribute__((noinline)) onRoof(const Target& t) {
	return (uint8_t)(t.win - Constants::RoofTargetBase) < Constants::MaxBuildings;
}

// Bottom edge (zoom units, exclusive) a target is visible to: window sill or street
int16_t clipZ(const Target& t) {
	if (onRoof(t))
		return (t.y + Constants::RoofSniperHeight) * Constants::ScopeZoom;
	return (t.win != 255 ? winY[t.win] + 6 : Constants::StreetY) * Constants::ScopeZoom;
}

bool winBusy(uint8_t w) {
	for (uint8_t i = 0; i < Constants::MaxTargets; i++)
		if (tg[i].kind != TargetKind::None && tg[i].win == w)
			return true;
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

void loadHi() {
	if (EEPROM.read(Constants::EepromAddress) == Constants::EepromMagic)
		EEPROM.get(Constants::EepromAddress + 1, hiscore);
	else
		hiscore = 0;
}

void saveHi() {
	if (score > hiscore) {
		hiscore = score;
		EEPROM.update(Constants::EepromAddress, Constants::EepromMagic);
		EEPROM.put(Constants::EepromAddress + 1, hiscore);
	}
}

// Is world point (wx, wy) on the passing car?
bool carAt(int16_t wx, int16_t wy) {
	int16_t left = (carX4 >> 2) - Constants::CarWidth / 2;
	return carDir && wx >= left && wx < left + Constants::CarWidth && wy >= Constants::StreetY - Constants::CarHeight && wy < Constants::StreetY;
}
