// The game doing what a list says, on its own, and photographing itself: how whoever works on Sunset City sees the real game without sitting at it
// (unreal/tools/dev.ps1 run -Tour <file>). Never on while playing: only with -SunsetTour=<file> or -SunsetLive=<file> on the command line; the
// pictures go in -SunsetShots=<folder>. One thing a line:
//
//   wait 2                          seconds
//   ready 120                       until nothing is left to get ready for the graphics card (shaders, textures, meshes), at most this long
//   exec r.ScreenPercentage 100     a console command
//   go x y z yaw                    the player there; goto <part of an actor's or a mesh's name>: by the nearest one
//   turn yaw pitch                  which way they look
//   cam x y z pitch yaw fov         a camera there; camp: from the player (ahead, right, up); camr: in the room; camt: in the town; play: back to theirs
//   look x y z tx ty tz fov         a camera there, looking at that; lookr: in the room
//   face n far side up fov          a camera in front of someone's face (0 the one behind the counter, 1, 2... the others in the room, me: the player),
//                                   that far off, to its left and up; faces far: a picture of each of them, on one page too
//   shot name [ui]                  a picture (ui: with what is on the screen)
//   sheet name cols wide / sheetend the pictures between them on one page too
//   room name / out                 into a room (shop, bank, ...), and out again (room name stay: not if in it already); rooms: every room,
//                                   photographed from its corners; gor x y yaw: the player there, in the room's own numbers
//   town 0 / town city              to a town, and back
//   door n / door bank n            up to the nth nearest door (of one kind of room); door n out: there, with your back to it
//   enter bank                      in off the street, through a door of its own
//   key E 0.2                       a key held this long; stick LeftX 1 2: a stick
//   wanted 3, weapon 2, money 500, health 40, do Punch_Jab (a move), hud 0, menu 1 (the shop), wear n (the n-th of Ace's clothes)
//   aims 1                          the player aims where they look, wherever the tour's camera is
//   boom 900 0 0 650 1              an explosion there, from the player (ahead, right, up), this far reaching: 0 a grenade's, 1 a rocket's, 2 a car's
//   fx 0 300 0 0 0 0 1              one of the effects (SunsetCityBlast.h) there, its pitch and yaw from the way the player faces, its size
//   car 1                           the nearest car blown up (0.2: set alight; nothing: which cars there are); camcar 500 500 120 60: a camera by it
//   officer 300 0 180               a police officer there (ahead, right), turned this far from the way the player faces
//   put /Game/a/BP_a 300 0 0        something from a blueprint there (ahead, right), turned this far from facing the player; put: all of them away
//   person Ace_M 300 0 0 [options]  one of the game's own people there, moved by the game, in their own clothes or in City Sample's (its options, in
//                                   one word: Skeleton=A,OutfitIndex=3); a person of City Sample's: person - 300 0 0 options; face it: the last one
//   hit punch left 1 [crowd]        the last one put there (crowd, or nobody put: the nearest person) is hit: shot, head, leg, shotgun, punch, kick,
//                                   stab, blast, car (the number: its metres a second), drop; from the front, back, left or right; how hard.
//                                   hurtme punch left 1: the player is. camwho 300 0 40 60 [me]: a camera by whoever was hit (ahead, right, up, fov), or by the player
//   mind fights [armed]             ... and what they are up to from then on (calm, fights, runs, cowers)
//   swing 0 / swing 1 / jump        the player punches, kicks, jumps, as their own keys would
//   strip name 8 0.15 [300 0 40 60] so many pictures this far apart in the game's time, slowed down, on one page (from beside whoever was hit, or with "me" at the end the player)
//   pose Idle_Stand 0 1 [me]        the last one put there does one of the moves, from this moment of it on, this fast, and stays in it; eyes: they
//                                   look into the camera (eyes off: at nobody)
//   lamp 150 -120 80 6000 3000 60   a soft lamp on whoever was put there last (or the player), as seen from the camera: away, right, up; its candela,
//                                   its kelvin, its size; lamp: all of them away, the backdrop too
//   backdrop 250 60                 something plain behind them, so far off, so many nits bright
//   cutout ace 96 24 7 0.35 20      ... and so many pictures of them, a 24th of a second apart, each in front of black and of grey, the world
//                                   standing still for both; the picture's exposure, how bright the grey is, how many frames each settles (SunsetCityStudio.h)
//   fps name 5                      how fast it runs over the next seconds, in the log
//   show /Game/a/Mesh.Mesh 0 0 1    a mesh on its own, up over the city, front on (its turn, how high from, how near); show: away again
//   find text / near metres / where what is in the world, in the log
//   list text                       the actors with this in their class or name, and their parts
//   props who filter                what a thing (Actor, Actor.Part, or an object's path) is set to, the settings with the filter in their names
//   set who setting = value         sets one, as text: set SkyLight.SkyLightComponent0 Intensity = 2 ; call who function words: calls one of its own
//   doors, meshes text n            the doors found; the meshes the instances near the camera are made of, with where the nearest n are
//   log text, stay (do not quit at the end), quit
#include "SunsetCityTour.h"
#include "SunsetCityDirector.h"
#include "SunsetCityAreaData.h"
#include "SunsetCityBlast.h"
#include "SunsetCityBodyAnim.h"
#include "SunsetCityFace.h"
#include "SunsetCityHurt.h"
#include "SunsetCityHurtLogic.h"
#include "SunsetCityPeople.h"
#include "SunsetCityRooms.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderTimer.h"
#include "RHI.h"
#include "UnrealClient.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogSunsetTour, Log, All);

namespace SunsetTour
{
	static float Num(const TArray<FString>& A, int32 i, float Else = 0.f) { return A.IsValidIndex(i) && !A[i].IsEmpty() ? FCString::Atof(*A[i]) : Else; }

