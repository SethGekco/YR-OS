#include "radsite/radsiteclass.h"

#include "library/delta2.h"
#include "library/gamma3.h"
#include "saveload/classids.h"
#include "types/technotypeclass.h"

#include "library/alpha4.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/gamenew.h"

// gamemd 0x65B4C0 RadSiteClass::SetBaseCell(CellStruct const * cell)
void RadSiteClass::SetBaseCell(CellStruct const * cell)
{
	BaseCell = *cell;
}

// gamemd 0x65B4D0 RadSiteClass::SetSpread(int spread)
void RadSiteClass::SetSpread(int spread)
{
	Spread = spread;
	SpreadInLeptons = spread * 256 + 128;
}

// gamemd 0x65B4F0 RadSiteClass::SetRadLevel(int level)
void RadSiteClass::SetRadLevel(int level)
{
	if constexpr (Library::Points) {
		// LIBRARY Alpha4 per-weapon radiation (1.07): a kind's values.
		Library::Alpha4::Enter_Rad_Site(this);
		// LIBRARY Delta2 RadType= (Phobos 0.2): a type's values.
		Library::Delta2::Enter_Rad_Site(this);
	}
	RadLevel = level;
	int duration = RulesClass::Instance->RadDurationMultiple * level;
	RadDuration = duration;
	RadTimeLeft = duration;
	if constexpr (Library::Points) {
		Library::Delta2::Leave_Rad_Site();
		Library::Alpha4::Leave_Rad_Site();
	}
}

// gamemd 0x65B510 RadSiteClass::GetRadLevel() const
int RadSiteClass::GetRadLevel() const
{
	if (RadDuration < 1) {
		return 0;
	}
	// The product can overflow for large levels and durations; kept as the
	// original's 32-bit arithmetic.
	return (RadTimeLeft * RadLevel) / RadDuration;
}

// gamemd 0x65B4B0 RadSiteClass::GetSpread()
int RadSiteClass::GetSpread() const
{
	return Spread;
}

#include "cell/cellclass.h"
#include "game/globals.h"
#include "lighting/lightsourceclass.h"
#include "map/mapclass.h"

// gamemd 0x65B160 RadSiteClass::Array initializer (?)
// gamemd 0x65B1A0 RadSiteClass::Array exit routine (?)
DynamicVectorClass<RadSiteClass *> RadSiteClass::Array;

// gamemd 0x65B1E0 RadSiteClass::RadSiteClass()
RadSiteClass::RadSiteClass()
	: AbstractClass()
{
	LightSource = nullptr;
	RadLevelTimer.StartTime = Unsorted::CurrentFrame;
	RadLevelTimer.TimeLeft = 0;
	RadLightTimer.TimeLeft = 0;
	RadLightTimer.StartTime = Unsorted::CurrentFrame;
	BaseCell = CellStruct{0, 0};
	Spread = 0;
	SpreadInLeptons = 0;
	RadLevel = 0;
	LevelSteps = 0;
	Intensity = 0;
	// Tint (+0x58..+0x63) is not written.
	IntensitySteps = 0;
	IntensityDecrement = 0;
	RadDuration = 0;
	RadTimeLeft = 0;
	// The original stores the four vtable pointers and appends to Array
	// with DynamicVectorClass::AddItem inlined.
	Array.AddItem(this);
}

// gamemd 0x65B2A0 RadSiteClass::RadSiteClass(NoInit) (?)
void RadSiteClass::ConstructNoInit()
{
	// AbstractClass's no-init constructor (0x4101C0) and the four vtable
	// words (0x7F0810, 0x7F07F4, 0x7F07EC, 0x7F07E4) first.
	RadLevelTimer.StartTime = Unsorted::CurrentFrame; // +0x28; 0xA8ED84
	RadLevelTimer.TimeLeft = 0;                       // +0x30
	RadLightTimer.TimeLeft = 0;                       // +0x3C
	RadLightTimer.StartTime = Unsorted::CurrentFrame; // +0x34
}

