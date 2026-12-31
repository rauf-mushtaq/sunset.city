// People's looks. City Sample's people in the street are built of parts: a body, and on it clothes, shoes, a face, hair (some of them
// grooms), each following the body's pose. As you walk past them, the people near you have their looks copied (a couple every second or
// so, each different one kept once, up to MaxLooks): copies of their parts, not put in the world, with copies of the materials the game made
// for them (their skin, their clothes' colours).
//
// Those looks are worn by:
//   the police on foot, and the clerks in the shops and the bank's teller (SpawnPerson): a character of the game's own with the look's body
//   as its mesh and the other parts on it, moved by Sunset City's own animation (USunsetPersonAnim: standing, walking and running, a pistol
//   held or aimed, hands up, a flinch), so they need nothing of Lyra's;
//   the player, in PEOPLE (P): anyone seen so far, or the person you are looking at. The player's own parts are hidden and the look's parts
//   follow the player's own body, which goes on moving as City Sample moves it (and as Sunset City's moves do). "Back to how you were"
//   takes it off. The look chosen is kept in Saved\SunsetCityLook.txt (SunsetCityLookText.h) and put on again next time.
//
// Where the PC has them, the game's own people come before all of these: Epic's MetaHumans in City Sample's clothes (SunsetCityCast.cpp).
#include "SunsetCityPeople.h"
#include "SunsetCityBodyAnim.h"
#include "SunsetCityCast.h"
#include "SunsetCityDirector.h"
#include "SunsetCityFace.h"
#include "SunsetCityLookText.h"

#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "LODSyncInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "ProceduralMeshComponent.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"

static TAutoConsoleVariable<int32> CVarScLooks(TEXT("sc.Looks"), 1,
	TEXT("Copy the looks of City Sample's people near you, for the police on foot, the clerks and PEOPLE (1), or not (0)."));

static TAutoConsoleVariable<int32> CVarScCast(TEXT("sc.Cast"), 26,
	TEXT("How many people the game has made up for itself (by City Sample's own wardrobe) as it starts, so that there is someone for every room (0: only those you pass in the street)."));

namespace SunsetPeople
{
	const int32 MaxLooks = 56;            // (people kept)
	const float Dressed = 3.f;            // (how smartly someone has to be dressed to stand behind a bank's counter: Smart)
	const int32 WantDressed = 8;          // (how many of those there should be)
	const int32 MaxParts = 40;            // (parts of one person)
	const float Near = 2500.f;            // (how close someone has to be to be looked at)
	const double Again = 45.0;            // (seconds before the same person is looked at again: the street's people are reused for others)

	// A part of how someone looks: a mesh, a skeletal mesh or a groom (hair, eyebrows, a beard), not one of Sunset City's own (the gun, the
	// hidden copy of the player's body, a look's parts).
	bool IsPart(const UActorComponent* C)
	{
		if (!C || C->ComponentHasTag(TEXT("SunsetBodyDriver")) || C->ComponentHasTag(TEXT("SunsetLook"))) return false;
		if (C->IsA<UProceduralMeshComponent>() || C->IsA<UInstancedStaticMeshComponent>()) return false;
		if (const USkinnedMeshComponent* S = Cast<USkinnedMeshComponent>(C)) return S->GetSkinnedAsset() != nullptr;
		if (const UStaticMeshComponent* M = Cast<UStaticMeshComponent>(C)) return M->GetStaticMesh() != nullptr;
		return C->IsA<USceneComponent>() && C->GetClass()->GetName().Contains(TEXT("Groom"));
	}

	// An asset that can be loaded again by its path (a mesh, a material, a groom, a class): not a component, not something in a level.
	bool IsLoadable(const UObject* Obj)
	{
		if (!Obj || Obj->IsA<UActorComponent>() || Obj->IsA<AActor>() || !Obj->HasAnyFlags(RF_Public)) return false;
		UPackage* Pkg = Obj->GetPackage();
		return Pkg && Pkg != GetTransientPackage() && !Pkg->HasAnyFlags(RF_Transient) && !Pkg->ContainsMap() && Pkg->GetName().StartsWith(TEXT("/"));
	}

	// A copy of a part is made with its original as its template, and so holds what the original had running too: its animation's instances
	// (the one after it, for the face and the clothes, as well), what follows it. Those are the original's: let go of here, before the copy is
	// used. (An instance left at another level of detail stops the game: "RootLOD == ...GetCalculatedForLOD()" in AnimInstance.cpp.)
	void LetGo(USceneComponent* Copy)
	{
		if (!Copy) return;
		for (TFieldIterator<FProperty> It(Copy->GetClass()); It; ++It)
		{
			if (!It->HasAnyPropertyFlags(CPF_Transient | CPF_DuplicateTransient)) continue;
			if (const FObjectPropertyBase* One = CastField<FObjectPropertyBase>(*It))
			{
				for (int32 k = 0; k < One->ArrayDim; ++k)
				{
					const UObject* V = One->GetObjectPropertyValue_InContainer(Copy, k);
					if (V && !IsLoadable(V)) One->SetObjectPropertyValue_InContainer(Copy, nullptr, k);
				}
			}
			else if (const FArrayProperty* Many = CastField<FArrayProperty>(*It))
			{
				if (!CastField<FObjectPropertyBase>(Many->Inner)) continue;
				FScriptArrayHelper_InContainer List(Many, Copy);
				List.EmptyValues();
			}
			else if (CastField<FStructProperty>(*It)) It->CopyCompleteValue_InContainer(Copy, Copy->GetClass()->GetDefaultObject());
		}
	}

	// A material a look can keep: one made in the game for that person is copied (its parent and its values), others are kept as they are.
	UMaterialInterface* KeepMaterial(UMaterialInterface* M, USunsetLook* Look, int32 Depth = 0)
	{
		UMaterialInstanceDynamic* Dyn = Cast<UMaterialInstanceDynamic>(M);
		if (!Dyn || Depth > 3) return M;
		UMaterialInterface* Parent = KeepMaterial(Dyn->Parent, Look, Depth + 1);
		if (!Parent) return nullptr;
		UMaterialInstanceDynamic* Copy = UMaterialInstanceDynamic::Create(Parent, Look);
		if (!Copy) return nullptr;
		Copy->CopyParameterOverrides(Dyn);
		Look->Made.Add(Copy);
		return Copy;
	}

	// Each word of the asset names in a look (for its few words): its meshes and grooms.
	TArray<FString> AssetNames(const USunsetLook* Look)
	{
		TArray<FString> Names;
		for (const USceneComponent* P : Look->Parts)
		{
			if (!P) continue;
			for (TFieldIterator<FObjectPropertyBase> It(P->GetClass()); It; ++It)
			{
				if (It->HasAnyPropertyFlags(CPF_Transient | CPF_Deprecated)) continue;
				const UObject* V = It->GetObjectPropertyValue_InContainer(P);
				if (V && IsLoadable(V) && !V->IsA<UClass>() && !V->IsA<UMaterialInterface>()) Names.AddUnique(V->GetName());
			}
		}
		return Names;
	}

	float Smart(const USunsetLook* Look)
	{
		if (!Look) return 0.f;
		struct FWord { const TCHAR* Word; float Worth; };
		static const FWord Words[] = { { TEXT("blazer"), 2.f }, { TEXT("_tie"), 1.5f }, { TEXT("vest"), 1.f }, { TEXT("buttondown"), 1.f }, { TEXT("slacks"), 1.f }, { TEXT("skirt"), 0.7f },
			{ TEXT("turtleneck"), 0.5f }, { TEXT("oxfords"), 0.6f }, { TEXT("loafers"), 0.5f }, { TEXT("dressflats"), 0.5f }, { TEXT("hair_"), 0.6f },
			{ TEXT("hoodie"), -2.f }, { TEXT("tank"), -2.f }, { TEXT("shorts"), -2.f }, { TEXT("cropped"), -1.f }, { TEXT("jeans"), -0.6f }, { TEXT("sneaker"), -0.5f }, { TEXT("crewneck"), -0.4f },
			{ TEXT("beanie"), -1.5f }, { TEXT("_cap"), -1.f }, { TEXT("_hat"), -1.f } };
		float Sum = 0.f;
		TArray<FString> Names = AssetNames(Look);
		for (FString& N : Names) N.ToLowerInline();
		for (const FWord& W : Words) for (const FString& N : Names) if (N.Contains(W.Word)) { Sum += W.Worth; break; }
		return Sum;
	}

