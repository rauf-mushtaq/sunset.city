#include "SunsetCityDirector.h"
#include "SunsetCityBlast.h"
#include "SunsetCityTour.h"
#include "SunsetCityGraphics.h"
#include "SunsetCityHud.h"
#include "SunsetCityHurt.h"
#include "SunsetCityPad.h"
#include "SunsetCityPadHid.h"
#include "SunsetCityRadio.h"
#include "SunsetCitySynth.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Camera/CameraActor.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Camera/PlayerCameraManager.h"
#include "ChaosVehicleMovementComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ShaderCompiler.h"
#include "Modules/ModuleManager.h"
#if WITH_EDITOR
#include "Materials/MaterialExpressionVectorParameter.h"
#endif

static TAutoConsoleVariable<FString> CVarScPoliceCar(TEXT("sc.PoliceCar"), TEXT(""),
	TEXT("The car the police drive, as a class path (for example /Game/Some/Folder/BP_Car_Sandbox.BP_Car_Sandbox_C). Empty: City Sample's own drivable cars, found by themselves."));
static TAutoConsoleVariable<int32> CVarScMaxCops(TEXT("sc.MaxCops"), 6, TEXT("The most police cars at once (at five stars)."));

static FAutoConsoleCommandWithWorldAndArgs GScWantedCmd(TEXT("sc.Wanted"), TEXT("sc.Wanted 3: set the wanted level (0 to 5 stars)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (!World) return;
		for (TActorIterator<ASunsetCityDirector> It(World); It; ++It) It->SetWanted(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 0, TEXT("(set from the console)"));
	}));

static FAutoConsoleCommandWithWorldAndArgs GScMoneyCmd(TEXT("sc.Money"), TEXT("sc.Money 5000: add money (or take it away, with a minus)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (!World || Args.Num() == 0) return;
		for (TActorIterator<ASunsetCityDirector> It(World); It; ++It) It->AddMoney(FCString::Atoi64(*Args[0]));
	}));

namespace
{
	const TCHAR* Section = TEXT("SunsetCity");
	const float HoldUpSeconds = 7.f;
	const float BankJobSeconds = 12.f;
	const float BustSeconds = 3.f;

	// A plain glowing material made here (the plugin brings no assets): unlit, its colour (and brightness) set by "Color". Opaque for the
	// light bar's lamps; added on top of what is behind for tracers. City Sample is played from the editor's program, which can make
	// materials as it runs; anywhere else the engine's plain shape material stands in.
	UMaterialInterface* MakeGlow(bool bAdditive)
	{
#if WITH_EDITOR
		UMaterial* M = NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient);
		M->SetShadingModel(MSM_Unlit);
		M->BlendMode = bAdditive ? BLEND_Additive : BLEND_Opaque;
		UMaterialExpressionVectorParameter* C = NewObject<UMaterialExpressionVectorParameter>(M);
		C->ParameterName = TEXT("Color");
		C->DefaultValue = FLinearColor(1.f, 1.f, 1.f, 1.f);
		M->GetExpressionCollection().AddExpression(C);
		M->GetEditorOnlyData()->EmissiveColor.Connect(0, C);
		M->PostEditChange();
		return M;
#else
		return LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
#endif
	}

	UMaterialInstanceDynamic* Tint(UMaterialInterface* Base, UObject* Outer, const FLinearColor& Color)
	{
		if (!Base) return nullptr;
		UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(Base, Outer);
		if (D) D->SetVectorParameterValue(TEXT("Color"), Color);
		return D;
	}

	FString Dollars(int64 N)
	{
		return TEXT("$") + FText::AsNumber(N).ToString();
	}
}