// gamemd 0x65B2F0 RadSiteClass::~RadSiteClass()
// gamemd 0x65BED0 RadSiteClass::~RadSiteClass() (deleting)
RadSiteClass::~RadSiteClass()
{
	// The base cell forgets its site, whichever site it holds (not checked,
	// quirk kept); a cell off the map is the map's InvalidCell.
	if constexpr (Library::Points) {
		// LIBRARY Alpha4 per-weapon radiation (1.07): the kind forgotten;
		// the cell keeps another site beside one of a kind.
		// LIBRARY Delta2 RadType=, owned radiation (Phobos 0.2): the same.
		RadSiteClass * const alpha = Library::Alpha4::Forget_Rad_Site(this);
		RadSiteClass * const delta = Library::Delta2::Forget_Rad_Site(this);
		MapClass::Instance.GetCellAt(BaseCell)->SetRadSite(delta != nullptr ? delta : alpha);
	} else {
		MapClass::Instance.GetCellAt(BaseCell)->SetRadSite(nullptr); // +0x40; 0x5657A0, 0x487C70
	}
	AbstractClass::AnnounceExpiredPointer(this, true); // 0x7258D0
	if (LightSource != nullptr) { // +0x24
		delete LightSource; // its slot 8 (+0x20), the deleting destructor, with 1
		LightSource = nullptr;
	}
	// Array's search (its slot 4) and DynamicVectorClass::RemoveItem
	// inlined (0xB04BD0).
	RadSiteClass * const self = this;
	int const index = Array.FindItemIndex(self);
	if (index != -1 && index < Array.Count) {
		Array.RemoveItem(index);
	}
	// AbstractClass::~AbstractClass (0x4101F0) follows.
}

// gamemd 0x65B470 RadSiteClass::GetClassID(ClassID *) const
long OPENYR_SYSTEM_CALL RadSiteClass::GetClassID(ClassID * id) const
{
	if (id == nullptr) {
		return static_cast<long>(0x80004003u);  // E_POINTER
	}
	// The four dwords 0x4104D740, 0x11D3D507, 0xA000388C, 0x44BE33C9.
	*id = ClassIds::RadSite;
	return 0;
}

// gamemd 0x65B3B0 RadSiteClass::ComputeCRC(CRCEngine &) const
void RadSiteClass::ComputeCRC(CRCEngine & crc) const
{
	AbstractClass::ComputeCRC(crc);
}

#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"

namespace {

// The body the four functions below share (inlined in each): the share of
// the site's level that reaches the cell at `cell`. The two cells are asked
// for their coordinates (slot 18), the base cell first; the distance is
// truncated; the share is (spread - distance) / spread * level, in that
// order, each step chopped as the x87 does.
double ShareAt(RadSiteClass const & site, CellStruct const & cell)
{
	CellClass * base = MapClass::Instance.GetCellAt(site.BaseCell);
	CellClass * other = MapClass::Instance.GetCellAt(cell);
	CoordStruct from{};
	base->GetCoords(&from);
	CoordStruct to{};
	other->GetCoords(&to);
	double const dx = static_cast<double>(from.X - to.X);
	double const dy = static_cast<double>(from.Y - to.Y);
	double const dz = static_cast<double>(from.Z - to.Z);
	int const distance = FPU::Ftol(Math::sqrt(dx * dx + dz * dz + dy * dy));
	int const spread = site.SpreadInLeptons;
	if (distance > spread) {
		return 0.0;
	}
	return FPU::Chop_Multiply(
		FPU::Chop_Divide(static_cast<double>(spread - distance), static_cast<double>(spread)),
		static_cast<double>(site.RadLevel));
}

} // namespace

// gamemd 0x65B8F0 RadSiteClass::GetRadLevelAt(CellStruct*)
double RadSiteClass::GetRadLevelAt(CellStruct const * cell) const
{
	return ShareAt(*this, *cell);
}