	// Whose face someone has (City Sample has six women's and six men's).
	FString FaceOf(const USunsetLook* Look)
	{
		for (const USceneComponent* P : Look->Parts)
		{
			const FString Name = SunsetFaces::NameOf(Cast<USkinnedMeshComponent>(P));
			if (!Name.IsEmpty()) return Name;
		}
		return FString();
	}

	void FaceLit(AActor* Who)
	{
		if (!Who) return;
		TArray<UPrimitiveComponent*> Parts;
		Who->GetComponents<UPrimitiveComponent>(Parts);
		for (UPrimitiveComponent* P : Parts) P->SetLightingChannels(true, true, false);
	}

	void BestDetail(AActor* Who)
	{
		if (!Who) return;
		TArray<UPrimitiveComponent*> Parts;
		Who->GetComponents<UPrimitiveComponent>(Parts);
		for (UPrimitiveComponent* P : Parts)
		{
			if (ILODSyncInterface* L = Cast<ILODSyncInterface>(P))
			{
				L->SetForceStreamedLOD(0);
				L->SetForceRenderedLOD(0);
			}
		}
	}

	void EmptyHands(AActor* Who, bool bStaff)
	{
		if (!Who) return;
		TArray<UStaticMeshComponent*> Parts;
		Who->GetComponents<UStaticMeshComponent>(Parts);
		for (UStaticMeshComponent* P : Parts)
		{
			const FString N = P->GetStaticMesh() ? P->GetStaticMesh()->GetName().ToLower() : FString();
			bool bHeld = false;
			for (const TCHAR* Word : { TEXT("briefcase"), TEXT("cup"), TEXT("phone"), TEXT("purse") }) bHeld |= N.StartsWith(Word);
			if (bHeld || (bStaff && N.Contains(TEXT("backpack")))) P->SetVisibility(false);
		}
	}

	// One of an actor's own switches, by its name (City Sample's classes are not ours to build against).
	void Switch(UObject* On, const TCHAR* Name, bool bValue)
	{
		if (const FBoolProperty* P = FindFProperty<FBoolProperty>(On->GetClass(), Name)) P->SetPropertyValue_InContainer(On, bValue);
	}

	void Tell(const AActor* Who, const TCHAR* Whose)
	{
		if (!Who) return;
		TArray<UPrimitiveComponent*> Parts;
		Who->GetComponents<UPrimitiveComponent>(Parts);
		for (const UPrimitiveComponent* P : Parts)
		{
			FString What;
			for (TFieldIterator<FObjectPropertyBase> It(P->GetClass()); It; ++It)
			{
				if (It->HasAnyPropertyFlags(CPF_Transient | CPF_Deprecated)) continue;
				const UObject* V = It->GetObjectPropertyValue_InContainer(P);
				if (V && IsLoadable(V) && !V->IsA<UClass>() && !V->IsA<UMaterialInterface>()) What += TEXT(" ") + V->GetName();
			}
			const ILODSyncInterface* L = Cast<ILODSyncInterface>(P);
			UE_LOG(LogTemp, Log, TEXT("Sunset City %s: %s on %s%s:%s, %d levels, best now %d, wants %d, told %d"), Whose, *P->GetClass()->GetName(), *GetNameSafe(P->GetAttachParent()),
				P->IsVisible() ? TEXT("") : TEXT(" (hidden)"), *What, L ? L->GetNumSyncLODs() : -1, L ? L->GetBestAvailableLOD() : -1, L ? L->GetDesiredSyncLOD() : -1, L ? L->GetForceRenderedLOD() : -1);
		}
	}

	SunsetLookText::FLook ToText(const USunsetLook* Look)
	{
		auto Utf = [](const FString& S) { return std::string(TCHAR_TO_UTF8(*S)); };
		auto Nine = [](const FTransform& T)
		{
			const FVector L = T.GetLocation(), S = T.GetScale3D();
			const FRotator R = T.Rotator();
			return std::array<double, 9>{ { L.X, L.Y, L.Z, R.Pitch, R.Yaw, R.Roll, S.X, S.Y, S.Z } };
		};
		SunsetLookText::FLook Out;
		Out.Name = Utf(Look->Name);
		Out.Radius = Look->Radius;
		Out.HalfHeight = Look->HalfHeight;
		Out.MeshPlace = Nine(Look->MeshPlace);
		for (int32 i = 0; i < Look->Parts.Num(); ++i)
		{
			const USceneComponent* P = Look->Parts[i];
			SunsetLookText::FPart Part;
			Part.Class = P ? Utf(P->GetClass()->GetPathName()) : std::string("/Script/Engine.SceneComponent");
			Part.Parent = Look->Parent[i];
			Part.Socket = Look->Socket[i].IsNone() ? std::string() : Utf(Look->Socket[i].ToString());
			Part.Leader = Look->Leader[i];
			Part.bHidden = Look->Hidden[i];
			Part.Place = Nine(Look->Place[i]);
			if (P)
			{
				// its assets (a mesh, a groom, an animation): what differs from its class's own
				const UObject* Def = P->GetClass()->GetDefaultObject();
				for (TFieldIterator<FObjectPropertyBase> It(P->GetClass()); It; ++It)
				{
					if (It->HasAnyPropertyFlags(CPF_Transient | CPF_Deprecated | CPF_DuplicateTransient)) continue;
					const UObject* V = It->GetObjectPropertyValue_InContainer(P);
					if (!IsLoadable(V) || V == It->GetObjectPropertyValue_InContainer(Def)) continue;
					Part.Sets.emplace_back(Utf(It->GetName()), Utf(V->GetPathName()));
				}
				// its materials (the ones set on it: the rest are its mesh's own)
				if (const UMeshComponent* Mesh = Cast<UMeshComponent>(P))
				{
					for (int32 s = 0; s < Mesh->OverrideMaterials.Num() && s < SunsetLookText::MaxSlots; ++s)
					{
						UMaterialInterface* M = Mesh->OverrideMaterials[s];
						if (!M) continue;
						SunsetLookText::FMaterial Mat;
						if (const UMaterialInstanceDynamic* Dyn = Cast<UMaterialInstanceDynamic>(M))
						{
							if (!IsLoadable(Dyn->Parent)) continue;          // (made from another made in the game: left as the mesh has it)
							Mat.Parent = Utf(Dyn->Parent->GetPathName());
							for (const FScalarParameterValue& V : Dyn->ScalarParameterValues) Mat.Scalars.emplace_back(Utf(V.ParameterInfo.Name.ToString()), double(V.ParameterValue));
							for (const FVectorParameterValue& V : Dyn->VectorParameterValues)
								Mat.Vectors.emplace_back(Utf(V.ParameterInfo.Name.ToString()), std::array<double, 4>{ { V.ParameterValue.R, V.ParameterValue.G, V.ParameterValue.B, V.ParameterValue.A } });
							for (const FTextureParameterValue& V : Dyn->TextureParameterValues)
								if (IsLoadable(V.ParameterValue)) Mat.Textures.emplace_back(Utf(V.ParameterInfo.Name.ToString()), Utf(V.ParameterValue->GetPathName()));
						}
						else if (IsLoadable(M)) Mat.Asset = Utf(M->GetPathName());
						else continue;
						if (int32(Part.Materials.size()) <= s) Part.Materials.resize(size_t(s) + 1);
						Part.Materials[size_t(s)] = Mat;
					}
				}
			}
			Out.Parts.push_back(Part);
		}
		return Out;
	}

