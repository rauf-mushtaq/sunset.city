// The game's own people at work: you, the police, whoever stands behind a counter, the customers. Who they are, what they can be and what they wear is
// a table (SunsetCityCast.h); each of them is one of Epic's MetaHumans made for the game (/Game/MetaHumans/<Name>), dressed out of City Sample's wardrobe.
//
// They are made ready one after another in the background as the game starts (UpdateCast calls UpdateMade): first loaded, then their clothes made up on
// someone of City Sample's out of sight, then the two put together (SunsetCityPeople.cpp: MadePerson, BeginCast, Dressed). The one you play is loaded
// before the game shows. Whoever is needed sooner comes first. On a PC without them nothing changes: everybody is one of City Sample's.
#include "SunsetCityCast.h"
#include "SunsetCityDirector.h"
#include "SunsetCityPeople.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"

static TAutoConsoleVariable<int32> CVarScMade(TEXT("sc.Made"), 1,
	TEXT("The game's own people (Epic's MetaHumans) as you, the police, the clerks and the customers (1), or everybody from City Sample's crowd (0)."));

namespace SunsetCastGame
{
	const FLinearColor PoliceNavy(0.0085f, 0.0110f, 0.0210f, 1.f);          // (nearly black, as the real thing is)
	const FLinearColor GuardGrey(0.0230f, 0.0235f, 0.0250f, 1.f);
	const FLinearColor ShoeBlack(0.0060f, 0.0060f, 0.0065f, 1.f);

	// Someone dressed for something, as one number.
	static int32 KeyOf(int32 Member, int32 Outfit, bool bUniform) { return Member * 64 + Outfit + (bUniform ? 32 : 0); }
	static int32 MemberOf(int32 Key) { return Key / 64; }
	static int32 OutfitIn(int32 Key) { return Key % 32; }
	static bool InUniform(int32 Key) { return (Key % 64) >= 32; }

	static FString NameOf(int32 Member) { return FString(UTF8_TO_TCHAR(SunsetCast::Members[Member].Name)); }
	static FString PackageOf(int32 Member) { return TEXT("/Game/MetaHumans/") + NameOf(Member) + TEXT("/BP_") + NameOf(Member); }
	static FString ClassOf(int32 Member) { return PackageOf(Member) + TEXT(".BP_") + NameOf(Member) + TEXT("_C"); }

	// What someone wears, the Which-th of what they have: their work clothes first (if they have a job), then what they wear when off.
	static int32 ClothesOf(int32 Member, int32& Which)
	{
		const SunsetCast::FMember& M = SunsetCast::Members[Member];
		const bool bWork = M.Job != SunsetCast::You && M.Job != SunsetCast::Folk;
		const int32 Many = bWork ? 4 : 3;
		Which = ((Which % Many) + Many) % Many;
		if (bWork && Which == 0) return KeyOf(Member, SunsetCast::OutfitOf(Member, M.Job), SunsetCast::Uniformed(M.Job));
		return KeyOf(Member, SunsetCast::OutfitOf(Member, SunsetCast::Folk, bWork ? Which - 1 : Which), false);
	}
}

// Which of them this PC has (they are made on it, or copied to it: unreal/tools/workshop).
void ASunsetCityDirector::FindMade()
{
	if (MadeHere.Num() > 0) return;
	int32 Many = 0;
	for (int32 i = 0; i < SunsetCast::NumMembers; ++i)
	{
		const bool bHere = CVarScMade.GetValueOnGameThread() != 0 && FPackageName::DoesPackageExist(SunsetCastGame::PackageOf(i));
		MadeHere.Add(bHere);
		Many += bHere ? 1 : 0;
	}
	if (Many > 0) for (const int i : SunsetCast::Order())
	{
		int32 Which = 0;
		if (MadeHere[i]) MadeQueue.Add(SunsetCastGame::ClothesOf(i, Which));
	}
	UE_LOG(LogTemp, Log, TEXT("Sunset City: %d of the game's own %d people are here%s"), Many, SunsetCast::NumMembers, Many == 0 ? TEXT(" (everybody comes from City Sample's crowd)") : TEXT(""));
}

