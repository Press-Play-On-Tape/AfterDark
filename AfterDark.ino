// AFTER DARK - a sniper game for the Arduboy
//
// Watch the city skyline at night. People appear in windows and walk the
// street, but at normal view they all look alike. Raise your scope to tell
// hostiles (helmet, goggles, rifle) from civilians before you take the shot.
//
// Controls:
//   D-pad : move aim (double-tap: jump to the next person that way)
//   A     : raise / lower scope
//   B     : fire
//
// A blinking figure is a hostile about to fire at you. Take it out first!
//
// Shoot out the street lamps to darken the street: in the dark, hostiles take
// longer to spot you, take longer to aim, and often miss. The eye in the HUD
// shows how visible you are.
//
// Graphics: the sprites are PNG sheets in images/ (<name>_<W>x<H>.png, frames
// side by side; white = white, opaque black = black, transparent = not drawn).
// After editing them run  python3 tools/png2sprites.py  to regenerate src/Images.h.
// Sprites with transparency are drawn with Sprites::drawExternalMask(), opaque
// HUD icons with Sprites::drawOverwrite(). Buildings, windows, lighting and the
// scope lens are generated in code because their size and placement vary.

#include "src/utils/Arduboy2Ext.h"
#include <EEPROM.h>
#include "src/Images.h"
#include "src/PPOT.h"
#include "src/Enums.h" // enum classes and namespace Constants
#include "src/Target.h"
#include "src/Building.h"
#include "src/Particle.h"
#include "src/fonts/Font3x5.h" // filmote's Font3x5 (BSD-3), used for the HUD

Arduboy2Ext arduboy; // no Arduboy2 text: all text is Font3x5
Font3x5 font3x5;
BeepPin1 beep;

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------
// Target, Building and Particle live in src/ (one class per header)

GameState gs = GameState::SplashScreen;
Building blds[Constants::MaxBuildings];
uint8_t nb;
Building back[Constants::MaxSkylineBuildings];
uint8_t nback;
uint8_t winX[Constants::MaxWindows], winY[Constants::MaxWindows];
WindowState winState[Constants::MaxWindows];
uint8_t nwin;
uint8_t starX[Constants::StarCount], starY[Constants::StarCount];
uint8_t cloudX[2];
Target tg[Constants::MaxTargets];
Particle parts[Constants::MaxParticles];
Point holes[Constants::MaxBulletHoles]; // bullet holes in building walls, zoom units (Arduboy2's Point)
uint8_t nhole, holeIdx;

int16_t aimX, aimY;   // in zoom units (world * ScopeZoom)
int16_t viewX, viewY; // aim + sway
bool scoped;
uint8_t ampQ, phase, moveHeld;
uint8_t aHeld;      // frames A has been held in the scope; 255 = ignore this press (it scoped in, or you gasped)
uint8_t breath;     // frames of held breath left
uint8_t accX, accY; // fractional aim movement, 1/8 zoom units
uint8_t tapBtn, tapFrame; // last direction tapped and when (low byte of frameCount): a quick second tap jumps
uint8_t ammo, cycleT, reloadT;
uint8_t hearts, level, kills, killsNeeded;
uint16_t score, hiscore;
uint16_t spawnT, spawnInt, aimDelay;
uint8_t flashT, shakeT;
uint16_t stateT; // frames in the current screen (title intro, area clear, game over)
int8_t shX, shY;
const __FlashStringHelper* msg;
uint8_t msgT;
bool inverted;
uint8_t lampOn = 0b111;       // bit per street lamp
int16_t carX4;                // passing car: centre, world x in 1/4 pixels
int8_t carDir;                // its speed in 1/4 px per frame (+ right, - left); 0 = no car
uint16_t carT;                // frames until the next car
uint8_t missT;                // an enemy shot that missed: frames left of its tracer and crack (0 = none)
int16_t missFromX, missFromY; // where it came from: the shooter, world pixels
uint8_t missX, missY;         // where it cracked the screen, screen pixels (centre of the hole)

