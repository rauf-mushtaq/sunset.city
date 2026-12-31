// Names Unreal itself has at file level: given to the compiler before every part of the game that has no engine in it, so that one of ours with the same
// name, called without saying whose it is, does not compile here either (in the game it is "an ambiguous symbol").
#pragma once

struct FFrame;
struct FKey;
struct FBox;
struct FColor;
struct FPlane;
struct FSphere;
struct FMath;
struct FPaths;
struct FHitResult;
struct FBodyInstance;
struct FTimeline;
struct FCurveKey;
struct FSlot;
struct FPoly;
class FName;
class FText;
class FString;
class FArchive;
class FOutputDevice;
class FProperty;
class FField;
class FScene;
class FEvent;
class FEditor;
class UObject;
class UClass;
class AActor;
class APawn;
