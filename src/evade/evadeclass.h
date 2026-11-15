#pragma once

struct IStream;

// What a campaign mission hands to the next one (YRpp EvadeClass.h; names
// and offsets from there): the scenario's global variables, the player's
// money, the mission timer, the difficulty and the stage. 0x44 bytes, no
// vtable. The scenario loaders (0x685670, 0x685DC0, 0x6863E0) apply it with
// Do.
class EvadeClass
{
public:
	// The one carry-over record (YRpp EvadeClass::Instance).
	static EvadeClass Instance; // 0x8A38E0

	// Applies the record to the scenario just loaded: the 50 global
	// variables (ScenarioClass::SetGlobalVariable, each byte as a flag);
	// CarryOverMoney times the scenario's CarryOverMoney share, held to its
	// CarryOverCap unless that is -1 (a share at or above the cap gives the
	// cap) and truncated, given to the current player (HouseClass::GiveMoney)
	// and added to its StartingCredits; the handicap of CarryOverDifficulty
	// (HouseClass::AssignHandicap). With the scenario's TimerInherit and a
	// carried timer of at least one frame the mission timer restarts now
	// with that many frames (its +0x04 word gets the high half of the cap
	// as a double, an x87 leftover; it is left alone when the cap is -1).
	// The scenario's Stage becomes CarryOverStage in every case.
	void Do();

	// (?) The record made afresh: the globals and the money, timer and
	// stage 0, the difficulty 1 (normal); answers the record. The
	// executable reaches it as EvadeClass's constructor, run in place on
	// Instance when a campaign starts (0x52DF05); here it is a member so
	// that Instance keeps the executable's all-zero start. Named by
	// behavior.
	EvadeClass * Reset();

	// (?) The record taken from the mission that ends (the scenario
	// loader, 0x685A9A): the 50 global variables' values, the current
	// player's Available_Money, the frames left on the mission timer (its
	// TimeLeft when it has not started, else less the frames since its
	// start, 0 once those reach it), the player's AIDifficulty and the
	// scenario's Stage. Named by behavior.
	void Capture();

	// (?) The record into a saved game: its 0x44 bytes (Pack_Image) in one
	// write, whose HRESULT is the answer. Named by behavior; the saved
	// game's object writer (Game::Save_All) calls it on Instance and drops
	// the answer.
	long Save(IStream * stream) const;

	// (?) The record back from a saved game: its 0x44 bytes in one read
	// (what the stream gives lands on the record; bytes it does not give
	// stay), whose HRESULT is the answer. Named by behavior; Game::Load_All
	// calls it on Instance and drops the answer.
	long Load(IStream * stream);

	// Not a game function: the record as the executable writes it (its
	// memory, 0x44 bytes): each field at its offset, the two padding pairs
	// (+0x32, +0x42) zero.
	static int const ImageSize = 0x44;
	void Pack_Image(unsigned char * image) const;
	// The fields back from such an image (the padding is dropped).
	void Unpack_Image(unsigned char const * image);

	char CarryOverGlobals[50] = {}; // +0x00
	int CarryOverMoney = 0;         // +0x34
	int CarryOverTimer = 0;         // +0x38
	int CarryOverDifficulty = 0;    // +0x3C
	short CarryOverStage = 0;       // +0x40
};

static_assert(sizeof(EvadeClass) == 0x44);