	// An object of the running game by its name: "Actor", "Actor.Part" (a bit of either name is enough, the shortest match first), or a whole path.
	static UObject* Named(UWorld* World, const FString& Who)
	{
		if (Who.StartsWith(TEXT("/"))) return StaticFindObject(UObject::StaticClass(), nullptr, *Who);
		FString Of = Who, Part;
		Who.Split(TEXT("."), &Of, &Part);
		AActor* Best = nullptr;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			AActor* A = *It;
			if (!A->GetName().Contains(Of) && !A->GetClass()->GetName().Contains(Of)) continue;
			if (A->GetName().Equals(Of, ESearchCase::IgnoreCase)) { Best = A; break; }
			if (!Best || A->GetName().Len() < Best->GetName().Len()) Best = A;
		}
		if (!Best || Part.IsEmpty()) return Best;
		UActorComponent* Got = nullptr;
		for (UActorComponent* C : Best->GetComponents())
		{
			if (!C || (!C->GetName().Contains(Part) && !C->GetClass()->GetName().Contains(Part))) continue;
			if (!Got || C->GetName().Len() < Got->GetName().Len()) Got = C;
		}
		return Got;
	}

	static void Props(UObject* O, const FString& Filter)
	{
		int32 n = 0;
		for (TFieldIterator<FProperty> It(O->GetClass()); It; ++It)
		{
			if (!Filter.IsEmpty() && !It->GetName().Contains(Filter)) continue;
			FString V;
			It->ExportText_InContainer(0, V, O, O, O, PPF_None);
			UE_LOG(LogSunsetTour, Display, TEXT("  %s.%s = %s"), *O->GetClass()->GetName(), *It->GetName(), *V.Left(400));
			if (++n >= 160) break;
		}
	}

	static void Read(FSunsetTour& T, const FString& Text)
	{
		TArray<FString> All;
		Text.ParseIntoArrayLines(All);
		for (FString& L : All)
		{
			L.TrimStartAndEndInline();
			if (!L.IsEmpty() && !L.StartsWith(TEXT("#"))) T.Lines.Add(L);
		}
	}

	static void Send(APlayerController* PC, const FKey& Key, EInputEvent Event, float Push)
	{
		const UGameViewportClient* VC = PC->GetWorld() ? PC->GetWorld()->GetGameViewport() : nullptr;
		PC->InputKey(FInputKeyEventArgs(VC ? VC->Viewport : nullptr, IPlatformInputDeviceMapper::Get().GetDefaultInputDevice(), Key, Event, Push, false, FPlatformTime::Cycles64()));
	}

	static void Smaller(const TArray<FColor>& From, int32 W, int32 H, int32 ToW, TArray<FColor>& Out, FIntPoint& Size)
	{
		// (each pixel the average of the ones it stands for)
		const int32 TW = FMath::Clamp(ToW, 16, W), TH = FMath::Max(1, H * TW / W);
		Size = FIntPoint(TW, TH);
		Out.SetNumUninitialized(TW * TH);
		for (int32 y = 0; y < TH; ++y)
		{
			const int32 Y0 = y * H / TH, Y1 = FMath::Max(Y0 + 1, (y + 1) * H / TH);
			for (int32 x = 0; x < TW; ++x)
			{
				const int32 X0 = x * W / TW, X1 = FMath::Max(X0 + 1, (x + 1) * W / TW);
				int32 R = 0, G = 0, B = 0, N = 0;
				for (int32 v = Y0; v < Y1; ++v) for (int32 u = X0; u < X1; ++u) { const FColor& C = From[v * W + u]; R += C.R; G += C.G; B += C.B; ++N; }
				Out[y * TW + x] = FColor(uint8(R / N), uint8(G / N), uint8(B / N), 255);
			}
		}
	}

	static void SaveSheet(FSunsetTour& T)
	{
		if (T.Sheet.IsEmpty() || T.Cells.Num() == 0) { T.Sheet.Empty(); return; }
		const int32 Gap = 6, Cols = FMath::Clamp(T.SheetCols, 1, T.Cells.Num()), Rows = (T.Cells.Num() + Cols - 1) / Cols;
		int32 CW = 0, CH = 0;
		for (const FIntPoint& S : T.CellSize) { CW = FMath::Max(CW, S.X); CH = FMath::Max(CH, S.Y); }
		const int32 W = Cols * CW + (Cols - 1) * Gap, H = Rows * CH + (Rows - 1) * Gap;
		TArray<FColor> Page;
		Page.Init(FColor(20, 20, 20, 255), W * H);
		for (int32 i = 0; i < T.Cells.Num(); ++i)
		{
			const int32 X = (i % Cols) * (CW + Gap), Y = (i / Cols) * (CH + Gap);
			for (int32 y = 0; y < T.CellSize[i].Y; ++y) FMemory::Memcpy(&Page[(Y + y) * W + X], &T.Cells[i][y * T.CellSize[i].X], T.CellSize[i].X * sizeof(FColor));
		}
		const FString File = FPaths::Combine(T.Folder, T.Sheet + TEXT(".jpg"));
		FImageUtils::SaveImageByExtension(*File, FImageView(Page.GetData(), W, H), 88);
		UE_LOG(LogSunsetTour, Display, TEXT("page %s (%d pictures)"), *File, T.Cells.Num());
		T.Sheet.Empty();
		T.Cells.Reset();
		T.CellSize.Reset();
	}

	static FString NameOfPart(const UActorComponent* C)
	{
		if (const UStaticMeshComponent* S = Cast<UStaticMeshComponent>(C)) return S->GetStaticMesh() ? S->GetStaticMesh()->GetName() : FString();
		if (const USkeletalMeshComponent* K = Cast<USkeletalMeshComponent>(C)) return K->GetSkeletalMeshAsset() ? K->GetSkeletalMeshAsset()->GetName() : FString();
		return FString();
	}
}

void ASunsetCityDirector::StartTour()
{
	FString File, Live;
	FParse::Value(FCommandLine::Get(), TEXT("SunsetTour="), File);
	FParse::Value(FCommandLine::Get(), TEXT("SunsetLive="), Live);
	if (File.IsEmpty() && Live.IsEmpty()) return;
	Tour = MakeShared<FSunsetTour>();
	Tour->LiveFile = Live;
	if (!FParse::Value(FCommandLine::Get(), TEXT("SunsetShots="), Tour->Folder)) Tour->Folder = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SunsetCityShots"));
	IFileManager::Get().MakeDirectory(*Tour->Folder, true);
	FString Text;
	if (!File.IsEmpty() && !FFileHelper::LoadFileToString(Text, *File)) UE_LOG(LogSunsetTour, Error, TEXT("could not read %s"), *File);
	SunsetTour::Read(*Tour, Text);
	if (!Live.IsEmpty()) Tour->LiveStamp = IFileManager::Get().GetTimeStamp(*Live);          // (what is in it already is not for now)
	if (UGameViewportClient* VC = GetWorld()->GetGameViewport())
	{
		TWeakPtr<FSunsetTour> Weak = Tour;
		VC->OnScreenshotCaptured().AddLambda([Weak](int32 W, int32 H, const TArray<FColor>& Pixels)
		{
			const TSharedPtr<FSunsetTour> T = Weak.Pin();
			if (!T.IsValid() || !T->bShot || Pixels.Num() < W * H) return;
			T->bShot = false;
			const FString Path = FPaths::Combine(T->Folder, T->ShotName + TEXT(".jpg"));
			TArray<FColor> Solid = Pixels;
			for (FColor& C : Solid) C.A = 255;
			FImageUtils::SaveImageByExtension(*Path, FImageView(Solid.GetData(), W, H), T->Studio.IsBusy() ? 97 : 90);
			if (!T->Sheet.IsEmpty()) SunsetTour::Smaller(Solid, W, H, T->SheetWide, T->Cells.AddDefaulted_GetRef(), T->CellSize.AddDefaulted_GetRef());
			UE_LOG(LogSunsetTour, Display, TEXT("shot %s %dx%d"), *Path, W, H);
		});
	}
	UE_LOG(LogSunsetTour, Display, TEXT("tour of %d lines, pictures in %s"), Tour->Lines.Num(), *Tour->Folder);
}

void ASunsetCityDirector::TourCamera(APlayerController* PC, const FVector& At, const FRotator& Way, float Fov)
{
	ACameraActor* Cam = Tour->Camera.Get();
	if (!Cam)
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Cam = GetWorld()->SpawnActor<ACameraActor>(At, Way, P);
		if (!Cam) return;
		Cam->GetCameraComponent()->bConstrainAspectRatio = false;
		Tour->Camera = Cam;
	}
	Cam->SetActorLocationAndRotation(At, Way);
	Cam->GetCameraComponent()->SetFieldOfView(Fov > 1.f ? Fov : 75.f);
	if (PC->GetViewTarget() != Cam) PC->SetViewTarget(Cam);
	if (PC->PlayerCameraManager) PC->PlayerCameraManager->bGameCameraCutThisFrame = true;
}