// current draw transform: screen = world * zoom + off
uint8_t zoom = 1;
int16_t offX, offY;

// ---------------------------------------------------------------------------
// Rendering (defined in AfterDark_Render.ino, which Arduino appends after this file)
// ---------------------------------------------------------------------------
void patFill(int16_t x, int16_t y, int16_t w, int16_t h, FillPattern pat, FillOperation op = FillOperation::Replace);
void centerText(const __FlashStringHelper* s, int16_t y);
void panelRow(const __FlashStringHelper* label, uint16_t n, int16_t x, int16_t right, int16_t y);
void drawPanel(int16_t x, int16_t y, int16_t w, int16_t h);
void drawDimmedCity();
void drawHUD();
void drawPlay();
void drawCar();
void drawMiss();

// Splash screen (defined in AfterDark_SplashScreen.ino)
void splashScreen();

// Title screen (defined in AfterDark_Title.ino)
void titleScreen();

// Utilities (defined in AfterDark_Utils.ino)
constexpr uint16_t Hz(uint16_t f);
void snd(uint16_t count, uint8_t dur);
inline int16_t TX(int16_t wx);
inline int16_t TY(int16_t wy);
inline int16_t ZX(int16_t zx);
inline int16_t ZY(int16_t zy);
uint16_t rnd16();
int16_t rnd(uint16_t n);
int16_t rnd(int16_t lo, int16_t hi);
void showMsg(const __FlashStringHelper* m, uint8_t frames);
uint8_t streetFrame(const Target& t);
uint8_t winFrame(const Target& t);
bool maskBit(const uint8_t* m, uint8_t w, uint8_t h, uint8_t frame, uint8_t c, uint8_t r);
bool __attribute__((noinline)) onRoof(const Target& t);
int16_t clipZ(const Target& t);
bool winBusy(uint8_t w);
uint8_t litLamps();
uint8_t darkness();
uint16_t spotTime(uint16_t life);
uint8_t aimTime();
void loadHi();
void saveHi();
bool carAt(int16_t wx, int16_t wy);

// random number state (see rnd16() in AfterDark_Utils.ino)
uint16_t rngState = 1;

// ---------------------------------------------------------------------------
// Level setup
// ---------------------------------------------------------------------------
void genCity() {
	// distant skyline
	nback = 0;
	uint8_t x = rnd(0, 3);
	while (x < 128 && nback < Constants::MaxSkylineBuildings) {
		Building& b = back[nback++];
		b.x = x;
		b.w = rnd(8, 20);
		b.top = rnd(14, 30);
		x += b.w + rnd(0, 3);
	}

	// front buildings with windows
	nb = 0;
	nwin = 0;
	x = rnd(0, 4);
	while (x < 124 && nb < Constants::MaxBuildings) {
		Building& b = blds[nb++];
		b.x = x;
		b.w = rnd(17, 30);
		b.top = rnd(22, 36);
		for (uint8_t wy = b.top + 4; wy + 9 <= Constants::StreetY - 4; wy += 12) {
			for (uint8_t wx = b.x + 3; wx + 7 <= b.x + b.w - 2 && wx + 7 < 127; wx += 10) {
				if (nwin < Constants::MaxWindows) {
					uint8_t r = rnd(100);
					winX[nwin] = wx;
					winY[nwin] = wy;
					winState[nwin] = r < 30 ? WindowState::Lit : (r < 45 ? WindowState::BlindDown : WindowState::Dark);
					nwin++;
				}
			}
		}
		x += b.w + rnd(1, 6);
	}

	// stars only in open sky
	for (uint8_t i = 0; i < Constants::StarCount; i++) {
		uint8_t sx = rnd(0, 128), top = Constants::StreetY;
		for (uint8_t j = 0; j < nb; j++)
			if (sx + 1 >= blds[j].x && sx <= blds[j].x + blds[j].w && blds[j].top - 9 < top)
				top = blds[j].top - 9;
		for (uint8_t j = 0; j < nback; j++)
			if (sx + 1 >= back[j].x && sx <= back[j].x + back[j].w && back[j].top < top)
				top = back[j].top;
		starX[i] = sx;
		starY[i] = rnd(0, max(2, min(40, top - 2)));
	}
	cloudX[0] = rnd(0, 200);
	cloudX[1] = rnd(0, 200);
}