ASunsetCityDirector::ASunsetCityDirector()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	PrimaryActorTick.bTickEvenWhenPaused = true;          // (for SETTINGS, which pauses the game: nothing else runs while paused)
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ASunsetCityDirector::BeginPlay()
{
	Super::BeginPlay();
	Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	LoadLyra();
	LoadMoves();
	PreloadPlayer();
	Controls.Load();
	Glow = MakeGlow(false);
	GlowAdd = MakeGlow(true);
	Bodies = MakeShared<FSunsetBodies>();

	PlayerGun = NewObject<USunsetCitySynth>(this);
	PlayerGun->Setup(false, false, 0.f);
	PlayerGun->SetupAttachment(GetRootComponent());
	PlayerGun->RegisterComponent();
	PlayerGun->Start();
	CarRadio = NewObject<USunsetCityRadio>(this);
	CarRadio->SetupAttachment(GetRootComponent());
	CarRadio->RegisterComponent();
	CarRadio->Start();

	if (GConfig)
	{
		FString M;
		if (GConfig->GetString(Section, TEXT("Money"), M, GGameUserSettingsIni)) Money = FMath::Max<int64>(0, FCString::Atoi64(*M));
		GConfig->GetInt(Section, TEXT("Weapon"), Weapon, GGameUserSettingsIni);
		Weapon = FMath::Clamp(Weapon, 0, 5);
	}
	LoadProgress();
	LoadInteriors();
	CarRadio->Tune(RadioStation);
	Hud.Preset = FSunsetCityGraphics::Name(FSunsetCityGraphics::Saved());

	if (UGameViewportClient* VC = GetWorld()->GetGameViewport())
	{
		HudWidget = SNew(SSunsetCityHud).Director(this);
		VC->AddViewportWidgetContent(HudWidget.ToSharedRef(), 5);
	}
	SearchRetry = 4.f;
	// which build this is (the one-click script writes it after building): on screen at the start, and in the log for its checkup
	FString Version;
	FFileHelper::LoadFileToString(Version, *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SunsetCityVersion.txt")));
	Version.TrimStartAndEndInline();
	if (Version.IsEmpty()) Version = TEXT("unknown");
	UE_LOG(LogTemp, Log, TEXT("Sunset City: version %s"), *Version);
	Say(TEXT("SUNSET CITY"), FString::Printf(TEXT("Version %s.  Graphics: %s.  %s: the keys.  M: settings"), *Version, *Hud.Preset, *Controls.Label(ESunsetAct::Help)));

	// What is missing, and why: said on screen a few seconds in (the one-click window says more, and puts it on the desktop).
	TArray<FString> Missing;
	if (!bLyraList) Missing.Add(TEXT("no gun models or arm animations (Lyra Starter Game was not found when the game was set up)"));
	else if (LyraListed == 0) Missing.Add(TEXT("no gun models or arm animations (Lyra was found, but not what the game wants from it)"));
	else if (LyraNotLoaded + LyraWrongKind > 0)
		Missing.Add(FString::Printf(TEXT("%d of %d gun models and animations from Lyra did not load"), LyraNotLoaded + LyraWrongKind, LyraListed));
	if (!bInteriors)
		Missing.Add(InteriorPaths.Num() == 0 ? TEXT("no rooms to go into (the interiors are not set up)") : TEXT("the rooms' models did not all come in, so the doors stay shut"));
	if (Missing.Num() > 0)
	{
		StartNote = TEXT("Missing: ") + FString::Join(Missing, TEXT("; ")) + TEXT(". Close the game and double-click Sunset City: its window says why, and puts it on the desktop to send.");
		StartNoteIn = 5.f;
		UE_LOG(LogTemp, Warning, TEXT("Sunset City: %s"), *StartNote);
	}
	StartTour();
}

void ASunsetCityDirector::EndPlay(const EEndPlayReason::Type Reason)
{
	if (Effects.IsValid()) { Effects->End(); Effects.Reset(); }
	EndInteriorNow();
	LeaveArea();
	if (bFronts && bDoorsChanged) SaveDoors();
	for (int32 i = 0; i < Doors.Num(); ++i) TakeDownFront(i);
	if (IsValid(DoorCam)) DoorCam->Destroy();
	DoorCam = nullptr;
	if (AActor* Watched = BumpWatched.Get()) Watched->OnActorHit.RemoveDynamic(this, &ASunsetCityDirector::PlayerBumped);
	StandUpNow(Cast<ACharacter>(PlayerPawn.Get()));
	Disarm();
	EndBody();
	if (MenuKind != 0) CloseMenu(nullptr);
	SaveProgress();
	Controls.RestoreCitySample();          // (City Sample's own controls back as its files have them)
	if (Controls.bOpen) { Controls.bOpen = false; Controls.Save(); }
	if (HudWidget.IsValid())
	{
		if (UGameViewportClient* VC = GetWorld() ? GetWorld()->GetGameViewport() : nullptr) VC->RemoveViewportWidgetContent(HudWidget.ToSharedRef());
		HudWidget.Reset();
	}
	if (SlowMo > 0.f && GetWorld()) UGameplayStatics::SetGlobalTimeDilation(GetWorld(), 1.f);
	if (CustodyKind != 0 && IsValid(PlayerPawn))          // (ended in the cells: the character could move again)
		if (ACharacter* Ch = Cast<ACharacter>(PlayerPawn.Get())) if (UCharacterMovementComponent* CM = Ch->GetCharacterMovement()) CM->SetMovementMode(MOVE_Walking);
	ReleaseHostage(true);
	for (int32 i = Officers.Num() - 1; i >= 0; --i) RemoveOfficer(i);
	if (Bodies.IsValid()) for (int32 i = Bodies->All.Num() - 1; i >= 0; --i) ForgetBody(i);
	Bodies.Reset();
	TakeOffLook();          // (the look the player wears is kept in Saved\SunsetCityLook.txt as it is chosen)
	PlayerLook = nullptr;
	Looks.Reset();
	Super::EndPlay(Reason);
}

// ------------------------------------------------------------------------------------------------------------------------ every frame

void ASunsetCityDirector::Tick(float Dt)
{
	Super::Tick(Dt);
	// The city has been seen once (half a minute of play with no shaders left to prepare): the one-click script (SunsetCity.ps1) then starts the
	// game full screen from now on, instead of in a window with the log beside it.
	{
		static float SeenFor = 0.f; static bool bNoted = false;
		const bool bShadersBusy = GShaderCompilingManager && GShaderCompilingManager->GetNumRemainingJobs() > 0;
		SeenFor = bShadersBusy ? 0.f : SeenFor + Dt;
		if (!bNoted && SeenFor > 30.f)
		{
			bNoted = true;
			FFileHelper::SaveStringToFile(TEXT("1"), *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SunsetCitySeen.txt")));
		}
	}
	UWorld* W = GetWorld();
	APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
	if (!PC) return;
	if (Tour.IsValid()) UpdateTour(PC);          // (only for whoever works on the game: SunsetCityTour.cpp)
	if (Controls.Tick(PC)) { Hud.Preset = FSunsetCityGraphics::Name(FSunsetCityGraphics::Saved()); UpdatePadLook(false); return; }          // (SETTINGS is open: the game is paused)
	if (MenuTick(PC) || W->IsPaused()) { UpdatePadLook(false); return; }          // (the shop or the jobs are open, or the game is paused)
	{
		const FString PadSays = SunsetCityTakePadNote();          // (a PS controller connected or gone: SunsetCityPad.cpp)
		if (!PadSays.IsEmpty()) Note(TEXT("Controller: ") + PadSays);
	}
	const AWorldSettings* WS = W->GetWorldSettings();
	const float Real = Dt / FMath::Max(0.01f, WS ? WS->GetEffectiveTimeDilation() : 1.f);
	if (Reapplied < 0.f && DoorPhase == 0 && CustodyKind == 0 && TravelPhase == 0) FSunsetCityGraphics::Hold(Real);          // (the PS5 graphics: 30 a second or more)
	if (StartNoteIn > 0.f)
	{
		StartNoteIn -= Real;
		if (StartNoteIn <= 0.f) { Note(StartNote); Hud.SmallTime = 15.f; }
	}

	// City Sample sets its own graphics settings as it starts: put the preset back once it has.
	if (Reapplied >= 0.f)
	{
		Reapplied += Real;
		if (Reapplied > 3.f) { FSunsetCityGraphics::ApplySavedPreset(W); Reapplied = -1.f; }
	}
	QuietIn -= Real;
	if (QuietIn <= 0.f) { QuietIn = 0.5f; QuietCitySample(PC); }

	ReadPlayer(PC);
	if (!bHaveCity && bOnFoot && PlayerPawn && InArea < 0)
	{
		bHaveCity = true;
		CityLoc = PlayerLoc;
		CityRot = FRotator(0.f, PlayerPawn->GetActorRotation().Yaw, 0.f);
	}
	if (!bHaveHome && bOnFoot && PlayerPawn)
	{
		// where the game began on foot: after the cells or the hospital, you are let out here
		bHaveHome = true;
		HomeLoc = PlayerLoc;
		HomeRot = FRotator(0.f, PlayerPawn->GetActorRotation().Yaw, 0.f);
	}
	if (CustodyKind != 0 && CustodyTime >= 0.f) { UpdateCustody(PC, Real); UpdatePadLook(false); return; }          // (the custody or hospital screen: nothing else runs)
	if (TravelPhase != 0 && TravelPhase < 4) { UpdateTravel(PC, Real); UpdatePadLook(false); return; }          // (in a taxi, behind the dark screen: SunsetCityAreas.cpp)
	ProgressTimer += Real;
	if (ProgressTimer > 5.f) { ProgressTimer = 0.f; SaveProgress(); }
	UpdateInterior(PC, Real);          // (doors, the rooms, what you do inside: SunsetCityInteriors.cpp)
	UpdateArea(PC, Dt, Real);          // (a town outside the city: what turns and floats, who walks about)
	if (TravelPhase != 0) UpdateTravel(PC, Real);          // (the screen coming back up)
	const bool bInside = InRoom >= 0;          // (in a room, under the street: the police and the people outside wait)
	if (!bInside) UpdateTrail();
	HandleKeys(PC, Real);
	UpdateHoldUp(Dt);
	UpdateDuck(PC);
	UpdateHostage(Dt);
	UpdateProjectiles(Dt);
	if (!bInside) UpdatePeople(Dt);
	UpdateLooks(Real);          // (people's looks copied as you pass them; the one the player wears kept on: SunsetCityPeople.cpp)
	SinceShot = FMath::Min(100.f, SinceShot + Dt);
	UpdateGunModel();
	UpdateDropped(Dt);
	UpdateBodies(Dt);          // (whoever is hurt, falling, down or in a fight, you too: SunsetCityHurt.cpp)
	UpdateAnims(Dt);

	bAnySees = false;
	bNearArrest = false;
	for (int32 i = Cops.Num() - 1; i >= 0 && !bInside; --i)
	{
		FSunsetCop& C = Cops[i];
		if (!IsValid(C.Car)) { Cops.RemoveAt(i); continue; }
		DriveCop(C, Dt);
		bAnySees |= C.bSees;
		const FVector L = C.Car->GetActorLocation();
		const float Dist = FVector::Dist(L, PlayerLoc);
		const bool bSeen = OnCamera(L + FVector(0, 0, 150));
		const bool bDone = (C.bWrecked || Wanted == 0) && CrewOut(C.Car) == 0;          // (not while its officers are still out on foot)
		if ((bDone && C.Idle > 4.f && !bSeen) || (bDone && C.Idle > 90.f && Dist > 6000.f) || (Dist > 25000.f && !bSeen)) RemoveCop(i);
	}
	if (!bInside)
	{
		UpdateOfficers(Dt);
		UpdateWanted(Dt);
	}
	UpdateHealth(Dt);
	UpdateJob(Dt);
	UpdateRadio(Real);
	UpdateEffects(Real);
	UpdateBlasts(Real);

	if (SlowMo > 0.f)
	{
		SlowMo -= Real;
		if (SlowMo <= 0.f)
		{
			UGameplayStatics::SetGlobalTimeDilation(W, 1.f);
			if (CustodyKind != 0) StartCustody(PC);
			else PC->ResetIgnoreMoveInput();
		}
	}

	Hud.Money = Money;
	Hud.Wanted = Wanted;
	Hud.bSeen = bAnySees;
	Hud.Health = Health;
	Hud.Armour = Armour;
	Hud.Ammo = Mag[Weapon];
	Hud.Spare = Spare[Weapon];
	Hud.bShowAmmo = Weapon >= 1 && Weapon <= 4;
	Hud.Grenades = Grenades;
	Hud.bHostage = Hostage.IsValid();
	Hud.bDucking = bDucking;
	Hud.bCrosshair = bOnFoot;
	{
		static const TCHAR* Names[6] = { TEXT("FISTS"), TEXT("PISTOL"), TEXT("SUBMACHINE GUN"), TEXT("SHOTGUN"), TEXT("ROCKET LAUNCHER"), TEXT("KNIFE") };
		Hud.Weapon = Names[FMath::Clamp(Weapon, 0, 5)];
	}
	Hud.bReloading = Reload > 0.f;
	Hud.bOnFoot = bOnFoot;
	Hud.bAiming = bAiming;
	if (HoldUp >= 0.f)
	{
		Hud.Progress = HoldUp / (bBankJob ? BankJobSeconds : HoldUpSeconds);
		Hud.ProgressText = bBankJob ? TEXT("The bank job: keep the gun on the teller") : TEXT("Holding up the place: stay close");
	}
	else if (BustTime > 0.05f) { Hud.Progress = BustTime / BustSeconds; Hud.ProgressText = TEXT("Police: \"Get on the ground!\"  Move to get away"); }
	else if (Robbing >= 0) { Hud.Progress = FMath::Clamp(RobTime / FMath::Max(0.1f, RobNeed), 0.f, 1.f); Hud.ProgressText = RobNeed > 5.f ? TEXT("Cracking the safe: stay at it") : TEXT("Filling the bag"); }
	else if (Train >= 0.f) { Hud.Progress = TrainProgress(); Hud.ProgressText = TEXT("Training"); }
	else Hud.Progress = -1.f;
	Hud.bRadar = !Hud.bHelp;
	FillRadar();
	Hud.BigTime -= Real;
	Hud.SmallTime -= Real;
	Hud.Hurt = FMath::Max(0.f, Hud.Hurt - Real * 1.5f);
	UpdatePadLook(SlowMo <= 0.f);
}

// The PS controller, when the game reads it itself (SunsetCityPad.cpp): the light bar flashes red and blue while the police want you (dimmer when
// none of them can see you), pulses red when you are badly hurt, is warm white in a room and sunset orange otherwise; the five little lights under
// the touchpad count your stars. A PS5 controller's triggers push back like what is in your hands: R2 clicks like a pistol's trigger, buzzes for
// the submachine gun, is a heavy pull for the shotgun and the rocket launcher (and goes slack while reloading or empty); L2, aiming, gives a little
// with a gun out; in a car both are a light pedal. Everything is plain in menus, paused and in the cells.
void ASunsetCityDirector::UpdatePadLook(bool bPlaying)
{
	const double Now = FPlatformTime::Seconds();
	SunsetPad::FLook L;
	auto Colour = [&L](float R, float G, float B)
	{
		L.R = uint8(FMath::RoundToInt(FMath::Clamp(R, 0.f, 1.f) * 255.f));
		L.G = uint8(FMath::RoundToInt(FMath::Clamp(G, 0.f, 1.f) * 255.f));
		L.B = uint8(FMath::RoundToInt(FMath::Clamp(B, 0.f, 1.f) * 255.f));
	};
	if (Wanted > 0)
	{
		const float Bright = bAnySees ? 1.f : 0.3f;
		if (FMath::Fmod(Now, 1.0) < 0.5) Colour(Bright, 0.f, 0.f);
		else Colour(0.f, 0.08f * Bright, Bright);
	}
	else if (Health < 30.f)
	{
		// (in 12 steps, so it is not a new report every frame)
		const float Pulse = FMath::RoundToFloat((0.5f + 0.5f * FMath::Sin(float(Now) * 4.f)) * 12.f) / 12.f;
		Colour(0.25f + 0.75f * Pulse, 0.f, 0.f);
	}
	else if (InRoom >= 0) Colour(1.f, 0.72f, 0.42f);
	else Colour(1.f, 0.32f, 0.04f);
	const int32 Stars = FMath::Clamp(Wanted, 0, 5);
	L.PlayerLights = Stars > 0 ? uint8((1 << Stars) - 1) : 0x04;          // (no stars: the middle one, player 1)

	auto Push = [](SunsetPad::ETrigger Kind, uint8 Start, uint8 End, uint8 Strength, uint8 Frequency)
	{
		SunsetPad::FTrigger T;
		T.Kind = Kind; T.Start = Start; T.End = End; T.Strength = Strength; T.Frequency = Frequency;
		return T;
	};
	if (bPlaying && bInCar)
	{
		L.R2 = Push(SunsetPad::ETrigger::Feedback, 1, 0, 2, 0);          // the accelerator
		L.L2 = Push(SunsetPad::ETrigger::Feedback, 1, 0, 4, 0);          // the brake, firmer
	}
	else if (bPlaying && bOnFoot)
	{
		const bool bGun = Weapon >= 1 && Weapon <= 4;
		const bool bReady = bGun && Reload <= 0.f && Mag[Weapon] > 0;
		if (bGun) L.L2 = Push(SunsetPad::ETrigger::Feedback, 2, 0, 2, 0);
		if (bReady)
		{
			switch (Weapon)
			{
			case 1: L.R2 = Push(SunsetPad::ETrigger::Weapon, 4, 6, 5, 0); break;          // pistol: a click
			case 2: L.R2 = Push(SunsetPad::ETrigger::Vibration, 3, 0, 5, 14); break;      // submachine gun: buzzes while held
			case 3: L.R2 = Push(SunsetPad::ETrigger::Weapon, 3, 6, 8, 0); break;          // shotgun: a heavy pull
			default: L.R2 = Push(SunsetPad::ETrigger::Weapon, 2, 7, 8, 0); break;         // rocket launcher: a long, heavy pull
			}
		}
	}
	SunsetCitySetPadLook(L);
}

// ------------------------------------------------------------------------------------------------------------------------ the player

void ASunsetCityDirector::ReadPlayer(APlayerController* PC)
{
	if (PC->PlayerCameraManager)
	{
		CamLoc = PC->PlayerCameraManager->GetCameraLocation();
		CamRot = PC->PlayerCameraManager->GetCameraRotation();
		CamFov = PC->PlayerCameraManager->GetFOVAngle();
	}
	APawn* P = PC->GetPawn();
	PlayerPawn = P;
	if (!P) { bOnFoot = false; bInCar = false; bOtherPawn = true; return; }
	if (BumpWatched.Get() != P)
	{
		// (what the player walks into: SunsetCityInteriors.cpp, for the doors)
		P->OnActorHit.AddUniqueDynamic(this, &ASunsetCityDirector::PlayerBumped);
		BumpWatched = P;
	}
	PlayerLoc = P->GetActorLocation();
	PlayerVel = P->GetVelocity();
	bInCar = P->FindComponentByClass<UChaosVehicleMovementComponent>() != nullptr;
	bOtherPawn = !bInCar && P->GetClass()->GetName().Contains(TEXT("Drone"));        // (City Sample's camera drone: no shooting, no trail)
	bOnFoot = !bInCar && !bOtherPawn;
	PlayerEye = bInCar ? PlayerLoc + FVector(0, 0, 110) : P->GetPawnViewLocation();
	if (Tour.IsValid() && Tour->bAims && bOnFoot)
	{
		// (photographed from somewhere else while aiming where the player looks: SunsetCityTour.cpp)
		CamRot = PC->GetControlRotation();
		CamLoc = PlayerEye - CamRot.Vector() * 260.0 + FRotationMatrix(CamRot).GetUnitAxis(EAxis::Y) * 45.0;
	}
}

void ASunsetCityDirector::UpdateTrail()
{
	if (!PlayerPawn || bOtherPawn) return;
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetGround), false, PlayerPawn.Get());
	Q.AddIgnoredActor(this);
	const FVector From = PlayerLoc + FVector(0, 0, 50);
	if (!GetWorld()->LineTraceSingleByChannel(H, From, From - FVector(0, 0, 600), ECC_Visibility, Q)) return;
	PlayerGround = H.ImpactPoint;
	bHaveGround = true;
	if (H.ImpactNormal.Z < 0.8f) return;
	if (Trail.Num() > 0 && FVector::Dist(Trail.Last(), PlayerGround) > 6000.f)
	{
		// a jump (the drone, a restart): the way here is not known
		Trail.Reset();
		for (FSunsetCop& C : Cops) C.TrailIndex = -1;
	}
	if (Trail.Num() == 0 || FVector::Dist(Trail.Last(), PlayerGround) > 800.f)
	{
		Trail.Add(PlayerGround);
		if (Trail.Num() > 600)
		{
			Trail.RemoveAt(0, 100);
			for (FSunsetCop& C : Cops) C.TrailIndex = FMath::Max(-1, C.TrailIndex - 100);
		}
	}
}

