#pragma once

#include "runtime/timer.h"
#include "runtime/vectorclass.h"

class AbstractClass;
class AircraftClass;
class CellClass;

// The missiles and aircraft that fly into a cell (YRpp Kamikaze.h): one
// node per aircraft with the cell it dives at, re-aimed twice a second.
//
// Add (0x54E3B0) is not converted: it needs AircraftClass +0x6CA and
// TechnoClass slot 247. Save and Load (0x54E750, 0x54E7B0) wait for an
// IStream model.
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

	static Kamikaze Instance;  // 0xABC5F8

	CDTimerClass UpdateTimer;                     // +0x00
	DynamicVectorClass<KamikazeControl *> Nodes;  // +0x0C
};
