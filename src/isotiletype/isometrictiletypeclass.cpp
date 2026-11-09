#include "isotiletype/isometrictiletypeclass.h"

DynamicVectorClass<IsometricTileTypeClass *> IsometricTileTypeClass::Array;

// The values the loader resets them to before reading the theater.
int IsometricTileTypeClass::RampBase = -1;
int IsometricTileTypeClass::RampSmooth = -1;
int IsometricTileTypeClass::GreenTile = -1;
int IsometricTileTypeClass::PaveTile = -1;
int IsometricTileTypeClass::MiscPaveTile = -1;
int IsometricTileTypeClass::ClearToSandLat = -1;
int IsometricTileTypeClass::ClearToGreenLat = -1;
int IsometricTileTypeClass::BridgeSet = -1;
int IsometricTileTypeClass::WoodBridgeSet = -1;
int IsometricTileTypeClass::CliffSet = -1;
int IsometricTileTypeClass::ShorePieces = -1;
int IsometricTileTypeClass::WaterSet = -1;
int IsometricTileTypeClass::WaterfallEast = -1;
int IsometricTileTypeClass::WaterfallWest = -1;
int IsometricTileTypeClass::WaterfallNorth = -1;
int IsometricTileTypeClass::WaterfallSouth = -1;
int IsometricTileTypeClass::CliffRamps = -1;
int IsometricTileTypeClass::PavedRoads = -1;
int IsometricTileTypeClass::PavedRoadEnds = -1;
int IsometricTileTypeClass::Medians = -1;
int IsometricTileTypeClass::DestroyableCliffs = -2;
int IsometricTileTypeClass::WaterCliffs = -1;
int IsometricTileTypeClass::WaterCaves = -1;
int IsometricTileTypeClass::DirtRoadJunction = -1;
int IsometricTileTypeClass::DirtRoadCurve = -1;
int IsometricTileTypeClass::DirtRoadStraight = -1;
int IsometricTileTypeClass::PavedRoadSlopes = -1;