void ASunsetCityDirector::HandleKeys(APlayerController* PC, float Real)
{
	if (Controls.Pressed(PC, ESunsetAct::Help)) Hud.bHelp = !Hud.bHelp;
	if (Controls.Pressed(PC, ESunsetAct::Graphics))
	{
		const int32 Next = FSunsetCityGraphics::Next(FSunsetCityGraphics::Saved());
		FSunsetCityGraphics::Apply(GetWorld(), Next);
		Hud.Preset = FSunsetCityGraphics::Name(Next);
		Note(FString::Printf(TEXT("Graphics: %s"), *Hud.Preset));
	}
	if (SlowMo > 0.f) return;
	if (DoorPhase >= 5) { bAiming = false; return; }          // (walking through a door: SunsetCityDoors.cpp)
	StreetKeys(PC);
	if (MenuKind != 0) return;          // (a menu has just opened)

	bAiming = bOnFoot && !PlayerDown() && Controls.Down(PC, ESunsetAct::Aim);
	CombatKeys(PC, Real);
	if (Controls.Pressed(PC, ESunsetAct::HoldUp) && !PlayerDown() && !InteriorKey(PC)) StartHoldUp(PC);          // (a door, or something inside, first)

	// aiming brings the camera in a little
	Zoom = FMath::FInterpTo(Zoom, bAiming ? 1.f : 0.f, Real, 10.f);
	if (APlayerCameraManager* Cam = PC->PlayerCameraManager)
	{
		if (Zoom > 0.002f)
		{
			if (DefaultFov <= 0.f) DefaultFov = Cam->GetFOVAngle();
			Cam->SetFOV(FMath::Lerp(DefaultFov, DefaultFov * 0.68f, Zoom));
		}
		else if (DefaultFov > 0.f) { Cam->UnlockFOV(); DefaultFov = 0.f; }
	}
}

void ASunsetCityDirector::StartHoldUp(APlayerController* PC)
{
	if (!bOnFoot || HoldUp >= 0.f || !PlayerPawn.Get()) return;
	FHitResult H;
	FString Why;
	const bool bWall = WallAhead(H, true, &Why);          // (SunsetCityInteriors.cpp: the same check as for a door)
	if (!bWall)
	{
		Note(FString::Printf(TEXT("Go right up to a building's door or shop front and press %s: with your fists to go in or buy, with a gun out to hold it up. (Door check: %s.)"),
			*Controls.Label(ESunsetAct::HoldUp), *Why));
		return;
	}
	if (Weapon == 0)
	{
		// with your fists: the shop (SunsetCityStreet.cpp)
		if (Wanted > 0) Note(TEXT("The shop will not serve you while the police are after you."));
		else
		{
			if (!bInteriors) Note(TEXT("No rooms to go into: the interiors were not set up (close the game and double-click Sunset City to see why). The shop's menu instead."));
			OpenMenu(PC, 1);
		}
		return;
	}
	const FIntPoint Cell(FMath::FloorToInt(H.ImpactPoint.X / 4000.f), FMath::FloorToInt(H.ImpactPoint.Y / 4000.f));
	const double Now = GetWorld()->GetTimeSeconds();
	if (const double* T = HeldUp.Find(Cell))
	{
		if (Now - *T < 300.0) { Note(TEXT("This place was held up a moment ago: there is nothing left. Try another street.")); return; }
	}
	HeldUp.Add(Cell, Now);
	HoldUp = 0.f;
	HoldUpAt = PlayerLoc;
	bBankJob = false;
	Say(TEXT("HOLD-UP"), TEXT("Stay close until the money is in the bag"));
}

