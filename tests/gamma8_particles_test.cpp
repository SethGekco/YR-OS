// Library Gamma 8 (Ares 0.C): a gas particle's DamageRange= (every object
// in range once, in place of the particle's cell), a shape particle's
// Palette= (gamemd's without a file), a projectile's AttachedSystem= (a
// smoke system only, made at the launch and ended with the projectile),
// and SpawnsParticle.RangeMinimum=/.RangeMaximum= (a section of the circle
// each, at the distance, at the animation's height). The hooks
// (ParticleClass's gas update and DrawIt, BulletClass::MoveTo and its
// destructor, AnimClass's spawning) are checked by the code review.

#include "w12n_common.h"
#include "fakes.h"

#include "animtype/animtypeclass.h"
#include "bullettype/bullettypeclass.h"
#include "cell/cellclass.h"
#include "ini/cciniclass.h"
#include "library/gamma8.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "particle/particleclass.h"
#include "particle/particlesystemclass.h"
#include "particle/particlesystemtypeclass.h"
#include "particle/particletypeclass.h"
#include "types/warheadtypeclass.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <new>

using namespace W12n;

namespace {

void TestGas()
{
	ParticleTypeClass & gas = *new ParticleTypeClass("G8QGAS"); // kept
	WarheadTypeClass & warhead = *new WarheadTypeClass("G8QGASWH"); // kept
	gas.Damage = 10;
	gas.Warhead = &warhead;
	CCINIClass rules;
	rules.WriteString("G8QGAS", "DamageRange", "1.5");
	void * const memory = ::operator new(sizeof(ParticleClass));
	std::memset(memory, 0, sizeof(ParticleClass));
	ParticleClass * const particle = static_cast<ParticleClass *>(memory); // never constructed: the fields only
	particle->Type = &gas;
	particle->Location = Centre(5, 5);
	FakeUnit near;
	FakeUnit next;
	FakeUnit far;
	Place(near, Centre(5, 5));
	Place(next, Centre(6, 5));
	Place(far, Centre(9, 5));
	CellClass * const here = MapClass::Instance.GetCellAt(CellStruct{5, 5});
	CellClass * const right = MapClass::Instance.GetCellAt(CellStruct{6, 5});
	CellClass * const away = MapClass::Instance.GetCellAt(CellStruct{9, 5});
	here->FirstObject = &near;
	right->FirstObject = &next;
	away->FirstObject = &far;

	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Library::Gamma8::Read_Particle_Type(&gas, &rules);
	Check("gamma7: gamemd's cell", !Library::Gamma8::Gas_Damage(particle) && near.DamagesReceived == 0);
	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Gamma8::Read_Particle_Type(&gas, &rules);
	Check("gamma8: in range, each once", Library::Gamma8::Gas_Damage(particle) && near.DamagesReceived == 1
		&& next.DamagesReceived == 1 && far.DamagesReceived == 0 && next.LastDamage == 10
		&& next.LastDamageWarhead == &warhead);
	CCINIClass none;
	none.WriteString("G8QGAS", "DamageRange", "0");
	Library::Gamma8::Read_Particle_Type(&gas, &none);
	Check("gamma8: 0, gamemd's cell", !Library::Gamma8::Gas_Damage(particle));
	Check("gamma8: no palette, gamemd's", Library::Gamma8::Particle_Palette(&gas, nullptr) == nullptr);
	CCINIClass missing;
	missing.WriteString("G8QGAS", "Palette", "G8QNONE.PAL");
	Library::Gamma8::Read_Particle_Type(&gas, &missing);
	ConvertClass * const stock = reinterpret_cast<ConvertClass *>(&warhead); // a marker, not drawn with
	Check("gamma8: a palette not found, gamemd's", Library::Gamma8::Particle_Palette(&gas, stock) == stock);
	Library::Clear();
	here->FirstObject = nullptr;
	right->FirstObject = nullptr;
	away->FirstObject = nullptr;
	::operator delete(memory);
}

void TestAttached()
{
	BulletTypeClass & shell = *new BulletTypeClass("G8QSHELL"); // kept
	BulletTypeClass & flare = *new BulletTypeClass("G8QFLARE"); // kept
	CCINIClass rules;
	rules.WriteString("G8QSHELL", "AttachedSystem", "G8QSMOKE");
	rules.WriteString("G8QFLARE", "AttachedSystem", "G8QSPARK");
	ParticleSystemTypeClass * const smoke = ParticleSystemTypeClass::FindOrAllocate("G8QSMOKE");
	ParticleSystemTypeClass * const spark = ParticleSystemTypeClass::FindOrAllocate("G8QSPARK");
	smoke->BehavesLike = 0;
	spark->BehavesLike = 3;
	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Library::Gamma8::Read_Projectile_System(&shell, &rules);
	Check("gamma7: none", Library::Gamma8::Attached_System(&shell) == nullptr);
	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Gamma8::Read_Projectile_System(&shell, &rules);
	Library::Gamma8::Read_Projectile_System(&flare, &rules);
	Check("gamma8: a smoke system", Library::Gamma8::Attached_System(&shell) == smoke);
	Check("gamma8: not a spark one", Library::Gamma8::Attached_System(&flare) == nullptr);
	TypedFakeBullet bullet;
	bullet.Type = &shell;
	bullet.Location = Centre(3, 3);
	int const before = ParticleSystemClass::Array.Count;
	Library::Gamma8::Bullet_Launched(&bullet);
	Check("gamma8: made at the launch", Library::Gamma8::Attached_Systems() == 1
		&& ParticleSystemClass::Array.Count == before + 1);
	ParticleSystemClass * const system = ParticleSystemClass::Array.Items[ParticleSystemClass::Array.Count - 1];
	Check("gamma8: owned by the projectile", system->Owner == &bullet && system->Type == smoke);
	Library::Gamma8::Bullet_Gone(&bullet);
	Check("gamma8: ended with it", Library::Gamma8::Attached_Systems() == 0 && system->TimeToDie);
	delete system;
	Library::Clear();
}

void TestSpawn()
{
	AnimTypeClass & anim = *new AnimTypeClass("G8QANIM"); // kept
	anim.NumParticles = 4;
	CCINIClass art;
	art.WriteString("G8QANIM", "SpawnsParticle.RangeMinimum", "2.0");
	art.WriteString("G8QANIM", "SpawnsParticle.RangeMaximum", "2.0");
	CoordStruct const base = Centre(8, 8, 40);
	Library::Clear();
	Library::Select(Library::Id::Gamma7);
	Library::Gamma8::Read_Spawn_Range(&anim, &art);
	CoordStruct const stock = Library::Gamma8::Particle_Spawn_Place(&anim, 0, base);
	Check("gamma7: at the animation", stock.X == base.X && stock.Y == base.Y && stock.Z == base.Z);
	Library::Clear();
	Library::Select(Library::Id::Gamma8);
	Library::Gamma8::Read_Spawn_Range(&anim, &art);
	for (int index = 0; index < 4; ++index) {
		CoordStruct const place = Library::Gamma8::Particle_Spawn_Place(&anim, index, base);
		double const dx = place.X - base.X;
		double const dy = base.Y - place.Y;
		double const distance = std::sqrt(dx * dx + dy * dy);
		double angle = std::atan2(dy, dx);
		if (angle < 0.0) {
			angle += 2.0 * 3.14159265358979323846;
		}
		int const section = static_cast<int>(angle / (3.14159265358979323846 / 2.0));
		Check("gamma8: two cells off", std::fabs(distance - 512.0) < 1.5);
		Check("gamma8: in its own quarter", section == index);
		Check("gamma8: at the animation's height", place.Z == base.Z);
	}
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	world.Reset();
	TestGas();
	world.Reset();
	TestAttached();
	world.Reset();
	TestSpawn();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