// One line. False when it takes time: the rest waits.
bool ASunsetCityDirector::TourLine(APlayerController* PC, const FString& Line)
{
	using namespace SunsetTour;
	FSunsetTour& T = *Tour;
	FString Verb, Rest;
	if (!Line.Split(TEXT(" "), &Verb, &Rest)) Verb = Line;
	Rest.TrimStartAndEndInline();
	TArray<FString> A;
	Rest.ParseIntoArrayWS(A);
	const APawn* P = PC->GetPawn();
	const FVector Here = P ? P->GetActorLocation() : CamLoc;
	auto Is = [&Verb](const TCHAR* S) { return Verb.Equals(S, ESearchCase::IgnoreCase); };
	auto Toward = [](const FVector& From, const FVector& To) { return (To - From).Rotation(); };

	if (Is(TEXT("wait"))) { T.Wait = Num(A, 0, 1.f); return false; }
	if (Is(TEXT("ready"))) { T.ReadyMost = Num(A, 0, 120.f); T.ReadyFor = 0.f; T.Calm = 0.f; return false; }
	if (Is(TEXT("exec"))) { PC->ConsoleCommand(Rest, true); return true; }
	if (Is(TEXT("log"))) { UE_LOG(LogSunsetTour, Display, TEXT("%s"), *Rest); return true; }
	if (Is(TEXT("go")))
	{
		MovePlayer(PC, FVector(Num(A, 0), Num(A, 1), Num(A, 2)), Num(A, 3));
		return true;
	}
	if (Is(TEXT("gor")))
	{
		if (InRoom >= 0) MovePlayer(PC, RoomOrigin + FVector(Num(A, 0), Num(A, 1), 95.f), Num(A, 2));
		return true;
	}
	if (Is(TEXT("turn"))) { PC->SetControlRotation(FRotator(Num(A, 1), Num(A, 0), 0.f)); return true; }
	if (Is(TEXT("aims"))) { T.bAims = Num(A, 0, 1.f) > 0.5f; return true; }
	if (Is(TEXT("boom")))
	{
		const FRotator Facing(0.f, P ? P->GetActorRotation().Yaw : 0.f, 0.f);
		Explode(Here + Facing.RotateVector(FVector(Num(A, 0, 900.f), Num(A, 1), Num(A, 2))), Num(A, 3, 650.f), 220.f, int32(Num(A, 4, 1.f)));
		return true;
	}
	if (Is(TEXT("fx")))
	{
		const FRotator Facing(0.f, P ? P->GetActorRotation().Yaw : 0.f, 0.f);
		const int32 Which = FMath::Clamp(int32(Num(A, 0)), 0, int32(FSunsetBlasts::NumFx) - 1);
		const bool bMade = Effects.IsValid() && Effects->Show(GetWorld(), FSunsetBlasts::EFx(Which), Here + Facing.RotateVector(FVector(Num(A, 1, 300.f), Num(A, 2), Num(A, 3))),
			FRotator(Num(A, 4), Facing.Yaw + Num(A, 5), 0.f), Num(A, 6, 1.f)) != nullptr;
		if (!bMade) UE_LOG(LogSunsetTour, Warning, TEXT("no effect %d"), Which);
		return true;
	}
	if (Is(TEXT("car")))
	{
		AActor* Near = nullptr;
		double Best = 8000.0;
		int32 Count = 0;
		for (TActorIterator<APawn> It(GetWorld()); It; ++It)
		{
			if (!IsCar(*It) || *It == P || It->IsHidden()) continue;
			++Count;
			const double D = FVector::Dist(It->GetActorLocation(), Here);
			const UPrimitiveComponent* Root = Cast<UPrimitiveComponent>(It->GetRootComponent());
			if (D < 6000.0) UE_LOG(LogSunsetTour, Display, TEXT("car %s %.0f m off, %s, at %s"), *It->GetClass()->GetName(), D * 0.01, Root && Root->IsSimulatingPhysics() ? TEXT("moves by physics") : TEXT("does not"), *It->GetActorLocation().ToCompactString());
			if (D < Best) { Best = D; Near = *It; }
		}
		UE_LOG(LogSunsetTour, Display, TEXT("%d cars"), Count);
		if (Near && A.Num() > 0)
		{
			// (nearer than 0.42: blown up at once; else alight first)
			const FVector L = Near->GetActorLocation();
			HitCar(Near, Num(A, 0, 1.f), L + FVector(120.f, 60.f, -40.f));
			UE_LOG(LogSunsetTour, Display, TEXT("hit %s at %s"), *Near->GetName(), *L.ToCompactString());
		}
		return true;
	}
	if (Is(TEXT("officer")))
	{
		// (nobody they came with, and nobody they are after: one to look at)
		const FRotator Facing(0.f, P ? P->GetActorRotation().Yaw : 0.f, 0.f);
		const FVector At = Here + Facing.RotateVector(FVector(Num(A, 0, 300.f), Num(A, 1), 0.f));
		FVector Ground, Muzzle;
		USceneComponent* Gun = nullptr;
		TSharedPtr<FSunsetGunModel> Pistol;
		const bool bMade = GroundAt(At, Ground) && SpawnOfficer(Ground, Facing.Yaw + Num(A, 2, 180.f), Gun, Muzzle, Pistol) != nullptr;
		UE_LOG(LogSunsetTour, Display, TEXT("officer: %s"), !bMade ? TEXT("no") : Pistol.IsValid() ? TEXT("with a pistol") : TEXT("without a pistol"));
		return true;
	}
	if (Is(TEXT("put")) || Is(TEXT("person")))
	{
		if (A.Num() == 0)
		{
			for (const TWeakObjectPtr<AActor>& Each : T.Put) if (AActor* X = Each.Get()) X->Destroy();
			T.Put.Reset();
			return true;
		}
		const FRotator Facing(0.f, P ? P->GetActorRotation().Yaw : 0.f, 0.f);
		const FVector At = Here + Facing.RotateVector(FVector(Num(A, 1, 300.f), Num(A, 2), 0.f));
		FVector Ground = At - FVector(0, 0, 90);
		GroundAt(At, Ground);
		const float Yaw = Facing.Yaw + 180.f + Num(A, 3);
		const double From = FPlatformTime::Seconds();
		AActor* Made = nullptr;
		if (Is(TEXT("put")))
		{
			FString Path = A[0];
			if (!Path.Contains(TEXT("."))) Path += TEXT(".") + FPaths::GetBaseFilename(Path);
			if (!Path.EndsWith(TEXT("_C"))) Path += TEXT("_C");
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (UClass* Class = LoadClass<AActor>(nullptr, *Path)) Made = GetWorld()->SpawnActor<AActor>(Class, FTransform(FRotator(0.f, Yaw - 90.f, 0.f), Ground), SP);          // (Epic's people face their own +Y)
		}
		else
		{
			USunsetLook* Look = A[0] == TEXT("-") ? nullptr : MadePerson(A[0]);
			if (A.IsValidIndex(4))
			{
				USunsetLook* Clothes = FromWardrobe(A[4]);
				Look = Look ? Dressed(Look, Clothes) : Clothes;
			}
			if (ACharacter* B = SpawnPerson(Ground, Yaw, Look, TEXT("SunsetShown"), true))
			{
				if (USunsetPersonAnim* Anim = PersonAnim(B)) { Anim->bLooks = true; Anim->LooksAt = PlayerEye; }
				SunsetPeople::BestDetail(B);
				Made = B;
			}
		}
		UE_LOG(LogSunsetTour, Display, TEXT("%s %s: %s (%.2f s)"), Is(TEXT("put")) ? TEXT("put") : TEXT("person"), *A[0], Made ? *Made->GetName() : TEXT("no"), FPlatformTime::Seconds() - From);
		if (Made) { T.Put.Add(Made); SunsetPeople::Tell(Made, TEXT("shown")); }
		return true;
	}
	if (Is(TEXT("hit")) || Is(TEXT("hurtme")))
	{
		struct FKind { const TCHAR* Name; SunsetHurt::EHow How; float Damage, Speed, Up, High; };
		static const FKind Kinds[] = {
			{ TEXT("shot"), SunsetHurt::Shot, 34.f, 350.f, 0.f, 0.72f }, { TEXT("head"), SunsetHurt::Shot, 102.f, 350.f, 0.f, 0.94f }, { TEXT("leg"), SunsetHurt::Shot, 34.f, 350.f, 0.f, 0.3f },
			{ TEXT("shotgun"), SunsetHurt::Shot, 128.f, 650.f, 0.f, 0.7f }, { TEXT("punch"), SunsetHurt::Fist, 14.f, 210.f, 25.f, 0.88f }, { TEXT("kick"), SunsetHurt::Foot, 20.f, 330.f, 60.f, 0.6f },
			{ TEXT("stab"), SunsetHurt::Blade, 45.f, 150.f, 0.f, 0.65f }, { TEXT("blast"), SunsetHurt::Blast, 70.f, 850.f, 330.f, 0.5f }, { TEXT("drop"), SunsetHurt::Drop, 40.f, 0.f, 0.f, 0.f } };
		const bool bMe = Is(TEXT("hurtme"));
		const FString Kind = A.Num() > 0 ? A[0].ToLower() : FString(TEXT("shot")), Side = A.Num() > 1 ? A[1].ToLower() : FString(TEXT("front"));
		const float Hard = Num(A, 2, 1.f);
		ACharacter* Who = bMe ? Cast<ACharacter>(PlayerPawn.Get()) : nullptr;
		const bool bCrowd = A.IsValidIndex(3) && A[3].Equals(TEXT("crowd"), ESearchCase::IgnoreCase);
		if (!bMe && !bCrowd && T.Put.Num() > 0) Who = Cast<ACharacter>(T.Put.Last().Get());
		if (!bMe && !Who)
		{
			double Nearest = 4000.0;
			for (TActorIterator<ACharacter> It(GetWorld()); It; ++It)
			{
				ACharacter* C = *It;
				const double D = FVector::Dist(C->GetActorLocation(), Here);
				if (D < Nearest && IsPerson(C) && !C->IsHidden() && !IsDown(C) && !C->Tags.Contains(TEXT("SunsetShown"))) { Nearest = D; Who = C; }
			}
			// (taken out of the crowd first, so that it is known who to look at)
			if (ACharacter* Ours = Who && !OfficerOf(Who) ? StandIn(Who) : nullptr) Who = Ours;
		}
		if (!Who) { UE_LOG(LogSunsetTour, Warning, TEXT("%s: nobody there"), *Line); return true; }
		const FVector Fwd = Who->GetActorForwardVector().GetSafeNormal2D(), Rt = Who->GetActorRightVector().GetSafeNormal2D();
		const FVector Way = Side == TEXT("back") ? Fwd : Side == TEXT("left") ? Rt : Side == TEXT("right") ? -Rt : -Fwd;
		const FVector Feet = Who->GetActorLocation() - FVector(0, 0, 90);
		SunsetHurt::EHow How = SunsetHurt::Shot;
		float Damage = 0.f, High = 0.5f;
		FVector Push = FVector::ZeroVector;
		if (Kind == TEXT("car"))
		{
			const double Speed = 100.0 * (A.IsValidIndex(2) ? Hard : 9.f);
			How = SunsetHurt::Car;
			Damage = float(SunsetHurt::CarHurts(Speed));
			Push = Way * SunsetHurt::CarThrows(Speed) + FVector(0, 0, SunsetHurt::CarLifts(Speed));
			High = 0.3f;
		}
		else for (const FKind& K : Kinds)
		{
			if (Kind != K.Name) continue;
			How = K.How;
			Damage = K.Damage * Hard;
			Push = Way * K.Speed + FVector(0, 0, K.Up);
			High = K.High;
		}
		const FVector At = Feet + FVector(0, 0, 180.0 * High) - Way * 12.0;
		if (bMe) HurtMe(Damage, Push, At, How);
		else HurtPerson(Who, Damage, Push, At, How == SunsetHurt::Fist || How == SunsetHurt::Foot, How, false);
		T.Who = Who;
		const FSunsetBody* B = BodyFor(Who);
		const FSunsetWhole* W = WholeOf(Who);
		UE_LOG(LogSunsetTour, Display, TEXT("%s: %s, %.0f off, pushed %.0f; now %s, mind %d, move %s"), *Line, *Who->GetName(), Damage, Push.Size(), !B ? TEXT("not hurt") : B->IsDown() ? TEXT("down") : TEXT("up"),
			B ? int32(B->Mind) : -1, W && W->Doing.IsValid() ? UTF8_TO_TCHAR(W->Doing->Name.c_str()) : TEXT("none"));
		return true;
	}
	if (Is(TEXT("mind")))
	{
		ACharacter* Who = Cast<ACharacter>(T.Who.Get());
		if (!Who && T.Put.Num() > 0) Who = Cast<ACharacter>(T.Put.Last().Get());
		static const TCHAR* const Minds[] = { TEXT("calm"), TEXT("fights"), TEXT("runs"), TEXT("cowers") };
		if (Who && A.IsValidIndex(1) && A[1].Equals(TEXT("armed"), ESearchCase::IgnoreCase)) Who = DrawOn(Who);
		if (FSunsetBody* B = Who ? BodyFor(Who, true) : nullptr)
			for (int32 i = 0; i < int32(UE_ARRAY_COUNT(Minds)); ++i) if (A.Num() > 0 && A[0].Equals(Minds[i], ESearchCase::IgnoreCase)) { B->Mind = SunsetHurt::EMind(i); B->MindFor = 0.f; B->Cowered = 0.f; }
		T.Who = Who;
		UE_LOG(LogSunsetTour, Display, TEXT("mind %s: %s"), *Rest, *GetNameSafe(Who));
		return true;
	}
	if (Is(TEXT("camwho")))
	{
		const AActor* Who = A.Contains(TEXT("me")) ? PlayerPawn.Get() : T.Who.Get();
		if (!Who && T.Put.Num() > 0) Who = T.Put.Last().Get();
		if (!Who) { UE_LOG(LogSunsetTour, Warning, TEXT("camwho: nobody was hit")); return true; }
		const FVector L = Who->GetActorLocation(), From = L + FRotator(0.f, Who->GetActorRotation().Yaw, 0.f).RotateVector(FVector(Num(A, 0, 300.f), Num(A, 1), Num(A, 2, 40.f)));
		TourCamera(PC, From, Toward(From, L), Num(A, 3, 60.f));
		// (and how they are)
		static const TCHAR* const States[] = { TEXT("up"), TEXT("falling"), TEXT("limp"), TEXT("lying"), TEXT("rising") };
		const FSunsetBody* B = BodyFor(Who);
		const FSunsetWhole* W = WholeOf(Who);
		const ACharacter* C = Cast<ACharacter>(Who);
		UE_LOG(LogSunsetTour, Display, TEXT("%s is %s (%.2f s), mind %d, move %s at %.2f, hips %.0f above their feet's place"), *Who->GetName(), B ? States[int32(B->State)] : TEXT("untouched"), B ? B->For : 0.f,
			B ? int32(B->Mind) : -1, W && W->Doing.IsValid() ? UTF8_TO_TCHAR(W->Doing->Name.c_str()) : TEXT("none"), W ? W->DoingAt : 0.f,
			C && C->GetMesh() ? C->GetMesh()->GetSocketLocation(TEXT("pelvis")).Z - L.Z + 90.0 : 0.0);
		return true;
	}
	if (Is(TEXT("pose")) || Is(TEXT("eyes")) || Is(TEXT("lamp")) || Is(TEXT("backdrop")) || Is(TEXT("cutout")))
	{
		// whoever is being photographed, and from where
		const bool bMe = A.Num() > 0 && A.Last().Equals(TEXT("me"), ESearchCase::IgnoreCase);
		ACharacter* Who = !bMe && T.Put.Num() > 0 ? Cast<ACharacter>(T.Put.Last().Get()) : nullptr;
		if (!Who) Who = Cast<ACharacter>(PlayerPawn.Get());
		ACameraActor* Cam = T.Camera.Get();
		if (!Who || !Cam) { UE_LOG(LogSunsetTour, Warning, TEXT("%s: nobody there, or no camera yet"), *Line); return true; }
		const FVector Eye = Cam->GetActorLocation(), Chest = Who->GetActorLocation() + FVector(0, 0, 45);
		if (Is(TEXT("pose")))
		{
			const TSharedPtr<const SunsetMoves::FMove> Move = MoveBook.IsValid() && A.Num() > 0 ? MoveBook->Find(A[0]) : TSharedPtr<const SunsetMoves::FMove>();
			FSunsetWhole* W = BodyFor(Who, true) ? WholeOf(Who) : nullptr;
			if (W && Move.IsValid()) W->Do(Move, 0.f, Num(A, 1), Num(A, 2, 1.f), true);
			UE_LOG(LogSunsetTour, Display, TEXT("pose %s: %s"), *Rest, W && Move.IsValid() ? TEXT("yes") : TEXT("NO"));
		}
		else if (Is(TEXT("eyes")))
		{
			if (USunsetPersonAnim* Anim = PersonAnim(Who)) { Anim->bLooks = !(A.Num() > 0 && A[0] == TEXT("off")); Anim->LooksAt = Eye; }
		}
		else if (Is(TEXT("lamp")))
		{
			if (A.Num() == 0) T.Studio.Clear();
			else T.Studio.Lamp(this, Chest, Eye, FVector(Num(A, 0), Num(A, 1), Num(A, 2)), Num(A, 3, 3000.f), Num(A, 4, 5000.f), FMath::Max(1.f, Num(A, 5, 60.f)));
		}
		else if (Is(TEXT("backdrop"))) T.Studio.Backdrop(this, Glow, Chest, Eye, Num(A, 0, 250.f), Num(A, 1));
		else T.Studio.Begin(Cam->GetCameraComponent(), A.Num() > 0 ? A[0] : FString(TEXT("cut")), int32(Num(A, 1, 1.f)), Num(A, 2, 24.f), Num(A, 3, 7.f), Num(A, 4, 0.35f), int32(Num(A, 5, 20.f)));
		return !T.Studio.IsBusy();
	}
	if (Is(TEXT("swing"))) { UE_LOG(LogSunsetTour, Display, TEXT("swing %s: %s"), *Rest, SwingAt(Num(A, 0) > 0.5f) ? TEXT("yes") : TEXT("NO")); return true; }
	if (Is(TEXT("jump"))) { JumpKey(PC); return true; }
	if (Is(TEXT("strip")))
	{
		// (a tenth of the speed: a picture takes a moment)
		TArray<FString> More;
		const FString Name = A.Num() > 0 ? A[0] : FString(TEXT("strip"));
		const int32 Many = FMath::Clamp(int32(Num(A, 1, 8.f)), 1, 40);
		const float Every = FMath::Max(0.02f, Num(A, 2, 0.15f));
		More.Add(TEXT("exec slomo 0.1"));
		More.Add(FString::Printf(TEXT("sheet %s %d 640"), *Name, FMath::Min(4, Many)));
		for (int32 i = 0; i < Many; ++i)
		{
			if (A.IsValidIndex(3)) More.Add(FString::Printf(TEXT("camwho %.0f %.0f %.0f %.0f%s"), Num(A, 3), Num(A, 4), Num(A, 5, 40.f), Num(A, 6, 60.f), A.Contains(TEXT("me")) ? TEXT(" me") : TEXT("")));
			More.Add(FString::Printf(TEXT("shot %s_%d"), *Name, i + 1));
			More.Add(FString::Printf(TEXT("wait %.2f"), FMath::Max(0.05f, Every * 10.f - 0.15f)));
		}
		More.Add(TEXT("sheetend"));
		More.Add(TEXT("exec slomo 1"));
		T.Lines.Insert(More, T.At);
		return true;
	}
	if (Is(TEXT("camcar")))
	{
		// from beside the last car that was hit: camcar <ahead> <right> <up> <fov>
		if (Effects.IsValid() && Effects->Wrecks.Num() > 0)
			if (const AActor* C = Effects->Wrecks.Last().Car.Get())
			{
				const FVector L = C->GetActorLocation() + FVector(0, 0, 70), From = L + FRotator(0.f, C->GetActorRotation().Yaw, 0.f).RotateVector(FVector(Num(A, 0, 500.f), Num(A, 1, 500.f), Num(A, 2, 120.f)));
				TourCamera(PC, From, Toward(From, L), Num(A, 3, 60.f));
				return true;
			}
		UE_LOG(LogSunsetTour, Warning, TEXT("no car was hit"));
		return true;
	}
	if (Is(TEXT("show")))
	{
		// a mesh on its own, over the city, its front (its +X) turned a little off the sun: show <path> <turn> <up> <near>; nothing: away again
		if (AActor* Old = T.Shown.Get()) Old->Destroy();
		T.Shown = nullptr;
		if (A.Num() == 0) return true;
		UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *A[0]);
		if (!M) { UE_LOG(LogSunsetTour, Warning, TEXT("no mesh %s"), *A[0]); return true; }
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		const FTransform At(FRotator(0.f, 60.f + Num(A, 1), 0.f), Here + FVector(0.0, 0.0, 30000.0));
		AActor* Holder = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), At, SP);
		if (!Holder) return true;
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Holder);
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(M);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Holder->SetRootComponent(C);
		C->SetWorldTransform(At);
		C->RegisterComponent();
		T.Shown = Holder;
		const FBox Box = M->GetBoundingBox();
		const FVector Mid = At.TransformPosition(Box.GetCenter()), Size = Box.GetSize();
		const float Far = FMath::Max(1.05f * float(FMath::Max(Size.Y / 1.7, Size.Z)), 60.f) * Num(A, 3, 1.f) / FMath::Tan(FMath::DegreesToRadians(20.f)) * 0.62f + 0.5f * float(Size.X);
		const FVector From = Mid + At.GetRotation().RotateVector(FVector(Far, -0.22f * Far, (0.04f + 0.01f * Num(A, 2)) * Far));
		TourCamera(PC, From, Toward(From, Mid), 40.f);
		UE_LOG(LogSunsetTour, Display, TEXT("shows %s: %.0f x %.0f x %.0f cm"), *M->GetName(), Size.X, Size.Y, Size.Z);
		return true;
	}
	if (Is(TEXT("cam"))) { TourCamera(PC, FVector(Num(A, 0), Num(A, 1), Num(A, 2)), FRotator(Num(A, 3), Num(A, 4), 0.f), Num(A, 5)); return true; }
	if (Is(TEXT("camp")))
	{
		const FRotator Facing(0.f, P ? P->GetActorRotation().Yaw : 0.f, 0.f);
		TourCamera(PC, Here + Facing.RotateVector(FVector(Num(A, 0), Num(A, 1), Num(A, 2))), FRotator(Num(A, 3), Facing.Yaw + Num(A, 4), 0.f), Num(A, 5));
		return true;
	}
	if (Is(TEXT("camr"))) { TourCamera(PC, RoomOrigin + FVector(Num(A, 0), Num(A, 1), Num(A, 2)), FRotator(Num(A, 3), Num(A, 4), 0.f), Num(A, 5)); return true; }
	if (Is(TEXT("camt"))) { TourCamera(PC, AreaOrigin + FVector(Num(A, 0), Num(A, 1), Num(A, 2)), FRotator(Num(A, 3), Num(A, 4), 0.f), Num(A, 5)); return true; }
	if (Is(TEXT("look")) || Is(TEXT("lookr")) || Is(TEXT("lookt")) || Is(TEXT("lookp")))
	{
		const FVector Base = Is(TEXT("lookr")) ? RoomOrigin : Is(TEXT("lookt")) ? AreaOrigin : Is(TEXT("lookp")) ? Here : FVector::ZeroVector;
		const FVector From = Base + FVector(Num(A, 0), Num(A, 1), Num(A, 2)), To = Base + FVector(Num(A, 3), Num(A, 4), Num(A, 5));
		TourCamera(PC, From, Toward(From, To), Num(A, 6));
		return true;
	}
	if (Is(TEXT("face")))
	{
		const bool bMe = A.Num() > 0 && A[0].Equals(TEXT("me"), ESearchCase::IgnoreCase);
		const int32 n = int32(Num(A, 0));
		const bool bIt = A.Num() > 0 && A[0].Equals(TEXT("it"), ESearchCase::IgnoreCase);
		const AActor* Who = bMe ? static_cast<const AActor*>(P) : bIt ? (T.Put.Num() > 0 ? T.Put.Last().Get() : nullptr) : n == 0 ? Clerk.Get() : Folk.IsValidIndex(n - 1) ? Folk[n - 1].Get() : nullptr;
		const USkeletalMeshComponent* Face = nullptr;
		if (IsValid(Who))
		{
			TInlineComponentArray<USkeletalMeshComponent*> Parts(Who);
			for (const USkeletalMeshComponent* S : Parts) if (S->IsVisible() && SunsetFaces::IsFace(S)) Face = S;
		}
		if (!Face) { UE_LOG(LogSunsetTour, Warning, TEXT("face %s: nobody there, or no face"), *Rest); return true; }
		const FTransform At = Face->GetSocketTransform(TEXT("FACIAL_C_FacialRoot"));          // (X to the face's left, Y down, Z out of it)
		const FVector Mid = At.TransformPosition(FVector(0.0, 1.5, 8.0));
		const FVector From = Mid + At.GetUnitAxis(EAxis::Z) * Num(A, 1, 60.f) + At.GetUnitAxis(EAxis::X) * Num(A, 2) - At.GetUnitAxis(EAxis::Y) * Num(A, 3);
		TourCamera(PC, From, Toward(From, Mid), Num(A, 4, 30.f));
		const ACharacter* Ch = Cast<ACharacter>(Who);
		const USkeletalMeshComponent* M = Ch ? Ch->GetMesh() : nullptr;
		UE_LOG(LogSunsetTour, Display, TEXT("face %s: %s on %s, its head %.1f cm from the body's"), *Rest, *SunsetFaces::NameOf(Face), *GetNameSafe(M ? M->GetSkeletalMeshAsset() : nullptr),
			M ? FVector::Dist(Face->GetSocketLocation(TEXT("head")), M->GetSocketLocation(TEXT("head"))) : -1.0);
		return true;
	}
	if (Is(TEXT("faces")))
	{
		TArray<FString> More;
		const FString Name = InRoom >= 0 ? SunsetRooms::Str(SunsetInteriorData::Rooms[InRoom].Name) : FString(TEXT("street"));
		More.Add(FString::Printf(TEXT("sheet faces_%s 4 640"), *Name));
		for (int32 i = 0; i <= Folk.Num(); ++i)
		{
			if (i == 0 ? !IsValid(Clerk) : !IsValid(Folk[i - 1])) continue;
			More.Add(FString::Printf(TEXT("face %d %.0f %.0f 4 34"), i, Num(A, 0, 70.f), i % 2 ? 22.f : -22.f));
			More.Add(TEXT("wait 1.2"));
			More.Add(FString::Printf(TEXT("shot face_%s_%d"), *Name, i));
		}
		More.Add(TEXT("sheetend"));
		T.Lines.Insert(More, T.At);
		return true;
	}
	if (Is(TEXT("play")))
	{
		if (PC->GetPawn()) PC->SetViewTarget(PC->GetPawn());
		return true;
	}
	if (Is(TEXT("shot")))
	{
		T.bShot = true;
		T.ShotName = A.Num() ? A[0] : FString(TEXT("shot"));
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(T.Folder, T.ShotName + TEXT(".png")), A.Num() > 1 && A[1] == TEXT("ui"), false);
		T.Wait = 0.05f;
		return false;
	}
	if (Is(TEXT("sheet")))
	{
		SaveSheet(T);
		T.Sheet = A.Num() ? A[0] : FString(TEXT("sheet"));
		T.SheetCols = FMath::Max(1, int32(Num(A, 1, 3.f)));
		T.SheetWide = FMath::Max(64, int32(Num(A, 2, 640.f)));
		return true;
	}
	if (Is(TEXT("sheetend"))) { SaveSheet(T); return true; }
	if (Is(TEXT("room")))
	{
		for (int32 r = 0; r < int32(UE_ARRAY_COUNT(SunsetInteriorData::Rooms)); ++r)
		{
			if (A.Num() == 0 || !SunsetRooms::Str(SunsetInteriorData::Rooms[r].Name).Equals(A[0], ESearchCase::IgnoreCase)) continue;
			if (InRoom == r && A.Num() > 1) { UE_LOG(LogSunsetTour, Display, TEXT("room %s: in already, by door %d, at %s"), *A[0], DoorIndex, *RoomOrigin.ToString()); return true; }
			if (InRoom >= 0) GoOut(PC);
			if (InRoom < 0 && BuiltRoom < 0) { DoorOut = Here; DoorOutYaw = P ? float(P->GetActorRotation().Yaw) : 0.f; }
			DoorIndex = -1;
			if (InRoom < 0 && BuiltRoom != r)
			{
				// (built while you are still outside, as when you walk up to a door; in a second later. A door close by has its own room made ready
				// meanwhile, in place of this one: the second time, straight in)
				ClearRoom();
				if (ReadyRoom(r, -1) && T.RoomTried != r)
				{
					T.RoomTried = r;
					T.Lines.Insert(TArray<FString>{ TEXT("wait 1.5"), TEXT("room ") + A[0] }, T.At);
					return true;
				}
			}
			T.RoomTried = -1;
			const bool bIn = GoIn(PC, r);
			UE_LOG(LogSunsetTour, Display, TEXT("room %s: %s at %s"), *A[0], bIn ? TEXT("in") : TEXT("NOT READY"), *RoomOrigin.ToString());
			return true;
		}
		UE_LOG(LogSunsetTour, Warning, TEXT("no room called %s"), *Rest);
		return true;
	}
	if (Is(TEXT("rooms")))
	{
		TArray<FString> More;
		for (int32 r = 0; r < int32(UE_ARRAY_COUNT(SunsetInteriorData::Rooms)); ++r)
		{
			const SunsetInteriorData::FRoom& R = SunsetInteriorData::Rooms[r];
			const FString N = SunsetRooms::Str(R.Name);
			if (A.Num() > 0 && !A.Contains(N)) continue;
			const float X = R.SizeX, H = R.SizeY * 0.5f, Z = R.SizeZ;
			More.Add(FString::Printf(TEXT("sheet room_%s 3 900"), *N));
			More.Add(TEXT("room ") + N);
			More.Add(TEXT("play"));
			More.Add(TEXT("ready 240"));
			More.Add(TEXT("wait 4"));
			More.Add(FString::Printf(TEXT("shot room_%s_you"), *N));
			auto Eye = [&More, &N](const TCHAR* Which, float x, float y, float z, float tx, float ty, float tz)
			{
				More.Add(FString::Printf(TEXT("lookr %.0f %.0f %.0f %.0f %.0f %.0f 84"), x, y, z, tx, ty, tz));
				More.Add(TEXT("wait 1.6"));
				More.Add(FString::Printf(TEXT("shot room_%s_%s"), *N, Which));
			};
			const float Up = FMath::Min(Z - 35.f, 205.f);
			Eye(TEXT("a"), 45.f, -H + 45.f, Up, X * 0.7f, H * 0.5f, 95.f);
			Eye(TEXT("b"), X - 45.f, -H + 45.f, Up, X * 0.3f, H * 0.5f, 95.f);
			Eye(TEXT("c"), X - 45.f, H - 45.f, Up, X * 0.3f, -H * 0.5f, 95.f);
			Eye(TEXT("d"), 45.f, H - 45.f, Up, X * 0.7f, -H * 0.5f, 95.f);
			Eye(TEXT("e"), 60.f, R.DoorY, 165.f, X, R.DoorY * 0.5f, 120.f);
			More.Add(TEXT("play"));
			More.Add(FString::Printf(TEXT("fps room_%s 3"), *N));
			More.Add(TEXT("sheetend"));
			More.Add(TEXT("out"));
			More.Add(TEXT("wait 1"));
		}
		T.Lines.Insert(More, T.At);
		return true;
	}
	if (Is(TEXT("out"))) { if (InRoom >= 0) { DoorPhase = 0; GoOut(PC); } return true; }
	if (Is(TEXT("town")))
	{
		const int32 To = A.Num() && A[0].IsNumeric() ? FCString::Atoi(*A[0]) : -1;
		if (To >= 0 && !(AreaReady.IsValidIndex(To) && AreaReady[To])) { UE_LOG(LogSunsetTour, Warning, TEXT("town %d has not come in"), To); return true; }
		if (To == InArea) return true;
		TravelTo = To;
		TravelPhase = 1;
		TravelTime = 0.f;
		PC->SetIgnoreMoveInput(true);
		T.Wait = 1.f;
		return false;
	}
	if (Is(TEXT("enter")) && A.Num() > 0)
	{
		// (in off the street by a door of its own, walking; where there is none yet, the street in its windows is the one at the nearest door)
		bool bAny = false;
		for (const FSunsetFront& D : Doors)
		{
			const int32 Behind = SunsetRooms::RoomOf(D.Place);
			bAny |= Behind >= 0 && SunsetRooms::Str(SunsetInteriorData::Rooms[Behind].Name).Equals(A[0], ESearchCase::IgnoreCase);
		}
		if (bAny) T.Lines.Insert(TArray<FString>{ TEXT("door ") + A[0], TEXT("wait 5"), TEXT("key E 0.3"), TEXT("wait 9"), TEXT("room ") + A[0] + TEXT(" stay") }, T.At);
		else T.Lines.Insert(TArray<FString>{ TEXT("door 0 out"), TEXT("wait 5"), TEXT("room ") + A[0] }, T.At);
		return true;
	}
	if (Is(TEXT("door")))
	{
		// (up to the nth nearest door, facing it; or "door bank 1": the nth nearest of one kind of room's)
		TArray<int32> Order;
		const bool bKind = A.Num() > 0 && !A[0].IsNumeric();
		for (int32 i = 0; i < Doors.Num(); ++i)
		{
			const int32 Behind = bKind ? SunsetRooms::RoomOf(Doors[i].Place) : -1;
			if (!bKind || (Behind >= 0 && SunsetRooms::Str(SunsetInteriorData::Rooms[Behind].Name).Equals(A[0], ESearchCase::IgnoreCase))) Order.Add(i);
		}
		Order.Sort([this, &Here](int32 a, int32 b) { return FVector::DistSquared(Doors[a].At, Here) < FVector::DistSquared(Doors[b].At, Here); });
		const int32 n = int32(Num(A, bKind ? 1 : 0));
		if (!Order.IsValidIndex(n)) { UE_LOG(LogSunsetTour, Warning, TEXT("only %d doors for \"%s\""), Order.Num(), *Rest); return true; }
		const FSunsetFront& D = Doors[Order[n]];
		const float Facing = A.Num() > 1 && A.Last() == TEXT("out") ? D.Yaw + 180.f : D.Yaw;
		MovePlayer(PC, D.StandAt(), Facing);
		UE_LOG(LogSunsetTour, Display, TEXT("door %d: %s, front %d, at %s yaw %.0f"), Order[n], SunsetRooms::PlaceName(D.Place), D.Front, *D.At.ToString(), D.Yaw);
		return true;
	}
	if (Is(TEXT("key")) || Is(TEXT("stick")))
	{
		const bool bStick = Is(TEXT("stick"));
		FSunsetTourKey K;
		K.Key = FKey(FName(A.Num() ? *(bStick ? TEXT("Gamepad_") + A[0] : A[0]) : TEXT("E")));
		if (!K.Key.IsValid()) { UE_LOG(LogSunsetTour, Warning, TEXT("no key called %s"), *Rest); return true; }
		K.Push = bStick ? Num(A, 1, 1.f) : 0.f;
		K.Left = Num(A, bStick ? 2 : 1, 0.12f);
		if (!bStick) Send(PC, K.Key, IE_Pressed, 1.f);
		T.Held.Add(K);
		return true;
	}
	if (Is(TEXT("wanted"))) { SetWanted(int32(Num(A, 0))); return true; }
	if (Is(TEXT("weapon"))) { SelectWeapon(FMath::Clamp(int32(Num(A, 0)), 0, 5)); return true; }
	if (Is(TEXT("money"))) { AddMoney(int64(Num(A, 0))); return true; }
	if (Is(TEXT("health"))) { Health = Num(A, 0, 100.f); return true; }
	if (Is(TEXT("do"))) { const bool bOk = PlayMove(*Rest); if (!bOk) UE_LOG(LogSunsetTour, Warning, TEXT("could not play %s"), *Rest); return true; }
	if (Is(TEXT("menu"))) { OpenMenu(PC, int32(Num(A, 0, 1.f))); return true; }
	if (Is(TEXT("closemenu"))) { CloseMenu(PC); return true; }
	if (Is(TEXT("wear")) && A.Num() > 0 && !A[0].IsNumeric())
	{
		// (one of the game's own people, in their own clothes or City Sample's)
		USunsetLook* Look = MadePerson(A[0]);
		if (Look && A.IsValidIndex(1)) Look = Dressed(Look, FromWardrobe(A[1]));
		UE_LOG(LogSunsetTour, Display, TEXT("wear %s: %s"), *Rest, WearLook(Look) ? TEXT("on") : TEXT("NO"));
		return true;
	}
	if (Is(TEXT("wear"))) { const int32 n = int32(Num(A, 0)); UE_LOG(LogSunsetTour, Display, TEXT("wear %d: %s"), n, WearAce(n) ? TEXT("on") : TEXT("NO")); return true; }
	if (Is(TEXT("hud"))) { Hud.bHidden = Num(A, 0) < 0.5f; return true; }
	if (Is(TEXT("fps")))
	{
		T.Rate = A.Num() ? A[0] : FString(TEXT("here"));
		T.RateLeft = Num(A, 1, 5.f);
		T.RateSum = T.RateWorst = T.RateGame = T.RateDraw = T.RateGpu = 0.f;
		T.RateAll.Reset();
		return false;
	}
	if (Is(TEXT("where")))
	{
		UE_LOG(LogSunsetTour, Display, TEXT("player %s yaw %.0f, camera %s %s fov %.0f, room %d, town %d (%s), wanted %d, doors %d, looks %d, cars %d, officers %d"), *Here.ToString(), P ? P->GetActorRotation().Yaw : 0.0,
			*CamLoc.ToString(), *CamRot.ToString(), CamFov, InRoom, InArea, *AreaOrigin.ToString(), Wanted, Doors.Num(), Looks.Num(), Cops.Num(), Officers.Num());
		return true;
	}
	if (Is(TEXT("find")) || Is(TEXT("goto")) || Is(TEXT("near")))
	{
		// what is in the world with this in its name (its class, itself, or a mesh on it), the nearest first; near: everything within so many metres
		const bool bNear = Is(TEXT("near"));
		const double Reach = bNear ? Num(A, 0, 30.f) * 100.0 : 1.0e12;
		const FString What = bNear ? (A.Num() > 1 ? A[1] : FString()) : Rest;
		struct FHit2 { double D; FString Text; FVector At; };
		TArray<FHit2> Got;
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			AActor* Who = *It;
			const double D = FVector::Dist(Who->GetActorLocation(), CamLoc);
			FString Parts;
			TInlineComponentArray<UMeshComponent*> Meshes;
			Who->GetComponents(Meshes);
			bool bIsIt = What.IsEmpty() || Who->GetName().Contains(What) || Who->GetClass()->GetName().Contains(What);
			FVector At = Who->GetActorLocation();
			double Best = D;
			int32 Listed = 0;
			for (UMeshComponent* M : Meshes)
			{
				const FString N = NameOfPart(M);
				if (N.IsEmpty()) continue;
				const bool bPart = !What.IsEmpty() && N.Contains(What);
				const double DM = FMath::Max(0.0, FVector::Dist(M->Bounds.Origin, CamLoc) - (bNear ? M->Bounds.SphereRadius : 0.0));
				if (bPart || (bNear && DM < Reach)) { if (!bIsIt || bPart || DM < Best) { Best = DM; At = M->Bounds.Origin; } bIsIt = bIsIt || bPart; }
				if ((bPart || What.IsEmpty()) && Listed++ < 6)
				{
					Parts += TEXT(" ") + N;
					if (const UInstancedStaticMeshComponent* I = Cast<UInstancedStaticMeshComponent>(M)) Parts += FString::Printf(TEXT("x%d"), I->GetInstanceCount());
				}
			}
			if (bIsIt && Best < Reach) Got.Add({ Best, FString::Printf(TEXT("%s [%s] at %s%s"), *Who->GetName(), *Who->GetClass()->GetName(), *At.ToCompactString(), *Parts), At });
		}
		Got.Sort([](const FHit2& a, const FHit2& b) { return a.D < b.D; });
		UE_LOG(LogSunsetTour, Display, TEXT("%s %s: %d"), *Verb, *Rest, Got.Num());
		for (int32 i = 0; i < FMath::Min(Got.Num(), 40); ++i) UE_LOG(LogSunsetTour, Display, TEXT("  %.0f m  %s"), Got[i].D / 100.0, *Got[i].Text);
		if (Is(TEXT("goto")) && Got.Num() > 0) MovePlayer(PC, Got[0].At + FVector(-400.0, 0.0, 150.0), 0.f);
		return true;
	}
	if (Is(TEXT("list")))
	{
		int32 n = 0;
		for (TActorIterator<AActor> It(GetWorld()); It && n < 60; ++It)
		{
			AActor* Who = *It;
			if (!Who->GetName().Contains(Rest) && !Who->GetClass()->GetName().Contains(Rest)) continue;
			FString Parts;
			for (const UActorComponent* C : Who->GetComponents()) if (C && Parts.Len() < 400) Parts += TEXT(" ") + C->GetName() + TEXT(":") + C->GetClass()->GetName();
			UE_LOG(LogSunsetTour, Display, TEXT("  %s [%s] at %s %s%s:%s"), *Who->GetName(), *Who->GetClass()->GetName(), *Who->GetActorLocation().ToCompactString(), *Who->GetActorRotation().ToCompactString(),
				Who->IsHidden() ? TEXT(" hidden") : TEXT(""), *Parts);
			++n;
		}
		UE_LOG(LogSunsetTour, Display, TEXT("list %s: %d"), *Rest, n);
		return true;
	}
	if (Is(TEXT("props")) || Is(TEXT("set")) || Is(TEXT("call")))
	{
		UObject* O = A.Num() ? Named(GetWorld(), A[0]) : nullptr;
		if (!O) { UE_LOG(LogSunsetTour, Warning, TEXT("nothing called %s"), A.Num() ? *A[0] : TEXT("")); return true; }
		if (Is(TEXT("props")))
		{
			UE_LOG(LogSunsetTour, Display, TEXT("props of %s"), *O->GetPathName());
			Props(O, A.Num() > 1 ? A[1] : FString());
			return true;
		}
		const FString Words = Rest.Mid(A[0].Len()).TrimStartAndEnd();
		if (Is(TEXT("call")))
		{
			FStringOutputDevice Said;
			const bool bOk = O->CallFunctionByNameWithArguments(*Words, Said, nullptr, true);
			UE_LOG(LogSunsetTour, Display, TEXT("call %s %s: %s %s"), *O->GetName(), *Words, bOk ? TEXT("done") : TEXT("NO SUCH FUNCTION"), *Said);
			return true;
		}
		FString Setting, Value;
		if (!Words.Split(TEXT("="), &Setting, &Value)) return true;
		Setting.TrimStartAndEndInline();
		Value.TrimStartAndEndInline();
		// (a setting inside a struct: Settings.AutoExposureBias)
		void* At = O;
		UStruct* Of = O->GetClass();
		FString Head, Tail = Setting;
		FProperty* Prop = nullptr;
		while (true)
		{
			const bool bMore = Tail.Split(TEXT("."), &Head, &Setting);
			Prop = Of->FindPropertyByName(FName(bMore ? *Head : *Tail));
			if (!Prop || !bMore) break;
			const FStructProperty* In = CastField<FStructProperty>(Prop);
			if (!In) { Prop = nullptr; break; }
			At = In->ContainerPtrToValuePtr<void>(At);
			Of = In->Struct;
			Tail = Setting;
		}
		const bool bSet = Prop && Prop->ImportText_InContainer(*Value, At, O, PPF_None) != nullptr;
		UE_LOG(LogSunsetTour, Display, TEXT("set %s %s: %s"), *O->GetName(), *Words, bSet ? TEXT("done") : TEXT("NOT DONE"));
		if (UActorComponent* C = Cast<UActorComponent>(O)) { if (C->IsRegistered()) C->ReregisterComponent(); }
		return true;
	}
	if (Is(TEXT("doors")))
	{
		for (int32 i = 0; i < Doors.Num() && i < 80; ++i)
		{
			const FSunsetFront& D = Doors[i];
			UE_LOG(LogSunsetTour, Display, TEXT("  door %d: %s, front %d, at %s yaw %.0f, %.0f m away"), i, SunsetRooms::PlaceName(D.Place), D.Front, *D.At.ToCompactString(), D.Yaw, FVector::Dist(D.At, CamLoc) / 100.0);
		}
		UE_LOG(LogSunsetTour, Display, TEXT("doors: %d"), Doors.Num());
		return true;
	}
	if (Is(TEXT("meshes")))
	{
		// each mesh with this in its name that instances (or single parts) are made of, how many, and where the nearest ones are
		const FString What = A.Num() ? A[0] : FString();
		const int32 Show = int32(Num(A, 1, 2.f));
		struct FMany { int32 N = 0; TArray<TPair<double, FTransform>> Near; };
		TMap<FString, FMany> By;
		for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
		{
			UStaticMeshComponent* M = *It;
			if (M->GetWorld() != GetWorld() || !M->IsRegistered() || !M->GetStaticMesh() || !M->GetStaticMesh()->GetName().Contains(What)) continue;
			FMany& Of = By.FindOrAdd(M->GetStaticMesh()->GetName());
			auto Add = [&Of, this](const FTransform& X) { ++Of.N; Of.Near.Add(TPair<double, FTransform>(FVector::Dist(X.GetLocation(), CamLoc), X)); };
			if (const UInstancedStaticMeshComponent* I = Cast<UInstancedStaticMeshComponent>(M))
			{
				for (int32 k = 0; k < I->GetInstanceCount(); ++k) { FTransform X; if (I->GetInstanceTransform(k, X, true)) Add(X); }
			}
			else Add(M->GetComponentTransform());
		}
		By.KeySort([](const FString& a, const FString& b) { return a < b; });
		int32 n = 0;
		for (TPair<FString, FMany>& K : By)
		{
			if (++n > 120) break;
			K.Value.Near.Sort([](const TPair<double, FTransform>& a, const TPair<double, FTransform>& b) { return a.Key < b.Key; });
			FString At;
			for (int32 i = 0; i < Show && i < K.Value.Near.Num(); ++i)
			{
				const FTransform& X = K.Value.Near[i].Value;
				At += FString::Printf(TEXT(" | %.0f m: %s yaw %.0f scale %s"), K.Value.Near[i].Key / 100.0, *X.GetLocation().ToCompactString(), X.Rotator().Yaw, *X.GetScale3D().ToCompactString());
			}
			UE_LOG(LogSunsetTour, Display, TEXT("  %s x%d%s"), *K.Key, K.Value.N, *At);
		}
		UE_LOG(LogSunsetTour, Display, TEXT("meshes %s: %d kinds"), *What, By.Num());
		return true;
	}
	if (Is(TEXT("stay"))) { T.LiveIdle = -1.0e9f; return true; }
	if (Is(TEXT("quit"))) { T.bQuit = true; return false; }
	UE_LOG(LogSunsetTour, Warning, TEXT("not understood: %s"), *Line);
	return true;
}