void ASunsetCityDirector::UpdateHoldUp(float Dt)
{
	if (HoldUp < 0.f) return;
	if (!bOnFoot || FVector::Dist2D(PlayerLoc, HoldUpAt) > 450.f) { HoldUp = -1.f; bBankJob = false; Note(TEXT("You left before the money was in the bag.")); return; }
	const float Before = HoldUp;
	HoldUp += Dt;
	// (a bank's alarm brings more police, and the money in its vault is far more than a till's)
	const int32 AlarmStars = bBankJob ? 2 : 1;
	if (Before < 2.f && HoldUp >= 2.f && Wanted < AlarmStars) SetWanted(AlarmStars, bBankJob ? TEXT("The bank's alarm is ringing") : TEXT("The alarm is ringing"));
	if (HoldUp >= (bBankJob ? BankJobSeconds : HoldUpSeconds))
	{
		const int64 Got = int64(bBankJob ? FMath::RandRange(80, 250) : FMath::RandRange(6, 35)) * 100;
		AddMoney(Got);
		HoldUp = -1.f;
		if (Job == 0) ++JobCount;
		AddCharge(bBankJob ? TEXT("Bank robbery") : TEXT("Armed robbery"));
		const int32 Stars = bBankJob ? 3 : 2;
		if (Wanted < Stars) SetWanted(Stars);
		Say(TEXT("+") + Dollars(Got), bBankJob ? TEXT("The vault's money is in the bag: now get away") : TEXT("Now get away"));
		bBankJob = false;
	}
}

void ASunsetCityDirector::UpdateHealth(float Dt)
{
	SinceHurt += Dt;
	if (SinceHurt > 6.f && Health < 50.f) Health = FMath::Min(50.f, Health + 4.f * Dt);       // (on your own you get back to half)
}

void ASunsetCityDirector::Busted()
{
	if (CustodyKind != 0) return;
	CustodyKind = 1;
	++Arrests;
	// the fine: a tenth of what you have and five hundred, more for each arrest before (the lawyer is not free either)
	EndOfChase(TEXT("BUSTED"), FMath::Min<int64>(Money, 500 + Money / 10 + 250 * FMath::Min(Arrests - 1, 8)));
}

void ASunsetCityDirector::Wasted()
{
	if (CustodyKind != 0) return;
	CustodyKind = 2;
	++Deaths;
	EndOfChase(TEXT("WASTED"), FMath::Min<int64>(Money, 1000));
}

void ASunsetCityDirector::EndOfChase(const FString& Text, int64 Fine)
{
	if (Job >= 0) EndJob(false, TEXT("The job is off."));
	Armour = 0.f;
	Rumble(1.f, 0.6f, true);
	CustodyStars = Wanted;
	CustodyCharges = Charges;
	CustodyFine = Fine;
	CustodyTime = -1.f;
	bCustodyMoved = false;
	AddMoney(-Fine);
	Say(Text, Fine > 0 ? FString::Printf(TEXT("It cost you %s"), *Dollars(Fine)) : FString());
	Hud.BigTime = 4.f;
	SetWanted(0);
	Health = 100.f;
	ResetCombat();
	HoldUp = -1.f;
	bBankJob = false;
	BustTime = 0.f;
	SlowMo = CustodyKind == 2 ? 3.4f : 2.5f;          // (long enough to see yourself go down)
	UGameplayStatics::SetGlobalTimeDilation(GetWorld(), CustodyKind == 2 ? 0.34f : 0.25f);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) PC->SetIgnoreMoveInput(true);
}

// ------------------------------------------------------------------------------------------------------------------------ the cells, the hospital

// What a chase is for, from the reasons the wanted level went up: the charge sheet at the custody desk.
void ASunsetCityDirector::AddCharge(const TCHAR* Why)
{
	static const TCHAR* Map[][2] = {
		{ TEXT("(set from the console)"), nullptr },
		{ TEXT("jeweller"), TEXT("Robbing a jeweller's") },
		{ TEXT("silent alarm"), TEXT("Burglary") },
		{ TEXT("neighbour"), TEXT("Burglary") },
		{ TEXT("alarm"), TEXT("Armed robbery") },
		{ TEXT("robbery"), TEXT("Armed robbery") },
		{ TEXT("called the police"), TEXT("Firing a gun in the street") },
		{ TEXT("saw you shoot"), TEXT("Firing a gun in the street") },
		{ TEXT("shot at the police"), TEXT("Shooting at the police") },
		{ TEXT("Officer down"), TEXT("Killing a police officer") },
		{ TEXT("officer"), TEXT("Attacking a police officer") },
		{ TEXT("police car"), TEXT("Wrecking a police car") },
		{ TEXT("Murder"), TEXT("Murder") },
		{ TEXT("Assault"), TEXT("Assault") },
		{ TEXT("explosion"), TEXT("Causing an explosion") },
		{ TEXT("Hostage"), TEXT("Taking a hostage") },
	};
	const FString W(Why);
	FString Charge;
	bool bFound = false;
	for (const auto& M : Map)
	{
		if (!W.Contains(M[0])) continue;
		bFound = true;
		if (M[1]) Charge = M[1];
		break;
	}
	if (!bFound) { Charge = W; int32 Colon; if (Charge.FindChar(TEXT(':'), Colon)) Charge.LeftInline(Colon); }
	if (!Charge.IsEmpty() && Charges.Num() < 6) Charges.AddUnique(Charge);
}

// The slow-motion moment is over: the screen goes dark and the custody desk (or the hospital) takes over. The police cars go, the people who were
// fighting calm down, and behind the dark screen you are taken back to where the game began.
void ASunsetCityDirector::StartCustody(APlayerController* PC)
{
	const bool bJail = CustodyKind == 1;
	CustodyTime = 0.f;
	CustodyLength = bJail ? FMath::Min(7.f + 1.5f * float(CustodyStars) + 0.5f * float(FMath::Min(Arrests - 1, 8)), 18.f) : 6.f;
	bCustodyMoved = false;
	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);
	Trail.Reset();
	for (FSunsetPerson& P : People) P.bFighting = false;
	if (Bodies.IsValid()) for (FSunsetBody& B : Bodies->All) if (B.Mind == SunsetHurt::Fights) { B.Mind = SunsetHurt::Runs; B.MindFor = 8.f; }
	FightNear = -100.f;
	ShotsHeard = 0;
	CallDelay = -1.f;
	Charges.Reset();
	SaveProgress();

	Hud.CustodyLines.Reset();
	if (bJail)
	{
		Hud.CustodyTitle = TEXT("CENTRAL CUSTODY");
		Hud.CustodyLines.Add(FString::Printf(TEXT("Arrest number %d.  Booked after a %d-star chase."), Arrests, FMath::Max(1, CustodyStars)));
		Hud.CustodyLines.Add(TEXT(""));
		Hud.CustodyLines.Add(TEXT("CHARGES"));
		if (CustodyCharges.Num() == 0) Hud.CustodyLines.Add(TEXT("Resisting arrest"));
		for (const FString& C : CustodyCharges) Hud.CustodyLines.Add(C);
		Hud.CustodyLines.Add(TEXT(""));
		const int32 Days = 1 + 2 * FMath::Max(1, CustodyStars) + FMath::Min(Arrests - 1, 10);
		Hud.CustodyLines.Add(FString::Printf(TEXT("Held for %d days.  Fine and costs: %s"), Days, *Dollars(CustodyFine)));
		Hud.CustodyLines.Add(TEXT("Your guns are given back to you as you leave, loaded."));
	}
	else
	{
		Hud.CustodyTitle = TEXT("GENERAL HOSPITAL");
		Hud.CustodyLines.Add(TEXT("Brought in by ambulance.  Patched up and discharged."));
		Hud.CustodyLines.Add(TEXT(""));
		Hud.CustodyLines.Add(FString::Printf(TEXT("Hospital bill: %s"), *Dollars(CustodyFine)));
		Hud.CustodyLines.Add(FString::Printf(TEXT("Times you have been brought in: %d"), Deaths));
	}
}