// gamemd 0x65B9C0 RadSiteClass::Radiate()
// Rows first (y outside, x inside), from BaseCell - Spread to BaseCell +
// Spread inclusive; the counters are ints, cut to shorts for the cell.
void RadSiteClass::Radiate()
{
	int const firstX = BaseCell.X - Spread;
	int const endX = firstX + 1 + Spread * 2;
	int const firstY = BaseCell.Y - Spread;
	int const endY = firstY + 1 + Spread * 2;
	for (int y = firstY; y < endY; ++y) {
		for (int x = firstX; x < endX; ++x) {
			CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
			double const amount = ShareAt(*this, cell);
			MapClass::Instance.GetCellAt(cell)->RadLevel_Increase(amount);
		}
	}
}

// gamemd 0x65BB50 RadSiteClass::Deactivate()
// RadTimeLeft / RadLevelDelay is an integer division done once before the
// loops, also for a site without cells; a zero [Radiation] RadLevelDelay
// divides by zero, as in the original.
void RadSiteClass::Deactivate()
{
	if constexpr (Library::Points) {
		// LIBRARY Alpha4 per-weapon radiation (1.07): a kind's values.
		Library::Alpha4::Enter_Rad_Site(this);
		// LIBRARY Delta2 RadType= (Phobos 0.2): a type's values.
		Library::Delta2::Enter_Rad_Site(this);
	}
	int const delay = RulesClass::Instance->RadLevelDelay;
	int steps;
	if constexpr (Fixes::Enabled) {
		// FIX RadSiteDeactivateZeroDelay: the executable divides RadTimeLeft
		// by a RadLevelDelay of 0 (a divide fault); this counts no steps
		// left then.
		steps = delay != 0 ? RadTimeLeft / delay : 0;
	} else {
		steps = RadTimeLeft / delay;
	}
	double const stepsLeft = static_cast<double>(steps + 1);
	int const firstX = BaseCell.X - Spread;
	int const endX = firstX + 1 + Spread * 2;
	int const firstY = BaseCell.Y - Spread;
	int const endY = firstY + 1 + Spread * 2;
	for (int y = firstY; y < endY; ++y) {
		for (int x = firstX; x < endX; ++x) {
			CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
			double const share = ShareAt(*this, cell);
			double const amount = FPU::Chop_Multiply(
				FPU::Chop_Divide(share, static_cast<double>(LevelSteps)), stepsLeft);
			MapClass::Instance.GetCellAt(cell)->RadLevel_Decrease(amount);
		}
	}
	if constexpr (Library::Points) {
		Library::Delta2::Leave_Rad_Site();
		Library::Alpha4::Leave_Rad_Site();
	}
}

// gamemd 0x65BD00 RadSiteClass::DecreaseRadiation()
void RadSiteClass::DecreaseRadiation()
{
	int const firstX = BaseCell.X - Spread;
	int const endX = firstX + 1 + Spread * 2;
	int const firstY = BaseCell.Y - Spread;
	int const endY = firstY + 1 + Spread * 2;
	for (int y = firstY; y < endY; ++y) {
		for (int x = firstX; x < endX; ++x) {
			CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
			double const share = ShareAt(*this, cell);
			MapClass::Instance.GetCellAt(cell)->RadLevel_Decrease(
				FPU::Chop_Divide(share, static_cast<double>(LevelSteps)));
		}
	}
}

#include "lighting/lightsourceclass.h"
#include "scenario/scenarioclass.h"

namespace {

// A level times its factor, at most 2000 (the compare at 0x7EDAE0), then
// _ftol.
int Light_Level(int level, double factor)
{
	double value = FPU::Chop_Multiply(static_cast<double>(level), factor);
	if (2000.0 < value) {
		value = 2000.0;
	}
	return FPU::Ftol(value);
}

} // namespace

