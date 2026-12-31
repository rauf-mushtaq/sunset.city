#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SunsetWorkshopLibrary.generated.h"

class UMetaHumanCharacter;
class USkeletalMesh;
class UTexture2D;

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

	/** Draws in the skin that clothes cover, by a centimetre or so (the trunk, the arms down to the wrists, the legs down to the ankles), so that it cannot come
	 *  through City Sample's clothes in a step or a bend: a MetaHuman's thighs are a little rounder than the bodies those were cut for. The neck, the upper chest,
	 *  the hands and the feet stay as they are. Once only for each body. Gives a line on what was done. */
	UFUNCTION(BlueprintCallable, Category = "Sunset City|Workshop")
	static FString TuckBody(USkeletalMesh* Body, float Share = 1.f);

	/** Makes the feet as narrow, as low and as short as City Sample's shoes are inside: a MetaHuman stands on bare, flat feet, and the toes come through the leather.
	 *  The ankle over the shoe stays as it is. Once only for each body. */
	UFUNCTION(BlueprintCallable, Category = "Sunset City|Workshop")
	static FString TuckFeet(USkeletalMesh* Body, float Share = 1.f);

	/** Socks: the skin's own pictures are painted over from the toes up to High cm above the ankle's joint. Colour: the skin's colours; Surface: its shine (may be none). */
	UFUNCTION(BlueprintCallable, Category = "Sunset City|Workshop")
	static FString PaintSocks(USkeletalMesh* Body, UTexture2D* Colour, UTexture2D* Surface, FLinearColor Wool, float High = 14.f);
};