void ASunsetCityDirector::UpdateCustody(APlayerController* PC, float Real)
{
	CustodyTime += Real;
	const float Fade = 0.6f;
	// behind the dark screen: taken to where the game began, and held still there while the city around it loads
	if (!bCustodyMoved && CustodyTime >= Fade)
	{
		bCustodyMoved = true;
		EndInteriorNow();          // (busted or wasted in a room: out of it, behind the dark screen)
		bCustodyFar = InArea >= 0;
		CustodyWait = 0.f;
		LeaveArea();          // (in a town: you are let out in the city)
		for (int32 i = Cops.Num() - 1; i >= 0; --i) RemoveCop(i);
		for (int32 i = Officers.Num() - 1; i >= 0; --i) RemoveOfficer(i);
		ACharacter* Ch = Cast<ACharacter>(PlayerPawn.Get());
		StandUpNow(Ch);
		if (Ch && bHaveHome)
		{
			// (a home in a town is too far: then where the game began)
			const bool bCity = bHaveCity && AreaAt(HomeLoc) >= 0;
			const FRotator OutRot = bCity ? CityRot : HomeRot;
			CustodyTo = bCity ? CityLoc : HomeLoc;
			Ch->TeleportTo(CustodyTo, OutRot);
			PC->SetControlRotation(OutRot);
			if (UCharacterMovementComponent* CM = Ch->GetCharacterMovement()) { CM->StopMovementImmediately(); CM->DisableMovement(); }
		}
	}
	// walk out early (after a few seconds): Enter, Space, the left mouse button or the controller's bottom face button
	const bool bSkip = PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::SpaceBar)
		|| PC->WasInputKeyJustPressed(EKeys::LeftMouseButton) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom);
	const float SkipAfter = 3.5f;
	if (bSkip && CustodyTime > SkipAfter) CustodyTime = FMath::Max(CustodyTime, CustodyLength - Fade);

	if (bCustodyFar && bCustodyMoved && CustodyTime > CustodyLength - Fade)
	{
		// (back from a town: not before there is a street to stand on)
		CustodyWait += Real;
		if (CustodyWait > 40.f || GroundThere(CustodyTo)) bCustodyFar = false;
		else CustodyTime = CustodyLength - Fade;
	}

	Hud.Custody = FMath::Clamp(CustodyTime / FMath::Max(0.1f, CustodyLength), 0.f, 1.f);
	Hud.CustodyAlpha = FMath::Clamp(CustodyTime / Fade, 0.f, 1.f) * FMath::Clamp((CustodyLength - CustodyTime) / Fade, 0.f, 1.f);
	const TCHAR* Button = Controls.bPs ? TEXT("Cross") : TEXT("A");
	Hud.CustodyFoot = CustodyTime > SkipAfter ? FString::Printf(TEXT("Enter, Space or %s: %s"), Button, CustodyKind == 1 ? TEXT("walk out") : TEXT("leave"))
		: FString(CustodyKind == 1 ? TEXT("Being processed...") : TEXT("Being treated..."));
	Hud.Wanted = 0;
	Hud.Progress = -1.f;
	Hud.Hurt = 0.f;
	Hud.Health = Health;
	Hud.Money = Money;
	if (CustodyTime < CustodyLength) return;

	// out again
	const bool bJail = CustodyKind == 1;
	CustodyKind = 0;
	CustodyTime = -1.f;
	Hud.Custody = -1.f;
	Hud.CustodyAlpha = 0.f;
	if (ACharacter* Ch = Cast<ACharacter>(PlayerPawn.Get()))
		if (UCharacterMovementComponent* CM = Ch->GetCharacterMovement()) CM->SetMovementMode(MOVE_Walking);
	PC->ResetIgnoreMoveInput();
	PC->ResetIgnoreLookInput();
	Say(bJail ? TEXT("RELEASED") : TEXT("DISCHARGED"), bJail ? TEXT("Keep your head down for a while") : TEXT("Try not to come back"));
}

// Rounds and grenades are kept between games (a magazine of 6 and 36 spare stay that way), so a restart is not a free refill.
void ASunsetCityDirector::LoadProgress()
{
	if (!GConfig) return;
	FString V;
	if (GConfig->GetString(Section, TEXT("Ammo"), V, GGameUserSettingsIni))
	{
		TArray<FString> P;
		V.ParseIntoArray(P, TEXT(","), true);
		if (P.Num() >= 13)
		{
			for (int32 i = 0; i < 6; ++i)
			{
				Mag[i] = FMath::Max(0, FCString::Atoi(*P[i]));
				Spare[i] = FMath::Max(-1, FCString::Atoi(*P[6 + i]));
			}
			Grenades = FMath::Clamp(FCString::Atoi(*P[12]), 0, 20);
		}
	}
	GConfig->GetInt(Section, TEXT("Arrests"), Arrests, GGameUserSettingsIni);
	int32 SavedArmour = 0;
	GConfig->GetInt(Section, TEXT("Armour"), SavedArmour, GGameUserSettingsIni);
	Armour = float(FMath::Clamp(SavedArmour, 0, 100));
	GConfig->GetInt(Section, TEXT("Radio"), RadioStation, GGameUserSettingsIni);
	RadioStation = FMath::Clamp(RadioStation, -1, 2);
	GConfig->GetInt(Section, TEXT("Deaths"), Deaths, GGameUserSettingsIni);
	Arrests = FMath::Max(0, Arrests);
	Deaths = FMath::Max(0, Deaths);
	SavedSig = 0;
}

// Whether what happens is kept for the next time: not while the game photographs itself (SunsetCityTour.cpp), which robs banks and changes clothes
// on the player's own save.
bool ASunsetCityDirector::Keeps() const
{
	return GConfig && !Tour.IsValid();
}

// City Sample's own list of keys, over the left of the screen from the start and again with every car, put away: this game has its own (F1 or H), and
// two lists that do not agree are worse than none. (By name: this plugin does not link to City Sample's code.)
void ASunsetCityDirector::QuietCitySample(APlayerController* PC)
{
	if (!PC) return;
	for (UActorComponent* C : PC->GetComponents())
	{
		if (!C) continue;
		UFunction* Shown = C->FindFunction(TEXT("IsControlsOverlayActive"));
		UFunction* Away = Shown ? C->FindFunction(TEXT("RemoveControlsOverlay")) : nullptr;
		const FBoolProperty* Says = Shown ? CastField<FBoolProperty>(Shown->GetReturnProperty()) : nullptr;
		alignas(16) uint8 Room[64] = {};
		if (!Away || !Says || Shown->ParmsSize > int32(sizeof(Room)) || Away->ParmsSize > 0) continue;
		C->ProcessEvent(Shown, Room);
		if (Says->GetPropertyValue_InContainer(Room)) C->ProcessEvent(Away, nullptr);
	}
}

