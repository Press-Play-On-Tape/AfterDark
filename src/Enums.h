#pragma once

// Enumerations and constants for AfterDark

#include <Arduboy2.h> // EEPROM_STORAGE_SPACE_START, PROGMEM

// What a target is
enum class TargetKind : uint8_t {
	None, // free slot
	Hostile,
	CivilianMan,
	CivilianWoman,
};

// What a target is doing
enum class TargetState : uint8_t {
	Active, // in a window or walking, not yet threatening
	Aiming, // drawing a bead on the player (blinks / glints)
	Dead,
};

// Which screen the game is on
enum class GameState : uint8_t {
	SplashScreen,
	TitleScreen,
	Playing,
	AreaCleared,
	GameOver,
};

// Byte-wise fill patterns used by patFill()
enum class FillPattern : uint8_t {
	SolidBlack,
	SolidWhite,
	Dither50Percent,
	Dither25Percent,
	Dither12Percent,
};

// How patFill() combines a pattern with what is already on screen
enum class FillOperation : uint8_t {
	Replace, // overwrite the area
	Lighten, // OR: only adds lit pixels
	Darken,  // AND: only removes lit pixels
};

// Window states, which are also the empty-window frames of Images::WindowBig / Images::WindowSmall
enum class WindowState : uint8_t {
	Dark,
	Lit,
	BlindDown,
};

// ---------------------------------------------------------------------------
// Game constants
// ---------------------------------------------------------------------------
namespace Constants {

	// World and screen layout
	constexpr uint8_t ScopeZoom = 3;     // scope magnification
	constexpr uint8_t StreetY = 57;      // street line (world y)
	constexpr uint8_t HudTop = 58;       // HUD strip: rows 58..63 (3x5 font)
	constexpr uint8_t ScopeCentreX = 64; // scope centre on screen
	constexpr uint8_t ScopeCentreY = 29;
	constexpr uint8_t ScopeRadius = 28;

	// Capacities
	constexpr uint8_t MaxTargets = 6; // max simultaneous targets
	constexpr uint8_t MaxWindows = 48;
	constexpr uint8_t MaxBuildings = 8;
	constexpr uint8_t MaxSkylineBuildings = 10; // distant, dimmed skyline
	constexpr uint8_t MaxParticles = 14;
	constexpr uint8_t MaxBulletHoles = 8;
	constexpr uint8_t StarCount = 18;
	constexpr uint8_t MoonX = 112; // centre of the moon, world pixels (it is about 13 across)
	constexpr uint8_t MoonY = 7;
	constexpr uint8_t MoonStarGap = 10;       // stars stay at least this far from the moon's centre: its radius plus ~3
	constexpr uint8_t StreetLampCount = 3;

	// Gameplay
	constexpr uint8_t CarWidth = 14; // passing car, world pixels (the big sprite is 3x)
	constexpr uint8_t CarHeight = 5;
	constexpr uint8_t CarWheelShift = 3; // the wheels turn one frame every 2^3 = 8 quarter pixels (2 world pixels) driven
	constexpr uint16_t CarGapMin = 480; // frames between cars: 8..20 seconds
	constexpr uint16_t CarGapMax = 1200;
	constexpr uint8_t CarSpeedMin = 2; // car speed, 1/4 px per frame
	constexpr uint8_t CarSpeedMax = 3;
	constexpr uint8_t WalkStepFrames = 2; // street walkers step once every this many frames
	constexpr uint8_t EnemyMissPercent = 15;     // chance an enemy shot misses you anyway...
	constexpr uint8_t EnemyMissPerDarkLamp = 20; // ...plus this much for each street lamp shot out
	constexpr uint8_t MissShotFrames = 96;       // a missed shot: tracer, then the crack it leaves on the screen
	constexpr uint8_t MissTracerFrames = 6;      // frames the tracer takes to reach you
	constexpr uint8_t BreathFrames = 150;        // how long you can hold your breath in the scope (2.5 s)
	constexpr uint8_t BreathTapFrames = 10;      // A held longer than this holds your breath; a quicker tap leaves the scope
	constexpr uint8_t SwayRestQ = 10;            // sway when settled (ampQ; >> 3 gives the swing in pixels)
	constexpr uint8_t SwayGaspQ = 48;            // sway after running out of breath (was 64)
	constexpr uint8_t SwayMoveQ = 54;            // most sway moving the aim builds up (was 72)
	constexpr uint8_t SwayRecoilQ = 60;          // sway right after firing (was 80)
	constexpr uint8_t SwayStartQ = 30;           // sway at the start of an area (was 40)
	constexpr uint8_t AimFrictionPercent = 40;   // gliding over a person runs at this % of the speed...
	constexpr uint8_t AimFrictionMinSpeed = 4;   // ...but at least this (1/8 zoom units per frame), so you can still move off them
	constexpr uint8_t HostileAimFrames = 75;     // frames a hostile aims before firing
	constexpr uint8_t MagazineSize = 5;
	constexpr uint8_t MaxHearts = 3;              // lives: you start with this many, and clearing an area gives one back
	constexpr uint8_t TargetHitWidth = 13; // hit box of a person, in scope pixels
	constexpr uint8_t TargetHitHeight = 21;