void startLevel() {
	genCity();
	for (uint8_t i = 0; i < Constants::MaxTargets; i++)
		tg[i].kind = TargetKind::None;
	for (uint8_t i = 0; i < Constants::MaxParticles; i++)
		parts[i].t = 0;
	nhole = 0;
	holeIdx = 0;
	lampOn = 0b111;
	missT = 0;
	carDir = 0;
	carT = rnd(180, 600); // the first car comes along within 3..10 seconds
	ammo = Constants::MagazineSize;
	reloadT = 0;
	cycleT = 0;
	kills = 0;
	killsNeeded = 3 + level * 2;
	spawnInt = max(35, 115 - level * 10);
	aimDelay = level == 1 ? 260 : max(70, 230 - level * 20); // area 1: hostiles slower to spot you
	spawnT = 50;
	aimX = 64 * Constants::ScopeZoom;
	aimY = 30 * Constants::ScopeZoom;
	scoped = false;
	ampQ = 40;
	breath = Constants::BreathFrames;
	showMsg(F("GET READY"), 70);
	gs = GameState::Playing;
}

void newGame() {
	rngState = arduboy.generateRandomSeed() | 1; // never 0: xorshift would stick at 0
	score = 0;
	hearts = 3;
	level = 1;
	startLevel();
}

// ---------------------------------------------------------------------------
// Gameplay
// ---------------------------------------------------------------------------
void spawn() {
	uint8_t s = 255;
	for (uint8_t i = 0; i < Constants::MaxTargets; i++)
		if (tg[i].kind == TargetKind::None) {
			s = i;
			break;
		}
	if (s == 255)
		return;
	Target& t = tg[s];

	t.kind = rnd(100) < 55 ? TargetKind::Hostile : (rnd(2) ? TargetKind::CivilianMan : TargetKind::CivilianWoman);
	t.state = TargetState::Active;
	t.t = 0;
	t.win = 255;
	t.dir = 0;
	t.crouch = false;

	bool placed = false;
	// now and then a hostile sniper lies on a roof, clear of its antenna / water tower / vent
	if (t.kind == TargetKind::Hostile && level > 1 && rnd(100) < 15) { // not in area 1
		uint8_t n = rnd(nb);
		Building& b = blds[n];
		uint8_t x0 = (b.w % 3 == 1) ? b.x + b.w - Constants::RoofSniperWidth : b.x;
		if (!winBusy(Constants::RoofTargetBase + n) && x0 + Constants::RoofSniperWidth <= 128) {
			t.win = Constants::RoofTargetBase + n;
			t.x4 = x0 << 2;
			t.y = b.top - 1 - Constants::RoofSniperHeight;
			t.faceR = rnd(2);
			placed = true;
		}
	}
	if (!placed && nwin && rnd(100) < 70) {
		for (uint8_t tries = 0; tries < 10 && !placed; tries++) {
			uint8_t w = rnd(nwin);
			if (!winBusy(w) && winState[w] != WindowState::BlindDown) { // nobody shows behind a lowered blind
				t.win = w;
				t.x4 = (winX[w] + 3) << 2;
				t.y = winY[w] + 1;
				placed = true;
			}
		}
	}
	if (!placed) {
		int8_t spd = rnd(3) == 0 ? 2 : 1;
		t.dir = rnd(2) ? spd : -spd;
		t.x4 = t.dir > 0 ? -4 * 4 : 131 * 4;
		t.y = Constants::StreetY - 7;
	}

	if (t.kind == TargetKind::Hostile) {
		t.life = t.dir ? rnd(aimDelay / 2, aimDelay) : aimDelay + rnd(0, 60);
	}
	else {
		t.life = rnd(120, 260);
	}
}