void ASunsetCityDirector::SaveProgress()
{
	if (!Keeps()) return;
	int32 Sig = Grenades * 31 + Weapon + Arrests * 7919 + Deaths * 104729 + FMath::RoundToInt(Armour) * 613 + (RadioStation + 1) * 1999;
	for (int32 i = 0; i < 6; ++i) Sig = Sig * 17 + Mag[i] * 3 + Spare[i];
	if (Sig == SavedSig) return;
	SavedSig = Sig;
	FString V;
	for (int32 i = 0; i < 6; ++i) V += FString::Printf(TEXT("%d,"), Mag[i]);
	for (int32 i = 0; i < 6; ++i) V += FString::Printf(TEXT("%d,"), Spare[i]);
	V += FString::Printf(TEXT("%d"), Grenades);
	GConfig->SetString(Section, TEXT("Ammo"), *V, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("Arrests"), Arrests, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("Deaths"), Deaths, GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("Armour"), FMath::RoundToInt(Armour), GGameUserSettingsIni);
	GConfig->SetInt(Section, TEXT("Radio"), RadioStation, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void ASunsetCityDirector::AddMoney(int64 Amount)
{
	Money = FMath::Max<int64>(0, Money + Amount);
	if (Keeps())
	{
		GConfig->SetString(Section, TEXT("Money"), *LexToString(Money), GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

// ------------------------------------------------------------------------------------------------------------------------ the police

void ASunsetCityDirector::SetWanted(int32 Stars, const TCHAR* Why)
{
	Stars = FMath::Clamp(Stars, 0, 5);
	if (Stars == Wanted) return;
	if (Stars > Wanted)
	{
		LastStarUp = GetWorld()->GetTimeSeconds();
		Unseen = 0.f;
		if (Wanted == 0) SpawnTimer = 2.f;
	}
	const bool bUp = Stars > Wanted;
	Wanted = Stars;
	if (Why) Note(Why);
	if (bUp && Why) AddCharge(Why);
	if (Stars == 0) Charges.Reset();
	if (bUp && bSearched && PoliceCarClasses.Num() == 0) Note(TEXT("No car was found for the police: see the log, or name one with sc.PoliceCar"));
}

void ASunsetCityDirector::FindPoliceCars()
{
	// A car named in the console or on the command line (-ExecCmds="sc.PoliceCar /Game/...") comes first.
	const FString Named = CVarScPoliceCar.GetValueOnGameThread();
	if (!Named.IsEmpty())
	{
		UClass* C = LoadObject<UClass>(nullptr, *Named);
		if (C && C->IsChildOf(APawn::StaticClass())) { PoliceCarClasses.Add(C); bSearched = true; return; }
		UE_LOG(LogTemp, Warning, TEXT("Sunset City: sc.PoliceCar %s is not a pawn class; looking for City Sample's cars instead."), *Named);
	}
	IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	if (AR.IsLoadingAssets()) return;          // (still reading the project's files: try again in a few seconds)
	bSearched = true;

	// City Sample's drivable cars are blueprints whose names end in _Sandbox (or that come from its vehicle class); cars before
	// trucks, vans and buses, and nothing that is only a parent of others.
	FARFilter F;
	F.ClassPaths.Add(UBlueprint::StaticClass()->GetClassPathName());
	F.PackagePaths.Add(TEXT("/Game"));
	F.bRecursivePaths = true;
	TArray<FAssetData> Found;
	AR.GetAssets(F, Found);
	TArray<TPair<int32, FString>> Ranked;
	for (const FAssetData& A : Found)
	{
		const FString N = A.AssetName.ToString();
		FString Parent;
		A.GetTagValue(FName(TEXT("NativeParentClass")), Parent);
		const bool bSandbox = N.EndsWith(TEXT("_Sandbox"));
		const bool bVehicle = Parent.Contains(TEXT("WheeledVehiclePawn")) || Parent.Contains(TEXT("VehicleBase"));
		if (!bSandbox && !bVehicle) continue;
		if (N.Contains(TEXT("Base")) || N.Contains(TEXT("Parent")) || N.Contains(TEXT("Template")) || N.Contains(TEXT("Drone"))) continue;
		int32 Score = bSandbox ? 0 : 10;
		if (N.Contains(TEXT("Truck")) || N.Contains(TEXT("Bus")) || N.Contains(TEXT("Van")) || N.Contains(TEXT("Bike")) || N.Contains(TEXT("Moto"))) Score += 5;
		Ranked.Add(TPair<int32, FString>(Score, A.GetObjectPathString() + TEXT("_C")));
	}
	Ranked.Sort([](const TPair<int32, FString>& X, const TPair<int32, FString>& Y) { return X.Key != Y.Key ? X.Key < Y.Key : X.Value < Y.Value; });
	int32 Tried = 0;
	for (const TPair<int32, FString>& R : Ranked)
	{
		if (PoliceCarClasses.Num() >= 4 || ++Tried > 10) break;
		UClass* C = LoadObject<UClass>(nullptr, *R.Value);
		if (C && C->IsChildOf(APawn::StaticClass()) && !C->HasAnyClassFlags(CLASS_Abstract))
		{
			PoliceCarClasses.Add(C);
			UE_LOG(LogTemp, Log, TEXT("Sunset City: police car %s"), *R.Value);
		}
	}
	if (PoliceCarClasses.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("Sunset City: no drivable cars found for the police (looked for blueprints ending in _Sandbox). Name one with sc.PoliceCar."));
	}
}

void ASunsetCityDirector::UpdateWanted(float Dt)
{
	if (!bSearched)
	{
		SearchRetry -= Dt;
		if (SearchRetry <= 0.f) { SearchRetry = 5.f; FindPoliceCars(); }
	}
	// gunfire that people hear: after a few shots, someone calls the police
	ShotsDecay += Dt;
	if (ShotsDecay > 20.f) ShotsHeard = 0;
	if (CallDelay >= 0.f)
	{
		CallDelay -= Dt;
		if (CallDelay < 0.f && Wanted == 0) SetWanted(1, TEXT("Someone called the police"));
	}
	// the police coming: more cars for more stars
	static const int32 CarsFor[6] = { 0, 1, 2, 3, 4, 6 };
	int32 Active = 0;
	for (const FSunsetCop& C : Cops) if (!C.bWrecked && IsValid(C.Car)) ++Active;
	SpawnTimer -= Dt;
	if (Wanted > 0 && PoliceCarClasses.Num() > 0 && SpawnTimer <= 0.f && Active < FMath::Min(CarsFor[Wanted], CVarScMaxCops.GetValueOnGameThread()))
	{
		SpawnTimer = SpawnCop() ? 3.5f : 1.f;
	}
	if (Wanted == 0) { BustTime = 0.f; return; }
	// out of their sight long enough, and they lose you
	if (bAnySees) Unseen = 0.f; else Unseen += Dt;
	if (Unseen > 10.f + 4.f * Wanted)
	{
		SetWanted(0);
		Say(TEXT("YOU LOST THEM"));
		return;
	}
	// standing still next to a police car that has stopped by you: arrested
	if (bNearArrest && bOnFoot && PlayerVel.Size2D() < 250.f && !Hostage.IsValid()) BustTime += Dt;
	else BustTime = FMath::Max(0.f, BustTime - Dt * 0.7f);
	if (BustTime > BustSeconds) Busted();
}

bool ASunsetCityDirector::SpawnCop()
{
	FVector Loc;
	FRotator Rot;
	if (!PlaceForCop(Loc, Rot)) return false;
	const TSubclassOf<APawn> Cls = PoliceCarClasses[FMath::RandRange(0, PoliceCarClasses.Num() - 1)];
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;
	APawn* Car = GetWorld()->SpawnActor<APawn>(Cls, Loc, Rot, P);
	if (!Car) return false;
	UChaosVehicleMovementComponent* M = Car->FindComponentByClass<UChaosVehicleMovementComponent>();
	if (!M)
	{
		UE_LOG(LogTemp, Warning, TEXT("Sunset City: %s has no Chaos vehicle movement, so it cannot be a police car."), *Cls->GetName());
		Car->Destroy();
		PoliceCarClasses.Remove(Cls);
		return false;
	}
	if (!Car->GetController()) Car->SpawnDefaultController();
	M->SetRequiresControllerForInputs(false);
	if (UPrimitiveComponent* R = Cast<UPrimitiveComponent>(Car->GetRootComponent())) R->WakeAllRigidBodies();
	FSunsetCop& C = Cops.AddDefaulted_GetRef();
	C.Car = Car;
	C.Move = M;
	C.ShotTimer = FMath::FRandRange(1.f, 2.f);
	DressCop(C);
	return true;
}

bool ASunsetCityDirector::GroundAt(const FVector& Near, FVector& Out) const
{
	FHitResult H;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetCopGround), false, PlayerPawn.Get());
	Q.AddIgnoredActor(this);
	if (!GetWorld()->LineTraceSingleByChannel(H, Near + FVector(0, 0, 300), Near - FVector(0, 0, 800), ECC_Visibility, Q)) return false;
	if (H.ImpactNormal.Z < 0.85f || Cast<APawn>(H.GetActor()) || UnderSea(H.ImpactPoint)) return false;
	Out = H.ImpactPoint;
	return true;
}

bool ASunsetCityDirector::RoomForCar(const FVector& Ground, const FRotator& Facing) const
{
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetCopRoom), false, this);
	return !GetWorld()->OverlapBlockingTestByProfile(Ground + FVector(0, 0, 115), Facing.Quaternion(), TEXT("Vehicle"), FCollisionShape::MakeBox(FVector(280.f, 120.f, 70.f)), Q)
		&& Clear(Ground + FVector(0, 0, 200), Ground + FVector(0, 0, 1200));         // (open sky above: not under a building)
}

bool ASunsetCityDirector::PlaceForCop(FVector& OutLoc, FRotator& OutRot) const
{
	// Back along the way the player came, 90 to 200 m by road, where the camera cannot see: the police arrive the way you went.
	float Path = 0.f;
	for (int32 i = Trail.Num() - 1; i > 0; --i)
	{
		Path += FVector::Dist(Trail[i], Trail[i - 1]);
		if (Path < 9000.f) continue;
		if (Path > 20000.f) break;
		const FVector& T = Trail[i - 1];
		if (FVector::Dist(T, PlayerLoc) < 5000.f || OnCamera(T + FVector(0, 0, 150))) continue;
		FVector G;
		if (!GroundAt(T, G)) continue;
		FRotator R = (Trail[i] - Trail[i - 1]).GetSafeNormal2D().Rotation();
		R.Pitch = 0.f; R.Roll = 0.f;
		if (!RoomForCar(G, R)) continue;
		OutLoc = G + FVector(0, 0, 60);
		OutRot = R;
		return true;
	}
	// Otherwise somewhere round about at the player's level, out of sight, with open sky above.
	const float Level = bHaveGround ? PlayerGround.Z : PlayerLoc.Z - 90.f;
	for (int32 t = 0; t < 24; ++t)
	{
		const float A = FMath::FRand() * 2.f * PI, D = FMath::FRandRange(6000.f, 11000.f);
		FVector G;
		if (!GroundAt(FVector(PlayerLoc.X + FMath::Cos(A) * D, PlayerLoc.Y + FMath::Sin(A) * D, Level), G)) continue;
		if (FMath::Abs(G.Z - Level) > 600.f || OnCamera(G + FVector(0, 0, 150))) continue;
		FRotator R = (PlayerLoc - G).GetSafeNormal2D().Rotation();
		R.Pitch = 0.f; R.Roll = 0.f;
		if (!RoomForCar(G, R)) continue;
		OutLoc = G + FVector(0, 0, 60);
		OutRot = R;
		return true;
	}
	return false;
}

