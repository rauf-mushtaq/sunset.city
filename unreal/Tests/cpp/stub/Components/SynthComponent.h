#pragma once
class USynthComponent { public: USynthComponent(const FObjectInitializer&) {} virtual ~USynthComponent() {} int32 NumChannels = 1; bool bAutoActivate = true; bool bAllowSpatialization = true;
protected: virtual bool Init(int32&) { return true; } virtual int32 OnGenerateAudio(float* OutAudio, int32 NumSamples) = 0; };