	// High score storage
	constexpr uint16_t EepromAddress = EEPROM_STORAGE_SPACE_START + 420;
	constexpr uint8_t EepromMagic = 0x4E;

	// Window frames after the WindowState ones: person in a dark window, +4 in a lit one, then slumped
	constexpr uint8_t WindowFramePerson = 3; // + winFrame(): 0 enemy, 1 enemy aiming, 2 man, 3 woman
	constexpr uint8_t WindowFrameLitPerson = 7;
	constexpr uint8_t WindowFrameSlumped = 11; // + 1 when lit
	constexpr uint8_t HeadshotFrames = 16;     // a headless body in a window stays standing this long, then drops below the sill
	constexpr uint8_t HeadshotPuffFrames = 4;  // first frames of a headshot: a dithered puff where the head was

	constexpr uint8_t RoofTargetBase = 200; // Target.win: window index, 255 = in the street, RoofTargetBase + n = lying on the roof of buildings[n]
	constexpr uint8_t RoofSniperWidth = 8;  // prone sniper: 8 x 3 world pixels, resting on the roof ledge
	constexpr uint8_t RoofSniperHeight = 3;

	// Title intro: a scope sweeps across the banner, then pulls back to reveal the screen
	constexpr uint16_t TitleScanFrames = 300; // centre -> right -> far left -> centre (5s; keep a multiple of 4)
	constexpr uint16_t TitleZoomFrames = 40;  // pulling back
	constexpr uint16_t TitleIntroFrames = TitleScanFrames + TitleZoomFrames;
	constexpr uint8_t TitleScopeRadius = 19;                                                             // scope size while sweeping (shows both lines of the name)
	constexpr uint8_t TitleBannerX = 25;                                                                 // banner left: the 78-pixel banner is centred on the screen
	constexpr uint8_t TitleBannerY = 13;                                                                 // banner top: the 40-row banner is centred on the screen
	constexpr uint8_t TitleScopeY = TitleBannerY + 19;                                                   // centre line of the banner
	constexpr uint8_t TitleSweep = 32;                                                                   // how far either side of centre the scope travels
	constexpr uint16_t TitleHole1Frame = TitleIntroFrames + 20;                                          // bullet hole, top left, just after the reveal
	constexpr uint16_t TitleHole2Frame = TitleHole1Frame + 60;                                           // bullet hole, bottom right, a second later
	constexpr uint8_t TitleHoleFrameTime = 1;                                                            // frames each bullet hole animation frame shows for
	constexpr uint8_t TitleHoleAnimFrames = 3;                                                           // bullet hole: impact, spreading cracks, final hole
	constexpr uint16_t TitleEndFrame = TitleHole2Frame + (TitleHoleAnimFrames - 1) * TitleHoleFrameTime; // title animation finished

	const uint8_t StreetLampX[StreetLampCount] PROGMEM = { 20, 64, 104 }; // Lookup tables (in flash)

	const int8_t LensGlareOffsets[][2] PROGMEM = { { -11, -18 }, { -13, -17 }, { -15, -15 }, { -16, -13 }, { -17, -11 }, { -12, -15 }, { -14, -13 } };

	// Half-chord of the scope circle (radius ScopeRadius) and of the outer rim (ScopeRadius + 3)
	// at each offset from the centre - the same table works for rows and columns.
	const uint8_t ScopeLensHalfWidth[ScopeRadius + 1] PROGMEM = { 28, 27, 27, 27, 27, 27, 27, 27, 26, 26, 26, 25, 25, 24, 24, 23, 22, 22, 21, 20, 19, 18, 17, 15, 14, 12, 10, 7, 0 };
	const uint8_t ScopeRimHalfWidth[ScopeRadius + 4] PROGMEM = { 31, 30, 30, 30, 30, 30, 30, 30, 29, 29, 29, 28, 28, 28, 27, 27, 26, 25, 25, 24, 23, 22, 21, 20, 19, 18, 16, 15, 13, 10, 7, 0 };

	// One cycle of a sine wave, amplitude 16, for the scope sway
	const int8_t SwaySine[32] PROGMEM = {
		0, 3, 6, 9, 11, 13, 15, 16, 16, 16, 15, 13, 11, 9, 6, 3,
		0, -3, -6, -9, -11, -13, -15, -16, -16, -16, -15, -13, -11, -9, -6, -3
	};

} // namespace Constants