void ASunsetCityDirector::DressCop(FSunsetCop& Cop)
{
	APawn* Car = Cop.Car;
	USceneComponent* Root = Car->GetRootComponent();
	const FBox B = Car->CalculateComponentsBoundingBoxInLocalSpace(true);
	const float Top = B.IsValid ? float(B.Max.Z) : 150.f;
	const float X = B.IsValid ? float(B.GetCenter().X - B.GetExtent().X * 0.1) : 0.f;

	// the light bar: a dark base with a red half and a blue half that light up
	auto Part = [&](const FVector& Rel, const FVector& Scale, UMaterialInterface* Mat)
	{
		UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(Car);
		M->SetStaticMesh(Cube);
		M->SetMobility(EComponentMobility::Movable);
		M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		M->SetupAttachment(Root);
		M->SetRelativeLocation(Rel);
		M->SetRelativeScale3D(Scale);
		if (Mat) M->SetMaterial(0, Mat);
		M->RegisterComponent();
		return M;
	};
	Part(FVector(X, 0, Top + 3.f), FVector(0.32f, 1.3f, 0.06f), Tint(Glow, Car, FLinearColor(0.01f, 0.01f, 0.012f)));
	UMaterialInstanceDynamic* Red = Tint(Glow, Car, FLinearColor(0.3f, 0.01f, 0.01f));
	UMaterialInstanceDynamic* Blue = Tint(Glow, Car, FLinearColor(0.01f, 0.03f, 0.3f));
	Part(FVector(X, -32.f, Top + 10.f), FVector(0.25f, 0.6f, 0.09f), Red)->SetCastShadow(false);
	Part(FVector(X, 32.f, Top + 10.f), FVector(0.25f, 0.6f, 0.09f), Blue)->SetCastShadow(false);
	Cop.Lamps.Add(Red);
	Cop.Lamps.Add(Blue);

	// and the light they throw on the street and the buildings round about
	for (int32 i = 0; i < 2; ++i)
	{
		UPointLightComponent* L = NewObject<UPointLightComponent>(Car);
		L->SetMobility(EComponentMobility::Movable);
		L->SetupAttachment(Root);
		L->SetRelativeLocation(FVector(X, i == 0 ? -45.f : 45.f, Top + 30.f));
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(0.f);
		L->SetLightColor(i == 0 ? FLinearColor(1.f, 0.04f, 0.02f) : FLinearColor(0.05f, 0.2f, 1.f));
		L->SetAttenuationRadius(2500.f);
		L->SetSourceRadius(12.f);
		L->SetCastShadows(false);
		L->RegisterComponent();
		Cop.Lights.Add(L);
	}

	Cop.Siren = NewObject<USunsetCitySynth>(Car);
	Cop.Siren->Setup(true, true, 25000.f);
	Cop.Siren->SetupAttachment(Root);
	Cop.Siren->RegisterComponent();
	Cop.Siren->Start();
	Cop.Gun = NewObject<USunsetCitySynth>(Car);
	Cop.Gun->Setup(false, true, 15000.f);
	Cop.Gun->SetupAttachment(Root);
	Cop.Gun->RegisterComponent();
	Cop.Gun->Start();
}

void ASunsetCityDirector::DriveCop(FSunsetCop& Cop, float Dt)
{
	APawn* Car = Cop.Car;
	UChaosVehicleMovementComponent* M = Cop.Move;
	const FVector L = Car->GetActorLocation();
	const float Dist = FVector::Dist(L, PlayerLoc);
	const float Speed = M ? M->GetForwardSpeed() : 0.f;
	if (!Cop.bWrecked && Car->GetActorUpVector().Z < 0.3f) WreckCop(Cop);           // (on its side or its roof)
	const bool bChasing = Wanted > 0 && !Cop.bWrecked;

	// lights: two quick red flashes, then two blue
	Cop.Flash += Dt;
	const float T = FMath::Fmod(Cop.Flash, 0.8f);
	const bool bRed = bChasing && (T < 0.07f || (T > 0.14f && T < 0.21f));
	const bool bBlue = bChasing && ((T > 0.4f && T < 0.47f) || (T > 0.54f && T < 0.61f));
	if (Cop.Lights.Num() == 2)
	{
		Cop.Lights[0]->SetIntensity(bRed ? 2500.f : 0.f);
		Cop.Lights[1]->SetIntensity(bBlue ? 3200.f : 0.f);
	}
	if (Cop.Lamps.Num() == 2)
	{
		if (Cop.Lamps[0]) Cop.Lamps[0]->SetVectorParameterValue(TEXT("Color"), bRed ? FLinearColor(80.f, 3.f, 1.5f) : FLinearColor(0.3f, 0.01f, 0.01f));
		if (Cop.Lamps[1]) Cop.Lamps[1]->SetVectorParameterValue(TEXT("Color"), bBlue ? FLinearColor(3.f, 12.f, 100.f) : FLinearColor(0.01f, 0.03f, 0.3f));
	}
	if (Cop.Siren) Cop.Siren->SetSiren(bChasing);

	if (!bChasing || !M)
	{
		if (M) { M->SetThrottleInput(0.f); M->SetBrakeInput(0.f); M->SetSteeringInput(0.f); M->SetHandbrakeInput(true); }
		Cop.Idle += Dt;
		Cop.bSees = false;
		return;
	}
	Cop.Idle = 0.f;
	if (Cop.Dropped > 0)
	{
		// its officers are out on foot (SunsetCityOfficers.cpp): parked, lights on, until they are back in
		M->SetThrottleInput(0.f); M->SetBrakeInput(0.f); M->SetSteeringInput(0.f); M->SetHandbrakeInput(true);
		Cop.bSees = false;
		return;
	}

	// can they see you? (a clear line from the car's roof to your head: walls, buildings and other cars are in the way)
	Cop.bSees = !bOtherPawn && Dist < 9000.f && Clear(L + FVector(0, 0, 140), PlayerEye, Car, PlayerPawn.Get());
	if (Cop.bSees && Dist < 900.f && FMath::Abs(Speed) < 300.f) bNearArrest = true;

	// where to drive: straight at you when you are close and in sight; otherwise along the way you went
	FVector Target = PlayerLoc;
	const bool bDirect = Cop.bSees && Dist < 4000.f;
	if (!bDirect && Trail.Num() > 1)
	{
		const int32 From = Cop.TrailIndex < 0 ? 0 : FMath::Max(0, Cop.TrailIndex - 4);
		const int32 To = Cop.TrailIndex < 0 ? Trail.Num() - 1 : FMath::Min(Trail.Num() - 1, Cop.TrailIndex + 25);
		int32 Best = From;
		double BestD = 1e30;
		for (int32 i = From; i <= To; ++i)
		{
			const double D = FVector::DistSquared2D(Trail[i], L);
			if (D < BestD) { BestD = D; Best = i; }
		}
		if (BestD < FMath::Square(3500.0))
		{
			Cop.TrailIndex = Best;
			float Ahead = 1500.f + FMath::Max(0.f, Speed) * 0.5f;
			int32 k = Best;
			while (k + 1 < Trail.Num() && Ahead > 0.f) { Ahead -= FVector::Dist2D(Trail[k], Trail[k + 1]); ++k; }
			Target = (k == Trail.Num() - 1) ? PlayerLoc : Trail[k];
		}
		else
		{
			Target = Trail[Best];          // (off the way: back onto it first)
			Cop.TrailIndex = -1;
		}
	}

	const FVector Local = Car->GetActorTransform().InverseTransformVectorNoScale(Target - L);
	const float Ang = FMath::Atan2(float(Local.Y), float(Local.X));
	float Steer = FMath::Clamp(Ang * 1.8f, -1.f, 1.f);

	// feelers ahead: steer round what is in the way
	const FVector Fwd = Car->GetActorForwardVector(), Right = Car->GetActorRightVector();
	const float Look = FMath::Clamp(FMath::Abs(Speed) * 0.9f, 700.f, 2400.f);
	const FVector Eye = L + FVector(0, 0, 70) + Fwd * 260.f;
	auto Free = [&](const FVector& D)
	{
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetFeeler), false, Car);
		Q.AddIgnoredActor(this);
		if (PlayerPawn.Get()) Q.AddIgnoredActor(PlayerPawn.Get());
		FHitResult H;
		return GetWorld()->LineTraceSingleByChannel(H, Eye, Eye + D * Look, ECC_Visibility, Q) ? H.Distance / Look : 1.f;
	};
	const float C0 = Free(Fwd), CL = Free((Fwd - Right * 0.45f).GetSafeNormal()), CR = Free((Fwd + Right * 0.45f).GetSafeNormal());
	Steer += (CR - CL) * 1.2f;
	if (C0 < 0.5f) Steer += (CR >= CL ? 1.f : -1.f) * (0.5f - C0) * 3.f;
	Steer = FMath::Clamp(Steer, -1.f, 1.f);

	// speed: fast on the straight, slower into turns and towards what is in the way, and pull up next to you
	float Desired = FMath::Lerp(2600.f, 700.f, FMath::Clamp(FMath::Abs(Ang) / 1.2f, 0.f, 1.f));
	Desired = FMath::Min(Desired, 600.f + 2800.f * C0);
	if (bDirect) Desired = FMath::Min(Desired, FMath::Max(0.f, (Dist - 650.f) * 1.1f));
	float Throttle = 0.f, Brake = 0.f;
	if (Speed < Desired - 100.f) Throttle = FMath::Clamp((Desired - Speed) / 700.f, 0.35f, 1.f);
	else if (Speed > Desired + 250.f) Brake = FMath::Clamp((Speed - Desired) / 900.f, 0.2f, 1.f);

	// turning round when you are behind, and backing out when stuck
	if (Cop.ReverseTime <= 0.f)
	{
		if (FMath::Abs(Ang) > 2.f && Speed < 600.f && Dist > 900.f) { Cop.ReverseTime = 1.4f; Cop.ReverseSteer = Ang > 0.f ? -1.f : 1.f; }
		if (Throttle > 0.3f && FMath::Abs(Speed) < 80.f) Cop.StuckTime += Dt; else Cop.StuckTime = FMath::Max(0.f, Cop.StuckTime - Dt);
		if (Cop.StuckTime > 1.6f) { Cop.ReverseTime = 1.5f; Cop.ReverseSteer = Steer > 0.f ? -1.f : 1.f; Cop.StuckTime = 0.f; }
	}
	if (Cop.ReverseTime > 0.f)
	{
		Cop.ReverseTime -= Dt;
		Throttle = 0.f;
		Brake = 1.f;            // (a stopped car's brake is reverse)
		Steer = Cop.ReverseSteer;
	}
	M->SetHandbrakeInput(false);
	M->SetThrottleInput(Throttle);
	M->SetBrakeInput(Brake);
	M->SetSteeringInput(Steer);

	// from two stars they shoot, when they can see you
	if (Wanted >= 2 && Cop.bSees && Dist < 4500.f && SlowMo <= 0.f)
	{
		Cop.ShotTimer -= Dt;
		if (Cop.ShotTimer <= 0.f)
		{
			Cop.ShotTimer = FMath::FRandRange(0.6f, 1.3f) * (1.3f - 0.1f * Wanted);
			CopShoots(Cop);
		}
	}
}