	// The look's parts put on Who: copies of them, attached and following one another as on the person they came from. Body stands for the
	// look's body (part 0), Who's own mesh: with bBodyToo (the player) the look's body goes on as a copy following it, else Body takes the
	// look's body's mesh and materials itself (someone the game puts out). Returns what was put on.
	TArray<USceneComponent*> PutOn(USunsetLook* Look, ACharacter* Who, USkeletalMeshComponent* Body, bool bBodyToo)
	{
		TArray<USceneComponent*> Put;
		const int32 N = Look->Parts.Num();
		TArray<USceneComponent*> Made;
		Made.SetNumZeroed(N);
		USkeletalMeshComponent* Shape = N > 0 ? Cast<USkeletalMeshComponent>(Look->Parts[0]) : nullptr;
		if (!Shape || !Body || !Who) return Put;
		if (!bBodyToo)
		{
			Body->SetSkeletalMeshAsset(Shape->GetSkeletalMeshAsset());
			Body->EmptyOverrideMaterials();
			for (int32 s = 0; s < Shape->OverrideMaterials.Num(); ++s) if (Shape->OverrideMaterials[s]) Body->SetMaterial(s, Shape->OverrideMaterials[s]);
			Body->SetVisibility(!Look->Hidden[0]);
			Made[0] = Body;
		}
		// (where a part goes: the part it was on, the body standing for the look's own)
		auto On = [&](int32 k) -> USceneComponent* { return (k > 0 && k < N && Made[k]) ? Made[k] : Body; };
		for (int32 i = bBodyToo ? 0 : 1; i < N; ++i)
		{
			USceneComponent* Tpl = Look->Parts[i];
			if (!Tpl) continue;
			USceneComponent* C = NewObject<USceneComponent>(Who, Tpl->GetClass(), NAME_None, RF_Transient, Tpl);
			if (!C) continue;
			LetGo(C);
			C->ComponentTags.Add(TEXT("SunsetLook"));
			if (USkinnedMeshComponent* S = Cast<USkinnedMeshComponent>(C)) S->LeaderPoseComponent.Reset();
			if (i == 0)
			{
				// (the look's body over the player's: it takes the player's pose, it has no animation of its own)
				if (USkeletalMeshComponent* SK = Cast<USkeletalMeshComponent>(C)) SK->SetAnimInstanceClass(nullptr);
				C->SetupAttachment(Body);
				C->SetRelativeTransform(FTransform::Identity);
			}
			else
			{
				C->SetupAttachment(On(Look->Parent[i]), Look->Socket[i]);
				C->SetRelativeTransform(Look->Place[i]);
			}
			if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(C)) Prim->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			// (a face that takes no one's pose has its own animation, which does not know this body: ours)
			USkeletalMeshComponent* Face = i > 0 && Look->Leader[i] < 0 && SunsetFaces::IsFace(Cast<USkinnedMeshComponent>(C)) ? Cast<USkeletalMeshComponent>(C) : nullptr;
			if (Face) SunsetFaces::Begin(Face);
			C->RegisterComponent();
			if (Face) SunsetFaces::Follow(Face, Body, GetNameSafe(Shape->GetSkeletalMeshAsset()));
			Made[i] = C;
			Put.Add(C);
		}
		// whose pose each takes: the first in its chain of leaders (a follower's leader cannot be a follower itself)
		for (int32 i = 0; i < N; ++i)
		{
			USkinnedMeshComponent* S = Cast<USkinnedMeshComponent>(Made[i]);
			if (!S || S == Body) continue;
			int32 L = i == 0 ? 0 : Look->Leader[i];
			if (L < 0) continue;
			for (int32 Hops = 0; Hops < N && L > 0 && Look->Leader[L] >= 0 && Look->Leader[L] != L; ++Hops) L = Look->Leader[L];
			USkinnedMeshComponent* To = Cast<USkinnedMeshComponent>(L == 0 ? static_cast<USceneComponent*>(Body) : Made[L]);
			if (To && To != S) S->SetLeaderPoseComponent(To);
		}
		return Put;
	}

	// The person the game puts out takes the look's capsule, and its body stands where the look's did.
	void Fit(ACharacter* Who, const USunsetLook* Look)
	{
		if (UCapsuleComponent* Cap = Who->GetCapsuleComponent()) Cap->SetCapsuleSize(Look->Radius, Look->HalfHeight);
		if (USkeletalMeshComponent* M = Who->GetMesh()) M->SetRelativeTransform(Look->MeshPlace);
	}
}

// ------------------------------------------------------------------------------------------------------------------------ looks from the street

// A copy of how From looks: its body (its mesh), then what is attached under it, then any other of its parts that show. Null if it has no
// body, or is not to be seen (bUnseen: it is hidden on purpose, and looked at all the same).
USunsetLook* ASunsetCityDirector::CaptureLook(ACharacter* From, bool bUnseen)
{
	USkeletalMeshComponent* Shape = From ? From->GetMesh() : nullptr;
	if (!Shape || (From->IsHidden() && !bUnseen)) return nullptr;
	USunsetLook* Look = LookOf(From, Shape);
	if (const UCapsuleComponent* Cap = Look ? From->GetCapsuleComponent() : nullptr)
	{
		Look->Radius = Cap->GetUnscaledCapsuleRadius();
		Look->HalfHeight = Cap->GetUnscaledCapsuleHalfHeight();
		Look->MeshPlace = Shape->GetComponentTransform().GetRelativeTransform(Cap->GetComponentTransform());
	}
	return Look;
}

// ... of anyone at all whose body is Shape.
USunsetLook* ASunsetCityDirector::LookOf(AActor* From, USkeletalMeshComponent* Shape)
{
	if (!From || !Shape || !Shape->GetSkeletalMeshAsset()) return nullptr;
	TArray<USceneComponent*> Order;
	Order.Add(Shape);
	for (int32 i = 0; i < Order.Num() && Order.Num() < SunsetPeople::MaxParts; ++i)
	{
		for (USceneComponent* Child : Order[i]->GetAttachChildren())
		{
			if (Child && Child->GetOwner() == From && SunsetPeople::IsPart(Child) && !Order.Contains(Child)) Order.Add(Child);
		}
	}
	TArray<USceneComponent*> Others;
	From->GetComponents<USceneComponent>(Others);
	for (USceneComponent* C : Others) if (Order.Num() < SunsetPeople::MaxParts && SunsetPeople::IsPart(C) && !Order.Contains(C)) Order.Add(C);
	// (someone with nothing showing is not worth having)
	bool bShows = false;
	for (const USceneComponent* C : Order) bShows |= C->IsVisible() && C->IsA<USkinnedMeshComponent>();
	if (!bShows) return nullptr;

	USunsetLook* Look = NewObject<USunsetLook>(GetTransientPackage());          // (not under an actor: its parts belong to no one)
	const FTransform BodyAt = Shape->GetComponentTransform();
	Look->MeshPlace = Shape->GetRelativeTransform();
	for (int32 i = 0; i < Order.Num(); ++i)
	{
		USceneComponent* Src = Order[i];
		USceneComponent* Copy = NewObject<USceneComponent>(Look, Src->GetClass(), NAME_None, RF_Transient, Src);
		SunsetPeople::LetGo(Copy);
		Copy->SetupAttachment(nullptr);
		int32 Up = i == 0 ? -1 : Order.IndexOfByKey(Src->GetAttachParent());
		FTransform At = Src->GetRelativeTransform();
		FName Socket = Src->GetAttachSocketName();
		if (i > 0 && (Up < 0 || Up >= i))
		{
			// (on something that is not a part, or one that comes after it: on the body, where it is now)
			Up = 0;
			At = Src->GetComponentTransform().GetRelativeTransform(BodyAt);
			Socket = NAME_None;
		}
		if (i == 0) { At = FTransform::Identity; Socket = NAME_None; }
		int32 Lead = -1;
		if (USkinnedMeshComponent* S = Cast<USkinnedMeshComponent>(Src))
		{
			if (USkinnedMeshComponent* L = S->LeaderPoseComponent.Get())
			{
				Lead = Order.IndexOfByKey(L);
				if (Lead < 0 || Lead == i) Lead = 0;
			}
			CastChecked<USkinnedMeshComponent>(Copy)->LeaderPoseComponent.Reset();
		}
		if (i == 0) Lead = -1;
		// its own copies of the materials the game made for this person
		if (UPrimitiveComponent* P = Cast<UPrimitiveComponent>(Src))
		{
			UPrimitiveComponent* CP = CastChecked<UPrimitiveComponent>(Copy);
			for (int32 s = 0; s < P->GetNumMaterials(); ++s)
			{
				UMaterialInterface* M = P->GetMaterial(s);
				if (Cast<UMaterialInstanceDynamic>(M)) CP->SetMaterial(s, SunsetPeople::KeepMaterial(M, Look));
			}
		}
		Look->Parts.Add(Copy);
		Look->Parent.Add(Up);
		Look->Leader.Add(Lead);
		Look->Socket.Add(Socket);
		Look->Hidden.Add(!Src->IsVisible());
		Look->Place.Add(At);
	}
	Look->Key = UTF8_TO_TCHAR(SunsetLookText::KeyOf(SunsetPeople::ToText(Look)).c_str());
	std::vector<std::string> Names;
	for (const FString& N : SunsetPeople::AssetNames(Look)) Names.push_back(std::string(TCHAR_TO_UTF8(*N)));
	Look->Name = UTF8_TO_TCHAR(SunsetLookText::Describe(Names).c_str());
	Look->bFits = MoveBook.IsValid() && MoveBook->RigFor(Shape->GetSkeletalMeshAsset()).IsValid();
	return Look;
}

