// VERIFIES 0x65AD50
// VERIFIES 0x65AD90
// VERIFIES 0x65ADC0
// VERIFIES 0x65ADF0
// VERIFIES 0x65AD50 (RadioClass::ContainsLink), 0x65AD90 (FindLinkIndex),
// 0x65ADC0 (HasFreeLink), 0x65ADF0 (HasFreeLink(TechnoClass const *)).
// Expected values read off the pseudocode.
#include "techno/radioclass.h"
#include "fakes.h"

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

} // namespace

int main()
{
	// Only addresses are compared, so any distinct pointers serve as technos.
	TechnoClass * a = reinterpret_cast<TechnoClass *>(0x10);
	TechnoClass * b = reinterpret_cast<TechnoClass *>(0x20);
	TechnoClass * c = reinterpret_cast<TechnoClass *>(0x30);
	TechnoClass * d = reinterpret_cast<TechnoClass *>(0x40);
	TechnoClass * links[3] = {nullptr, a, b};
	FakeRadio radio{};
	radio.RadioLinks.Items = links;
	radio.RadioLinks.Capacity = 3;

	Check("contains a", radio.ContainsLink(a));
	Check("contains b", radio.ContainsLink(b));
	Check("does not contain c", !radio.ContainsLink(c));
	Check("never contains null", !radio.ContainsLink(nullptr));
	Check("index of a", radio.FindLinkIndex(a) == 1);
	Check("index of b", radio.FindLinkIndex(b) == 2);
	Check("index of c", radio.FindLinkIndex(c) == -1);
	Check("index of null", radio.FindLinkIndex(nullptr) == -1);
	Check("free slot", radio.HasFreeLink());
	Check("free slot for d", radio.HasFreeLink(d));

	links[0] = c;
	Check("no free slot", !radio.HasFreeLink());
	Check("no free slot for d", !radio.HasFreeLink(d));
	Check("own slot counts as free", radio.HasFreeLink(b));

	radio.RadioLinks.Capacity = 0;
	radio.RadioLinks.Items = nullptr;
	Check("empty vector has no free slot", !radio.HasFreeLink() && !radio.HasFreeLink(a));
	Check("empty vector contains nothing", !radio.ContainsLink(a) && radio.FindLinkIndex(a) == -1);

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
