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

	static Theater const Array[6]; // 0x7E1B78

	// YRpp Theater::LastTheater (0x822CF8): the theater whose art was last
	// loaded, -1 before any. The types' LoadTheaterSpecificArt bodies skip
	// a theater that is already loaded.
	static int LastTheater;
};