// One of the people made for the game with Epic's MetaHuman Creator (unreal/tools/workshop/make_people.py), in the clothes they were made with.
// Null if they are not in the project.
USunsetLook* ASunsetCityDirector::MadePerson(const FString& Name)
{
	if (const TObjectPtr<USunsetLook>* Had = MadePeople.Find(Name)) return *Had;
	MadePeople.Add(Name, nullptr);
	const FString Pack = FString::Printf(TEXT("/Game/MetaHumans/%s/BP_%s"), *Name, *Name);
	UClass* Class = FPackageName::DoesPackageExist(Pack) ? LoadClass<AActor>(nullptr, *FString::Printf(TEXT("%s.BP_%s_C"), *Pack, *Name)) : nullptr;
	if (!Class || !GetWorld())
	{
		UE_LOG(LogTemp, Log, TEXT("Sunset City: %s is not here."), *Name);
		return nullptr;
	}
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	SP.ObjectFlags |= RF_Transient;
	AActor* A = GetWorld()->SpawnActor<AActor>(Class, FTransform(PlayerLoc + FVector(0.0, 0.0, 60000.0)), SP);
	if (!A) return nullptr;
	TArray<USkeletalMeshComponent*> Meshes;
	A->GetComponents<USkeletalMeshComponent>(Meshes);
	USkeletalMeshComponent* Body = nullptr;
	for (USkeletalMeshComponent* M : Meshes) if (M->GetName() == TEXT("Body")) Body = M;
	USunsetLook* Look = LookOf(A, Body);
	A->Destroy();
	if (!Look) return nullptr;
	Look->Radius = 34.f;
	Look->HalfHeight = 92.f;
	Look->Name = Name;
	// (facing ahead, whichever way the mesh faces; its feet on the ground)
	double Turned = -90.0;
	if (const TSharedPtr<const SunsetMoves::FRig> Rig = MoveBook.IsValid() ? MoveBook->RigFor(Body->GetSkeletalMeshAsset()) : nullptr; Rig.IsValid())
		Turned = -FMath::RadiansToDegrees(FMath::Atan2(Rig->Fwd.Y, Rig->Fwd.X));
	Look->MeshPlace = FTransform(FRotator(0.0, Turned, 0.0), FVector(0.0, 0.0, -double(Look->HalfHeight)));
	MadePeople.Add(Name, Look);
	UE_LOG(LogTemp, Log, TEXT("Sunset City: %s, one of the game's own people: %d parts, turned %.0f%s"), *Name, Look->Parts.Num(), Turned, Look->bFits ? TEXT("") : TEXT(" (the moves do not fit their body)"));
	return Look;
}

// Someone out of City Sample's wardrobe, made up as Options say, there and then (its own words for them: who, what build, which outfit in which
// colours). Null if it cannot be asked.
USunsetLook* ASunsetCityDirector::FromWardrobe(const FString& Options)
{
	if (!CastClass) CastClass = LoadClass<ACharacter>(nullptr, TEXT("/Game/Crowd/Blueprints/BP_CrowdCharacter.BP_CrowdCharacter_C"));
	UFunction* Build = CastClass ? CastClass->FindFunctionByName(TEXT("BuildCharacter")) : nullptr;
	const FProperty* Asked = CastClass ? FindFProperty<FProperty>(CastClass, TEXT("CharacterOptions")) : nullptr;
	if (!Build || Build->ParmsSize != 0 || !Asked || !GetWorld()) return nullptr;
	const FTransform At(FRotator::ZeroRotator, PlayerLoc + FVector(0.0, 0.0, 60000.0));
	ACharacter* B = GetWorld()->SpawnActorDeferred<ACharacter>(CastClass, At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!B) return nullptr;
	B->SetFlags(RF_Transient);
	B->Tags.Add(TEXT("SunsetMade"));
	B->AutoPossessAI = EAutoPossessAI::Disabled;
	B->SetActorHiddenInGame(true);
	SunsetPeople::Switch(B, TEXT("bShouldBuildOnConstruct"), false);
	SunsetPeople::Switch(B, TEXT("bShouldAsyncLoad"), false);
	B->FinishSpawning(At);
	B->SetActorEnableCollision(false);
	B->SetActorTickEnabled(false);
	TArray<UActorComponent*> Parts;
	B->GetComponents(Parts);
	for (UActorComponent* P : Parts) if (P->GetClass()->GetName().Contains(TEXT("MassAgent"))) P->UnregisterComponent();
	const bool bRead = Asked->ImportText_InContainer(*(TEXT("(") + Options + TEXT(")")), B, B, PPF_None) != nullptr;
	if (!bRead) UE_LOG(LogTemp, Warning, TEXT("Sunset City: the wardrobe does not know what \"%s\" is."), *Options);
	B->ProcessEvent(Build, nullptr);
	USunsetLook* Look = CaptureLook(B, true);
	B->Destroy();
	return Look;
}

// Person's body, face and hair, in what In has on (the clothes, the shoes, a bag). City Sample's clothes are cut for the same bodies as the game's
// own people have (Epic's tall ones), so one of the same build fits.
USunsetLook* ASunsetCityDirector::Dressed(USunsetLook* Person, USunsetLook* In)
{
	if (!Person || !In || Person->Parts.Num() == 0) return Person;
	USunsetLook* Look = NewObject<USunsetLook>(GetTransientPackage());
	Look->Radius = Person->Radius;
	Look->HalfHeight = Person->HalfHeight;
	Look->MeshPlace = Person->MeshPlace;
	Look->Name = Person->Name;
	Look->bFits = Person->bFits;
	Look->Member = Person->Member;
	if (const USkeletalMeshComponent* Theirs = In->Parts.Num() > 0 ? Cast<USkeletalMeshComponent>(In->Parts[0]) : nullptr) Look->Frame = Theirs->GetSkeletalMeshAsset();
	for (UMaterialInstanceDynamic* M : Person->Made) Look->Made.Add(M);
	for (UMaterialInstanceDynamic* M : In->Made) Look->Made.Add(M);
	const auto Add = [Look](USunsetLook* From, int32 i, int32 Up, int32 Lead)
	{
		Look->Parent.Add(Up);
		Look->Leader.Add(Lead);
		Look->Socket.Add(From->Socket[i]);
		Look->Hidden.Add(From->Hidden[i]);
		Look->Place.Add(From->Place[i]);
		return Look->Parts.Add(From->Parts[i]);
	};
	TArray<int32> Now;
	Now.Init(INDEX_NONE, Person->Parts.Num());
	for (int32 i = 0; i < Person->Parts.Num(); ++i)
	{
		// (their own clothes stay behind: cloth, on the body)
		const USkinnedMeshComponent* S = Cast<USkinnedMeshComponent>(Person->Parts[i]);
		if (i > 0 && S && !SunsetFaces::IsFace(S)) continue;
		const int32 Up = Person->Parent[i], Lead = Person->Leader[i];
		if (i > 0 && (!Now.IsValidIndex(Up) || Now[Up] == INDEX_NONE)) continue;
		Now[i] = Add(Person, i, i == 0 ? -1 : Now[Up], Now.IsValidIndex(Lead) ? Now[Lead] : -1);
	}
	for (int32 i = 1; i < In->Parts.Num(); ++i)
	{
		USceneComponent* P = In->Parts[i];
		const USkinnedMeshComponent* S = Cast<USkinnedMeshComponent>(P);
		const FString Called = S && S->GetSkinnedAsset() ? S->GetSkinnedAsset()->GetName().ToLower() : FString();
		const bool bClothes = S && !SunsetFaces::IsFace(S) && !Called.EndsWith(TEXT("_base")) && !Called.Contains(TEXT("_body"));
		const bool bCarried = Cast<UStaticMeshComponent>(P) && In->Parent[i] == 0;
		if (bClothes || bCarried) Add(In, i, 0, bClothes ? 0 : -1);
	}
	Look->Key = UTF8_TO_TCHAR(SunsetLookText::KeyOf(SunsetPeople::ToText(Look)).c_str());
	return Look;
}

