// City Sample's own crowd and traffic, from underneath (SunsetCityMass.h).
#include "SunsetCityMass.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "MassActorSubsystem.h"
#include "MassCommandBuffer.h"
#include "MassCommands.h"
#include "MassEntityManager.h"
#include "MassEntitySubsystem.h"
#include "UObject/UObjectGlobals.h"

namespace SunsetMass
{
	namespace
	{
		// The table, and this actor's entry in it (false: it has none; it was not Mass that made it).
		bool EntryOf(UWorld* World, const AActor* Who, FMassEntityManager*& OutAll, FMassEntityHandle& OutEntry)
		{
			UMassActorSubsystem* Actors = World ? World->GetSubsystem<UMassActorSubsystem>() : nullptr;
			UMassEntitySubsystem* Table = World ? World->GetSubsystem<UMassEntitySubsystem>() : nullptr;
			if (!Actors || !Table || !Who) return false;
			OutAll = &Table->GetMutableEntityManager();
			OutEntry = Actors->GetEntityHandleFromActor(Who);
			return OutEntry.IsSet() && OutAll->IsEntityValid(OutEntry);
		}
	}

	void NoDriver(UWorld* World, const AActor* Car)
	{
		// (what City Sample keeps about a car's driver: which of its people it is comes first, in one byte, and 255 is nobody. Its module is not
		// one this one is built on, so it is found by name, and left alone if it is not the size it was)
		static const TCHAR* Kept = TEXT("/Script/MassTraffic.MassTrafficDriverVisualizationFragment");
		const UScriptStruct* Seat = FindObject<UScriptStruct>(nullptr, Kept);
		FMassEntityManager* All = nullptr;
		FMassEntityHandle Entry;
		if (!Seat || Seat->GetStructureSize() != 8 || !EntryOf(World, Car, All, Entry)) return;
		All->Defer().PushCommand<FMassDeferredSetCommand>([Entry, Seat](FMassEntityManager& Now)
		{
			if (!Now.IsEntityActive(Entry)) return;
			const FStructView Who = Now.GetFragmentDataStruct(Entry, Seat);
			if (Who.IsValid()) *Who.GetMemory() = 255;
		});
	}

	bool LetGo(UWorld* World, const AActor* Person)
	{
		FMassEntityManager* All = nullptr;
		FMassEntityHandle Entry;
		if (!EntryOf(World, Person, All, Entry)) return false;
		All->Defer().DestroyEntity(Entry);
		return true;
	}
}
