#pragma once

// A theater's names and files (YRpp Theater.h): the table of six at
// 0x7E1B78, 0x70 bytes each. Only the IDs are filled in so far; the other
// strings and the lighting floats are a later conversion of the table's
// remaining bytes (MERGE).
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
	float RadarTerrainBrightness;  // +0x58
	float Unknown5C;               // +0x5C
	float Unknown60;               // +0x60
	float Unknown64;               // +0x64
	int Unknown68;                 // +0x68
	int Unknown6C;                 // +0x6C

	// The index of the theater with this ID (case-insensitive), or -1.
	static int FindIndex(char const * id);

	static Theater const Array[6]; // 0x7E1B78
};