void enemyFires(Target& t) {
	t.kind = TargetKind::None;
	// some shots miss anyway, and firing blind - each dark lamp - makes it likelier.
	// A miss flies past as a tracer and cracks the screen (see drawMiss()).
	if (rnd(100) < Constants::EnemyMissPercent + darkness() * Constants::EnemyMissPerDarkLamp) {
		missT = Constants::MissShotFrames;
		missFromX = t.x4 >> 2;
		missFromY = t.y + 2;                                     // about where the rifle is
		missX = TX(missFromX) < 64 ? rnd(68, 112) : rnd(16, 60); // across the screen from the shooter (as you see it now)
		missY = rnd(10, 42);
		showMsg(F("SHOT MISSED"), 50);
		return;
	}
	if (hearts)
		hearts--;
	shakeT = 20;
	flashT = 3;
	snd(Hz(90), 20);
	showMsg(F("YOU ARE HIT!"), 60);
}

void updateTargets() {
	for (uint8_t i = 0; i < Constants::MaxTargets; i++) {
		Target& t = tg[i];
		if (t.kind == TargetKind::None)
			continue;
		t.t++;

		if (t.state == TargetState::Dead) {
			if (t.t > 40)
				t.kind = TargetKind::None;
			continue;
		}

		if (t.dir && t.state == TargetState::Active && arduboy.frameCount % Constants::WalkStepFrames == 0) {
			t.x4 += t.dir;
			int16_t wx = t.x4 >> 2;
			if (wx < -5 || wx > 132) {
				t.kind = TargetKind::None;
				continue;
			}
		}

		// a street hostile behind the passing car can't see you through it:
		// spotting you and aiming at you both wait until the car has gone
		if (t.kind == TargetKind::Hostile && t.win == 255 && carAt(t.x4 >> 2, Constants::StreetY - 1)) {
			t.t--;
			continue;
		}

		if (t.kind == TargetKind::Hostile) {
			if (t.state == TargetState::Active && t.t >= spotTime(t.life)) {
				t.state = TargetState::Aiming;
				t.t = 0;
				t.crouch = t.dir && rnd(100) < 40; // street hostiles sometimes kneel to fire
				snd(Hz(1400), 4);
			}
			else if (t.state == TargetState::Aiming) {
				if ((t.t & 15) == 0)
					snd(Hz(1400), 3);
				if (t.t >= aimTime())
					enemyFires(t);
			}
		}
		else if (!t.dir && t.t >= t.life) {
			t.kind = TargetKind::None; // civilian steps away from the window
		}
	}
}

// Returns 0 = miss, 1 = body, 2 = head. zx/zy are in zoom units.
uint8_t hitTest(const Target& t, int16_t zx, int16_t zy) {
	if (zy >= clipZ(t))
		return 0;                                                                                       // hidden below the sill
	if (onRoof(t)) {                                                                                    // prone on a roof: x4 is the left edge
		int16_t lx = zx - (t.x4 >> 2) * Constants::ScopeZoom, ly = zy - t.y * Constants::ScopeZoom + 1; // art row (drawn 1px high)
		if (lx < 0 || lx >= Constants::RoofSniperWidth * Constants::ScopeZoom || ly < 0)
			return 0;
		if (!maskBit(Images::PEOPLE_ROOF_MASK, 26, 16, t.faceR, lx + 1, ly + 1))
			return 0;
		uint8_t hx = t.faceR ? Constants::RoofSniperWidth * Constants::ScopeZoom - 1 - lx : lx;
		return (ly < 4 && hx >= 9 && hx <= 15) ? 2 : 1; // head is above the rifle
	}
	int16_t lx = zx - ((t.x4 >> 2) * Constants::ScopeZoom - 5);
	int16_t ly = zy - (t.y * Constants::ScopeZoom);
	if (lx < 0 || lx >= Constants::TargetHitWidth || ly < 0 || ly >= Constants::TargetHitHeight)
		return 0;
	bool solid = t.win != 255
	                 ? maskBit(Images::HIT_WINDOW, 13, 16, winFrame(t), lx, ly)
	                 : maskBit(Images::PEOPLE_STREET_MASK, 15, 24, streetFrame(t), lx + 1, ly + 1); // street mask includes the outline
	if (!solid)
		return 0;
	return ly < (t.crouch && t.state == TargetState::Aiming ? 13 : 7) ? 2 : 1; // kneeling: head is 6 rows lower
}

