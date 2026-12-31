#include "SunsetWorkshopLibrary.h"

#include "AnimationRuntime.h"
#include "AssetCompilingManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Math/Float16Color.h"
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

FString USunsetWorkshopLibrary::TuckFeet(USkeletalMesh* Body, float Share)
{
	using namespace SunsetTuck;
	if (!Body) return TEXT("no body");
	const FReferenceSkeleton& Ref = Body->GetRefSkeleton();
	TArray<FTransform> Space;
	FAnimationRuntime::FillUpComponentSpaceTransforms(Ref, Ref.GetRefBonePose(), Space);
	FVector Ankle[2], Along[2], Side[2];
	double Ball[2] = { 0., 0. };
	for (int32 k = 0; k < 2; ++k)
	{
		const int32 Foot = Ref.FindBoneIndex(k ? TEXT("foot_r") : TEXT("foot_l")), Toes = Ref.FindBoneIndex(k ? TEXT("ball_r") : TEXT("ball_l"));
		if (!Space.IsValidIndex(Foot) || !Space.IsValidIndex(Toes)) return TEXT("not one of the bodies this knows");
		Ankle[k] = Space[Foot].GetLocation();
		Along[k] = (Space[Toes].GetLocation() - Ankle[k]).GetSafeNormal2D();
		Side[k] = FVector(-Along[k].Y, Along[k].X, 0.);
		Ball[k] = FVector::DotProduct(Space[Toes].GetLocation() - Ankle[k], Along[k]);
	}
	FString Said;
	int32 Done = 0;
	Body->Modify();
	for (int32 Lod = 0; Lod < Body->GetNumSourceModels(); ++Lod)
	{
		if (!Body->HasMeshDescription(Lod)) continue;
		Body->ModifyMeshDescription(Lod);
		FMeshDescription* Mesh = Body->GetMeshDescription(Lod);
		if (!Mesh) continue;
		FSkeletalMeshAttributes Of(*Mesh);
		TVertexAttributesRef<FVector3f> Places = Of.GetVertexPositions();
		double Ground = TNumericLimits<double>::Max();
		for (const FVertexID V : Mesh->Vertices().GetElementIDs()) Ground = FMath::Min(Ground, double(Places[V].Z));
		int32 Moved = 0;
		double Most = 0.;
		for (const FVertexID V : Mesh->Vertices().GetElementIDs())
		{
			const FVector P(Places[V]);
			const int32 k = FVector::DistSquared2D(P, Ankle[0]) < FVector::DistSquared2D(P, Ankle[1]) ? 0 : 1;
			const FVector R = P - Ankle[k];
			const double High = P.Z - Ground, Joint = Ankle[k].Z - Ground;
			if (High > Joint + 3. || FVector2D(R.X, R.Y).Size() > 28.) continue;
			double X = FVector::DotProduct(R, Along[k]), S = FVector::DotProduct(R, Side[k]), Z = High;
			// all of what lies ahead of the ankle, whatever its height; at the ankle and the heel only what the shoe covers
			const double In = FMath::Max(double(Ramp(2.5, 6.5, X)), 1. - double(Ramp(Joint - 4.5, Joint - 0.5, High))) * Share;
			if (In <= 0.) continue;
			const double Heel = Ramp(1., -4., X);
			const double S2 = S * FMath::Lerp(0.62, 0.72, Heel), Z2 = 3.2 + (Z - 3.2) * 0.52;
			const double Tip = Ball[k] - 3., X2 = X > Tip ? Tip + (X - Tip) * 0.55 : X < 0. ? X * 0.72 : X;
			X = FMath::Lerp(X, X2, In);
			S = FMath::Lerp(S, S2, In);
			Z = FMath::Lerp(Z, Z2, In);
			const FVector To = FVector(Ankle[k].X, Ankle[k].Y, Ground) + Along[k] * X + Side[k] * S + FVector(0., 0., Z);
			Most = FMath::Max(Most, FVector::Dist(To, P));
			Places[V] = FVector3f(To);
			++Moved;
		}
		Body->CommitMeshDescription(Lod);
		Said += FString::Printf(TEXT("; detail %d: %d places, up to %.1f cm"), Lod, Moved, Most);
		++Done;
	}
	if (!Done) return TEXT("its shape is not kept in a form that can be changed");
	Body->PostEditChange();
	FAssetCompilingManager::Get().FinishAllCompilation();
	Body->MarkPackageDirty();
	return FString::Printf(TEXT("the feet are in the shoes%s"), *Said);
}

namespace SunsetTuck
{
	/** Every pixel of a picture that lies in one of these triangles (in pixels), and a few round them. */
	template <typename FEach>
	void Within(const TArray<FVector2D>& Corners, int32 W, int32 H, TArray<uint8>& Mask, FEach Each)
	{
		Mask.SetNumZeroed(W * H);
		for (int32 t = 0; t + 2 < Corners.Num(); t += 3)
		{
			const FVector2D A = Corners[t], B = Corners[t + 1], C = Corners[t + 2];
			const double Whole = FVector2D::CrossProduct(B - A, C - A);
			if (FMath::Abs(Whole) < 1e-9) continue;
			const int32 X0 = FMath::Clamp(FMath::FloorToInt32(FMath::Min3(A.X, B.X, C.X)) - 2, 0, W - 1), X1 = FMath::Clamp(FMath::CeilToInt32(FMath::Max3(A.X, B.X, C.X)) + 2, 0, W - 1);
			const int32 Y0 = FMath::Clamp(FMath::FloorToInt32(FMath::Min3(A.Y, B.Y, C.Y)) - 2, 0, H - 1), Y1 = FMath::Clamp(FMath::CeilToInt32(FMath::Max3(A.Y, B.Y, C.Y)) + 2, 0, H - 1);
			const double Size = FMath::Max(0.5, FMath::Sqrt(FMath::Abs(Whole)));
			const double Slack = -1.6 / Size;
			for (int32 Y = Y0; Y <= Y1; ++Y)
				for (int32 X = X0; X <= X1; ++X)
				{
					const FVector2D P(X + 0.5, Y + 0.5);
					const double U = FVector2D::CrossProduct(C - B, P - B) / Whole, V = FVector2D::CrossProduct(A - C, P - C) / Whole, Q = 1. - U - V;
					if (U < Slack || V < Slack || Q < Slack || Mask[Y * W + X]) continue;
					Mask[Y * W + X] = 1;
					Each(X, Y);
				}
		}
	}
}