// gamemd 0x65B530 RadSiteClass::Add(int)
void RadSiteClass::Add(int amount)
{
	if constexpr (Library::Points) {
		// LIBRARY Alpha4 per-weapon radiation (1.07): a kind's values.
		Library::Alpha4::Enter_Rad_Site(this);
		// LIBRARY Delta2 RadType= (Phobos 0.2): a type's values.
		Library::Delta2::Enter_Rad_Site(this);
	}
	// fild, fmul, fdiv on the x87 (chopped), then _ftol (0x7C5F00).
	double const scaled = FPU::Chop_Multiply(static_cast<double>(RadLevel), static_cast<double>(RadTimeLeft)); // +0x4C; +0x70
	int const left = FPU::Ftol(FPU::Chop_Divide(scaled, static_cast<double>(RadDuration))); // +0x6C
	Deactivate(); // 0x65BB50
	RadLevel = left + amount;
	RadDuration = RulesClass::Instance->RadDurationMultiple * RadLevel; // 0x8871E0; +0x1804
	RadTimeLeft = RadDuration;
	Activate(); // 0x65B580
	if constexpr (Library::Points) {
		Library::Delta2::Leave_Rad_Site();
		Library::Alpha4::Leave_Rad_Site();
	}
}

// gamemd 0x65B580 RadSiteClass::Activate()
// Modelling: the timers' clock words (+0x2C, +0x38) get an uninitialized
// stack word in the original; they carry no data and nothing reads them,
// so they are left alone here. A zero delay (or a RadLightDelay longer
// than the duration) divides by zero, and a failed allocation of the light
// source is written through, as in the original.
void RadSiteClass::Activate()
{
	if constexpr (Library::Points) {
		// LIBRARY Alpha4 per-weapon radiation (1.07): a kind's values.
		Library::Alpha4::Enter_Rad_Site(this);
		// LIBRARY Delta2 RadType= (Phobos 0.2): a type's values.
		Library::Delta2::Enter_Rad_Site(this);
	}
	RulesClass const * const rules = RulesClass::Instance; // 0x8871E0
	int const levelDelay = rules->RadLevelDelay; // +0x1810
	int const lightDelay = rules->RadLightDelay; // +0x1814
	RadLevelTimer.StartTime = Unsorted::CurrentFrame; // +0x28; 0xA8ED84
	RadLevelTimer.TimeLeft = levelDelay;
	RadLightTimer.StartTime = Unsorted::CurrentFrame; // +0x34
	RadLightTimer.TimeLeft = lightDelay;

	// The colour bytes (+0x1830..+0x1832), red and blue -128 in a snow
	// theater, each times 1000 / 255 (signed, toward zero).
	int red = rules->RadColor.R;
	int const green = rules->RadColor.G;
	int blue = rules->RadColor.B;
	bool snow = ScenarioClass::Instance->Theater == 1; // 0xA8B230; +0x1258
	if constexpr (Library::Points) {
		// LIBRARY Gamma3 (0.3): RadColor= as given in snow too.
		snow = snow && !Library::Gamma3::Snow_Keeps_Rad_Color();
	}
	if (snow) {
		red = -128;
		blue = -128;
	}
	int const intensity = Light_Level(RadLevel, rules->RadLightFactor); // +0x4C; +0x1820
	int const redLevel = Light_Level(red * 1000 / 255, rules->RadTintFactor); // +0x1828
	int const greenLevel = Light_Level(green * 1000 / 255, rules->RadTintFactor);
	int const blueLevel = Light_Level(blue * 1000 / 255, rules->RadTintFactor);
	Tint[0] = redLevel;   // +0x58
	Tint[1] = greenLevel; // +0x5C
	Tint[2] = blueLevel;  // +0x60
	Intensity = intensity; // +0x54
	if constexpr (Fixes::Enabled) {
		// FIX RadSiteZeroDelay: the executable divides the duration by
		// RadLevelDelay and RadLightDelay and the intensity by the second
		// answer unchecked: a zero delay, or a RadLightDelay longer than the
		// duration, is a divide fault; this counts no steps and no
		// intensity step then.
		LevelSteps = levelDelay != 0 ? RadDuration / levelDelay : 0; // +0x50; +0x6C
		IntensitySteps = lightDelay != 0 ? RadDuration / lightDelay : 0; // +0x64
		IntensityDecrement = IntensitySteps != 0 ? intensity / IntensitySteps : 0; // +0x68
	} else {
		LevelSteps = RadDuration / levelDelay; // +0x50; +0x6C
		IntensitySteps = RadDuration / lightDelay; // +0x64
		IntensityDecrement = intensity / IntensitySteps; // +0x68
	}

	CoordStruct center;
	MapClass::Instance.GetCellAt(BaseCell)->GetCoords(&center); // 0x5657A0; slot 18
	if (LightSource == nullptr) { // +0x24
		// operator new(0x4C); null when it fails.
		LightSource = GameNew<LightSourceClass>(center.X, center.Y, center.Z, SpreadInLeptons, intensity, redLevel,
			greenLevel, blueLevel); // 0x554760; +0x48
		bool made = true;
		if constexpr (Fixes::Enabled) {
			// FIX RadSiteLightAllocFailed: the executable writes DetailLevel
			// through a failed allocation of the light source (address
			// 0x34, a fault); this sets nothing up then.
			made = LightSource != nullptr;
		}
		if (made) {
			LightSource->DetailLevel = 0; // +0x34
			LightSource->Activate(false); // 0x554A60
		}
	} else {
		LightSource->ChangeLevels(intensity, redLevel, greenLevel, blueLevel, false); // 0x554AA0
	}
	Radiate(); // 0x65B9C0
	if constexpr (Library::Points) {
		Library::Delta2::Leave_Rad_Site();
		Library::Alpha4::Leave_Rad_Site();
	}
}

