// The (capacity, items) constructors of vectors the middle range's code
// builds whose element types have no .cpp of this range (wave 17b): the
// score screen's MPlayerScoreType * (vtable 0x7EE3D0; 0x5C42D0 and 0x5C44E0
// build one), the players' NodeNameType * and the campaigns'
// CoopCampaignClass * (0x7EE390, 0x7EE3B0; 0x5C1470 builds both), the INI
// files' CCINIClass * (0x7EB80C; 0x52CD70), the tile pictures'
// unsigned short * (0x7ECD0C; IsometricTileTypeClass::Load and 0x5C3B10),
// the missions' MultiMission const * (0x7EEF50; no caller) and, for the
// rules' aircraft list, DynamicVectorClass<AircraftTypeClass const *>
// (0x7EACC8; RulesClass's no-init constructor and 0x511850). Each is the
// template's body of runtime/vectorclass.h again: the given items, else a
// new block of `capacity` pointers counted as owned even when the allocator
// returned null (the DynamicVectorClass one then counts no items and grows
// by 10).
#include "runtime/vectorclass.h"

class AircraftTypeClass;
class CCINIClass;
class CoopCampaignClass;
class MultiMission;
struct MPlayerScoreType;
struct NodeNameType;

// gamemd 0x5C59E0 VectorClass<MPlayerScoreType *>::VectorClass(int, MPlayerScoreType * *)
template VectorClass<MPlayerScoreType *>::VectorClass(int, MPlayerScoreType * *);
// gamemd 0x5C5A30 VectorClass<NodeNameType *>::VectorClass(int, NodeNameType * *)
template VectorClass<NodeNameType *>::VectorClass(int, NodeNameType * *);
// gamemd 0x5C5A80 VectorClass<CoopCampaignClass *>::VectorClass(int, CoopCampaignClass * *)
template VectorClass<CoopCampaignClass *>::VectorClass(int, CoopCampaignClass * *);
// gamemd 0x538B30 VectorClass<CCINIClass *>::VectorClass(int, CCINIClass * *)
template VectorClass<CCINIClass *>::VectorClass(int, CCINIClass * *);
// gamemd 0x54A850 VectorClass<unsigned short *>::VectorClass(int, unsigned short * *)
template VectorClass<unsigned short *>::VectorClass(int, unsigned short * *);
// gamemd 0x5EF0B0 VectorClass<MultiMission const *>::VectorClass(int, MultiMission const * *)
template VectorClass<MultiMission const *>::VectorClass(int, MultiMission const * *);
// gamemd 0x513560 DynamicVectorClass<AircraftTypeClass const *>::DynamicVectorClass(int, AircraftTypeClass const * *)
template DynamicVectorClass<AircraftTypeClass const *>::DynamicVectorClass(int, AircraftTypeClass const * *);
