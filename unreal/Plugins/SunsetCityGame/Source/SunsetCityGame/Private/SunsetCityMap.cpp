#include "SunsetCityMap.h"

#include "Async/Async.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeLock.h"
#include "Modules/ModuleManager.h"
#include "TextureResource.h"
#include "ZoneGraphData.h"
#include "ZoneGraphTypes.h"

#include <atomic>

namespace SunsetCityMapFile
{
	// What City Sample's lanes are for, by the bits of their tags (Config\DefaultPlugins.ini names them).
	constexpr uint32 Vehicle = 1u << 1, Crossing = 1u << 4, Freeway = 1u << 5, OnRamp = 1u << 23, OffRamp = 1u << 24;

	constexpr float PerPixel = 60.f, Round = 19000.f;          // (cm of the city to a pixel of the picture, and how far it goes on past the last street)

	FString Folder() { return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SunsetCity"), TEXT("map")); }

	SunsetMap::FXy Flat(const FVector& P) { return { float(P.X), float(P.Y) }; }

	struct FTile { FString File; float X0 = 0.f, Y0 = 0.f, Per = 100.f; };

	// The photograph: its tiles put together into one.
	bool ReadPhoto(const TArray<FTile>& Tiles, SunsetMap::FPhoto& Out)
	{
		TArray<FImage> Got;
		TArray<const FTile*> Of;
		float X0 = 1.0e12f, Y0 = 1.0e12f, X1 = -1.0e12f, Y1 = -1.0e12f;
		for (const FTile& T : Tiles)
		{
			FImage I;
			if (!FImageUtils::LoadImage(*T.File, I)) continue;
			I.ChangeFormat(ERawImageFormat::BGRA8, EGammaSpace::sRGB);
			X0 = FMath::Min(X0, T.X0); Y0 = FMath::Min(Y0, T.Y0);
			X1 = FMath::Max(X1, T.X0 + float(I.SizeX) * T.Per); Y1 = FMath::Max(Y1, T.Y0 + float(I.SizeY) * T.Per);
			Got.Add(MoveTemp(I));
			Of.Add(&T);
		}
		if (Got.Num() == 0) return false;
		const float Per = Of[0]->Per;
		const int32 W = FMath::RoundToInt((X1 - X0) / Per), H = FMath::RoundToInt((Y1 - Y0) / Per);
		if (W < 2 || H < 2 || W > 8192 || H > 8192) return false;
		Out.W = W; Out.H = H; Out.X0 = X0; Out.Y0 = Y0; Out.Per = Per;
		Out.Rgb.assign(size_t(W) * size_t(H) * 3, 255);          // (white: nothing there)
		for (int32 i = 0; i < Got.Num(); ++i)
		{
			const TArrayView64<FColor> C = Got[i].AsBGRA8();
			const int32 Px = FMath::RoundToInt((Of[i]->X0 - X0) / Per), Py = FMath::RoundToInt((Of[i]->Y0 - Y0) / Per);
			for (int32 y = 0; y < Got[i].SizeY && Py + y < H; ++y) for (int32 x = 0; x < Got[i].SizeX && Px + x < W; ++x)
			{
				const FColor& K = C[int64(y) * Got[i].SizeX + x];
				uint8_t* To = &Out.Rgb[(size_t(Py + y) * size_t(W) + size_t(Px + x)) * 3];
				To[0] = K.R; To[1] = K.G; To[2] = K.B;
			}
		}
		return true;
	}
}

// What is painted away from the game: what it is made of, and what comes of it.
struct FSunsetMap::FWork
{
	SunsetMap::FCity City;
	TArray<SunsetCityMapFile::FTile> Tiles;
	SunsetMap::FPicture Picture;
	struct FMip { int32 W = 0, H = 0; std::vector<uint8_t> Bgra; };
	TArray<FMip> Mips;          // (the picture's smaller ones, half as wide each)
	bool bPhoto = false;
	double Took = 0.0;
	std::atomic<bool> bDone{ false };
};

void FSunsetMap::Tick(UWorld* World, float Real)
{
	if (Work.IsValid())
	{
		if (Work->bDone.load()) { ShowPicture(); Work.Reset(); }
		return;
	}
	if (bStreets || !World) return;
	Wait -= Real;
	if (Wait > 0.f) return;
	Wait = 1.f;
	++Looks;
	if (ReadStreets(World)) StartPainting();
	else if (Looks == 60) UE_LOG(LogTemp, Warning, TEXT("Sunset City map: no streets found in this city yet (its zone graph is not there)"));
}

// The streets, from the city's zone graph: the lanes cars drive on, each stretch's outline, and what leads into what.
bool FSunsetMap::ReadStreets(UWorld* World)
{
	for (TActorIterator<AZoneGraphData> It(World); It; ++It)
	{
		FScopeLock Lock(&It->GetStorageLock());
		const FZoneGraphStorage& S = It->GetStorage();
		if (S.Zones.Num() == 0 || S.Lanes.Num() == 0) continue;
		SunsetMap::FCity C;
		TArray<int32> New;
		New.Init(-1, S.Lanes.Num());
		for (const FZoneData& Z : S.Zones)
		{
			const uint32 T = Z.Tags.GetValue();
			if (!(T & SunsetCityMapFile::Vehicle) || Z.BoundaryPointsEnd - Z.BoundaryPointsBegin < 3) continue;
			SunsetMap::FZone Zone;
			Zone.Kind = T & (SunsetCityMapFile::Freeway | SunsetCityMapFile::OnRamp | SunsetCityMapFile::OffRamp) ? SunsetMap::Motorway : T & SunsetCityMapFile::Crossing ? SunsetMap::Junction : SunsetMap::Street;
			double High = 0.0;
			for (int32 i = Z.BoundaryPointsBegin; i < Z.BoundaryPointsEnd; ++i) { Zone.Edge.push_back(SunsetCityMapFile::Flat(S.BoundaryPoints[i])); High += S.BoundaryPoints[i].Z; }
			Zone.Z = float(High / double(Z.BoundaryPointsEnd - Z.BoundaryPointsBegin));
			Zone.Lane = int(C.Lanes.size());
			for (int32 i = Z.LanesBegin; i < Z.LanesEnd; ++i)
			{
				const FZoneLaneData& L = S.Lanes[i];
				if (L.PointsEnd - L.PointsBegin < 2) continue;
				New[i] = int32(C.Lanes.size());
				SunsetMap::FLane Lane;
				Lane.Zone = int(C.Zones.size());
				Lane.From = SunsetCityMapFile::Flat(S.LanePoints[L.PointsBegin]);
				Lane.To = SunsetCityMapFile::Flat(S.LanePoints[L.PointsEnd - 1]);
				for (int32 k = L.LinksBegin; k < L.LinksEnd; ++k) if (S.LaneLinks[k].Type == EZoneLaneLinkType::Outgoing) Lane.Next.push_back(S.LaneLinks[k].DestLaneIndex);
				C.Lanes.push_back(Lane);
			}
			Zone.Lanes = int(C.Lanes.size()) - Zone.Lane;
			C.Zones.push_back(Zone);
		}
		if (C.Zones.empty()) continue;
		for (SunsetMap::FLane& L : C.Lanes)
		{
			std::vector<int> Next;
			for (const int Was : L.Next) if (New.IsValidIndex(Was) && New[Was] >= 0) Next.push_back(New[Was]);
			L.Next = Next;
		}
		SunsetMap::Link(C);
		if (!C.bAny) continue;
		City = C;
		bStreets = true;
		UE_LOG(LogTemp, Log, TEXT("Sunset City map: %d streets and junctions, %d lanes, from (%.0f, %.0f) to (%.0f, %.0f)"), int32(City.Zones.size()), int32(City.Lanes.size()), City.Min.X, City.Min.Y, City.Max.X, City.Max.Y);
		return true;
	}
	return false;
}

void FSunsetMap::StartPainting()
{
	Work = MakeShared<FWork, ESPMode::ThreadSafe>();
	Work->City = City;
	TArray<FString> Lines;
	FFileHelper::LoadFileToStringArray(Lines, *FPaths::Combine(SunsetCityMapFile::Folder(), TEXT("map.txt")));
	for (const FString& Line : Lines)
	{
		TArray<FString> P;
		Line.ParseIntoArray(P, TEXT("|"), true);
		if (P.Num() != 5 || P[0] != TEXT("tile")) continue;
		SunsetCityMapFile::FTile T;
		T.File = FPaths::Combine(SunsetCityMapFile::Folder(), P[1]);
		T.X0 = FCString::Atof(*P[2]); T.Y0 = FCString::Atof(*P[3]); T.Per = FCString::Atof(*P[4]);
		if (T.Per > 1.f && IFileManager::Get().FileExists(*T.File)) Work->Tiles.Add(T);
	}
	FModuleManager::Get().LoadModule(TEXT("ImageWrapper"));          // (for the photograph's files: a module can only be loaded from here)
	TSharedPtr<FWork, ESPMode::ThreadSafe> Mine = Work;
	Async(EAsyncExecution::ThreadPool, [Mine]()
	{
		const double Start = FPlatformTime::Seconds();
		SunsetMap::FPhoto Photo;
		Mine->bPhoto = SunsetCityMapFile::ReadPhoto(Mine->Tiles, Photo);
		SunsetMap::Paint(Mine->City, Photo, SunsetCityMapFile::PerPixel, SunsetCityMapFile::Round, Mine->Picture);
		const std::vector<uint8_t>* Of = &Mine->Picture.Bgra;
		int32 W = Mine->Picture.W, H = Mine->Picture.H;
		Mine->Mips.Reserve(8);          // (so that none moves while the next is made from it)
		while (Mine->Mips.Num() < 6 && FMath::Min(W, H) > 64)
		{
			FWork::FMip& M = Mine->Mips.AddDefaulted_GetRef();
			SunsetMap::Halve(*Of, W, H, M.Bgra, M.W, M.H);
			Of = &M.Bgra;
			W = M.W; H = M.H;
		}
		Mine->Took = FPlatformTime::Seconds() - Start;
		Mine->bDone.store(true);
	});
}

// The picture painted: over to the graphics card.
void FSunsetMap::ShowPicture()
{
	const SunsetMap::FPicture& P = Work->Picture;
	if (P.W < 2 || P.H < 2 || P.Bgra.size() != size_t(P.W) * size_t(P.H) * 4) return;
	UTexture2D* T = UTexture2D::CreateTransient(P.W, P.H, PF_B8G8R8A8, NAME_None, TConstArrayView64<uint8>(P.Bgra.data(), int64(P.Bgra.size())));
	if (!T) return;
	for (const FWork::FMip& M : Work->Mips)
	{
		FTexture2DMipMap* Mip = new FTexture2DMipMap(M.W, M.H, 1);
		T->GetPlatformData()->Mips.Add(Mip);
		Mip->BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(Mip->BulkData.Realloc(int64(M.Bgra.size())), M.Bgra.data(), M.Bgra.size());
		Mip->BulkData.Unlock();
	}
	T->SRGB = true;
	T->Filter = TF_Trilinear;
	T->AddressX = TA_Clamp;
	T->AddressY = TA_Clamp;
	T->NeverStream = true;
	T->UpdateResource();
	Texture.Reset(T);
	Picture = SunsetMap::FPicture();
	Picture.W = P.W; Picture.H = P.H; Picture.X0 = P.X0; Picture.Y0 = P.Y0; Picture.Per = P.Per;
	Brush.SetResourceObject(T);
	Brush.ImageSize = FVector2f(float(P.W), float(P.H));
	Brush.DrawAs = ESlateBrushDrawType::Image;
	bPicture = true;
	UE_LOG(LogTemp, Log, TEXT("Sunset City map: painted in %.1f s, %d by %d, %s"), Work->Took, P.W, P.H, Work->bPhoto ? TEXT("over the photograph of the city from above") : TEXT("without a photograph of the city from above"));
}