// Keeps a look among the people seen, unless the same person is there already (then that one). Null if there is no room for more.
USunsetLook* ASunsetCityDirector::KeepLook(USunsetLook* Look)
{
	if (!Look) return nullptr;
	for (USunsetLook* Had : Looks) if (Had && Had->Key == Look->Key) return Had;
	if (Looks.Num() >= SunsetPeople::MaxLooks) return nullptr;
	Looks.Add(Look);
	UE_LOG(LogTemp, Log, TEXT("Sunset City: a look kept (%d): %s, %d parts%s"), Looks.Num(), Look->Name.IsEmpty() ? TEXT("someone") : *Look->Name, Look->Parts.Num(),
		Look->bFits ? TEXT("") : TEXT(" (the moves do not fit their body: not for the police or the clerks)"));
	return Look;
}

// Every second or so on foot in the street: the looks of a couple of the people near you that have not been looked at lately.
void ASunsetCityDirector::UpdateLooks(float Real)
{
	// the look the player chose last time, once there is a player
	if (!bLookLoaded && bOnFoot && !bOtherPawn && Cast<ACharacter>(PlayerPawn.Get()))
	{
		bLookLoaded = true;
		LoadLook();
	}
	// the look the player wears stays on: put on again on a new body (after a car, after the hospital), the player's own parts kept hidden
	ACharacter* Me = Cast<ACharacter>(PlayerPawn.Get());
	if (PlayerLook && Me && bOnFoot && !bOtherPawn)
	{
		bool bOn = WornMesh.Get() == Me->GetMesh() && WornParts.Num() > 0;
		for (const TWeakObjectPtr<USceneComponent>& W : WornParts) bOn &= W.IsValid();
		if (!bOn) WearLook(PlayerLook);
		for (const TWeakObjectPtr<USceneComponent>& H : HiddenOwn) if (USceneComponent* P = H.Get()) if (P->IsVisible()) P->SetVisibility(false);
	}

	UpdateCast(Real);
	LookScan -= Real;
	if (LookScan > 0.f || CVarScLooks.GetValueOnGameThread() == 0 || !bOnFoot || InRoom >= 0 || Looks.Num() >= SunsetPeople::MaxLooks || !GetWorld()) return;
	LookScan = 1.2f;
	const double Now = GetWorld()->GetRealTimeSeconds();
	for (auto It = LookTried.CreateIterator(); It; ++It) if (!It.Key().IsValid() || Now - It.Value() > SunsetPeople::Again) It.RemoveCurrent();

	TArray<TPair<double, ACharacter*>> Nearby;
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		ACharacter* C = *It;
		if (!IsPerson(C) || C->Tags.Contains(TEXT("SunsetMade")) || LookTried.Contains(TWeakObjectPtr<AActor>(C))) continue;
		const double D = FVector::Dist(C->GetActorLocation(), PlayerLoc);
		if (D < SunsetPeople::Near) Nearby.Add(TPair<double, ACharacter*>(D, C));
	}
	Nearby.Sort([](const TPair<double, ACharacter*>& A, const TPair<double, ACharacter*>& B) { return A.Key < B.Key; });
	for (int32 i = 0; i < Nearby.Num() && i < 2; ++i)
	{
		ACharacter* C = Nearby[i].Value;
		LookTried.Add(TWeakObjectPtr<AActor>(C), Now);
		KeepLook(CaptureLook(C));
	}
}

// City Sample makes its people up out of a wardrobe: a build, a face, hair, clothes and their colours, drawn at random. It is asked for some
// here as the game starts, one at a time and in the background, high over the city where no one sees them; each has their look copied once they
// are dressed, and goes. So there is somebody for every room from the start, a few of them dressed for behind a bank's counter, and not only
// those you happen to have walked past.
//
// The game's own people come first (SunsetCityCast.cpp): their clothes are made up on someone here as well, one after another; then a few of City
// Sample's, for PEOPLE.
void ASunsetCityDirector::UpdateCast(float Real)
{
	if (!MoveBook.IsValid() || !GetWorld() || !IsValid(PlayerPawn)) return;
	CastTime += Real;
	if (!IsValid(CastMember))
	{
		CastFor = INDEX_NONE;
		if (CastTime < CastPause) return;
		if (UpdateMade(Real)) return;
		const int32 Want = FMath::Min(MadeLooks.Num() > 12 ? FMath::Min(8, CVarScCast.GetValueOnGameThread()) : CVarScCast.GetValueOnGameThread(), SunsetPeople::MaxLooks - 16);
		if (Want <= 0) bCastOver = true;
		if (bCastOver) return;
		int32 Smart = 0;
		for (const USunsetLook* L : Looks) if (L && L->bFits && SunsetPeople::Smart(L) >= SunsetPeople::Dressed) ++Smart;
		const bool bEnough = CastMade >= Want && (Smart >= SunsetPeople::WantDressed || CastMade >= Want + 14 || MadeLooks.Num() > 12);
		if (bEnough || CastFails > 5 || Looks.Num() >= SunsetPeople::MaxLooks - 2)
		{
			bCastOver = true;
			UE_LOG(LogTemp, Log, TEXT("Sunset City: a cast of %d people made up (%d could not be), %d of all %d smartly dressed"), CastMade, CastFails, Smart, Looks.Num());
			return;
		}
		if (!BeginCast(FString()))
		{
			++CastFails;
			CastPause = 2.f;
			if (CastClass && CastClass->FindFunctionByName(TEXT("Randomize"))) return;
			bCastOver = true;
			UE_LOG(LogTemp, Warning, TEXT("Sunset City: City Sample's own people cannot be asked for here: only those you pass in the street are known"));
		}
		return;
	}
	USunsetLook* Look = nullptr;
	const int32 Done = CastDone(Real, Look);
	if (Done == 0) return;
	if (CastFor >= 0)
	{
		if (!KeepMade(CastFor, Done > 0 ? Look : nullptr)) UE_LOG(LogTemp, Warning, TEXT("Sunset City: clothes for one of the game's own people did not come (%d)"), CastFor);
	}
	else if (KeepLook(Look)) ++CastMade;
	else ++CastFails;
	CastMember->Destroy();
	CastMember = nullptr;
	CastTime = 0.f;
	CastPause = CastFor >= 0 || CastMade < 10 ? 0.1f : 0.6f;
	CastFor = INDEX_NONE;
}

// Someone of City Sample's made up in the background, high over the city where nobody sees them: as Options say, or (empty) at random.
bool ASunsetCityDirector::BeginCast(const FString& Options)
{
	if (!CastClass) CastClass = LoadClass<ACharacter>(nullptr, TEXT("/Game/Crowd/Blueprints/BP_CrowdCharacter.BP_CrowdCharacter_C"));
	UFunction* Dress = CastClass ? CastClass->FindFunctionByName(Options.IsEmpty() ? TEXT("Randomize") : TEXT("BuildCharacter")) : nullptr;
	const FProperty* Asked = CastClass ? FindFProperty<FProperty>(CastClass, TEXT("CharacterOptions")) : nullptr;
	if (!Dress || (!Options.IsEmpty() && (!Asked || Dress->ParmsSize != 0))) return false;
	CastTime = 0.f;
	CastDressed = 0.f;
	const FTransform At(FRotator::ZeroRotator, PlayerLoc + FVector(0.0, 0.0, 60000.0));
	ACharacter* B = GetWorld()->SpawnActorDeferred<ACharacter>(CastClass, At, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!B) return false;
	B->SetFlags(RF_Transient);
	B->Tags.Add(TEXT("SunsetMade"));
	B->AutoPossessAI = EAutoPossessAI::Disabled;
	B->SetActorHiddenInGame(true);
	SunsetPeople::Switch(B, TEXT("bShouldBuildOnConstruct"), false);          // (dressed once, below)
	SunsetPeople::Switch(B, TEXT("bShouldAsyncLoad"), true);
	B->FinishSpawning(At);
	B->SetActorEnableCollision(false);
	B->SetActorTickEnabled(false);
	TArray<UActorComponent*> Parts;
	B->GetComponents(Parts);
	for (UActorComponent* P : Parts)
	{
		if (P->GetClass()->GetName().Contains(TEXT("MassAgent"))) P->UnregisterComponent();          // (not one of the crowd that walks about)
		else P->SetComponentTickEnabled(false);
	}
	CastMember = B;
	if (!Options.IsEmpty()) Asked->ImportText_InContainer(*(TEXT("(") + Options + TEXT(")")), B, B, PPF_None);
	B->ProcessEvent(Dress, nullptr);
	return true;
}

