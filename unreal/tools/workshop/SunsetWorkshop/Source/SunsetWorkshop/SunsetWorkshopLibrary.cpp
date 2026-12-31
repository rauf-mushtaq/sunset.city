#include "SunsetWorkshopLibrary.h"

#include "AnimationRuntime.h"
#include "AssetCompilingManager.h"
#include "Engine/SkeletalMesh.h"
#include "MeshDescription.h"
#include "MetaHumanBodyType.h"
#include "MetaHumanCharacter.h"
#include "MetaHumanCharacterBodyIdentity.h"
#include "MetaHumanCharacterEditorSubsystem.h"
#include "Modules/ModuleManager.h"
#include "ReferenceSkeleton.h"
#include "SkeletalMeshAttributes.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, SunsetWorkshop)

bool USunsetWorkshopLibrary::SetFixedBody(UMetaHumanCharacter* Character, const FString& Body)
{
	UMetaHumanCharacterEditorSubsystem* Sub = UMetaHumanCharacterEditorSubsystem::Get();
	if (!Character || !Sub || !Sub->IsObjectAddedForEditing(Character)) return false;
	const int64 Value = StaticEnum<EMetaHumanBodyType>()->GetValueByNameString(Body);
	if (Value == INDEX_NONE) { UE_LOG(LogTemp, Error, TEXT("Workshop: there is no body called %s"), *Body); return false; }
	using EMode = UMetaHumanCharacterEditorSubsystem::EBodyMeshUpdateMode;
	// (as Epic's own importer of older MetaHumans does it)
	Sub->SetMetaHumanBodyType(Character, static_cast<EMetaHumanBodyType>(Value), EMode::Full);
	Sub->CommitBodyState(Character, Sub->GetBodyState(Character), EMode::Full);
	return Sub->GetBodyState(Character)->GetMetaHumanBodyType() == static_cast<EMetaHumanBodyType>(Value);
}

FString USunsetWorkshopLibrary::StateOf(UMetaHumanCharacter* Character)
{
	UMetaHumanCharacterEditorSubsystem* Sub = UMetaHumanCharacterEditorSubsystem::Get();
	if (!Character || !Sub) return TEXT("nobody");
	const bool bOpen = Sub->IsObjectAddedForEditing(Character);
	const TCHAR* Rig = TEXT("?");
	FString Body = TEXT("?");
	if (bOpen)
	{
		switch (Sub->GetRiggingState(Character))
		{
			case EMetaHumanCharacterRigState::Unrigged: Rig = TEXT("none"); break;
			case EMetaHumanCharacterRigState::RigPending: Rig = TEXT("asked for"); break;
			default: Rig = TEXT("rigged"); break;
		}
		Body = StaticEnum<EMetaHumanBodyType>()->GetNameStringByValue(static_cast<int64>(Sub->GetBodyState(Character)->GetMetaHumanBodyType()));
	}
	return FString::Printf(TEXT("%s: open %d, rig %s, face DNA %d, body DNA %d, blend shapes %d, fine textures %d, body %s"), *Character->GetName(), bOpen ? 1 : 0, Rig,
		Character->HasFaceDNA() ? 1 : 0, Character->HasBodyDNA() ? 1 : 0, Character->HasFaceDNABlendshapes() ? 1 : 0, Character->HasHighResolutionTextures() ? 1 : 0, *Body);
}

namespace SunsetTuck
{
	/** One bone's length of the body, and how far its skin goes in at its two ends (cm). */
	struct FLimb { FVector A, B; float InA, InB; int32 Kind; };
	enum { Trunk, UpperArm, Forearm, Thigh, Calf, Bare };

	float Ramp(double From, double To, double At)
	{
		const double T = FMath::Clamp((At - From) / (To - From), 0., 1.);
		return float(T * T * (3. - 2. * T));
	}
}