// gamemd 0x65BE90 RadSiteClass::DecreaseLight()
// A zero RadDuration divides by zero, as in the original.
void RadSiteClass::DecreaseLight()
{
	int const left = RadTimeLeft; // +0x70
	int const duration = RadDuration; // +0x6C
	auto const scaled = [&](int tint) {
		if constexpr (Fixes::Enabled) {
			// FIX RadSiteZeroDuration: the executable divides the tints by a
			// RadDuration of 0 (a divide fault); this takes the tint to 0.
			if (duration == 0) {
				return 0;
			}
		}
		return tint * left / duration;
	};
	LightSource->ChangeLevels(LightSource->LightIntensity - IntensityDecrement, scaled(Tint[0]), scaled(Tint[1]),
		scaled(Tint[2]), false); // +0x24; +0x68; 0x554AA0
}

#include "runtime/vectorclass.h"

// The vector functions the executable holds for RadSiteClass *: each is a
// template body of runtime/vectorclass.h again (tools/vectors.py compared its
// normalized pseudocode with a converted instantiation, which
// ledger/vectors.tsv names).
// gamemd 0x65C1B0 VectorClass<RadSiteClass *>::~VectorClass() (deleting)
// gamemd 0x65C200 DynamicVectorClass<RadSiteClass *>::~DynamicVectorClass() (deleting)
template VectorClass<RadSiteClass *>::~VectorClass();
// gamemd 0x65BF50 VectorClass<RadSiteClass *>::operator==(VectorClass<RadSiteClass *> const &) const
template bool VectorClass<RadSiteClass *>::operator==(VectorClass<RadSiteClass *> const &) const;
// gamemd 0x65BF90 VectorClass<RadSiteClass *>::SetCapacity(int, RadSiteClass * *)
template bool VectorClass<RadSiteClass *>::SetCapacity(int, RadSiteClass * *);
// gamemd 0x65C0D0 DynamicVectorClass<RadSiteClass *>::SetCapacity(int, RadSiteClass * *)
template bool DynamicVectorClass<RadSiteClass *>::SetCapacity(int, RadSiteClass * *);
// gamemd 0x65C040 VectorClass<RadSiteClass *>::Clear()
template void VectorClass<RadSiteClass *>::Clear();
// gamemd 0x65BEF0 DynamicVectorClass<RadSiteClass *>::Clear()
template void DynamicVectorClass<RadSiteClass *>::Clear();
// gamemd 0x65C070 VectorClass<RadSiteClass *>::FindItemIndex(RadSiteClass * const &) const
template int VectorClass<RadSiteClass *>::FindItemIndex(RadSiteClass * const &) const;
// gamemd 0x65C180 DynamicVectorClass<RadSiteClass *>::FindItemIndex(RadSiteClass * const &) const
template int DynamicVectorClass<RadSiteClass *>::FindItemIndex(RadSiteClass * const &) const;
// gamemd 0x65C0B0 VectorClass<RadSiteClass *>::GetItemIndex(RadSiteClass * const *) const
// gamemd 0x65BF20 VectorClass<RadSiteClass *>::GetItemIndex(RadSiteClass * const *) const (the DynamicVectorClass vtable copy)
template int VectorClass<RadSiteClass *>::GetItemIndex(RadSiteClass * const *) const;
// gamemd 0x65BF40 VectorClass<RadSiteClass *>::GetItem(int) const
template RadSiteClass * VectorClass<RadSiteClass *>::GetItem(int) const;