// The one you play, before the game shows (everything they are made of: a second or two).
void ASunsetCityDirector::PreloadPlayer()
{
	FindMade();
	FString Text;
	const bool bKept = FFileHelper::LoadFileToString(Text, *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SunsetCityLook.txt")));
	int32 Who = 0;
	if (bKept)
	{
		TArray<FString> F;
		Text.TrimStartAndEnd().ParseIntoArray(F, TEXT("\t"));
		if (F.Num() < 2 || !F[0].StartsWith(TEXT("sunset-person"))) return;          // (someone of the street)
		Who = SunsetCast::Find(std::string(TCHAR_TO_UTF8(*F[1])));
	}
	if (MadeHere.IsValidIndex(Who) && MadeHere[Who]) MadeKept = LoadClass<AActor>(nullptr, *SunsetCastGame::ClassOf(Who));
}

// Someone, dressed. bNow: made ready at once if they are not yet (a moment in which nothing moves); else they are asked for, and come next. Null: not
// ready, or not on this PC.
USunsetLook* ASunsetCityDirector::MadeLook(int32 Member, int32 Outfit, bool bUniform, bool bNow)
{
	FindMade();
	if (!MadeHere.IsValidIndex(Member) || !MadeHere[Member]) return nullptr;
	const int32 Key = SunsetCastGame::KeyOf(Member, Outfit, bUniform);
	if (const TObjectPtr<USunsetLook>* Had = MadeLooks.Find(Key)) return Had->Get();
	if (!bNow)
	{
		if (CastFor != Key) { MadeQueue.Remove(Key); MadeQueue.Insert(Key, 0); }
		return nullptr;
	}
	if (!MadePerson(SunsetCastGame::NameOf(Member))) return nullptr;
	MadeQueue.Remove(Key);
	return KeepMade(Key, FromWardrobe(UTF8_TO_TCHAR(SunsetCast::OrderOf(Member, Outfit).c_str())));
}

// Clothes on whoever Key is, kept. Null if they cannot be, or are not all there: nobody goes out half dressed.
USunsetLook* ASunsetCityDirector::KeepMade(int32 Key, USunsetLook* Clothes)
{
	const int32 Member = SunsetCastGame::MemberOf(Key);
	const TObjectPtr<USunsetLook>* Found = MadePeople.Find(SunsetCastGame::NameOf(Member));
	USunsetLook* Person = Found ? Found->Get() : nullptr;
	if (!Person || !Clothes) return nullptr;
	USunsetLook* Look = Dressed(Person, Clothes);
	TArray<UMeshComponent*> On;
	int32 Tops = 0, Bottoms = 0;
	for (int32 i = 1; Look && i < Look->Parts.Num(); ++i)
	{
		USkinnedMeshComponent* S = Cast<USkinnedMeshComponent>(Look->Parts[i]);
		const FString Called = S && S->GetSkinnedAsset() ? S->GetSkinnedAsset()->GetName().ToLower() : FString();
		if (Called.IsEmpty()) continue;
		for (const TCHAR* Word : { TEXT("button"), TEXT("neck"), TEXT("blazer"), TEXT("jacket"), TEXT("shirt") }) if (Called.Contains(Word)) { ++Tops; break; }
		for (const TCHAR* Word : { TEXT("jeans"), TEXT("slacks"), TEXT("skirt"), TEXT("trousers") }) if (Called.Contains(Word)) { ++Bottoms; break; }
		On.Add(S);
	}
	if (Tops == 0 || Bottoms == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("Sunset City: %s has no %s on: left out"), *SunsetCastGame::NameOf(Member), Tops == 0 ? TEXT("top") : TEXT("trousers"));
		return nullptr;
	}
	Look->Member = Member;
	Look->Name = UTF8_TO_TCHAR(SunsetCast::Members[Member].Called);
	if (SunsetCastGame::InUniform(Key))
	{
		SunsetPeople::TintParts(On, SunsetCast::Members[Member].Job == SunsetCast::Guard ? SunsetCastGame::GuardGrey : SunsetCastGame::PoliceNavy, false);
		SunsetPeople::TintParts(On, SunsetCastGame::ShoeBlack, true);
	}
	MadeLooks.Add(Key, Look);
	UE_LOG(LogTemp, Log, TEXT("Sunset City: %s is ready, in outfit %d%s: %d parts (%d ready, %d to come)"), *SunsetCastGame::NameOf(Member), SunsetCastGame::OutfitIn(Key),
		SunsetCastGame::InUniform(Key) ? TEXT(", a uniform") : TEXT(""), Look->Parts.Num(), MadeLooks.Num(), MadeQueue.Num());
	return Look;
}

