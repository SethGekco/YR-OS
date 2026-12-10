#pragma once

#include "abstract/abstractclass.h"
#include "audio/audiocontroller.h"
#include "runtime/vectorclass.h"

class HouseClass;
class ObjectClass;
class TechnoClass;

// A planted Ivan bomb (YRpp BombClass.h). Only the members the converted
// functions touch are declared, with their original offsets (the
// AbstractClass base takes the first 0x24 bytes).
class BombClass : public AbstractClass
{
public:
	// Nobody's bomb yet: no house, no target, not harmless, the ticking
	// sound the rules' BombTickingSound, not to be played; it joins
	// Array.
	BombClass();

	// The bomb leaves Array.
	~BombClass() override;

	// (?) What the executable's no-init constructor (0x4386F0) does:
	// AbstractClass's (0x4101C0), then the four vtable words: nothing.
	// The C++ object is made by its own constructor first.
	void ConstructNoInit();

	// gamemd 0x4393E0 BombClass::WhatAmI() const
	AbstractType WhatAmI() const override { return AbstractType::Bomb; }

	// Slot 12 (+0x30): the object's size in the executable, which the save
	// code writes that many bytes of (0x5C).
	// gamemd 0x4393D0 BombClass::Size() const
	int Size() const override { return 0x5C; }

	// Slot 13 (+0x34): the base's values, the ids of the owning house, the
	// planter and the target (in that order, each only when set), then
	// the Harmless flag.
	void ComputeCRC(CRCEngine & crc) const override;

	// Slot 3 (+0x0C), IPersist: the class id a saved game names the kind by.
	long OPENYR_SYSTEM_CALL GetClassID(ClassID * id) const override;

	// Slot 5 (+0x14), IPersistStream: AbstractClass's part (the image,
	// then the no-init constructor and the vtables again); a successful
	// read then gets a fresh ticking-sound controller, its
	// ShouldPlayTickingSound cleared and its house, planter and target
	// swizzled (in that order).
	long OPENYR_SYSTEM_CALL Load(IStream * stream) override;

	// Slot 6 (+0x18): AbstractClass's part, nothing of its own.
	long OPENYR_SYSTEM_CALL Save(IStream * stream, int clearDirty) override;

	// The bomb's fields in the saved image (see AbstractClass::Pack_Image);
	// the sound controller's words are not kept (Load makes a fresh one).
	void Pack_Image(unsigned char * image) const override;
	void Unpack_Image(unsigned char const * image) override;

	// The DeathBomb flag (a BOOL in the executable).
	bool IsDeathBomb() const;

	// Whether the bomb is past its detonation frame and still armed; a
	// death bomb never is by this test.
	bool TimeToExplode() const;

	// The frame of the ticking-bomb icon to draw, 0..11: two frames per
	// sixth of IvanTimedDelay since planting, the odd one while the flicker
	// is on; 12 for a death bomb.
	int GetCurrentFlickerFrame() const;

	// Takes the bomb off its target (the target forgets it and its
	// BombVisible) and makes it harmless: no owner, no house, no target,
	// the ticking sound ended (fading out) and not to be played again.
	void Disarm();

	// The bomb goes off (nothing for one without a target or already
	// harmless): the target forgets it and its BombVisible and the bomb
	// turns harmless. A target on the map (not in limbo) then takes the
	// blast at its Location (MapClass::DamageArea with the rules'
	// IvanDamage and IvanWarhead, from the planter, no house) and an
	// explosion is made there (MapClass::SelectDamageAnimation for the
	// land under it, once, flags 0x2600); a bridge repair hut destroys its
	// bridge, wooden when a cell within two of the hut shows a wooden
	// bridge tile (IsoTileTypeIndex in the 16 from WoodBridgeSet) or a
	// wooden bridge overlay (74 to 101), concrete otherwise. In every case
	// the owner, target and house are cleared, the ticking sound ended and
	// not to be played again.
	void Detonate();

	TechnoClass * Owner = nullptr;      // +0x24  who planted it
	HouseClass * OwnerHouse = nullptr;  // +0x28
	ObjectClass * Target = nullptr;     // +0x2C  what it is attached to
	int DeathBomb = 0;                  // +0x30  BOOL
	int PlantingFrame = 0;              // +0x34
	int DetonationFrame = 0;            // +0x38
	AudioController Audio;              // +0x3C  the ticking sound
	int TickSound = 0;                  // +0x50
	int ShouldPlayTickingSound = 0;     // +0x54  BOOL
	bool Harmless = false;              // +0x58  set once detonated or removed

	// (?) Every bomb (the DynamicVectorClass at 0x89C668; YRpp declares
	// none).
	static DynamicVectorClass<BombClass *> & Array;
};
