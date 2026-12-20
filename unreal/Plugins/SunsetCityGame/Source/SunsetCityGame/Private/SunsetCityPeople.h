// People's looks (SunsetCityPeople.cpp): copied from City Sample's people in the street as you walk past them, and worn by the police on
// foot, the clerks and the bank's teller, and by the player (P: PEOPLE).
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "SunsetCityPeople.generated.h"

class USceneComponent;
class UMaterialInstanceDynamic;

// One person's look: copies of the parts they are made of (their body and what is on it: clothes, shoes, a face, hair), never put in the
// world themselves, only copied again onto whoever wears the look; where each is attached and whose pose it takes.
UCLASS(Transient)
class USunsetLook : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Parts;                 // (the first is the body: a skeletal mesh)
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Made;         // (the materials made in the game that it wears: its own copies)
	TArray<int32> Parent;            // the part each is attached to (-1 for the body)
	TArray<int32> Leader;            // the part whose pose each takes (-1: its own)
	TArray<FName> Socket;
	TArray<bool> Hidden;
	TArray<FTransform> Place;        // against what it is attached to
	float Radius = 34.f, HalfHeight = 88.f;
	FTransform MeshPlace;            // the body in the capsule
	FString Name;                    // a few words for it ("Tall woman in a hoodie and jeans"), or empty
	FString Key;                     // (all of it but the name: the same person seen twice is kept once)
	bool bFits = false;              // Sunset City's moves fit its body (it can be an officer or a clerk)
	bool bLoaded = false;            // (read back from Saved\SunsetCityLook.txt, not seen in the street)
};
