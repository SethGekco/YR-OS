#pragma once

#include "runtime/timer.h"
#include "runtime/vectorclass.h"

class AbstractClass;
class AircraftClass;
class CellClass;
struct IStream;

// The missiles and aircraft that fly into a cell (YRpp Kamikaze.h): one
// node per aircraft with the cell it dives at, re-aimed twice a second.
class Kamikaze
{
public:
	struct KamikazeControl
	{
		AircraftClass * Item;  // +0x00
		CellClass * Cell;      // +0x04  null: the cell ahead of the aircraft, picked at every update
	};

	Kamikaze();
	~Kamikaze();

	// Starts the dive of `aircraft`: one that is not a spawned missile
	// just crashes; a missile gets a node aimed at the cell under `target`
	// (null: the cell ahead of it as it faces now) and one round.
	void Add(AircraftClass * aircraft, AbstractClass * target);

	// Every 30 frames: each aircraft is given one round and sent to attack
	// its cell.
	void Update();

	// Forgets the aircraft `object`; when `object` is instead some node's
	// target, that node is re-aimed at the cell under it. Only the last
	// matching node is treated. (YRpp types the parameter AircraftClass *;
	// it is compared with both fields and asked only for its coordinates.)
	void Remove(AbstractClass * object);

	// Drops every node and makes the next Update due in one frame.
	void Clear();

	// Writes the node count, then every node (the aircraft and the cell as
	// the four-byte pointers a saved game holds). Answers the last write's
	// HRESULT; a failed write ends it.
	long Save(IStream * stream);

	// Reads a count and that many nodes, appended to the list (a node the
	// full list cannot take is lost); both pointers of each are handed to
	// the swizzle manager. Answers the last read's HRESULT; a failed read
	// ends it.
	long Load(IStream * stream);

	static Kamikaze Instance;  // 0xABC5F8

	CDTimerClass UpdateTimer;                     // +0x00
	DynamicVectorClass<KamikazeControl *> Nodes;  // +0x0C
};
