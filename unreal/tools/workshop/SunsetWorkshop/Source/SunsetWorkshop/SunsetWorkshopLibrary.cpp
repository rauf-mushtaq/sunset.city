#include "SunsetWorkshopLibrary.h"

#include "MetaHumanBodyType.h"
#include "MetaHumanCharacter.h"
#include "MetaHumanCharacterBodyIdentity.h"
#include "MetaHumanCharacterEditorSubsystem.h"
#include "Modules/ModuleManager.h"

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
