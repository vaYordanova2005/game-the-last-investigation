#include "KeypadTones.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"
#include "TimerManager.h"

namespace
{
	constexpr int32 KeypadSampleRate = 44100;

	/** One tone into Samples: a square-ish wave (a cheap piezo), its ends ramped so it does not click. */
	void KeypadAddTone(TArray<int16>& Samples, float Hz, float Seconds, float Level)
	{
		const int32 Count = FMath::RoundToInt(Seconds * KeypadSampleRate);
		const int32 Ramp = FMath::Min(Count / 4, KeypadSampleRate / 400);
		for (int32 i = 0; i < Count; ++i)
		{
			const float T = static_cast<float>(i) / KeypadSampleRate;
			const float Phase = FMath::Sin(2.f * PI * Hz * T);
			// Clipped sine: between a sine and a square, the buzz of a small speaker behind a plate.
			const float Wave = FMath::Clamp(Phase * 2.2f, -1.f, 1.f);
			float Env = 1.f;
			if (i < Ramp)
			{
				Env = static_cast<float>(i) / Ramp;
			}
			else if (i > Count - Ramp)
			{
				Env = static_cast<float>(Count - i) / Ramp;
			}
			Samples.Add(static_cast<int16>(Wave * Env * Level * 32767.f));
		}
	}

	void KeypadAddSilence(TArray<int16>& Samples, float Seconds)
	{
		Samples.AddZeroed(FMath::RoundToInt(Seconds * KeypadSampleRate));
	}
}

void KeypadTones::Play(const UObject* WorldContext, ETone Tone)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}

	TArray<int16> Samples;
	switch (Tone)
	{
	case ETone::Press:
		KeypadAddTone(Samples, 2300.f, 0.055f, 0.16f);
		break;
	case ETone::Wrong:
		KeypadAddTone(Samples, 330.f, 0.16f, 0.22f);
		KeypadAddSilence(Samples, 0.07f);
		KeypadAddTone(Samples, 330.f, 0.24f, 0.22f);
		break;
	case ETone::Right:
		KeypadAddTone(Samples, 1400.f, 0.09f, 0.17f);
		KeypadAddSilence(Samples, 0.03f);
		KeypadAddTone(Samples, 2100.f, 0.16f, 0.17f);
		break;
	}
	const float Seconds = static_cast<float>(Samples.Num()) / KeypadSampleRate;

	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(GetTransientPackage());
	Wave->SetSampleRate(KeypadSampleRate);
	Wave->NumChannels = 1;
	Wave->Duration = Seconds;
	Wave->SoundGroup = SOUNDGROUP_Default;
	Wave->bLooping = false;
	Wave->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()), Samples.Num() * sizeof(int16));

	UAudioComponent* Audio = UGameplayStatics::SpawnSound2D(World, Wave, 1.f, 1.f, 0.f, nullptr, false, true);
	if (!Audio)
	{
		return;
	}
	// A procedural wave plays silence once its buffer is spent rather than ending by itself: stop it.
	TWeakObjectPtr<UAudioComponent> WeakAudio = Audio;
	FTimerHandle Handle;
	World->GetTimerManager().SetTimer(Handle, [WeakAudio]()
	{
		if (WeakAudio.IsValid())
		{
			WeakAudio->Stop();
		}
	}, Seconds + 0.1f, false);
}
