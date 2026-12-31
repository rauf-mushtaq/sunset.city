// A gun in someone's hand, put together from the real models of its parts (SunsetCityGunParts.h says which, where each goes and what moves
// when): the slide goes back with a shot, the pump is worked, the magazine comes out and another goes in, held in the left hand on its way.
#pragma once

#include "CoreMinimal.h"
#include "SunsetCityGunParts.h"

class AActor;
class USceneComponent;
class USkeletalMesh;
class USkeletalMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;

struct FSunsetGunModel
{
	~FSunsetGunModel() { Clear(); }

	// Puts it together in Hand (a body whose bones Rig knows), its components Owner's. Find gives a part's model by its name. False, and
	// nothing there, if a part's model is missing or the hand cannot be told.
	bool Build(AActor* Owner, USkeletalMeshComponent* Hand, const SunsetMoves::FRig& Rig, int32 InWeapon, TFunctionRef<UStaticMesh*(const char*)> Find);
	void Clear();
	bool IsFor(const USkeletalMeshComponent* Hand, int32 InWeapon) const;
	void Show(bool bShow);
	bool IsShown() const { return bShown && Root.IsValid(); }
	void Pose(const SunsetGunParts::FLook& Look);

	// In the world: a place on the gun (its own frame), the way it points, and where its magazine is now (in the gun, or in the left hand).
	FVector Place(const double* At) const;
	FVector Muzzle() const { return Kit ? Place(Kit->Muzzle) : FVector::ZeroVector; }
	FRotator Turned() const;
	UStaticMeshComponent* Part(SunsetGunParts::EDoes Does, bool bInHand = false) const;
	TArray<UStaticMeshComponent*> All() const;

	int32 Weapon = 0;
	const SunsetGunParts::FKit* Kit = nullptr;
	TWeakObjectPtr<USceneComponent> Root, LeftRoot;          // the gun's own frame, as the right hand holds it; and as the left hand would, its palm where it puts the magazine in
	SunsetGunParts::FLook Now;

private:
	UStaticMeshComponent* Add(AActor* Owner, USceneComponent* To, UStaticMesh* Mesh, const FVector& At);
	TWeakObjectPtr<USkeletalMeshComponent> Body;
	TWeakObjectPtr<const USkeletalMesh> BodyMesh;
	TArray<TWeakObjectPtr<UStaticMeshComponent>> Pieces;          // (as the kit's parts)
	TWeakObjectPtr<UStaticMeshComponent> Carried;                 // the magazine, the rocket or a shell in the left hand
	bool bShown = true;
};
