// VERIFIES 0x46CFC0
// VERIFIES 0x46D000
// VERIFIES 0x46D050
// VERIFIES 0x46D090
// VERIFIES 0x46CC10 (CampaignClass::~CampaignClass, the plain destructor: the same body)
// CampaignClass's checksum, Load, Save and destructor (wave 14b, lower
// range).
//
// Expected values by hand from the disassembly. The checksum is
// AbstractTypeClass's part (0x410BE0, converted; called again by its
// qualified name as the twin), then idxCD, the scenario as a C string and
// FinalMovie; the description does not count. Save writes the address and
// the 0x3A0-byte image (AbstractClass::Internal_Save); Load reads it back
// and runs the no-init constructor. The destructor announces the campaign
// to the type listeners and leaves CampaignClass::Array.
#include "w12n_common.h"

#include "campaign/campaignclass.h"
#include "object/pointerexpirednotification.h"
#include "rules/rulesclass.h"
#include "runtime/crc.h"
#include "swizzle/swizzlemanagerclass.h"

#include <cstdio>
#include <cstring>

using namespace W12n;

namespace {

struct FailingStream : ByteStream
{
	long OPENYR_SYSTEM_CALL Read(void *, unsigned long, unsigned long *) override
	{
		return static_cast<long>(static_cast<int>(0x80004005u));
	}
};

// A campaign that hears the type announcements.
struct Ear : CampaignClass
{
	Ear() : CampaignClass("EAR") {}
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		++Heard;
		LastObject = object;
		LastRemoved = removed;
	}
	int Heard = 0;
	AbstractClass * LastObject = nullptr;
	bool LastRemoved = false;
};

void Fill(CampaignClass & campaign)
{
	campaign.idxCD = 3;
	std::strcpy(campaign.Scenario, "ALL01SMD.MAP");
	campaign.FinalMovie = 17;
	char16_t const text[] = u"Operation";
	for (int i = 0; text[i] != 0; ++i) {
		campaign.Description[i] = static_cast<WideChar>(text[i]);
	}
}

void TestCRC()
{
	CampaignClass campaign("ALLIED1");
	Fill(campaign);
	CRCEngine got;
	campaign.CampaignClass::ComputeCRC(got);
	CRCEngine expected;
	campaign.AbstractTypeClass::ComputeCRC(expected);
	expected(3);
	expected(static_cast<char const *>("ALL01SMD.MAP"));
	expected(17);
	Check("crc: the base, idxCD, the scenario, FinalMovie", got() == expected());

	CRCEngine noBase;
	noBase(3);
	noBase(static_cast<char const *>("ALL01SMD.MAP"));
	noBase(17);
	Check("crc: the base counts", got() != noBase());

	campaign.Description[0] = 'X';
	CRCEngine same;
	campaign.CampaignClass::ComputeCRC(same);
	Check("crc: the description does not count", same() == got());
	// The scenario as a string: what follows its terminator does not count.
	campaign.Scenario[20] = 'Q';
	CRCEngine stillSame;
	campaign.CampaignClass::ComputeCRC(stillSame);
	Check("crc: bytes past the scenario's end do not count", stillSame() == got());
	campaign.Scenario[0] = 'B';
	CRCEngine changed;
	campaign.CampaignClass::ComputeCRC(changed);
	Check("crc: the scenario counts", changed() != got());
	campaign.Scenario[0] = 'A';
	campaign.FinalMovie = 18;
	CRCEngine movie;
	campaign.CampaignClass::ComputeCRC(movie);
	Check("crc: FinalMovie counts", movie() != got());
}

void TestSaveLoad()
{
	CampaignClass campaign("SOVIET2");
	Fill(campaign);
	campaign.Dirty = true;
	ByteStream stream;
	long const saved = campaign.CampaignClass::Save(&stream, 1);
	Check("save: 0, the address and the 0x3A0-byte image", saved == 0 && stream.Bytes.size() == 4 + 0x3A0);
	if (stream.Bytes.size() == 4 + 0x3A0) {
		Check("save: idxCD at +0x98, FinalMovie at +0x29C", stream.Word(4 + 0x98) == 3
			&& stream.Word(4 + 0x29C) == 17);
		Check("save: the scenario at +0x9C", std::strcmp(reinterpret_cast<char const *>(&stream.Bytes[4 + 0x9C]),
			"ALL01SMD.MAP") == 0);
		Check("save: the description at +0x2A0, two bytes a character", stream.Bytes[4 + 0x2A0] == 'O'
			&& stream.Bytes[4 + 0x2A1] == 0 && stream.Bytes[4 + 0x2A2] == 'p' && stream.Bytes[4 + 0x2A0 + 2 * 9] == 0);
		Check("save: the ID at +0x24", std::strcmp(reinterpret_cast<char const *>(&stream.Bytes[4 + 0x24]),
			"SOVIET2") == 0);
	}
	Check("save: dirty cleared", !campaign.Dirty);

	CampaignClass back("OTHER");
	int const count = CampaignClass::Array.Count;
	long const loaded = back.CampaignClass::Load(&stream);
	Check("load: 0", loaded == 0);
	Check("load: the values back", back.idxCD == 3 && back.FinalMovie == 17
		&& std::strcmp(back.Scenario, "ALL01SMD.MAP") == 0 && back.Description[0] == 'O' && back.Description[8] == 'n'
		&& back.Description[9] == 0 && std::strcmp(back.ID, "SOVIET2") == 0);
	Check("load: no new entry in the list", CampaignClass::Array.Count == count);
	SwizzleManagerClass::Instance.Reset();

	// A failed read: its answer, the campaign as it was.
	CampaignClass empty("EMPTY");
	empty.idxCD = 9;
	FailingStream nothing;
	long const failed = empty.CampaignClass::Load(&nothing);
	Check("load: a failed read, its answer, nothing loaded", static_cast<unsigned>(failed) == 0x80004005u
		&& empty.idxCD == 9 && std::strcmp(empty.ID, "EMPTY") == 0);
	SwizzleManagerClass::Instance.Reset();
}

void TestDestructor()
{
	int const before = CampaignClass::Array.Count;
	Ear ear;
	PointerExpiredNotification::NotifyInvalidType.Array.AddItem(&ear);
	CampaignClass * const first = new CampaignClass("FIRST");
	CampaignClass * const second = new CampaignClass("SECOND");
	Check("three more campaigns", CampaignClass::Array.Count == before + 3);
	delete first;
	Check("delete: announced to the type listeners, removed", ear.Heard == 1 && ear.LastObject == first
		&& ear.LastRemoved);
	Check("delete: out of the list, the others kept", CampaignClass::Array.Count == before + 2
		&& CampaignClass::Array.FindItemIndex(second) != -1 && CampaignClass::Array.FindItemIndex(&ear) != -1);
	delete second;
	Check("delete: the second", ear.Heard == 2 && ear.LastObject == second && CampaignClass::Array.Count == before + 1);
	DynamicVectorClass<AbstractClass *> & listeners = PointerExpiredNotification::NotifyInvalidType.Array;
	int const index = listeners.FindItemIndex(&ear);
	if (index != -1) {
		listeners.RemoveItem(index);
	}
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass; // never deleted: hears the type announcements
	TestCRC();
	TestSaveLoad();
	TestDestructor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