// The next one of them made ready. True as long as there is somebody to see to.
bool ASunsetCityDirector::UpdateMade(float Real)
{
	FindMade();
	if (MadeLoad.IsValid())
	{
		MadeWaits += Real;
		const bool bLoaded = MadeLoad->HasLoadCompleted();
		if (!bLoaded && MadeWaits < 90.f) return true;
		const FString Name = SunsetCastGame::NameOf(MadeLoading);
		if (bLoaded) MadePerson(Name);
		else { UE_LOG(LogTemp, Warning, TEXT("Sunset City: %s did not load"), *Name); MadePeople.Add(Name, nullptr); }
		MadeLoad.Reset();
		MadeLoading = -1;
		return true;          // (their clothes in the next frame)
	}
	if (MadeQueue.Num() == 0) return false;
	const int32 Key = MadeQueue[0], Member = SunsetCastGame::MemberOf(Key);
	if (MadeLooks.Contains(Key)) { MadeQueue.RemoveAt(0); return true; }
	const TObjectPtr<USunsetLook>* Person = MadePeople.Find(SunsetCastGame::NameOf(Member));
	if (!Person)
	{
		MadeWaits = 0.f;
		MadeLoading = Member;
		MadeLoad = UAssetManager::GetStreamableManager().RequestAsyncLoad(FSoftObjectPath(SunsetCastGame::ClassOf(Member)));
		if (!MadeLoad.IsValid()) { MadePeople.Add(SunsetCastGame::NameOf(Member), nullptr); MadeLoading = -1; }
		return true;
	}
	MadeQueue.RemoveAt(0);
	if (!Person->Get()) return true;
	if (BeginCast(UTF8_TO_TCHAR(SunsetCast::OrderOf(Member, SunsetCastGame::OutfitIn(Key)).c_str()))) CastFor = Key;
	return true;
}

