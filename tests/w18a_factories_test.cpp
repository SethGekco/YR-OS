// The class objects of the animation, particle, particle system, terrain
// and disk laser classes (wave 18a, foundation: the world pass's
// constructors handed over), and PriorityQueueClass's deleting destructor.
// Expected values by hand from the disassembly: each class object is
// TClassFactory's body but for the size and the constructor its
// CreateInstance calls (AnimClass 0x1C8 bytes with 0x422720, ParticleClass
// 0x138 with 0x62BB20, ParticleSystemClass 0x100 with 0x62DF20,
// TerrainClass 0xE0 with 0x71BDF0, DiskLaserClass 0x40 with 0x4A7A30). A
// made object is listed where that constructor lists it and is deleted
// again (ParticleSystemClass is concrete since wave 27c2). The queue's destructor
// frees the slot block (+0x08), then `delete` frees the queue: both
// pointers reach operator delete, in that order.
// VERIFIES 0x6C3940
// VERIFIES 0x6C3950
// VERIFIES 0x6C39C0
// VERIFIES 0x6C39E0
// VERIFIES 0x6C3A10
// VERIFIES 0x6C3A90
// VERIFIES 0x6C55C0
// VERIFIES 0x6C5690
// VERIFIES 0x6C58C0
// VERIFIES 0x6C5990
// VERIFIES 0x6BF2C0
// VERIFIES 0x6BF390
// VERIFIES 0x6C0DC0
// VERIFIES 0x6C0DD0
// VERIFIES 0x6C0E40
// VERIFIES 0x6C0E60
// VERIFIES 0x6C0E90
// VERIFIES 0x6C0F10
// VERIFIES 0x5AC340
#include "w12n_common.h"

#include "runtime/classfactories.h"

#include "disklaser/disklaserclass.h"
#include "particle/particleclass.h"
#include "particle/particlesystemclass.h"
#include "runtime/priorityqueue.h"
#include "target/targetindex.h"
#include "terrain/terrainclass.h"

#include <cstdio>
#include <cstdlib>
#include <new>

// The pointers handed to operator delete, the last 16 (replacing the
// global operator delete is allowed; the memory goes back to malloc's
// pool, where libstdc++'s operator new took it).
namespace {
void * Freed[16];
int FreedCount = 0;
} // namespace

void operator delete(void * memory) noexcept
{
	if (memory != nullptr) {
		Freed[FreedCount % 16] = memory;
		++FreedCount;
	}
	std::free(memory);
}

void operator delete(void * memory, std::size_t) noexcept
{
	::operator delete(memory);
}

using namespace W12n;

namespace {

constexpr long Ok = 0;
constexpr long Pointer = static_cast<long>(0x80004003u);
constexpr long NoInterface = static_cast<long>(0x80004002u);
constexpr long InvalidArg = static_cast<long>(0x80070057u);
constexpr long NoAggregation = static_cast<long>(0x80040110u);
constexpr long OutOfMemory = static_cast<long>(0x8007000Eu);

void Is(char const * name, char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s: %s\n", name, what);
		++failures;
	}
}

// The class object's own part: references, interfaces, locks.
template<class T>
void Own(char const * name, TClassFactory<T> * factory)
{
	using Factory = TClassFactory<T>;
	void * out = &out;
	Is(name, "QI: no buffer", factory->QueryInterface(LocomotionClass::IID_IUnknown, nullptr) == Pointer);
	Is(name, "QI: IUnknown", factory->QueryInterface(LocomotionClass::IID_IUnknown, &out) == Ok && out == factory
		&& factory->RefCount == 1);
	out = &out;
	Is(name, "QI: IClassFactory", factory->QueryInterface(Factory::IID_IClassFactory, &out) == Ok && out == factory
		&& factory->RefCount == 2);
	out = &out;
	Is(name, "QI: anything else", factory->QueryInterface(LocomotionClass::IID_IPersistStream, &out) == NoInterface
		&& out == nullptr && factory->RefCount == 2);
	Is(name, "AddRef", factory->AddRef() == 3 && factory->RefCount == 3);
	Is(name, "Release", factory->Release() == 2 && factory->RefCount == 2);
	Is(name, "LockServer: lock", factory->LockServer(1) == Ok && factory->RefCount == 3);
	Is(name, "LockServer: unlock", factory->LockServer(0) == Ok && factory->RefCount == 2);
	Is(name, "Release: one left", factory->Release() == 1);
}