// ... dressed by now?
int32 ASunsetCityDirector::CastDone(float Real, USunsetLook*& Out)
{
	// (all six: the frame, the body, the head, a top, a bottom, shoes; or, after a while, whatever there is)
	int32 On = 0, Of = 0;
	TArray<USkeletalMeshComponent*> Worn;
	CastMember->GetComponents<USkeletalMeshComponent>(Worn);
	for (const USkeletalMeshComponent* W : Worn)
	{
		if (W != CastMember->GetMesh() && !W->GetName().StartsWith(TEXT("Additional_"))) continue;
		++Of;
		On += W->GetSkeletalMeshAsset() ? 1 : 0;
	}
	const bool bAll = Of > 0 && On == Of, bMost = On >= 4 && CastTime > 6.f;
	CastDressed = bAll || bMost ? CastDressed + Real : 0.f;
	if (CastDressed < 0.4f && CastTime < 15.f) return 0;          // (a bag comes out of hiding a moment after the rest)
	Out = bAll || bMost ? CaptureLook(CastMember, true) : nullptr;
	return Out ? 1 : -1;
}

// One of the looks the police and the clerks can wear (one Sunset City's moves fit), at random, not Avoid if there is another. Null if none.
USunsetLook* ASunsetCityDirector::PickLook(const USunsetLook* Avoid) const
{
	TArray<USunsetLook*> Can;
	for (USunsetLook* L : Looks) if (L && L->bFits && L != Avoid && L != PlayerLook) Can.Add(L);
	if (Can.Num() == 0) for (USunsetLook* L : Looks) if (L && L->bFits) Can.Add(L);
	return Can.Num() > 0 ? Can[FMath::RandRange(0, Can.Num() - 1)] : nullptr;
}

// Someone for a room: not one of those in there already (Worn), nor the one you are, and with a face no one in there has if there is one left;
// bSmart: the best dressed of them (behind a bank's counter). Null if everyone seen is in there already.
USunsetLook* ASunsetCityDirector::PickLookFor(bool bSmart, const TArray<USunsetLook*>& Worn) const
{
	USunsetLook* Best = nullptr;
	float BestScore = -1.e9f;
	TArray<FString> Faces;
	for (const USunsetLook* W : Worn) if (W) Faces.Add(SunsetPeople::FaceOf(W));
	if (PlayerLook) Faces.Add(SunsetPeople::FaceOf(PlayerLook));
	for (USunsetLook* L : Looks)
	{
		if (!L || !L->bFits || L == PlayerLook || Worn.Contains(L)) continue;
		int32 Same = 0;
		const FString Face = SunsetPeople::FaceOf(L);
		for (const FString& F : Faces) if (!F.IsEmpty() && F == Face) ++Same;
		const float Score = FMath::FRand() + (bSmart ? 1.5f * SunsetPeople::Smart(L) : 0.f) - 5.f * float(Same);
		if (Score > BestScore) { BestScore = Score; Best = L; }
	}
	return Best;
}

FString ASunsetCityDirector::LookName(const USunsetLook* Look) const
{
	if (!Look) return FString();
	if (!Look->Name.IsEmpty()) return Look->Name;
	return FString::Printf(TEXT("Person %d"), Looks.IndexOfByKey(Look) + 1);
}

// ------------------------------------------------------------------------------------------------------------------------ people the game puts out

// Someone wearing Look, feet on Feet, facing Yaw, moved by Sunset City's own animation (the moves must fit the look's body). Tag says what
// they are (SunsetOfficer, SunsetClerk). bAlways: put there even if something is in the way (behind a counter). Null if they cannot be.
ACharacter* ASunsetCityDirector::SpawnPerson(const FVector& Feet, float Yaw, USunsetLook* Look, FName Tag, bool bAlways)
{
	if (!Look || !Look->bFits || Look->Parts.Num() == 0 || !MoveBook.IsValid()) return nullptr;
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = bAlways ? ESpawnActorCollisionHandlingMethod::AlwaysSpawn : ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
	SP.ObjectFlags |= RF_Transient;
	ACharacter* B = GetWorld()->SpawnActor<ACharacter>(ACharacter::StaticClass(), Feet + FVector(0, 0, Look->HalfHeight + 2.f), FRotator(0.f, Yaw, 0.f), SP);
	if (!B) return nullptr;
	B->Tags.Add(Tag);
	B->Tags.Add(TEXT("SunsetMade"));
	if (Look->Member >= 0) B->Tags.Add(FName(*FString::Printf(TEXT("SunsetWho_%d"), Look->Member)));
	SunsetPeople::Fit(B, Look);
	USkeletalMeshComponent* M = B->GetMesh();
	SunsetPeople::PutOn(Look, B, M, false);
	M->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;   // (the hand is where shots come from, seen or not)
	M->SetAnimInstanceClass(USunsetPersonAnim::StaticClass());
	USunsetPersonAnim* A = Cast<USunsetPersonAnim>(M->GetAnimInstance());
	const TSharedPtr<const SunsetMoves::FRig> Fitted = MoveBook->RigFor(M->GetSkeletalMeshAsset());
	if (!A || !Fitted.IsValid())
	{
		B->Destroy();
		return nullptr;
	}
	A->Rig = Fitted;
	A->Moves.Idle = MoveBook->Find(TEXT("Idle_Stand"));
	A->Moves.Walk = MoveBook->Find(TEXT("Walk_Street"));
	A->Moves.Run = MoveBook->Find(TEXT("Run_Jog"));
	A->Moves.Sprint = MoveBook->Find(TEXT("Run_Sprint"));
	A->Moves.Raise = MoveBook->Find(TEXT("HandsUp_Scared"));
	if (UCharacterMovementComponent* CM = B->GetCharacterMovement())
	{
		CM->bRunPhysicsWithNoController = true;          // (no controller: the director moves them)
		CM->bOrientRotationToMovement = true;
		CM->RotationRate = FRotator(0.f, 540.f, 0.f);
	}
	B->bUseControllerRotationYaw = false;
	return B;
}

USunsetPersonAnim* ASunsetCityDirector::PersonAnim(const AActor* A) const
{
	const ACharacter* C = Cast<ACharacter>(A);
	return (C && C->GetMesh()) ? Cast<USunsetPersonAnim>(C->GetMesh()->GetAnimInstance()) : nullptr;
}

// Someone's clothes in a colour (a uniform, a shop coat), where their materials have a colour to set.
void ASunsetCityDirector::TintClothes(ACharacter* Who, const FLinearColor& Colour)
{
	if (!Who) return;
	TArray<UMeshComponent*> Parts;
	Who->GetComponents<UMeshComponent>(Parts);
	SunsetPeople::TintParts(Parts, Colour, false);
}

// The parts whose names say they are clothes (not the body, the face or the hair), or the shoes: each of their colours.
void SunsetPeople::TintParts(const TArray<UMeshComponent*>& Parts, const FLinearColor& Colour, bool bShoes)
{
	static const TCHAR* const Clothes[] = { TEXT("top"), TEXT("btm"), TEXT("bottom"), TEXT("outfit"), TEXT("jacket"), TEXT("coat"), TEXT("shirt"), TEXT("hoodie"),
		TEXT("sweater"), TEXT("jumper"), TEXT("suit"), TEXT("blazer"), TEXT("trousers"), TEXT("pants"), TEXT("jeans"), TEXT("vest"), TEXT("dress"), TEXT("uniform"),
		TEXT("buttondown"), TEXT("buttonopen"), TEXT("slacks"), TEXT("skirt"), TEXT("crewneck"), TEXT("scoopneck"), TEXT("turtleneck") };
	static const TCHAR* const Shoes[] = { TEXT("loafers"), TEXT("oxfords"), TEXT("dressflats"), TEXT("sneaker"), TEXT("boots"), TEXT("shoe") };
	static const TCHAR* const Skin[] = { TEXT("body"), TEXT("head"), TEXT("face"), TEXT("hair"), TEXT("skin"), TEXT("eye"), TEXT("teeth"), TEXT("brow"), TEXT("lash") };
	for (UMeshComponent* P : Parts)
	{
		const USkinnedMeshComponent* S = Cast<USkinnedMeshComponent>(P);
		const FString Called = (S && S->GetSkinnedAsset()) ? S->GetSkinnedAsset()->GetName().ToLower() : FString();
		if (Called.IsEmpty()) continue;
		bool bClothes = false, bSkin = false;
		if (bShoes) for (const TCHAR* W : Shoes) bClothes |= Called.Contains(W);
		else for (const TCHAR* W : Clothes) bClothes |= Called.Contains(W);
		for (const TCHAR* W : Skin) bSkin |= Called.Contains(W);
		if (!bClothes || bSkin) continue;
		for (int32 s = 0; s < P->GetNumMaterials(); ++s)
		{
			UMaterialInterface* Was = P->GetMaterial(s);
			if (!Was) continue;
			TArray<FMaterialParameterInfo> Infos;
			TArray<FGuid> Ids;
			Was->GetAllVectorParameterInfo(Infos, Ids);
			TArray<FName> Colours;
			for (const FMaterialParameterInfo& Info : Infos)
			{
				const FString N = Info.Name.ToString().ToLower();
				if ((N.Contains(TEXT("color")) || N.Contains(TEXT("colour")) || N.Contains(TEXT("tint")) || N.Contains(TEXT("albedo"))) && !N.Contains(TEXT("skin"))) Colours.Add(Info.Name);
			}
			if (Colours.Num() == 0) continue;
			// (made in the game already, as a kept look's are: from what that was made from, with its values. One made from another has no paint at all.)
			UMaterialInstanceDynamic* Old = Cast<UMaterialInstanceDynamic>(Was);
			UMaterialInstanceDynamic* Dyn = UMaterialInstanceDynamic::Create(Old ? Old->Parent.Get() : Was, P);
			if (!Dyn) continue;
			if (Old) Dyn->CopyParameterOverrides(Old);
			for (const FName& N : Colours) Dyn->SetVectorParameterValue(N, Colour);
			P->SetMaterial(s, Dyn);
		}
	}
}

