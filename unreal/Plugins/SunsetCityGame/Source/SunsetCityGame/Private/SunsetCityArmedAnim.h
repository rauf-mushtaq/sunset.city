// The player's animation while a gun is in hand: Lyra's armed idle, jogging in four directions (blended by which way the player moves
// relative to where they face), aiming down the sights while the right mouse is held, and shots, reloads and the rest played over the upper
// body. Written in C++ (no animation blueprint): the director swaps the character's own animation for this one when a gun comes out, and
// back when it goes away or the player gets into a car.
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "SunsetCityArmedAnim.generated.h"

class UAnimSequenceBase;

// The animations for the gun in hand (any of them may be missing: the forward jog stands in for the other directions).
struct FSunsetArmedSet
{
	UAnimSequenceBase* Idle = nullptr;
	UAnimSequenceBase* Aim = nullptr;
	UAnimSequenceBase* Dir[4] = { nullptr, nullptr, nullptr, nullptr };          // forward, back, left, right
};

struct FSunsetArmedProxy : public FAnimInstanceProxy
{
	FSunsetArmedProxy() {}
	FSunsetArmedProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}

	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	FSunsetArmedSet Anims;
	UAnimSequenceBase* Action = nullptr;
	float ActionTime = 0.f, ActionLength = 0.f;
	float IdleTime = 0.f, Phase = 0.f, Move = 0.f, Heading = 0.f, AimAlpha = 0.f;
};

UCLASS(Transient, NotBlueprintable)
class USunsetArmedAnim : public UAnimInstance
{
	GENERATED_BODY()

public:
	// set by the director on the game thread
	FSunsetArmedSet Anims;
	bool bAiming = false;
	UAnimSequenceBase* PendingAction = nullptr;
	UPROPERTY() TArray<TObjectPtr<UAnimSequenceBase>> Keep;          // (keeps what is played loaded)

	void PlayAction(UAnimSequenceBase* Anim);

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override { return new FSunsetArmedProxy(this); }
};