// Someone for a job somewhere: none of those in Worn, nor you; the same one for the same Seed. Null: nobody who could (then from City Sample's crowd), or,
// with bComing, they are on their way.
USunsetLook* ASunsetCityDirector::PickMade(int32 InJob, uint32 Seed, const TArray<USunsetLook*>& Worn, bool& bComing)
{
	bComing = false;
	FindMade();
	const SunsetCast::EJob What = SunsetCast::EJob(InJob);
	std::vector<bool> There(size_t(SunsetCast::NumMembers), false), Taken(size_t(SunsetCast::NumMembers), false);
	const auto Take = [&Taken](const USunsetLook* L) { if (L && L->Member >= 0 && L->Member < SunsetCast::NumMembers) Taken[size_t(L->Member)] = true; };
	for (const USunsetLook* L : Worn) Take(L);
	Take(PlayerLook);
	const auto KeyFor = [&](int32 i)
	{
		const bool bUniform = SunsetCast::Uniformed(What);
		return SunsetCastGame::KeyOf(i, SunsetCast::OutfitOf(i, What, int32(Seed % 3u)), bUniform);
	};
	// (for the police whoever is ready will do; for a place it is always the same one, who is waited for)
	bool bAnyReady = false;
	for (int32 i = 0; i < SunsetCast::NumMembers; ++i)
	{
		if (!MadeHere[i]) continue;
		const TObjectPtr<USunsetLook>* Known = MadePeople.Find(SunsetCastGame::NameOf(i));
		if (Known && !Known->Get()) continue;          // (they did not load)
		There[size_t(i)] = true;
		bAnyReady |= SunsetCast::CanBe(i, What) && !Taken[size_t(i)] && MadeLooks.Contains(KeyFor(i));
	}
	if (bAnyReady && (What == SunsetCast::Police || What == SunsetCast::Folk))
		for (int32 i = 0; i < SunsetCast::NumMembers; ++i) if (There[size_t(i)] && !MadeLooks.Contains(KeyFor(i))) There[size_t(i)] = false;
	const int Who = SunsetCast::Pick(What, Seed, There, Taken);
	if (Who < 0) return nullptr;
	const int32 Key = KeyFor(Who);
	USunsetLook* Look = MadeLook(Who, SunsetCastGame::OutfitIn(Key), SunsetCastGame::InUniform(Key), false);
	bComing = Look == nullptr;
	return Look;
}

// Which of them somebody in the game is (-1: none).
int32 ASunsetCityDirector::WhoIs(const AActor* A) const
{
	if (A) for (const FName& T : A->Tags)
	{
		const FString S = T.ToString();
		if (S.StartsWith(TEXT("SunsetWho_"))) return FCString::Atoi(*S + 10);
	}
	return -1;
}

// ------------------------------------------------------------------------------------------------------------------------ you

// You as one of them, in the Which-th of their clothes.
bool ASunsetCityDirector::WearMade(int32 Member, int32 Which)
{
	if (Member < 0 || Member >= SunsetCast::NumMembers) return false;
	const int32 Key = SunsetCastGame::ClothesOf(Member, Which);
	USunsetLook* Look = MadeLook(Member, SunsetCastGame::OutfitIn(Key), SunsetCastGame::InUniform(Key), true);
	if (!Look || !WearLook(Look)) return false;
	WornWhich = Which;
	return true;
}

// What is kept of it between games: who, and in which clothes. ("-": the player City Sample came with, because you asked for them.)
FString ASunsetCityDirector::MadeText() const
{
	if (!PlayerLook) return TEXT("sunset-person\t-\t0\n");
	if (PlayerLook->Member < 0) return FString();
	return FString::Printf(TEXT("sunset-person\t%s\t%d\n"), *SunsetCastGame::NameOf(PlayerLook->Member), WornWhich);
}

// ... and put on again. Nothing kept: Ace, the man. False: it was somebody of the street (SunsetCityPeople.cpp reads that).
bool ASunsetCityDirector::LoadMade(const FString& Text, bool bKept)
{
	int32 Member = 0, Which = 0;
	if (bKept)
	{
		TArray<FString> F;
		Text.TrimStartAndEnd().ParseIntoArray(F, TEXT("\t"));
		if (F.Num() == 0 || !F[0].StartsWith(TEXT("sunset-person"))) return false;
		if (F.Num() < 2 || F[1] == TEXT("-")) return true;
		Member = SunsetCast::Find(std::string(TCHAR_TO_UTF8(*F[1])));
		Which = F.Num() > 2 ? FCString::Atoi(*F[2]) : 0;
	}
	FindMade();
	if (!MadeHere.IsValidIndex(Member) || !MadeHere[Member]) Member = MadeHere[0] ? 0 : 1;
	if (MadeHere[Member] && !WearMade(Member, Which)) UE_LOG(LogTemp, Warning, TEXT("Sunset City: %s could not be put on"), *SunsetCastGame::NameOf(Member));
	return true;
}