// ------------------------------------------------------------------------------------------------------------------------ the player

// The player in Look: their own parts hidden, the look's following their body. False if there is no player on foot to wear it.
bool ASunsetCityDirector::WearLook(USunsetLook* Look)
{
	ACharacter* Me = Cast<ACharacter>(PlayerPawn.Get());
	USkeletalMeshComponent* M = Me ? Me->GetMesh() : nullptr;
	if (!M || !Look || Look->Parts.Num() == 0 || !bOnFoot || bOtherPawn) return false;
	StandUpNow(Me);
	TakeOffLook();
	TArray<USceneComponent*> Own;
	Me->GetComponents<USceneComponent>(Own);
	for (USceneComponent* P : Own)
	{
		if (SunsetPeople::IsPart(P) && P->IsVisible()) { P->SetVisibility(false); HiddenOwn.Add(P); }
	}
	WornTick = uint8(M->VisibilityBasedAnimTickOption);
	M->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;          // (hidden, it still moves: the look follows it)
	// (their body as long as the look's: City Sample's own mesh of that build under it, unseen, for the player's animation to run on)
	const USkeletalMeshComponent* Shape = Cast<USkeletalMeshComponent>(Look->Parts[0]);
	USkeletalMesh* Frame = Look->Frame ? Look->Frame.Get() : Shape ? Shape->GetSkeletalMeshAsset() : nullptr;
	USkeletalMesh* Mine = M->GetSkeletalMeshAsset();
	if (Frame && Mine && Frame != Mine && Frame->GetSkeleton() && Frame->GetSkeleton() == Mine->GetSkeleton())
	{
		EndBody();
		UPhysicsAsset* Limp = M->GetPhysicsAsset();
		OwnFrame = Mine;
		M->SetSkeletalMeshAsset(Frame);
		if (!M->GetPhysicsAsset() && Limp) M->SetPhysicsAsset(Limp);
	}
	else UE_LOG(LogTemp, Log, TEXT("Sunset City: the player keeps their own build (%s for %s)."), *GetNameSafe(Mine), *GetNameSafe(Frame));
	WornMesh = M;
	for (USceneComponent* P : SunsetPeople::PutOn(Look, Me, M, true)) WornParts.Add(P);
	PlayerLook = Look;
	GunModelFor = -1;          // (the gun goes back in the hand it is in)
	if (InRoom >= 0) SunsetPeople::FaceLit(Me);
	UE_LOG(LogTemp, Log, TEXT("Sunset City: the player wears %s (%d parts)."), *LookName(Look), WornParts.Num());
	return WornParts.Num() > 0;
}

// The player back to their own parts.
void ASunsetCityDirector::TakeOffLook()
{
	for (const TWeakObjectPtr<USceneComponent>& W : WornParts) if (USceneComponent* P = W.Get()) P->DestroyComponent();
	WornParts.Reset();
	for (const TWeakObjectPtr<USceneComponent>& H : HiddenOwn) if (USceneComponent* P = H.Get()) P->SetVisibility(true);
	HiddenOwn.Reset();
	if (USkeletalMeshComponent* M = WornMesh.Get())
	{
		M->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption(WornTick);
		if (OwnFrame && M->GetSkeletalMeshAsset() != OwnFrame)
		{
			EndBody();
			M->SetPhysicsAsset(nullptr);
			M->SetSkeletalMeshAsset(OwnFrame);
		}
	}
	OwnFrame = nullptr;
	WornMesh.Reset();
	GunModelFor = -1;
}

// The person in the middle of the screen, up to 40 m off (for "become the person you are looking at"). Null if no one.
ACharacter* ASunsetCityDirector::PersonAhead() const
{
	const FVector From = CamLoc, Dir = CamRot.Vector();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetPersonAhead), false, PlayerPawn.Get());
	Q.AddIgnoredActor(this);
	FHitResult H;
	if (GetWorld()->LineTraceSingleByChannel(H, From, From + Dir * 4000.f, ECC_Pawn, Q))
	{
		ACharacter* C = Cast<ACharacter>(H.GetActor());
		if (IsPerson(C)) return C;
	}
	// (or whoever is nearest the middle, a little to the side)
	ACharacter* Best = nullptr;
	double BestCos = 0.985;
	for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
	{
		ACharacter* C = *It;
		if (!IsPerson(C)) continue;
		const FVector To = C->GetActorLocation() + FVector(0, 0, 40) - From;
		const double D = To.Size();
		if (D < 50.0 || D > 4000.0) continue;
		const double Cos = FVector::DotProduct(To / D, Dir);
		if (Cos > BestCos && Clear(From, C->GetActorLocation() + FVector(0, 0, 40), PlayerPawn.Get(), C)) { BestCos = Cos; Best = C; }
	}
	return Best;
}

