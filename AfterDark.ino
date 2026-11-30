#include "src/utils/Arduboy2Ext.h"

#include <EEPROM.h>
#include "src/Images.h"
#include "src/PPOT.h"
#include "src/Enums.h" // enum classes and namespace Constants
#include "src/utils/PatFill.h"
#include "src/utils/Sound.h"
#include "src/Target.h"
#include "src/Building.h"
#include "src/Particle.h"
#include "src/Cars.h"
#include "src/utils/PointU8.h"
#include "src/utils/PointS8.h"
#include "src/BulletHoles.h"
#include "src/Message.h"
#include "src/Windows.h"
#include "src/Player.h"
#include "src/fonts/Font3x5.h" // filmote's Font3x5 (BSD-3), used for the HUD

Arduboy2Ext arduboy; // no Arduboy2 text: all text is Font3x5
Font3x5 font3x5;
BeepPin1 beep;

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------
// Target, Building, Particle and Car live in src/ (one per header)

GameState gs = GameState::SplashScreen;

Building buildings[Constants::MaxBuildings];
Building backgroundBuildings[Constants::MaxSkylineBuildings];
uint8_t numberOfBuildings;
uint8_t numberOfBackgroundBuildings;
PointU8 stars[Constants::StarCount];
uint8_t cloudX[2];
BulletHoles bulletHoles; // in building walls

Target targets[Constants::MaxTargets];
Particle particles[Constants::MaxParticles];
Player player;
Car car;                                // the passing car

uint8_t level;
uint8_t kills;
uint8_t killsNeeded;
uint16_t hiscore;
uint16_t spawnTimer;
uint16_t spawnInt;
uint16_t aimDelay;
uint8_t flashTimer;
uint8_t shakeTimer;
uint16_t stateTimer;                    // frames in the current screen (title intro, area clear, game over)
PointS8 shake;                          // screen shake offset this frame, pixels
Message message;
bool inverted;
uint8_t lampOn = 0b111;                 // bit per street lamp
uint8_t missTimer;                      // an enemy shot that missed: frames left of its tracer and crack (0 = none)
Point missFrom;                         // where it came from: the shooter, world pixels
PointU8 miss;                           // where it cracked the screen, screen pixels (centre of the hole)

// current draw transform: screen = world * zoom + offset
uint8_t zoom = 1;
Point offset;
uint16_t rngState = 1;                  // random number state (see rnd16() in AfterDark_Utils.ino)

// ---------------------------------------------------------------------------
// Level setup
// ---------------------------------------------------------------------------
void generateCity() {

	// distant skyline
	numberOfBackgroundBuildings = 0;
	uint8_t x = rnd(0, 3);

	while (x < 128 && numberOfBackgroundBuildings < Constants::MaxSkylineBuildings) {
		Building& b = backgroundBuildings[numberOfBackgroundBuildings++];
		b.x = x;
		b.w = rnd(8, 20);
		b.top = rnd(14, 30);
		x += b.w + rnd(0, 3);
	}

	// front buildings with windows
	numberOfBuildings = 0;
	nwin = 0;
	x = rnd(0, 4);
	while (x < 124 && numberOfBuildings < Constants::MaxBuildings) {
		Building& b = buildings[numberOfBuildings++];
		b.x = x;
		b.w = rnd(17, 30);
		b.top = rnd(22, 36);
		for (uint8_t wy = b.top + 4; wy + 9 <= Constants::StreetY - 4; wy += 12) {
			for (uint8_t wx = b.x + 3; wx + 7 <= b.x + b.w - 2 && wx + 7 < 127; wx += 10) {
				if (nwin < Constants::MaxWindows) {
					uint8_t r = rnd(100);
					windows[nwin].x = wx;
					windows[nwin].y = wy;
					windowsState[nwin] = r < 30 ? WindowState::Lit : (r < 45 ? WindowState::BlindDown : WindowState::Dark);
					nwin++;
				}
			}
		}
		x += b.w + rnd(1, 6);
	}

	// stars only in open sky, and not right next to the moon
	for (uint8_t i = 0; i < Constants::StarCount; i++) {

		uint8_t sx;
		uint8_t sy;
		int8_t dx;
		int8_t dy;

		do {

			uint8_t top = Constants::StreetY;
			sx = rnd(0, 128);
			for (uint8_t j = 0; j < numberOfBuildings; j++) {
			
				if (sx + 1 >= buildings[j].x && sx <= buildings[j].x + buildings[j].w && buildings[j].top - 9 < top) {
					top = buildings[j].top - 9;
				}
			
			}

			for (uint8_t j = 0; j < numberOfBackgroundBuildings; j++) {

				if (sx + 1 >= backgroundBuildings[j].x && sx <= backgroundBuildings[j].x + backgroundBuildings[j].w && backgroundBuildings[j].top < top) {
					top = backgroundBuildings[j].top;
				}

			}

			sy = rnd(0, max(2, min(40, top - 2)));
			dx = sx - Constants::MoonX;
			dy = sy - Constants::MoonY;

		} while (dx * dx + dy * dy < Constants::MoonStarGap * Constants::MoonStarGap);

		stars[i].x = sx;
		stars[i].y = sy;

	}

	cloudX[0] = rnd(0, 200);
	cloudX[1] = rnd(0, 200);

}