void burst(int16_t zx, int16_t zy, uint8_t n) {
	for (uint8_t i = 0; i < Constants::MaxParticles && n; i++) {
		Particle& p = parts[i];
		if (p.t)
			continue;
		p.x = zx * 4;
		p.y = zy * 4;
		p.vx = rnd(-7, 8);
		p.vy = rnd(-11, -2);
		p.t = rnd(10, 22);
		n--;
	}
}

void addHole(int16_t zx, int16_t zy) {
	int16_t wx = zx / Constants::ScopeZoom, wy = zy / Constants::ScopeZoom;
	for (uint8_t i = 0; i < nb; i++) {
		if (wx >= blds[i].x && wx < blds[i].x + blds[i].w && wy > blds[i].top && wy < Constants::StreetY) {
			holes[holeIdx].x = zx;
			holes[holeIdx].y = zy;
			holeIdx = (holeIdx + 1) % Constants::MaxBulletHoles;
			if (nhole < Constants::MaxBulletHoles)
				nhole++;
			return;
		}
	}
}

// Returns true if the shot (zoom units) smashed a lit lamp
bool shootLamp(int16_t zx, int16_t zy) {
	int16_t wx = zx / Constants::ScopeZoom, wy = zy / Constants::ScopeZoom;
	for (uint8_t i = 0; i < Constants::StreetLampCount; i++) {
		uint8_t lx = pgm_read_byte(&Constants::StreetLampX[i]);
		if (!(lampOn & (1 << i)))
			continue;
		if (wx >= lx + 2 && wx < lx + 6 && wy >= Constants::StreetY - 14 && wy < Constants::StreetY - 10) {
			lampOn &= ~(1 << i);
			burst((lx + 4) * Constants::ScopeZoom, (Constants::StreetY - 12) * Constants::ScopeZoom, 10); // shattered glass
			snd(Hz(2200), 4);
			showMsg(litLamps() ? F("LIGHT OUT") : F("STREET DARK"), 45);
			return true;
		}
	}
	return false;
}

void fire() {
	if (reloadT || cycleT)
		return;
	if (!ammo) {
		snd(Hz(200), 2);
		return;
	}

	ammo--;
	cycleT = 28;
	flashT = 2;
	snd(Hz(160), 6);

	int16_t zx, zy;
	if (scoped) {
		zx = viewX;
		zy = viewY;
	}
	else {
		zx = aimX + rnd(-6, 7);
		zy = aimY + rnd(-6, 7);
	}

	// the passing car is in front of everyone on the street: it stops the bullet
	bool hit = carAt(zx / Constants::ScopeZoom, zy / Constants::ScopeZoom);
	if (hit)
		snd(Hz(1400), 3); // ricochet

	// topmost (last drawn) target wins
	for (int8_t i = Constants::MaxTargets - 1; i >= 0 && !hit; i--) {
		Target& t = tg[i];
		if (t.kind == TargetKind::None || t.state == TargetState::Dead)
			continue;
		uint8_t h = hitTest(t, zx, zy);
		if (!h)
			continue;
		hit = true;
		if (t.kind == TargetKind::Hostile) {
			kills++;
			score += 100 * level;
			if (onRoof(t))
				score += 50 * level; // the hardest shot in town
			if (h == 2) {
				score += 50 * level;
				showMsg(F("HEADSHOT!"), 45);
			}
			else
				showMsg(F("TARGET DOWN"), 45);
			snd(Hz(600), 5);
		}
		else {
			if (hearts)
				hearts--;
			shakeT = 10;
			showMsg(F("CIVILIAN!"), 70);
			snd(Hz(120), 25);
		}
		t.state = TargetState::Dead;
		t.t = 0;
	}
	bool lamp = !hit && shootLamp(zx, zy);
	if (!lamp)
		burst(zx, zy, hit ? 8 : 5);
	if (!hit && !lamp)
		addHole(zx, zy);

	// recoil
	aimY = max(0, aimY - 5);
	ampQ = 80;

	if (!ammo)
		reloadT = 100;
}