// gamemd 0x65B450 RadSiteClass::Save(IStream *, BOOL)
long OPENYR_SYSTEM_CALL RadSiteClass::Save(IStream * stream, int clearDirty)
{
	return Internal_Save(stream, clearDirty); // 0x410320
}

#include "game/globals.h"
#include "rules/rulesclass.h"
#include "swizzle/swizzlemanagerclass.h"
#include "trigger/triggerimage.h"

// gamemd 0x65B3D0 RadSiteClass::Load(IStream *)
long OPENYR_SYSTEM_CALL RadSiteClass::Load(IStream * stream)
{
	long const result = Internal_Load(stream); // 0x410380
	if (static_cast<int>(result) < 0) {
		return result;
	}
	// The no-init constructor: AbstractClass's (0x4101C0, the vtables),
	// then both timers started on this frame with nothing left (the Clock
	// words keep the loaded ones).
	RadLevelTimer.TimeLeft = 0;                          // +0x30
	RadLevelTimer.StartTime = Unsorted::CurrentFrame;    // +0x28; 0xA8ED84
	RadLightTimer.StartTime = Unsorted::CurrentFrame;    // +0x34
	RadLightTimer.TimeLeft = 0;                          // +0x3C
	SwizzleManagerClass::Instance.Swizzle(reinterpret_cast<void **>(&LightSource)); // 0x6CF240 on 0xB0C110; +0x24
	return result;
}

void RadSiteClass::Pack_Image(unsigned char * image) const
{
	using namespace TriggerImage;
	AbstractClass::Pack_Image(image);
	Put32(image, 0x24, IdOf(LightSource));
	Put32(image, 0x28, static_cast<unsigned>(RadLevelTimer.StartTime));
	Put32(image, 0x2C, static_cast<unsigned>(RadLevelTimer.Clock));
	Put32(image, 0x30, static_cast<unsigned>(RadLevelTimer.TimeLeft));
	Put32(image, 0x34, static_cast<unsigned>(RadLightTimer.StartTime));
	Put32(image, 0x38, static_cast<unsigned>(RadLightTimer.Clock));
	Put32(image, 0x3C, static_cast<unsigned>(RadLightTimer.TimeLeft));
	Put32(image, 0x40, static_cast<unsigned>(static_cast<unsigned short>(BaseCell.X))
		| static_cast<unsigned>(static_cast<unsigned short>(BaseCell.Y)) << 16);
	Put32(image, 0x44, static_cast<unsigned>(Spread));
	Put32(image, 0x48, static_cast<unsigned>(SpreadInLeptons));
	Put32(image, 0x4C, static_cast<unsigned>(RadLevel));
	Put32(image, 0x50, static_cast<unsigned>(LevelSteps));
	Put32(image, 0x54, static_cast<unsigned>(Intensity));
	Put32(image, 0x58, static_cast<unsigned>(Tint[0]));
	Put32(image, 0x5C, static_cast<unsigned>(Tint[1]));
	Put32(image, 0x60, static_cast<unsigned>(Tint[2]));
	Put32(image, 0x64, static_cast<unsigned>(IntensitySteps));
	Put32(image, 0x68, static_cast<unsigned>(IntensityDecrement));
	Put32(image, 0x6C, static_cast<unsigned>(RadDuration));
	Put32(image, 0x70, static_cast<unsigned>(RadTimeLeft));
}

