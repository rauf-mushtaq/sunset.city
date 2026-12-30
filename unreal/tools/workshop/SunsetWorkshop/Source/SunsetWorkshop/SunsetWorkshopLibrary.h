#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SunsetWorkshopLibrary.generated.h"

class UMetaHumanCharacter;

/** What MetaHuman Creator's editor subsystem can do that Python cannot ask it for (unreal.SunsetWorkshopLibrary). */
UCLASS()
class USunsetWorkshopLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Gives the character one of Epic's eighteen fixed bodies ("m_tal_nrw", "f_tal_nrw", ...): the bodies City Sample's people have, so that their clothes and moves
	 *  fit. The character must be open for editing (try_add_object_to_edit). */
	UFUNCTION(BlueprintCallable, Category = "Sunset City|Workshop")
	static bool SetFixedBody(UMetaHumanCharacter* Character, const FString& Body);

	/** One line on how far the character is: its rig, its textures, its body. */
	UFUNCTION(BlueprintCallable, Category = "Sunset City|Workshop")
	static FString StateOf(UMetaHumanCharacter* Character);
};
