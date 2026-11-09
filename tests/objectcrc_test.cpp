// VERIFIES 0x5F6250 (ObjectClass::ComputeCRC). The expected value is the
// same list of values fed by hand, in the pseudocode's order, to a second
// CRCEngine (whose operators have their own tests): the id and the dirty
// flag from AbstractClass, the ids of the next object and the tag when
// there are any, Health, IsOnMap, NeedsRedraw and IsSelected in campaign
// and skirmish games only, InLimbo, HasParachute, OnBridge, IsFallingDown,
// IsABomb, IsAlive, and the three coordinates.
#include "fakes.h"

#include "runtime/crc.h"
#include "session/sessionclass.h"
#include "trigger/tagclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned Sum(ObjectClass const & object)
{
	CRCEngine crc;
	object.ComputeCRC(crc);
	return crc();
}

// The list above, by hand. `flags` says whether the two per-machine flags
// are in it.
unsigned ByHand(ObjectClass const & object, bool flags)
{
	CRCEngine crc;
	crc(object.UniqueID);
	crc(object.Dirty);
	if (object.NextObject != nullptr) {
		crc(object.NextObject->UniqueID);
	}
	if (object.AttachedTag != nullptr) {
		crc(object.AttachedTag->UniqueID);
	}
	crc(object.Health);
	crc(object.IsOnMap);
	if (flags) {
		crc(object.NeedsRedraw);
		crc(object.IsSelected);
	}
	crc(object.InLimbo);
	crc(object.HasParachute);
	crc(object.OnBridge);
	crc(object.IsFallingDown);
	crc(object.IsABomb);
	crc(object.IsAlive);
	crc(object.Location.X);
	crc(object.Location.Y);
	crc(object.Location.Z);
	return crc();
}

} // namespace

int main()
{
	int const modeBefore = SessionClass::Instance.GameMode;
	{
		FakeObject object(AbstractType::Terrain);
		FakeObject next(AbstractType::Terrain);
		TagClass tag;
		object.UniqueID = 0x1234;
		object.Dirty = true;
		next.UniqueID = 0x77;
		tag.UniqueID = 0x99;
		object.Health = 200;
		object.IsOnMap = true;
		object.NeedsRedraw = true;
		object.IsSelected = false;
		object.InLimbo = false;
		object.HasParachute = true;
		object.OnBridge = false;
		object.IsFallingDown = true;
		object.IsABomb = false;
		object.IsAlive = true;
		object.Location = CoordStruct{0x1180, 0x2280, 416};

		// Campaign: everything, no neighbour and no tag.
		SessionClass::Instance.GameMode = static_cast<int>(GameMode::Campaign);
		unsigned const bare = Sum(object);
		Check("campaign, nothing linked", bare == ByHand(object, true));

		// Each linked object adds its id, the next object's first.
		object.NextObject = &next;
		unsigned const withNext = Sum(object);
		Check("the next object's id is fed", withNext == ByHand(object, true) && withNext != bare);
		object.AttachedTag = &tag;
		unsigned const withBoth = Sum(object);
		Check("the tag's id is fed after it", withBoth == ByHand(object, true) && withBoth != withNext);
		object.NextObject = nullptr;
		unsigned const withTag = Sum(object);
		Check("the tag's id alone", withTag == ByHand(object, true) && withTag != withBoth && withTag != bare);
		object.NextObject = &next;

		// The order is the next object's id, then the tag's: swapping the two
		// ids changes the sum.
		next.UniqueID = 0x99;
		tag.UniqueID = 0x77;
		Check("the two ids are fed in order", Sum(object) != withBoth && Sum(object) == ByHand(object, true));
		next.UniqueID = 0x77;
		tag.UniqueID = 0x99;

		// Every field of the list counts.
		object.Health = 201;
		Check("Health counts", Sum(object) != withBoth && Sum(object) == ByHand(object, true));
		object.Health = 200;
		object.IsOnMap = false;
		Check("IsOnMap counts", Sum(object) != withBoth && Sum(object) == ByHand(object, true));
		object.IsOnMap = true;
		object.InLimbo = true;
		Check("InLimbo counts", Sum(object) != withBoth && Sum(object) == ByHand(object, true));
		object.InLimbo = false;
		object.HasParachute = false;
		Check("HasParachute counts", Sum(object) != withBoth && Sum(object) == ByHand(object, true));
		object.HasParachute = true;
		object.OnBridge = true;
		Check("OnBridge counts", Sum(object) != withBoth && Sum(object) == ByHand(object, true));
		object.OnBridge = false;
		object.IsFallingDown = false;
		Check("IsFallingDown counts", Sum(object) != withBoth && Sum(object) == ByHand(object, true));
		object.IsFallingDown = true;
		object.IsABomb = true;
		Check("IsABomb counts", Sum(object) != withBoth && Sum(object) == ByHand(object, true));
		object.IsABomb = false;
		object.IsAlive = false;
		Check("IsAlive counts", Sum(object) != withBoth && Sum(object) == ByHand(object, true));
		object.IsAlive = true;
		object.Location.X += 1;
		Check("Location.X counts", Sum(object) != withBoth && Sum(object) == ByHand(object, true));
		object.Location.X -= 1;
		object.Location.Y += 1;
		Check("Location.Y counts", Sum(object) != withBoth && Sum(object) == ByHand(object, true));
		object.Location.Y -= 1;
		object.Location.Z += 1;
		Check("Location.Z counts", Sum(object) != withBoth && Sum(object) == ByHand(object, true));
		object.Location.Z -= 1;
		Check("back where it started", Sum(object) == withBoth);

		// Fields that are not in the list do not count.
		object.EstimatedHealth = 55;
		object.InOpenToppedTransport = true;
		object.WasFallingDown = true;
		object.IsInLogic = true;
		object.IsVisible = false;
		object.FallRate = -9;
		Check("the other fields do not count", Sum(object) == withBoth);

		// Campaign and skirmish: the redraw and selection flags count.
		object.NeedsRedraw = false;
		Check("campaign: NeedsRedraw counts", Sum(object) != withBoth && Sum(object) == ByHand(object, true));
		object.NeedsRedraw = true;
		object.IsSelected = true;
		Check("campaign: IsSelected counts", Sum(object) != withBoth && Sum(object) == ByHand(object, true));
		object.IsSelected = false;
		SessionClass::Instance.GameMode = static_cast<int>(GameMode::Skirmish);
		Check("skirmish: the same sum as the campaign", Sum(object) == withBoth);
		object.IsSelected = true;
		Check("skirmish: IsSelected counts", Sum(object) != withBoth && Sum(object) == ByHand(object, true));
		object.IsSelected = false;

		// Network games (and the modes between): neither flag is fed.
		for (int mode = 1; mode <= 4; ++mode) {
			SessionClass::Instance.GameMode = mode;
			unsigned const shared = Sum(object);
			Check("network: the two flags are left out", shared == ByHand(object, false) && shared != withBoth);
			object.NeedsRedraw = false;
			object.IsSelected = true;
			Check("network: the two flags do not count", Sum(object) == shared);
			object.NeedsRedraw = true;
			object.IsSelected = false;
		}
		SessionClass::Instance.GameMode = 6;
		Check("a mode past skirmish leaves them out too", Sum(object) == ByHand(object, false));

		// The object is not left linked to locals that die before it.
		object.NextObject = nullptr;
		object.AttachedTag = nullptr;
	}
	SessionClass::Instance.GameMode = modeBefore;

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
