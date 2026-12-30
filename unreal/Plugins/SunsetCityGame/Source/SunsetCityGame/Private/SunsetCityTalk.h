// A conversation under way (SunsetCityTalk.cpp plays it, SunsetCityHud.cpp shows it, SunsetCityTalkData.h has the words).
#pragma once

#include "CoreMinimal.h"
#include "SunsetCityTalkLogic.h"

class ACharacter;

enum class ESunsetTalkStage : uint8
{
	None,
	They,          // they are saying something
	Pick,          // your turn: what can be said is on the screen
	You,           // you are saying it
};

struct FSunsetTalk
{
	ESunsetTalkStage Stage = ESunsetTalkStage::None;
	int32 Which = -1;                            // (SunsetTalkData::Talks)
	TWeakObjectPtr<ACharacter> Who;
	bool bStreet = false;                        // someone in the street, and not behind a counter
	bool bSits = false;
	FIntPoint Place = FIntPoint::ZeroValue;      // (where it is, by the 40 m square of its door)

	int32 Part = -1, Ask = -1, Choice = -1, Line = -1;
	int32 NextPart = -1, NextAsk = -1;           // where it goes when this has been said (both -1: it is over)
	float Time = 0.f, Length = 0.f, Whole = 0.f;          // into this line, how long it is, and since the beginning
	std::vector<int> Offered;                    // (SunsetTalkData::Choices)
	int32 Cursor = 0;
	bool bMouse = false;                         // (picking with the mouse: its pointer is shown)
	FVector2D MouseAt = FVector2D(-1.0, -1.0);
	TMap<int32, int32> SaidLast;                 // a list of lines (its first) -> the one of them said last: kept from one conversation to the next
	SunsetTalk::FFacts Facts;
	bool bBought = false;
	int32 Mood = 0;                              // (in the street: 0 kind, 1 busy, 2 nervous, 3 looking for trouble)
	int32 Stars = 0;                             // how wanted you were when it began
	int32 Shift = 0;                             // a shift to start when it is over (SunsetLife::EJob)
	bool bFight = false, bFlee = false;

	// how they stand, and the hands and the head going with the words
	float WhoYaw = 0.f, MyYaw = 0.f;
	float NextGesture = 0.f;
	int32 LastGesture = -1;

	// the camera: over your shoulder at them (0) or over theirs at you (1), always on the same side of the line between you
	int32 Shot = -1;
	float Side = -1.f, Fov = 34.f, Drift = 0.f;
	FVector CamAt = FVector::ZeroVector, Aim = FVector::ZeroVector;
	float AimAcross = 0.f;                       // (how far off the middle of the picture their face is, in half widths: to the left below 0)

	// what was bought, put on the counter and picked up
	float PropTime = -1.f;
	FVector PropAt = FVector::ZeroVector;

	bool IsOn() const { return Stage != ESunsetTalkStage::None; }
};