FString USunsetWorkshopLibrary::TuckBody(USkeletalMesh* Body, float Share)
{
	using namespace SunsetTuck;
	if (!Body) return TEXT("no body");
	const FReferenceSkeleton& Ref = Body->GetRefSkeleton();
	TArray<FTransform> Space;
	FAnimationRuntime::FillUpComponentSpaceTransforms(Ref, Ref.GetRefBonePose(), Space);
	bool bAll = true;
	const auto At = [&](const FString& Name) -> FVector
	{
		const int32 i = Ref.FindBoneIndex(FName(*Name));
		if (!Space.IsValidIndex(i)) { bAll = false; return FVector::ZeroVector; }
		return Space[i].GetLocation();
	};
	const FVector Neck = At(TEXT("neck_01")), Pelvis = At(TEXT("pelvis")), Chest = At(TEXT("spine_05"));
	TArray<FLimb> Limbs;
	Limbs.Add({ Pelvis - FVector(0., 0., 6.), Chest, 1.1f, 1.1f, Trunk });
	Limbs.Add({ Chest, Neck, 1.1f, 1.1f, Trunk });
	Limbs.Add({ Neck, At(TEXT("head")), 0.f, 0.f, Bare });
	FVector Wrist[2], Ankle[2];
	for (int32 s = 0; s < 2; ++s)
	{
		const FString Side = s ? TEXT("_r") : TEXT("_l");
		const FVector Shoulder = At(TEXT("upperarm") + Side), Elbow = At(TEXT("lowerarm") + Side), Hip = At(TEXT("thigh") + Side), Knee = At(TEXT("calf") + Side);
		Wrist[s] = At(TEXT("hand") + Side);
		Ankle[s] = At(TEXT("foot") + Side);
		Limbs.Add({ Chest, Shoulder, 1.f, 0.9f, Trunk });
		Limbs.Add({ Shoulder, Elbow, 0.9f, 0.7f, UpperArm });
		Limbs.Add({ Elbow, Wrist[s], 0.7f, 0.6f, Forearm });
		Limbs.Add({ Wrist[s], At(TEXT("middle_01") + Side), 0.f, 0.f, Bare });
		Limbs.Add({ At(TEXT("middle_01") + Side), At(TEXT("middle_03") + Side), 0.f, 0.f, Bare });
		Limbs.Add({ Hip, Knee, 1.6f, 0.7f, Thigh });
		Limbs.Add({ Knee, Ankle[s], 0.6f, 0.5f, Calf });
		Limbs.Add({ Ankle[s], At(TEXT("ball") + Side), 0.f, 0.f, Bare });
	}
	if (!bAll) return TEXT("not one of the bodies this knows");

	// how far one place of the skin goes in
	const auto InAt = [&](const FVector& P, FVector& Axis) -> float
	{
		double Best = TNumericLimits<double>::Max();
		const FLimb* On = nullptr;
		for (const FLimb& L : Limbs)
		{
			const FVector C = FMath::ClosestPointOnSegment(P, L.A, L.B);
			const double D = FVector::Dist(P, C);
			if (D < Best) { Best = D; On = &L; Axis = C; }
		}
		if (!On || On->Kind == Bare) return 0.f;
		const double T = FVector::Dist(Axis, On->A) / FMath::Max(1., FVector::Dist(On->B, On->A));
		float In = FMath::Lerp(On->InA, On->InB, On->Kind == Thigh ? Ramp(0.7, 1., T) : float(T));
		for (int32 s = 0; s < 2; ++s)
		{
			if (On->Kind == Forearm) In *= Ramp(5., 10., FVector::Dist(P, Wrist[s]));                             // a cuff's length of bare wrist
			if (On->Kind == Calf) In *= Ramp(10., 17., FVector::Dist(P, Ankle[s]));                               // the ankle under a trouser leg
		}
		// what an open collar shows: the top of the chest and the shoulders beside the neck
		const double Aside = FMath::Abs(P.X - Neck.X) < FMath::Abs(P.Y - Neck.Y) ? FMath::Abs(P.Y - Neck.Y) : FMath::Abs(P.X - Neck.X);
		const float Shown = Ramp(-19., -12., P.Z - Neck.Z) * (1.f - Ramp(11., 16., Aside));
		return In * (1.f - Shown);
	};

	FString Said;
	int32 Done = 0;
	Body->Modify();
	for (int32 Lod = 0; Lod < Body->GetNumSourceModels(); ++Lod)
	{
		if (!Body->HasMeshDescription(Lod)) continue;                                                             // (made from a finer one, at the build)
		Body->ModifyMeshDescription(Lod);
		FMeshDescription* Mesh = Body->GetMeshDescription(Lod);
		if (!Mesh) continue;
		FSkeletalMeshAttributes Of(*Mesh);
		TVertexAttributesRef<FVector3f> Places = Of.GetVertexPositions();
		const int32 Num = Mesh->Vertices().GetArraySize();
		TArray<FVector> Normal, Axis;
		TArray<float> In;
		TArray<bool> bEdge;
		Normal.SetNumZeroed(Num);
		Axis.SetNumZeroed(Num);
		In.SetNumZeroed(Num);
		bEdge.SetNumZeroed(Num);
		for (const FTriangleID T : Mesh->Triangles().GetElementIDs())
		{
			const TArrayView<const FVertexID> V = Mesh->GetTriangleVertices(T);
			const FVector A(Places[V[0]]), B(Places[V[1]]), C(Places[V[2]]);
			const FVector N = FVector::CrossProduct(B - A, C - A);
			for (const FVertexID Each : V) Normal[Each.GetValue()] += N;
		}
		double Outward = 0.;
		for (const FVertexID V : Mesh->Vertices().GetElementIDs())
		{
			const int32 i = V.GetValue();
			const FVector P(Places[V]);
			In[i] = InAt(P, Axis[i]);
			Outward += FVector::DotProduct(Normal[i].GetSafeNormal(), (P - Axis[i]).GetSafeNormal());
		}
		const double Way = Outward < 0. ? -1. : 1.;
		// where the skin ends (the neck, against the face's own mesh) nothing moves; between, it goes over smoothly
		for (const FEdgeID E : Mesh->Edges().GetElementIDs())
			if (Mesh->GetNumEdgeConnectedTriangles(E) < 2)
				for (int32 k = 0; k < 2; ++k) bEdge[Mesh->GetEdgeVertex(E, k).GetValue()] = true;
		TArray<float> Sum;
		TArray<int32> Count;
		for (int32 Round = 0; Round < 12; ++Round)
		{
			Sum.Init(0.f, Num);
			Count.Init(0, Num);
			for (const FEdgeID E : Mesh->Edges().GetElementIDs())
			{
				const int32 a = Mesh->GetEdgeVertex(E, 0).GetValue(), b = Mesh->GetEdgeVertex(E, 1).GetValue();
				Sum[a] += In[b]; ++Count[a];
				Sum[b] += In[a]; ++Count[b];
			}
			for (int32 i = 0; i < Num; ++i)
				if (bEdge[i]) In[i] = 0.f;
				else if (Count[i]) In[i] = 0.5f * In[i] + 0.5f * Sum[i] / float(Count[i]);
		}
		float Most = 0.f;
		int32 Moved = 0;
		for (const FVertexID V : Mesh->Vertices().GetElementIDs())
		{
			const int32 i = V.GetValue();
			const FVector P(Places[V]);
			const float By = In[i] * Share;
			if (By < 0.02f) continue;
			FVector N = Normal[i].GetSafeNormal() * Way;
			if (N.IsNearlyZero()) N = (P - Axis[i]).GetSafeNormal();
			Places[V] = FVector3f(P - N * By);
			Most = FMath::Max(Most, By);
			++Moved;
		}
		Body->CommitMeshDescription(Lod);
		Said += FString::Printf(TEXT("; detail %d: %d of %d places, up to %.2f cm"), Lod, Moved, Mesh->Vertices().Num(), Most);
		++Done;
	}
	if (!Done) return TEXT("its shape is not kept in a form that can be changed");
	Body->PostEditChange();
	FAssetCompilingManager::Get().FinishAllCompilation();
	Body->MarkPackageDirty();
	return FString::Printf(TEXT("tucked in%s"), *Said);
}