void ASunsetCityDirector::CopShoots(FSunsetCop& Cop)
{
	const FVector L = Cop.Car->GetActorLocation();
	const FVector From = L + FVector(0, 0, 135) + (PlayerEye - L).GetSafeNormal2D() * 140.f;
	const FVector Aim = PlayerEye - FVector(0, 0, 25);
	if (!Clear(From, Aim, Cop.Car.Get(), PlayerPawn.Get())) return;               // never through a wall
	if (Hostage.IsValid()) { if (FMath::FRand() < 0.2f) Note(TEXT("Police: \"Let them go! Nobody has to get hurt!\"")); return; }      // (they hold fire while you have a hostage)
	const float Dist = FVector::Dist(From, Aim);
	float Chance = 0.18f + 0.42f * (1.f - FMath::Clamp(Dist / 4500.f, 0.f, 1.f));
	if (bInCar) Chance *= 0.6f;
	if (PlayerVel.Size() > 500.f) Chance *= 0.6f;
	const bool bHits = FMath::FRand() < Chance;
	FVector End = Aim;
	if (!bHits)
	{
		const FVector Dir = (Aim - From).GetSafeNormal();
		FVector Side = FVector::CrossProduct(Dir, FVector::UpVector).GetSafeNormal();
		if (Side.IsNearlyZero()) Side = FVector::RightVector;
		const FVector Up = FVector::CrossProduct(Side, Dir);
		const float A = FMath::FRand() * 2.f * PI;
		End = Aim + (Side * FMath::Cos(A) + Up * FMath::Sin(A)) * FMath::FRandRange(120.f, 260.f);
		End = From + (End - From).GetSafeNormal() * (Dist + 3000.f);
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetCopMiss), false, Cop.Car.Get());
		Q.AddIgnoredActor(this);
		Q.bReturnPhysicalMaterial = true;
		FHitResult H;
		if (GetWorld()->LineTraceSingleByChannel(H, From, End, ECC_Visibility, Q)) { End = H.ImpactPoint; HitMark(H); }
	}
	Tracer(From, End, false);
	MuzzleFlash(1, nullptr, From, (End - From).Rotation());
	if (!GunSound(1, From) && Cop.Gun) Cop.Gun->Bang(0.9f);
	if (bHits) HurtMe((bInCar ? 4.f : 7.f) * (bDucking || bRolling ? 0.5f : 1.f), (End - From).GetSafeNormal() * 300.0, End, SunsetHurt::Shot);
}

void ASunsetCityDirector::WreckCop(FSunsetCop& Cop)
{
	Cop.bWrecked = true;
	Cop.Health = 0;
	for (UPointLightComponent* L : Cop.Lights) if (L) L->SetIntensity(0.f);
	if (Cop.Siren) Cop.Siren->SetSiren(false);
	if (Cop.Move) { Cop.Move->SetThrottleInput(0.f); Cop.Move->SetHandbrakeInput(true); }
	Note(TEXT("Police car out of action"));
	if (Wanted > 0) AddCharge(TEXT("Wrecking a police car"));
	if (Wanted > 0 && GetWorld()->GetTimeSeconds() - LastStarUp > 15.f) SetWanted(Wanted + 1);
}

void ASunsetCityDirector::RemoveCop(int32 Index)
{
	if (IsValid(Cops[Index].Car)) Cops[Index].Car->Destroy();
	Cops.RemoveAt(Index);
}

FSunsetCop* ASunsetCityDirector::CopOf(const AActor* Actor)
{
	if (!Actor) return nullptr;
	for (FSunsetCop& C : Cops) if (C.Car.Get() == Actor) return &C;
	return nullptr;
}

// ------------------------------------------------------------------------------------------------------------------------ effects and looking

void ASunsetCityDirector::Tracer(const FVector& From, const FVector& To, bool bPlayer)
{
	FSunsetTracer* T = nullptr;
	for (FSunsetTracer& X : Tracers) if (X.Life <= 0.f) { T = &X; break; }
	if (!T)
	{
		if (Tracers.Num() >= 24) T = &Tracers[0];
		else
		{
			T = &Tracers.AddDefaulted_GetRef();
			UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
			M->SetStaticMesh(Cube);
			M->SetMobility(EComponentMobility::Movable);
			M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			M->SetCastShadow(false);
			M->SetupAttachment(GetRootComponent());
			M->SetUsingAbsoluteLocation(true);
			M->SetUsingAbsoluteRotation(true);
			M->SetUsingAbsoluteScale(true);
			if (UMaterialInstanceDynamic* D = Tint(GlowAdd, this, FLinearColor(30.f, 18.f, 8.f))) M->SetMaterial(0, D);
			M->SetVisibility(false);
			M->RegisterComponent();
			UPointLightComponent* L = NewObject<UPointLightComponent>(this);
			L->SetMobility(EComponentMobility::Movable);
			L->SetupAttachment(GetRootComponent());
			L->SetUsingAbsoluteLocation(true);
			L->SetIntensityUnits(ELightUnits::Candelas);
			L->SetIntensity(0.f);
			L->SetLightColor(FLinearColor(1.f, 0.72f, 0.4f));
			L->SetAttenuationRadius(900.f);
			L->SetCastShadows(false);
			L->RegisterComponent();
			T->Mesh = M;
			T->Light = L;
		}
	}
	T->From = From;
	T->To = To;
	T->Life = 0.07f;
	if (T->Mesh) T->Mesh->SetVisibility(true);
	if (T->Light)
	{
		T->Light->SetWorldLocation(From + (To - From).GetSafeNormal() * 30.f);
		T->Light->SetIntensity(bPlayer ? 4000.f : 2500.f);        // the muzzle flash
	}
}

void ASunsetCityDirector::UpdateEffects(float Real)
{
	for (FSunsetTracer& T : Tracers)
	{
		if (T.Life <= 0.f) continue;
		T.Life -= Real;
		if (T.Life <= 0.f)
		{
			if (T.Mesh) T.Mesh->SetVisibility(false);
			if (T.Light) T.Light->SetIntensity(0.f);
			continue;
		}
		// a short bright streak flying from the gun to where the bullet went
		const float K = 1.f - T.Life / 0.07f;
		const FVector D = T.To - T.From;
		const float Len = D.Size();
		const float Streak = FMath::Min(Len, 700.f);
		const FVector Dir = D / FMath::Max(1.f, Len);
		const FVector Mid = T.From + Dir * (K * (Len - Streak) + Streak * 0.5f);
		if (T.Mesh)
		{
			T.Mesh->SetWorldLocationAndRotation(Mid, Dir.Rotation());
			T.Mesh->SetWorldScale3D(FVector(Streak / 100.f, 0.012f, 0.012f));
		}
		if (T.Light && K > 0.5f) T.Light->SetIntensity(0.f);
	}
}

void ASunsetCityDirector::Say(const FString& Big, const FString& Small)
{
	Hud.Big = Big;
	Hud.BigTime = 3.f;
	if (!Small.IsEmpty()) Note(Small);
}

void ASunsetCityDirector::Note(const FString& Small)
{
	Hud.Small = Small;
	Hud.SmallTime = 4.f;
}

bool ASunsetCityDirector::Clear(const FVector& A, const FVector& B, const AActor* Ignore1, const AActor* Ignore2) const
{
	FCollisionQueryParams Q(SCENE_QUERY_STAT(SunsetSight), false, this);
	if (Ignore1) Q.AddIgnoredActor(Ignore1);
	if (Ignore2) Q.AddIgnoredActor(Ignore2);
	FHitResult H;
	return !GetWorld()->LineTraceSingleByChannel(H, A, B, ECC_Visibility, Q);
}

bool ASunsetCityDirector::OnCamera(const FVector& At) const
{
	const FVector V = At - CamLoc;
	const float D = V.Size();
	if (D < 1.f) return true;
	const float Half = FMath::DegreesToRadians(FMath::Min(85.f, CamFov * 0.5f + 15.f));
	if (FVector::DotProduct(V / D, CamRot.Vector()) < FMath::Cos(Half)) return false;
	return Clear(CamLoc, At, PlayerPawn.Get());
}