void startLevel() {

	generateCity();

	for (uint8_t i = 0; i < Constants::MaxTargets; i++) {
		targets[i].kind = TargetKind::None;
	}

	for (uint8_t i = 0; i < Constants::MaxParticles; i++) {
		particles[i].t = 0;
	}

	bulletHoles.clear();
	lampOn = 0b111;
	missTimer = 0;
	car.dir = 0;
	car.timer = rnd(180, 600); // the first car comes along within 3..10 seconds
	player.startLevel();
	kills = 0;
	killsNeeded = 3 + level * 2;
	spawnInt = max(35, 115 - level * 10);
	aimDelay = level == 1 ? 260 : max(70, 230 - level * 20); // area 1: hostiles slower to spot you
	spawnTimer = 50;
	message.show(F("GET READY"), 70);
	gs = GameState::Playing;

}

void newGame() {

	rngState = arduboy.generateRandomSeed() | 1; // never 0: xorshift would stick at 0
	player.newGame();
	level = 1;
	startLevel();

}

// ---------------------------------------------------------------------------
// Gameplay
// ---------------------------------------------------------------------------
void spawn() {

	uint8_t s = 255;

	for (uint8_t i = 0; i < Constants::MaxTargets; i++) {

		if (targets[i].kind == TargetKind::None) {
			s = i;
			break;
		}

	}

	if (s == 255) return;

	Target& t = targets[s];

	t.kind = rnd(100) < 55 ? TargetKind::Hostile : (rnd(2) ? TargetKind::CivilianMan : TargetKind::CivilianWoman);
	t.state = TargetState::Active;
	t.t = 0;
	t.win = 255;
	t.dir = 0;
	t.crouch = false;
	t.headless = false;

	bool placed = false;
	// now and then a hostile sniper lies on a roof, clear of its antenna / water tower / vent
	if (t.kind == TargetKind::Hostile && level > 1 && rnd(100) < 15) { // not in area 1

		uint8_t n = rnd(numberOfBuildings);
		Building& b = buildings[n];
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

			if (!winBusy(w) && windowsState[w] != WindowState::BlindDown) { // nobody shows behind a lowered blind
				t.win = w;
				t.x4 = (windows[w].x + 3) << 2;
				t.y = windows[w].y + 1;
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
	flashTimer = 3; // the screen inverts for every enemy shot, hit or miss

	// some shots miss anyway, and firing blind - each dark lamp - makes it likelier.
	// A miss flies past as a tracer and cracks the screen (see drawMiss()).
	if (rnd(100) < Constants::EnemyMissPercent + darkness() * Constants::EnemyMissPerDarkLamp) {

		missTimer = Constants::MissShotFrames;
		missFrom.x = t.x4 >> 2;
		missFrom.y = t.y + 2;                                     // about where the rifle is
		miss.x = TX(missFrom.x) < 64 ? rnd(68, 112) : rnd(16, 60); // across the screen from the shooter (as you see it now)
		miss.y = rnd(10, 42);
		message.show(F("SHOT MISSED"), 50);
		return;

	}

	player.decHearts();

	shakeTimer = 20;
	snd(Hz(90), 20);
	message.show(F("YOU ARE HIT!"), 60);
}

void updateTargets() {

	for (uint8_t i = 0; i < Constants::MaxTargets; i++) {

		Target& t = targets[i];
	
		if (t.kind == TargetKind::None) continue;

		t.t++;

		if (t.state == TargetState::Dead) {
			if (t.t > 40) {
				t.kind = TargetKind::None;
			}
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

				if ((t.t & 15) == 0) {
					snd(Hz(1400), 3);
				}

				if (t.t >= aimTime()) {
					enemyFires(t);
				}

			}

		}
		else if (!t.dir && t.t >= t.life) {

			t.kind = TargetKind::None; // civilian steps away from the window

		}

	}

}

// Returns 0 = miss, 1 = body, 2 = head. z is in zoom units.
uint8_t hitTest(const Target& t, Point z) {

	if (z.y >= clipZ(t)) return 0;                                                                       // hidden below the sill

	if (onRoof(t)) {                                                                                    // prone on a roof: x4 is the left edge

		int16_t lx = z.x - (t.x4 >> 2) * Constants::ScopeZoom;
		int16_t ly = z.y - t.y * Constants::ScopeZoom + 1; // art row (drawn 1px high)
	
		if (lx < 0 || lx >= Constants::RoofSniperWidth * Constants::ScopeZoom || ly < 0) return 0;
		if (!maskBit(Images::PeopleRoof_Mask, 26, 16, t.faceR, lx + 1, ly + 1)) return 0;

		uint8_t hx = t.faceR ? Constants::RoofSniperWidth * Constants::ScopeZoom - 1 - lx : lx;
		return (ly < 4 && hx >= 9 && hx <= 15) ? 2 : 1; // head is above the rifle

	}

	int16_t lx = z.x - ((t.x4 >> 2) * Constants::ScopeZoom - 5);
	int16_t ly = z.y - (t.y * Constants::ScopeZoom);

	if (lx < 0 || lx >= Constants::TargetHitWidth || ly < 0 || ly >= Constants::TargetHitHeight) return 0;
	bool solid = t.win != 255
	                 ? maskBit(Images::HitWindow, 13, 16, winFrame(t), lx, ly)
	                 : maskBit(Images::PeopleStreet_Mask, 15, 24, streetFrame(t), lx + 1, ly + 1); // street mask includes the outline

	if (!solid)	 return 0;

	return ly < (t.crouch && t.state == TargetState::Aiming ? 13 : 7) ? 2 : 1; // kneeling: head is 6 rows lower
}

// big: a headshot's spray, flung further and faster
void burst(Point z, uint8_t n, bool big = false) {

	for (uint8_t i = 0; i < Constants::MaxParticles && n; i++) {

		Particle& p = particles[i];
		if (p.t) continue;

		p.position.x = z.x * 4;
		p.position.y = z.y * 4;
		p.vx = big ? rnd(-12, 13) : rnd(-7, 8);
		p.vy = big ? rnd(-16, -3) : rnd(-11, -2);
		p.t = rnd(10, big ? 30 : 22);
		n--;

	}

}

void addHole(Point z) {

	int16_t wx = z.x / Constants::ScopeZoom;
	int16_t wy = z.y / Constants::ScopeZoom;

	for (uint8_t i = 0; i < numberOfBuildings; i++) {
	
		if (wx >= buildings[i].x && wx < buildings[i].x + buildings[i].w && wy > buildings[i].top && wy < Constants::StreetY) {
			bulletHoles.add(z);
			return;
		}

	}

}

// Returns true if the shot (zoom units) smashed a lit lamp
bool shootLamp(Point z) {

	int16_t wx = z.x / Constants::ScopeZoom;
	int16_t wy = z.y / Constants::ScopeZoom;

	for (uint8_t i = 0; i < Constants::StreetLampCount; i++) {

		uint8_t lx = pgm_read_byte(&Constants::StreetLampX[i]);

		if (!(lampOn & (1 << i))) continue;

		if (wx >= lx + 2 && wx < lx + 6 && wy >= Constants::StreetY - 14 && wy < Constants::StreetY - 10) {
			lampOn &= ~(1 << i);
			burst({ (int16_t)((lx + 4) * Constants::ScopeZoom), (Constants::StreetY - 12) * Constants::ScopeZoom }, 10); // shattered glass
			snd(Hz(2200), 4);
			message.show(litLamps() ? F("LIGHT OUT") : F("STREET DARK"), 45);
			return true;
		}

	}

	return false;

}

void fire() {

	if (player.reloadTimer || player.cycleTimer) return;

	if (!player.ammo) {
		snd(Hz(200), 2);
		return;
	}

	player.ammo--;
	player.cycleTimer = 28;
	flashTimer = 2;
	snd(Hz(160), 6);

	Point z;

	if (player.scoped) {
		z.x = player.view.x;
		z.y = player.view.y;
	}
	else {
		z.x = player.aim.x + rnd(-6, 7);
		z.y = player.aim.y + rnd(-6, 7);
	}

	// the passing car is in front of everyone on the street: it stops the bullet
	bool hit = carAt(z.x / Constants::ScopeZoom, z.y / Constants::ScopeZoom);
	bool headshot = false;
	
	if (hit) {
		snd(Hz(1400), 3); // ricochet
	}

	// topmost (last drawn) target wins
	for (int8_t i = Constants::MaxTargets - 1; i >= 0 && !hit; i--) {
		
		Target& t = targets[i];

		if (t.kind == TargetKind::None || t.state == TargetState::Dead)	continue;

		uint8_t h = hitTest(t, z);

		if (!h) continue;

		hit = true;

		if (t.kind == TargetKind::Hostile) {
		
			kills++;
			player.score += 100 * level;
			
			if (onRoof(t)) {
				player.score += 50 * level; // the hardest shot in town
			}

			if (h == 2) {
				player.score += 50 * level;
				t.headless = true; // the head is blown off (see drawHeadGone())
				headshot = true;
				message.show(F("HEADSHOT!"), 45);
			}
			else {
				message.show(F("TARGET DOWN"), 45);
			}

			snd(Hz(600), 5);

		}
		else {

			player.decHearts();
			shakeTimer = 10;
			message.show(F("CIVILIAN!"), 70);
			snd(Hz(120), 25);

		}

		t.state = TargetState::Dead;
		t.t = 0;
	}
	
	bool lamp = !hit && shootLamp(z);
	if (!lamp)
		burst(z, headshot ? Constants::MaxParticles : hit ? 8 : 5, headshot);
	if (!hit && !lamp)
		addHole(z);

	// recoil
	player.aim.y = max(0, player.aim.y - 5);
	player.ampQ = Constants::SwayRecoilQ;

	if (!player.ammo)
		player.reloadTimer = 100;
}

// A car drives along the street every now and again, from either end
void updateCar() {

	if (car.dir) {

		car.x4 += car.dir;
		int16_t x = car.x4 >> 2;

		if (x < -Constants::CarWidth || x > WIDTH + Constants::CarWidth) {
			car.dir = 0; // gone: wait for the next one
			car.timer = rnd(Constants::CarGapMin, Constants::CarGapMax);
		}

	}
	else if (--car.timer == 0) {

		car.dir = rnd(Constants::CarSpeedMin, Constants::CarSpeedMax + 1); // about 3.5..5 seconds to cross the street
		car.x4 = -Constants::CarWidth * 4;

		if (rnd(2)) {
			car.dir = -car.dir;
			car.x4 = (WIDTH + Constants::CarWidth) * 4;
		}

	}

}

// A missed enemy shot: a falling whizz as the tracer flies in, then a crack as it hits
void updateMiss() {

	if (!missTimer)	return;

	missTimer--;

	uint8_t e = Constants::MissShotFrames - missTimer; // frames since the shot (1..)
	if (e < Constants::MissTracerFrames) {
		snd(Hz(2000) + e * 300, 2); // whizz: the pitch falls as it comes closer
	}
	else if (e == Constants::MissTracerFrames) {
		snd(Hz(1800), 3); // crack
		shakeTimer = 8;
	}

}

// True if z, in zoom units, is over anyone alive: a loose box around them, so
// the aim friction doesn't flicker on and off over gaps in the art. Civilians count
// too, so it never gives away who is hostile.
bool overPerson(Point z) {

	for (uint8_t i = 0; i < Constants::MaxTargets; i++) {

		const Target& t = targets[i];
		if (t.kind == TargetKind::None || t.state == TargetState::Dead) continue;

		int16_t lx = z.x - (t.x4 >> 2) * Constants::ScopeZoom;
		int16_t ly = z.y - t.y * Constants::ScopeZoom;
		uint8_t w = Constants::RoofSniperWidth * Constants::ScopeZoom; // prone on a roof: x4 is the left edge

		if (!onRoof(t)) {

			lx += 5; // standing: x4 is the centre (the same box as hitTest())
			w = Constants::TargetHitWidth;

		}

		if (lx >= 0 && lx < w && ly >= 0 && z.y < clipZ(t)) {
			return true;
		}

	}

	return false;

}

void updatePlay() {

	updateMiss();
	player.updateScope();
	
	if (arduboy.justPressed(B_BUTTON)) {
		fire();
	}
	
	player.updateAim(overPerson(player.aim));
	player.updateRifle();

	if (spawnTimer) {
		spawnTimer--;
	}
	else {
		spawn();
		spawnTimer = spawnInt + rnd(0, 40);
	}

	// the city lives: lights flick on and off in empty rooms
	if (nwin && (arduboy.frameCount % 90) == 0) {

		uint8_t w = rnd(nwin);
		if (!winBusy(w)) {
			windowsState[w] = static_cast<WindowState>(rnd(3)); // lights on/off, blinds up/down
		}

	}

	updateTargets();
	updateCar();

	bool particlesFlying = false;

	for (uint8_t i = 0; i < Constants::MaxParticles; i++) {

		Particle& p = particles[i];
		
		if (!p.t) continue;

		particlesFlying = true;
		p.t--;
		p.position.x += p.vx;
		p.position.y += p.vy;
		if (p.t & 1) {
			p.vy++;
		}

	}

	if (player.hearts == 0) {

		saveHi();
		gs = GameState::GameOver;
		stateTimer = 0;
		player.scoped = false;

	}
	else if (kills >= killsNeeded && !particlesFlying) { // let the last kill's burst finish first

		player.score += player.hearts * 100 * level;
		gs = GameState::AreaCleared;
		stateTimer = 0;
		player.scoped = false;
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
	loadHighscore();
	
}

void loop() {

	if (!arduboy.nextFrame()) return;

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
			panelRow(F("BONUS"), player.hearts * 100 * level, 41, 88, 29);
			drawHUD();

			if (stateTimer < 255) {
				stateTimer++;
			}

			if (stateTimer > 150 || (stateTimer > 30 && arduboy.justPressed(A_BUTTON))) {
				level++;
				player.incHearts(); // a heart back for clearing the area (after the bonus, which counts the hearts you kept)
				startLevel();
			}

			break;

		case GameState::GameOver:

			drawDimmedCity();
			drawPanel(28, 10, 72, 43);
			centerText(F("MISSION FAILED"), 14);
			patFill(34, 22, 60, 1, FillPattern::Dither50Percent);
			panelRow(F("SCORE"), player.score, 37, 92, 25);
			panelRow(F("BEST"), hiscore, 37, 92, 33);
			panelRow(F("AREA"), level, 37, 92, 41);

			if (stateTimer < 255) {
				stateTimer++;
			}

			if (stateTimer > 40 && arduboy.justPressed(A_BUTTON)) {
				for (uint8_t i = 0; i < Constants::MaxTargets; i++)
					targets[i].kind = TargetKind::None;
				for (uint8_t i = 0; i < Constants::MaxParticles; i++)
					particles[i].t = 0;
				bulletHoles.clear();
				generateCity();
				gs = GameState::TitleScreen;
				stateTimer = 0; // replay the title intro
			}

			break;
	}

	flashTimer = flashTimer ? flashTimer - 1 : 0;
	bool inv = flashTimer > 0;

	if (inv != inverted) {
		arduboy.invert(inv);
		inverted = inv;
	}

	arduboy.display();

}