// The constructor, the class object's part, the refusals of
// CreateInstance and one object made through IUnknown (handed to `check`,
// which deletes it), then one refused for an interface it lacks (deleted
// by CreateInstance, slot 8).
template<class T, class Checker>
void Full(char const * name, bool concrete, Checker check)
{
	TClassFactory<T> * const factory = new TClassFactory<T>();
	Is(name, "ctor: no references", factory->RefCount == 0);
	Own(name, factory);
	void * out = &out;
	Is(name, "create: no buffer", factory->CreateInstance(nullptr, LocomotionClass::IID_IUnknown, nullptr)
		== InvalidArg);
	int outer = 0;
	Is(name, "create: no aggregation", factory->CreateInstance(&outer, LocomotionClass::IID_IUnknown, &out)
		== NoAggregation && out == nullptr);
	out = &out;
	long const made = factory->CreateInstance(nullptr, LocomotionClass::IID_IUnknown, &out);
	Is(name, "concrete as expected", GameNewWorks<T> == concrete);
	if constexpr (GameNewWorks<T>) {
		Is(name, "create: made", made == Ok && out != nullptr);
		if (out != nullptr) {
			check(static_cast<T *>(static_cast<AbstractClass *>(out)));
		}
		out = &out;
		Is(name, "create: unknown interface", factory->CreateInstance(nullptr, TClassFactory<T>::IID_IClassFactory,
			&out) == NoInterface && out == nullptr);
	} else {
		(void)check;
		Is(name, "create: abstract, out of memory", made == OutOfMemory && out == nullptr);
	}
	Is(name, "Release: the last (freed)", factory->Release() == 0);
}

void TestAnim()
{
	int const anims = AnimClass::Array.Count;
	Unsorted::CurrentFrame = 77;
	Full<AnimClass>("Anim", true, [&](AnimClass * anim) {
		Is("Anim", "listed in Array", AnimClass::Array.Count == anims + 1 && AnimClass::Array.Items[anims] == anim);
		Is("Anim", "0x422720's fields", anim->Animation.Timer.StartTime == 77 && anim->Animation.Step == 1
			&& anim->Type == nullptr && anim->LightConvertIndex == -1 && anim->TintColor == 1000
			&& anim->RemainingIterations == 1 && anim->SkipProcessOnce && anim->IsAlive);
		Is("Anim", "no id made (AbstractClass's -1)", anim->UniqueID == -1);
		delete anim;
		Is("Anim", "deleted, Array as it was", AnimClass::Array.Count == anims);
	});
	Is("Anim", "the refused one deleted", AnimClass::Array.Count == anims);
}

void TestParticle()
{
	int const particles = ParticleClass::Array.Count;
	Full<ParticleClass>("Particle", true, [&](ParticleClass * particle) {
		Is("Particle", "listed in Array", ParticleClass::Array.Count == particles + 1
			&& ParticleClass::Array.Items[particles] == particle);
		Is("Particle", "0x62BB20's fields", particle->Type == nullptr && particle->ParticleSystem == nullptr
			&& particle->Drift[0] == 0.0f && particle->Drift[1] == 0.0f && particle->Drift[2] == -1.0f);
		delete particle;
		Is("Particle", "deleted, Array as it was", ParticleClass::Array.Count == particles);
	});
	Is("Particle", "the refused one deleted", ParticleClass::Array.Count == particles);
}