void ASunsetCityDirector::UpdateTour(APlayerController* PC)
{
	FSunsetTour& T = *Tour;
	const float Real = float(FApp::GetDeltaTime());
	T.Clock += Real;
	for (int32 i = T.Held.Num() - 1; i >= 0; --i)
	{
		FSunsetTourKey& K = T.Held[i];
		K.Left -= Real;
		if (K.Push != 0.f) SunsetTour::Send(PC, K.Key, IE_Axis, K.Left > 0.f ? K.Push : 0.f);
		else if (K.Left <= 0.f) SunsetTour::Send(PC, K.Key, IE_Released, 0.f);
		if (K.Left <= 0.f) T.Held.RemoveAt(i);
	}
	if (T.RateLeft > 0.f)
	{
		T.RateLeft -= Real;
		T.RateAll.Add(Real * 1000.f);
		T.RateSum += Real * 1000.f;
		T.RateGame += FPlatformTime::ToMilliseconds(GGameThreadTime);
		T.RateDraw += FPlatformTime::ToMilliseconds(GRenderThreadTime);
		T.RateGpu += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
		if (T.RateLeft > 0.f) return;
		T.RateAll.Sort();
		const int32 N = FMath::Max(1, T.RateAll.Num());
		const float Mean = T.RateSum / N;
		UE_LOG(LogSunsetTour, Display, TEXT("fps %s: %.1f a second (%.1f ms; 1 in 100 over %.1f ms, the worst %.1f ms); game %.1f, draw %.1f, graphics card %.1f ms; %d frames"), *T.Rate, 1000.f / FMath::Max(0.1f, Mean), Mean,
			T.RateAll.Num() ? T.RateAll[FMath::Clamp(int32(N * 0.99f), 0, N - 1)] : 0.f, T.RateAll.Num() ? T.RateAll.Last() : 0.f, T.RateGame / N, T.RateDraw / N, T.RateGpu / N, N);
	}
	if (T.Studio.IsBusy())
	{
		FString Take;
		if (!T.Studio.Tick(GetWorld(), !T.bShot, Take)) return;
		T.bShot = true;
		T.ShotName = Take;
		FScreenshotRequest::RequestScreenshot(FPaths::Combine(T.Folder, Take + TEXT(".png")), false, false);
		return;
	}
	if (T.bShot)
	{
		T.Wait -= Real;
		if (T.Wait > -20.f) return;          // (it is taken as the frame is drawn)
		UE_LOG(LogSunsetTour, Warning, TEXT("the picture %s was not taken"), *T.ShotName);
		T.bShot = false;
	}
	if (T.ReadyMost > 0.f)
	{
		T.ReadyFor += Real;
		const int32 Left = RoomStillBuilding() + (!bCastOver && CastMade < 14 ? 1 : 0) + (IsValid(StreetEye) ? 1 : 0);          // (and people enough to be in it)
		T.Calm = Left == 0 ? T.Calm + Real : 0.f;
		if (T.Calm < 1.f && T.ReadyFor < T.ReadyMost) return;
		UE_LOG(LogSunsetTour, Display, TEXT("ready after %.0f s (%d left)"), T.ReadyFor, Left);
		T.ReadyMost = 0.f;
	}
	if (T.Wait > 0.f) { T.Wait -= Real; return; }
	if (TravelPhase != 0 || (DoorPhase != 0 && DoorPhase < 5)) return;          // (in a taxi, or a dark screen)
	T.Wait = 0.f;
	while (T.At < T.Lines.Num() && !T.bQuit)
	{
		const FString Line = T.Lines[T.At++];
		UE_LOG(LogSunsetTour, Verbose, TEXT("> %s"), *Line);
		if (!TourLine(PC, Line)) return;
	}
	if (T.bQuit || (T.LiveFile.IsEmpty() && T.LiveIdle > -1.f))
	{
		SunsetTour::SaveSheet(T);
		UE_LOG(LogSunsetTour, Display, TEXT("tour done after %.0f s"), T.Clock);
		Tour.Reset();
		FPlatformMisc::RequestExit(false);
		return;
	}
	if (T.LiveFile.IsEmpty()) return;
	// waiting for the file to change
	if (T.LiveIdle == 0.f && T.Lines.Num() > 0) UE_LOG(LogSunsetTour, Display, TEXT("done; waiting for %s to change"), *T.LiveFile);
	T.LiveIdle += Real;
	if (T.LiveIdle > 1500.f) { T.bQuit = true; return; }
	const FDateTime Stamp = IFileManager::Get().GetTimeStamp(*T.LiveFile);
	if (Stamp == T.LiveStamp || Stamp == FDateTime::MinValue()) return;
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *T.LiveFile)) return;          // (still being written)
	T.LiveStamp = Stamp;
	T.LiveIdle = 0.f;
	T.Lines.Reset();
	T.At = 0;
	SunsetTour::Read(T, Text);
	UE_LOG(LogSunsetTour, Display, TEXT("%d new lines"), T.Lines.Num());
}