// A car drives along the street every now and again, from either end
void updateCar() {
	if (carDir) {
		carX4 += carDir;
		int16_t x = carX4 >> 2;
		if (x < -Constants::CarWidth || x > WIDTH + Constants::CarWidth) {
			carDir = 0; // gone: wait for the next one
			carT = rnd(Constants::CarGapMin, Constants::CarGapMax);
		}
	}
	else if (--carT == 0) {
		carDir = rnd(Constants::CarSpeedMin, Constants::CarSpeedMax + 1); // about 3.5..5 seconds to cross the street
		carX4 = -Constants::CarWidth * 4;
		if (rnd(2)) {
			carDir = -carDir;
			carX4 = (WIDTH + Constants::CarWidth) * 4;
		}
	}
}

// A missed enemy shot: a falling whizz as the tracer flies in, then a crack as it hits
void updateMiss() {
	if (!missT)
		return;
	missT--;
	uint8_t e = Constants::MissShotFrames - missT; // frames since the shot (1..)
	if (e < Constants::MissTracerFrames)
		snd(Hz(2000) + e * 300, 2); // whizz: the pitch falls as it comes closer
	else if (e == Constants::MissTracerFrames) {
		snd(Hz(1800), 3); // crack
		shakeT = 8;
	}
}

// Double-tap jump: move the aim onto the nearest person in direction (dx, dy).
// Anyone counts, civilians too, so it never gives away who is hostile.
// Returns false if there is nobody that way.
bool jumpAim(int8_t dx, int8_t dy) {
	int16_t bestX = 0, bestY = 0;
	uint16_t best = 0xFFFF;
	for (uint8_t i = 0; i < Constants::MaxTargets; i++) {
		const Target& t = tg[i];
		if (t.kind == TargetKind::None || t.state == TargetState::Dead)
			continue;
		int16_t tx = (t.x4 >> 2) * Constants::ScopeZoom, ty = t.y * Constants::ScopeZoom;
		if (onRoof(t)) {
			tx += Constants::RoofSniperWidth * Constants::ScopeZoom / 2;
			ty += 4;
		}
		else
			ty += 6; // upper body: always above the sill
		int16_t along = dx ? (tx - aimX) * dx : (ty - aimY) * dy;
		int16_t across = dx ? abs(ty - aimY) : abs(tx - aimX);
		if (along <= Constants::ScopeZoom * 2) // not this way (or already on it)
			continue;
		uint16_t d = along + across * 2; // prefer people straight ahead
		if (d < best) {
			best = d;
			bestX = tx;
			bestY = ty;
		}
	}
	if (best == 0xFFFF)
		return false;
	aimX = bestX;
	aimY = bestY;
	snd(Hz(1100), 2);
	return true;
}

