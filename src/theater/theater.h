#pragma once

// A theater's names and files (YRpp Theater.h): the table of six at
// 0x7E1B78, 0x70 bytes each, every field as the executable holds it.
struct Theater
{
	char ID[0x10];                 // +0x00  "TEMPERATE"
	char UIName[0x20];             // +0x10  "Name:Temperate"
	char ControlFileName[0xA];     // +0x30  "TEMPERAT" (INI and MIX)
	char ArtFileName[0xA];         // +0x3A  "ISOTEMP" (MIX)
	char PaletteFileName[0xA];     // +0x44  "ISOTEM" (PAL)
	char Extension[0x4];           // +0x4E  "TEM"
	char MMExtension[0x4];         // +0x52  "MMT"
	char Letter[0x2];              // +0x56  "T"
	float RadarTerrainBrightness;  // +0x58  1.0 (0.8 for snow)
	float Unknown5C;               // +0x5C  1.6 (1.1 for snow)
	double Unknown60;              // +0x60  1.0 (0.75 for snow); YRpp has two floats here, but the eight bytes are one double
	int Unknown68;                 // +0x68  -1 (0 for urban)
	int Unknown6C;                 // +0x6C  0

	// The index of the theater with this ID (case-insensitive), or -1.
	static int FindIndex(char const * id);

	// Makes `theater` the scenario's (ScenarioClass Theater) and, unless
	// it is the LastTheater (which this does not change), loads it: the
	// theater archives (MixFileClass THEATER_*: the old ones deleted, the
	// MD one only for snow, theater 1), then <ControlFileName>.PAL into
	// TEMPERAT_PAL (each component times four; without the file a ramp
	// whose red is the index, green 255 less it and blue four times it,
	// quirk kept) and its copy, UNIT<Extension>.PAL into UnitPalette when
	// found (then every component of UnitPalette times four, found or
	// not), every colour scheme's light table remade from the two
	// (1000, 1000, 1000), the schemes' theater set
	// (ColorScheme::SetPaletteTheater) and each techno type's own palette
	// made (TechnoTypeClass::GeneratePalettes). The load reports progress
	// (SessionClass::SetProgress: 8 at once, then 6, 12, 12 to 25 over the
	// schemes, 25) and lets the game breathe (Game::CallBack) after the
	// unit palette and each scheme. The theater is not checked against
	// the table (one outside it has empty names here).
	// gamemd 0x5349C0 Theater::Init(TheaterType)
	static void Init(int theater);

	static Theater const Array[6]; // 0x7E1B78

	// YRpp Theater::LastTheater (0x822CF8): the theater whose art was last
	// loaded, -1 before any. The types' LoadTheaterSpecificArt bodies skip
	// a theater that is already loaded.
	static int LastTheater;
};