static FString LookFile() { return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SunsetCityLook.txt")); }

// The look the player wears, kept for next time (none: the file goes).
void ASunsetCityDirector::SaveLook()
{
	if (!Keeps()) return;
	const FString File = LookFile();
	FString Text = MadeText();          // (one of the game's own people, or none: only who)
	if (Text.IsEmpty()) Text = UTF8_TO_TCHAR(SunsetLookText::Write(SunsetPeople::ToText(PlayerLook)).c_str());
	if (!FFileHelper::SaveStringToFile(Text, *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		UE_LOG(LogTemp, Warning, TEXT("Sunset City: the look could not be kept in %s."), *File);
	}
}

// The look the player chose last time, made again from what was kept (its parts' classes, their assets, their materials) and put on.
void ASunsetCityDirector::LoadLook()
{
	FString Text;
	const bool bKept = FFileHelper::LoadFileToString(Text, *LookFile());
	if (LoadMade(Text, bKept) || !bKept) return;
	SunsetLookText::FLook Kept;
	std::string Why;
	if (!SunsetLookText::Read(std::string(TCHAR_TO_UTF8(*Text)), Kept, Why))
	{
		UE_LOG(LogTemp, Warning, TEXT("Sunset City: the look kept in %s is not one (%s): left off."), *LookFile(), UTF8_TO_TCHAR(Why.c_str()));
		return;
	}
	auto Ue = [](const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); };
	auto Place = [](const std::array<double, 9>& P)
	{
		return FTransform(FRotator(P[3], P[4], P[5]), FVector(P[0], P[1], P[2]), FVector(P[6], P[7], P[8]));
	};
	USunsetLook* Look = NewObject<USunsetLook>(GetTransientPackage());
	Look->Name = Ue(Kept.Name);
	Look->Radius = float(Kept.Radius);
	Look->HalfHeight = float(Kept.HalfHeight);
	Look->MeshPlace = Place(Kept.MeshPlace);
	Look->bLoaded = true;
	int32 Missing = 0;
	for (const SunsetLookText::FPart& Part : Kept.Parts)
	{
		UClass* Class = LoadObject<UClass>(nullptr, *Ue(Part.Class));
		if (!Class || !Class->IsChildOf(USceneComponent::StaticClass()) || Class->HasAnyClassFlags(CLASS_Abstract))
		{
			UE_LOG(LogTemp, Warning, TEXT("Sunset City: the kept look's part %s is not there now: left off."), *Ue(Part.Class));
			return;
		}
		USceneComponent* C = NewObject<USceneComponent>(Look, Class, NAME_None, RF_Transient);
		for (const auto& Set : Part.Sets)
		{
			FObjectPropertyBase* Prop = FindFProperty<FObjectPropertyBase>(Class, FName(*Ue(Set.first)));
			UClass* Want = Prop ? static_cast<UClass*>(Prop->PropertyClass) : nullptr;
			if (!Want) { ++Missing; continue; }
			UObject* V = StaticLoadObject(Want, nullptr, *Ue(Set.second));
			if (const FClassProperty* CP = CastField<FClassProperty>(Prop))
			{
				const UClass* Meta = CP->MetaClass;
				const UClass* VC = Cast<UClass>(V);
				if (!VC || !Meta || !VC->IsChildOf(Meta)) V = nullptr;
			}
			if (!V || !V->IsA(Want)) { ++Missing; continue; }
			Prop->SetObjectPropertyValue_InContainer(C, V);
		}
		if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(C))
		{
			for (size_t s = 0; s < Part.Materials.size(); ++s)
			{
				const SunsetLookText::FMaterial& Mat = Part.Materials[s];
				UMaterialInterface* M = nullptr;
				if (!Mat.Asset.empty()) M = LoadObject<UMaterialInterface>(nullptr, *Ue(Mat.Asset));
				else if (!Mat.Parent.empty())
				{
					UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, *Ue(Mat.Parent));
					UMaterialInstanceDynamic* Dyn = Parent ? UMaterialInstanceDynamic::Create(Parent, Look) : nullptr;
					if (Dyn)
					{
						for (const auto& V : Mat.Scalars) Dyn->SetScalarParameterValue(FName(*Ue(V.first)), float(V.second));
						for (const auto& V : Mat.Vectors) Dyn->SetVectorParameterValue(FName(*Ue(V.first)), FLinearColor(float(V.second[0]), float(V.second[1]), float(V.second[2]), float(V.second[3])));
						for (const auto& V : Mat.Textures) if (UTexture* T = LoadObject<UTexture>(nullptr, *Ue(V.second))) Dyn->SetTextureParameterValue(FName(*Ue(V.first)), T);
						Look->Made.Add(Dyn);
					}
					M = Dyn;
				}
				if (M) Prim->SetMaterial(int32(s), M);
				else if (!Mat.Asset.empty() || !Mat.Parent.empty()) ++Missing;
			}
		}
		if (Part.bHidden) C->SetHiddenInGame(true);
		Look->Parts.Add(C);
		Look->Parent.Add(Part.Parent);
		Look->Leader.Add(Part.Leader);
		Look->Socket.Add(Part.Socket.empty() ? FName() : FName(*Ue(Part.Socket)));
		Look->Hidden.Add(Part.bHidden);
		Look->Place.Add(Place(Part.Place));
	}
	const USkeletalMeshComponent* Shape = Cast<USkeletalMeshComponent>(Look->Parts[0]);
	if (!Shape || !Shape->GetSkeletalMeshAsset())
	{
		UE_LOG(LogTemp, Warning, TEXT("Sunset City: the kept look has no body now: left off."));
		return;
	}
	Look->Key = UTF8_TO_TCHAR(SunsetLookText::KeyOf(Kept).c_str());
	Look->bFits = MoveBook.IsValid() && MoveBook->RigFor(Shape->GetSkeletalMeshAsset()).IsValid();
	USunsetLook* Kept1 = KeepLook(Look);
	if (WearLook(Kept1 ? Kept1 : Look))
	{
		UE_LOG(LogTemp, Log, TEXT("Sunset City: the look kept from last time is on (%s)%s."), *LookName(PlayerLook),
			Missing > 0 ? *FString::Printf(TEXT(", %d of its assets not found"), Missing) : TEXT(""));
	}
}

// ------------------------------------------------------------------------------------------------------------------------ PEOPLE (P)

// (PeopleRows: which of the game's own people a line is; or one of these; or from 1000 on, one of the looks seen in the street)
namespace SunsetPeople { enum { RowAhead = -1, RowOwn = -2, RowClose = -3, RowSeen = 1000 }; }

void ASunsetCityDirector::BuildPeopleMenu()
{
	Hud.MenuTitle = TEXT("WHO DO YOU WANT TO BE?");
	PeopleRows.Reset();
	const bool bNo = !bOnFoot || bOtherPawn;
	auto Add = [this](const FString& Item, const FString& Price, bool bDim, int32 Row)
	{
		Hud.MenuItems.Add(Item);
		Hud.MenuPrices.Add(Price);
		Hud.MenuDim.Add(bDim);
		PeopleRows.Add(Row);
	};
	FindMade();
	const int32 Now = PlayerLook ? PlayerLook->Member : -1;
	int32 Many = 0;
	for (int32 i = 0; i < SunsetCast::NumMembers; ++i)
	{
		if (!MadeHere[i]) continue;
		Add(UTF8_TO_TCHAR(SunsetCast::Members[i].Called), i == Now ? FString(TEXT("you: again for other clothes")) : FString(), bNo, i);
		++Many;
	}
	Add(TEXT("The person you are looking at"), FString(), bNo, SunsetPeople::RowAhead);
	Add(TEXT("The player City Sample came with"), PlayerLook ? FString() : FString(TEXT("you")), PlayerLook == nullptr, SunsetPeople::RowOwn);
	for (int32 i = 0; i < Looks.Num(); ++i) Add(LookName(Looks[i]), Looks[i] == PlayerLook ? FString(TEXT("you")) : FString(), bNo, SunsetPeople::RowSeen + i);
	Add(TEXT("Close"), FString(), false, SunsetPeople::RowClose);
	Hud.MenuFoot = bNo ? FString(TEXT("Get out of the car first.")) : FString::Printf(TEXT("%d people, and %d more you have passed in the street."), Many, Looks.Num());
}

void ASunsetCityDirector::PeopleMenuChoose(int32 Index)
{
	const int32 Row = PeopleRows.IsValidIndex(Index) ? PeopleRows[Index] : SunsetPeople::RowClose;
	if (Row == SunsetPeople::RowClose) return;
	if (Row == SunsetPeople::RowOwn)
	{
		if (!PlayerLook) { MenuMessage = TEXT("That is you now."); return; }
		TakeOffLook();
		PlayerLook = nullptr;
		SaveLook();
		MenuMessage = TEXT("You are the player City Sample came with.");
		return;
	}
	if (!bOnFoot || bOtherPawn) { MenuMessage = TEXT("Get out of the car first."); return; }
	if (Row >= 0 && Row < SunsetPeople::RowSeen)
	{
		const bool bAgain = PlayerLook && PlayerLook->Member == Row;
		if (!WearMade(Row, bAgain ? WornWhich + 1 : 0)) { MenuMessage = TEXT("They could not be put on."); return; }
		SaveLook();
		MenuMessage = bAgain ? FString(TEXT("Other clothes.")) : TEXT("You are now: ") + LookName(PlayerLook);
		return;
	}
	USunsetLook* Look = nullptr;
	if (Row == SunsetPeople::RowAhead)
	{
		ACharacter* Them = PersonAhead();
		if (!Them) { MenuMessage = TEXT("No one there: close this, look at someone, and open it again."); return; }
		USunsetLook* Seen = CaptureLook(Them);
		if (!Seen) { MenuMessage = TEXT("Their look could not be copied."); return; }
		Look = KeepLook(Seen);
		if (!Look) Look = Seen;          // (no room to keep them in the list: worn all the same)
	}
	else if (Looks.IsValidIndex(Row - SunsetPeople::RowSeen)) Look = Looks[Row - SunsetPeople::RowSeen];
	if (!Look) return;
	if (Look == PlayerLook && WornParts.Num() > 0) { MenuMessage = TEXT("That is you now."); return; }
	if (!WearLook(Look)) { MenuMessage = TEXT("That look could not be put on."); return; }
	SaveLook();
	MenuMessage = TEXT("You are now: ") + LookName(Look);
}