void updatePlay() {
	updateMiss();
	// A: a tap scopes in; in the scope a tap scopes out, and holding it holds your breath
	if (arduboy.justPressed(A_BUTTON)) {
		if (scoped)
			aHeld = 0;
		else {
			scoped = true;
			aHeld = 255; // releasing this press mustn't scope straight out again
			snd(Hz(800), 2);
		}
	}
	bool holdingBreath = false;
	if (scoped && arduboy.pressed(A_BUTTON) && aHeld != 255) {
		if (aHeld < 254)
			aHeld++;
		holdingBreath = aHeld > Constants::BreathTapFrames;
	}
	if (arduboy.justReleased(A_BUTTON) && scoped && aHeld <= Constants::BreathTapFrames) {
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
	else if (breath < Constants::BreathFrames && (arduboy.frameCount & 1))
		breath++;
	if (arduboy.justPressed(B_BUTTON))
		fire();

	int8_t dx = 0, dy = 0;
	if (arduboy.pressed(LEFT_BUTTON))
		dx = -1;
	if (arduboy.pressed(RIGHT_BUTTON))
		dx = 1;
	if (arduboy.pressed(UP_BUTTON))
		dy = -1;
	if (arduboy.pressed(DOWN_BUTTON))
		dy = 1;

	// Aim movement, like key repeat with acceleration:
	//  - a tap moves exactly one pixel (one scope pixel when zoomed in)
	//  - holding pauses briefly, then glides, speeding up to a cap
	//  - pressing a new direction restarts this, so corrections stay fine
	const uint8_t tapStep = scoped ? 1 : Constants::ScopeZoom; // zoom units
	const uint8_t holdDelay = scoped ? 6 : 5;                  // frames before gliding
	const uint8_t vStart = scoped ? 4 : 8;                     // glide speed, 1/8 zoom units per frame...
	const uint8_t vRamp = scoped ? 1 : 2;                      // ...gaining this much each frame...
	const uint8_t vMax = scoped ? 16 : 26;                     // ...up to this (2 and 3.25 zoom units)
	if (arduboy.justPressed(LEFT_BUTTON) || arduboy.justPressed(RIGHT_BUTTON) ||
	    arduboy.justPressed(UP_BUTTON) || arduboy.justPressed(DOWN_BUTTON)) {
		moveHeld = 0;
		accX = accY = 0;
	}
	int16_t mx = 0, my = 0;
	if (dx || dy) {
		if (moveHeld == 0) {
			mx = dx * tapStep;
			my = dy * tapStep;
		}
		else if (moveHeld >= holdDelay) {
			uint8_t v = min(vStart + (moveHeld - holdDelay) * vRamp, (int)vMax);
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
		if (moveHeld < 255)
			moveHeld++;
	}
	else
		moveHeld = 0;

	// unscoped, a quick double-tap of a direction jumps to the next person that way
	if (!scoped) {
		uint8_t b = arduboy.justPressed(LEFT_BUTTON)    ? LEFT_BUTTON
		            : arduboy.justPressed(RIGHT_BUTTON) ? RIGHT_BUTTON
		            : arduboy.justPressed(UP_BUTTON)    ? UP_BUTTON
		            : arduboy.justPressed(DOWN_BUTTON)  ? DOWN_BUTTON
		                                                : 0;
		if (b) {
			if (b == tapBtn && (uint8_t)(arduboy.frameCount - tapFrame) <= Constants::DoubleTapFrames &&
			    jumpAim(b == LEFT_BUTTON ? -1 : b == RIGHT_BUTTON ? 1 : 0, b == UP_BUTTON ? -1 : b == DOWN_BUTTON ? 1 : 0)) {
				mx = my = 0;
				tapBtn = 0; // a third tap starts over
			}
			else {
				tapBtn = b;
				tapFrame = arduboy.frameCount;
			}
		}
	}
	aimX = constrain(aimX + mx, 0, 127 * Constants::ScopeZoom + 2);
	aimY = constrain(aimY + my, 0, Constants::StreetY * Constants::ScopeZoom + 2);

	// scope sway: grows while moving, settles when still
	if (dx || dy) {
		if (ampQ < 72)
			ampQ += 2;
	}
	else {
		// settles three times as fast with your breath held...
		uint8_t settle = holdingBreath ? 1 + (arduboy.frameCount & 1) : (arduboy.frameCount & 1);
		ampQ = ampQ > Constants::SwayRestQ + settle ? ampQ - settle : Constants::SwayRestQ;
	}
	if ((arduboy.frameCount % (holdingBreath ? 6 : 3)) == 0)
		phase++; // ...and drifts at half speed, but never stops completely
	uint8_t amp = ampQ >> 3;
	int16_t sx = ((int8_t)pgm_read_byte(&Constants::SwaySine[phase & 31]) * amp) >> 4;
	int16_t sy = ((int8_t)pgm_read_byte(&Constants::SwaySine[(phase * 2 + 8) & 31]) * amp) >> 4;
	viewX = aimX + sx;
	viewY = aimY + sy;

	if (cycleT) {
		cycleT--;
		if (cycleT == 12)
			snd(Hz(900), 2);
	}
	if (reloadT) {
		reloadT--;
		if (reloadT == 50 || reloadT == 1)
			snd(Hz(700), 2);
		if (!reloadT)
			ammo = Constants::MagazineSize;
	}

	if (spawnT)
		spawnT--;
	else {
		spawn();
		spawnT = spawnInt + rnd(0, 40);
	}

	// the city lives: lights flick on and off in empty rooms
	if (nwin && (arduboy.frameCount % 90) == 0) {
		uint8_t w = rnd(nwin);
		if (!winBusy(w))
			winState[w] = static_cast<WindowState>(rnd(3)); // lights on/off, blinds up/down
	}

	updateTargets();
	updateCar();

	for (uint8_t i = 0; i < Constants::MaxParticles; i++) {
		Particle& p = parts[i];
		if (!p.t)
			continue;
		p.t--;
		p.x += p.vx;
		p.y += p.vy;
		if (p.t & 1)
			p.vy++;
	}

	if (hearts == 0) {
		saveHi();
		gs = GameState::GameOver;
		stateT = 0;
		scoped = false;
	}
	else if (kills >= killsNeeded) {
		score += hearts * 100 * level;
		gs = GameState::AreaCleared;
		stateT = 0;
		scoped = false;
		snd(Hz(1000), 10);
	}
}

// ---------------------------------------------------------------------------
// Main
// ---------------------------------------------------------------------------
void setup() {
	arduboy.boot();
	arduboy.waitNoButtons();
	arduboy.setFrameRate(60);
	beep.begin();
	loadHi();
	genCity(); // backdrop for the title screen
}

void loop() {
	if (!arduboy.nextFrame())
		return;

	beep.timer();
	arduboy.pollButtons();
	arduboy.clear();

	switch (gs) {
	case GameState::SplashScreen:

		splashScreen();
		break;

	case GameState::TitleScreen:

		titleScreen();
		break;

	case GameState::Playing:

		updatePlay();
		drawPlay();

		break;

	case GameState::AreaCleared:

		drawDimmedCity();
		drawPanel(32, 16, 64, 24);
		centerText(F("AREA CLEAR!"), 20);
		panelRow(F("BONUS"), hearts * 100 * level, 41, 88, 29);
		drawHUD();

		if (stateT < 255) {
			stateT++;
		}

		if (stateT > 150 || (stateT > 30 && arduboy.justPressed(A_BUTTON))) {
			level++;
			startLevel();
		}

		break;

	case GameState::GameOver:

		drawDimmedCity();
		drawPanel(28, 10, 72, 43);
		centerText(F("MISSION FAILED"), 14);
		patFill(34, 22, 60, 1, FillPattern::Dither50Percent);
		panelRow(F("SCORE"), score, 37, 92, 25);
		panelRow(F("BEST"), hiscore, 37, 92, 33);
		panelRow(F("AREA"), level, 37, 92, 41);

		if (stateT < 255) {
			stateT++;
		}

		if (stateT > 40 && arduboy.justPressed(A_BUTTON)) {
			for (uint8_t i = 0; i < Constants::MaxTargets; i++)
				tg[i].kind = TargetKind::None;
			for (uint8_t i = 0; i < Constants::MaxParticles; i++)
				parts[i].t = 0;
			nhole = 0;
			genCity();
			gs = GameState::TitleScreen;
			stateT = 0; // replay the title intro
		}

		break;
	}

	flashT = flashT ? flashT - 1 : 0;
	bool inv = flashT > 0;
	if (inv != inverted) {
		arduboy.invert(inv);
		inverted = inv;
	}

	arduboy.display();
}
