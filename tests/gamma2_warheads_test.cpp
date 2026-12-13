// Library Gamma 2 (Ares 0.2): the warheads' Malicious= and PreImpactAnim=.

#include "w10a_world.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma2.h"
#include "library/library.h"
#include "types/warheadtypeclass.h"

#include <cstdio>
#include <cstring>

using namespace W10a;

namespace {

WarheadTypeClass & Warhead(char const * id)
{
	WarheadTypeClass & warhead = *new WarheadTypeClass; // kept, as the other tests' types
	std::strcpy(warhead.ID, id);
	return warhead;
}

void TestMalicious()
{
	WarheadTypeClass & spread = Warhead("G2SPREAD");
	WarheadTypeClass & plain = Warhead("G2PLAIN");
	CCINIClass ini;
	ini.WriteString("G2SPREAD", "Malicious", "no");
	Library::Clear();
	Library::Read_Warhead_Type(&spread, &ini);
	Check("gamemd: malicious", Library::Gamma2::Malicious(&spread));
	Library::Select(Library::Id::Gamma1);
	Library::Read_Warhead_Type(&spread, &ini);
	Check("gamma1: malicious", Library::Gamma2::Malicious(&spread));
	Library::Select(Library::Id::Gamma2);
	Library::Read_Warhead_Type(&spread, &ini);
	Library::Read_Warhead_Type(&plain, &ini);
	Check("Malicious=no", !Library::Gamma2::Malicious(&spread));
	Check("by default yes", Library::Gamma2::Malicious(&plain) && Library::Gamma2::Malicious(nullptr));

	Check("nothing noted: an announcement", !Library::Gamma2::Miner_Alert_Quiet());
	WarheadTypeClass const * const before = Library::Gamma2::Hit_By(&spread);
	Check("a non-malicious hit: quiet", before == nullptr && Library::Gamma2::Miner_Alert_Quiet());
	WarheadTypeClass const * const inner = Library::Gamma2::Hit_By(&plain);
	Check("a malicious one: an announcement", inner == &spread && !Library::Gamma2::Miner_Alert_Quiet());
	Library::Gamma2::Hit_By(inner);
	Check("the outer one back", Library::Gamma2::Miner_Alert_Quiet());
	Library::Gamma2::Hit_By(before);
	Check("none again", !Library::Gamma2::Miner_Alert_Quiet());

	Library::Clear();
	Check("cleared: malicious", Library::Gamma2::Malicious(&spread));
}

void TestPreImpact()
{
	WarheadTypeClass & ball = Warhead("G2BALL");
	WarheadTypeClass & none = Warhead("G2NOBALL");
	WarheadTypeClass & plain = Warhead("G2PLAINBALL");
	CCINIClass ini;
	ini.WriteString("G2BALL", "PreImpactAnim", "G2BALLANIM");
	ini.WriteString("G2NOBALL", "PreImpactAnim", "none");
	AnimTypeClass * anim = reinterpret_cast<AnimTypeClass *>(1);

	Library::Clear();
	Library::Read_Warhead_Type(&ball, &ini);
	Check("gamemd: no key", !Library::Gamma2::Pre_Impact_Anim(&ball, &anim));

	Library::Select(Library::Id::Gamma2);
	Library::Read_Warhead_Type(&ball, &ini);
	Library::Read_Warhead_Type(&none, &ini);
	Library::Read_Warhead_Type(&plain, &ini);
	Check("the key's animation", Library::Gamma2::Pre_Impact_Anim(&ball, &anim) && anim != nullptr
		&& std::strcmp(anim->ID, "G2BALLANIM") == 0);
	anim = reinterpret_cast<AnimTypeClass *>(1);
	Check("none: decided, no animation", Library::Gamma2::Pre_Impact_Anim(&none, &anim) && anim == nullptr);
	Check("no key: gamemd's", !Library::Gamma2::Pre_Impact_Anim(&plain, &anim) && !Library::Gamma2::Pre_Impact_Anim(nullptr, &anim));
	bool waits = false;
	Check("no projectile: nothing", !Library::Gamma2::Pre_Impact(nullptr, &waits) && !waits);
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestMalicious();
	TestPreImpact();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