void RadSiteClass::Unpack_Image(unsigned char const * image)
{
	using namespace TriggerImage;
	AbstractClass::Unpack_Image(image);
	// The saved game's id; Load hands it to the swizzle manager.
	LightSource = FromId<LightSourceClass>(Get32(image, 0x24));
	RadLevelTimer.StartTime = static_cast<int>(Get32(image, 0x28));
	RadLevelTimer.Clock = static_cast<int>(Get32(image, 0x2C));
	RadLevelTimer.TimeLeft = static_cast<int>(Get32(image, 0x30));
	RadLightTimer.StartTime = static_cast<int>(Get32(image, 0x34));
	RadLightTimer.Clock = static_cast<int>(Get32(image, 0x38));
	RadLightTimer.TimeLeft = static_cast<int>(Get32(image, 0x3C));
	unsigned const cell = Get32(image, 0x40);
	BaseCell = CellStruct{static_cast<short>(cell & 0xFFFFu), static_cast<short>(cell >> 16)};
	Spread = static_cast<int>(Get32(image, 0x44));
	SpreadInLeptons = static_cast<int>(Get32(image, 0x48));
	RadLevel = static_cast<int>(Get32(image, 0x4C));
	LevelSteps = static_cast<int>(Get32(image, 0x50));
	Intensity = static_cast<int>(Get32(image, 0x54));
	Tint[0] = static_cast<int>(Get32(image, 0x58));
	Tint[1] = static_cast<int>(Get32(image, 0x5C));
	Tint[2] = static_cast<int>(Get32(image, 0x60));
	IntensitySteps = static_cast<int>(Get32(image, 0x64));
	IntensityDecrement = static_cast<int>(Get32(image, 0x68));
	RadDuration = static_cast<int>(Get32(image, 0x6C));
	RadTimeLeft = static_cast<int>(Get32(image, 0x70));
}

// gamemd 0x65B800 RadSiteClass::Update()
void RadSiteClass::Update()
{
	if constexpr (Library::Points) {
		// LIBRARY Alpha4 per-weapon radiation (1.07): a kind's values.
		Library::Alpha4::Enter_Rad_Site(this);
		// LIBRARY Delta2 RadType= (Phobos 0.2): a type's values.
		Library::Delta2::Enter_Rad_Site(this);
	}
	--RadTimeLeft; // +0x70
	// Both timers' GetTimeLeft inlined. The Clock words of the restarted
	// timers get an uninitialized stack word in the executable; they are
	// left alone here.
	if (RadLevelTimer.GetTimeLeft() == 0) { // +0x28
		DecreaseRadiation(); // 0x65BD00
		RadLevelTimer.StartTime = Unsorted::CurrentFrame;
		RadLevelTimer.TimeLeft = RulesClass::Instance->RadLevelDelay; // 0x8871E0, +0x1810
	}
	if (RadLightTimer.GetTimeLeft() == 0) { // +0x34
		DecreaseLight(); // 0x65BE90, inlined
		RadLightTimer.StartTime = Unsorted::CurrentFrame;
		RadLightTimer.TimeLeft = RulesClass::Instance->RadLightDelay; // +0x1814
	}
	if (RadTimeLeft <= 0) {
		// The deleting destructor (slot 8) with 1; the executable tests
		// `this` for null first.
		delete this;
	}
	if constexpr (Library::Points) {
		Library::Delta2::Leave_Rad_Site();
		Library::Alpha4::Leave_Rad_Site(); // reads nothing of the site
	}
}