void TestSystem()
{
	int const systems = ParticleSystemClass::Array.Count;
	Full<ParticleSystemClass>("ParticleSystem", true, [&](ParticleSystemClass * system) {
		Is("ParticleSystem", "listed in Array", ParticleSystemClass::Array.Count == systems + 1
			&& ParticleSystemClass::Array.Items[systems] == system);
		Is("ParticleSystem", "0x62DF20's fields", system->Type == nullptr && system->Owner == nullptr
			&& system->Target == nullptr && system->Particles.Count == 0 && system->Particles.CapacityIncrement == 10
			&& system->Lifetime == 0 && system->SpotlightRadius == 0 && !system->TimeToDie);
		delete system;
		Is("ParticleSystem", "deleted, Array as it was", ParticleSystemClass::Array.Count == systems);
	});
	Is("ParticleSystem", "the refused one deleted", ParticleSystemClass::Array.Count == systems);
}

void TestTerrain()
{
	int const objects = TerrainClass::Array.Count;
	int const indexed = TargetIndex.Count();
	Unsorted::CurrentFrame = 88;
	Full<TerrainClass>("Terrain", true, [&](TerrainClass * tree) {
		Is("Terrain", "listed in Array", TerrainClass::Array.Count == objects + 1
			&& TerrainClass::Array.Items[objects] == tree);
		Is("Terrain", "0x71BDF0's fields", tree->Animation.Timer.StartTime == 88 && tree->Animation.Step == 1
			&& tree->Type == nullptr && !tree->IsBurning && !tree->IsCrumbling);
		Is("Terrain", "in TargetIndex under the id it has (-1)", tree->UniqueID == -1
			&& TargetIndex.Count() == indexed + 1 && TargetIndex.Is_Present(-1) && TargetIndex[-1] == tree);
		delete tree;
		Is("Terrain", "deleted, Array and TargetIndex as they were", TerrainClass::Array.Count == objects
			&& TargetIndex.Count() == indexed);
	});
	Is("Terrain", "the refused one deleted", TerrainClass::Array.Count == objects && TargetIndex.Count() == indexed);
}

void TestDiskLaser()
{
	int const lasers = DiskLaserClass::Array.Count;
	Full<DiskLaserClass>("DiskLaser", true, [&](DiskLaserClass * laser) {
		Is("DiskLaser", "listed in Array", DiskLaserClass::Array.Count == lasers + 1
			&& DiskLaserClass::Array.Items[lasers] == laser);
		Is("DiskLaser", "0x4A7A30's fields", laser->Owner == nullptr && laser->Target == nullptr
			&& laser->Weapon == nullptr && laser->Progress == 0 && laser->Damage == 0);
		delete laser;
		Is("DiskLaser", "deleted, Array as it was", DiskLaserClass::Array.Count == lasers);
	});
	Is("DiskLaser", "the refused one deleted", DiskLaserClass::Array.Count == lasers);
}

void TestQueueDelete()
{
	PriorityQueueClass * const queue = new PriorityQueueClass;
	queue->Count = 0;
	queue->Capacity = 4;
	queue->Nodes = static_cast<PriorityQueueNode **>(::operator new(5 * sizeof(PriorityQueueNode *)));
	void * const block = queue->Nodes;
	int const before = FreedCount;
	delete queue;
	Is("Queue", "the slot block, then the queue", FreedCount == before + 2 && Freed[before % 16] == block
		&& Freed[(before + 1) % 16] == static_cast<void *>(queue));
	// No block: operator delete of null, the queue alone counted.
	PriorityQueueClass * const empty = new PriorityQueueClass{};
	int const again = FreedCount;
	delete empty;
	Is("Queue", "a null block", FreedCount == again + 1 && Freed[again % 16] == static_cast<void *>(empty));
}

} // namespace

int main()
{
	static World world;
	TestAnim();
	TestParticle();
	TestSystem();
	TestTerrain();
	TestDiskLaser();
	TestQueueDelete();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18a_factories: all passed\n");
	return 0;
}