FString USunsetWorkshopLibrary::PaintSocks(USkeletalMesh* Body, UTexture2D* Colour, UTexture2D* Surface, FLinearColor Wool, float High)
{
	using namespace SunsetTuck;
	if (!Body || !Colour) return TEXT("no body, or no picture of its skin");
	int32 Lod = 0;
	while (Lod < Body->GetNumSourceModels() && !Body->HasMeshDescription(Lod)) ++Lod;
	const FMeshDescription* Mesh = Body->GetMeshDescription(Lod);
	if (!Mesh) return TEXT("its shape is not kept in a form that can be read");
	const FReferenceSkeleton& Ref = Body->GetRefSkeleton();
	TArray<FTransform> Space;
	FAnimationRuntime::FillUpComponentSpaceTransforms(Ref, Ref.GetRefBonePose(), Space);
	const int32 Foot = Ref.FindBoneIndex(TEXT("foot_l"));
	if (!Space.IsValidIndex(Foot)) return TEXT("not one of the bodies this knows");
	const double Joint = Space[Foot].GetLocation().Z, Top = Joint + High;
	FSkeletalMeshConstAttributes Of(*Mesh);
	const TVertexAttributesConstRef<FVector3f> Places = Of.GetVertexPositions();
	const TVertexInstanceAttributesConstRef<FVector2f> Uvs = Of.GetVertexInstanceUVs();
	TArray<FVector2D> Spots;
	for (const FTriangleID T : Mesh->Triangles().GetElementIDs())
	{
		const TArrayView<const FVertexInstanceID> I = Mesh->GetTriangleVertexInstances(T);
		bool bLow = true;
		for (const FVertexInstanceID Each : I) bLow &= Places[Mesh->GetVertexInstanceVertex(Each)].Z < Top;
		if (bLow) for (const FVertexInstanceID Each : I) Spots.Add(FVector2D(Uvs.Get(Each, 0)));
	}
	FString Said;
	for (UTexture2D* Tex : { Colour, Surface })
	{
		if (!Tex) continue;
		const int32 W = Tex->Source.GetSizeX(), H = Tex->Source.GetSizeY();
		const ETextureSourceFormat Format = Tex->Source.GetFormat();
		TArray<FVector2D> In;
		In.Reserve(Spots.Num());
		for (const FVector2D& Uv : Spots) In.Add(FVector2D((Uv.X - FMath::Floor(Uv.X)) * W, (Uv.Y - FMath::Floor(Uv.Y)) * H));
		const bool bColour = Tex == Colour;
		const FColor AsBytes = Tex->SRGB ? Wool.ToFColorSRGB() : Wool.ToFColor(false);
		int32 Painted = 0;
		bool bKnown = true;
		Tex->Modify();
		uint8* Data = Tex->Source.LockMip(0);
		if (!Data) { Said += TEXT("; a picture could not be opened"); continue; }
		TArray<uint8> Mask;
		Within(In, W, H, Mask, [&](int32 X, int32 Y)
		{
			// (knitted: ribs down the leg, hardly to be seen; the surface's second channel is how rough it is)
			const float Rib = 0.88f + 0.24f * ((X / 3) % 2) * 0.5f;
			if (Format == TSF_BGRA8)
			{
				uint8* P = Data + (SIZE_T(Y) * W + X) * 4;
				if (bColour) { P[0] = uint8(AsBytes.B * Rib); P[1] = uint8(AsBytes.G * Rib); P[2] = uint8(AsBytes.R * Rib); }
				else P[1] = 232;
			}
			else if (Format == TSF_RGBA16)
			{
				uint16* P = reinterpret_cast<uint16*>(Data) + (SIZE_T(Y) * W + X) * 4;
				if (bColour) { P[0] = uint16(AsBytes.R * 257 * Rib); P[1] = uint16(AsBytes.G * 257 * Rib); P[2] = uint16(AsBytes.B * 257 * Rib); }
				else P[1] = 59600;
			}
			else if (Format == TSF_RGBA16F)
			{
				FFloat16* P = reinterpret_cast<FFloat16*>(Data) + (SIZE_T(Y) * W + X) * 4;
				if (bColour) { P[0] = Wool.R * Rib; P[1] = Wool.G * Rib; P[2] = Wool.B * Rib; }
				else P[1] = 0.91f;
			}
			else { bKnown = false; return; }
			++Painted;
		});
		Tex->Source.UnlockMip(0);
		if (!bKnown) { Said += FString::Printf(TEXT("; %s is kept in a form (%d) this does not know"), *Tex->GetName(), int32(Format)); continue; }
		Tex->PostEditChange();
		Tex->MarkPackageDirty();
		Said += FString::Printf(TEXT("; %s: %d of %d"), *Tex->GetName(), Painted, W * H);
	}
	FAssetCompilingManager::Get().FinishAllCompilation();
	return FString::Printf(TEXT("socks: %d triangles%s"), Spots.Num() / 3, *Said);
}
