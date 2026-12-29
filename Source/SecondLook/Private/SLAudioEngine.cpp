#include "SLAudioEngine.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

float USLAudioEngine::SliderToLinearGain(float Slider01)
{
	const float Clamped = FMath::Clamp(Slider01, 0.0f, 1.0f);
	if (Clamped <= 0.0001f) return 0.0f;
	return FMath::Min(Clamped * Clamped, MaxPeakHeadroomLinear);
}

void USLAudioEngine::SetBusSlider(ESLAudioBus Bus, float Slider01)
{
	BusSliders.Add(Bus, FMath::Clamp(Slider01, 0.0f, 1.0f));
	if (AmbienceComp)
	{
		AmbienceComp->SetVolumeMultiplier(GetBusGain(ESLAudioBus::Ambience) * GetBusGain(ESLAudioBus::Master));
	}
}

float USLAudioEngine::GetBusGain(ESLAudioBus Bus) const
{
	const float* Val = BusSliders.Find(Bus);
	return SliderToLinearGain(Val ? *Val : 0.85f);
}

float USLAudioEngine::ComputeOcclusionFactor(const UWorld* World, const FVector& ListenerLoc, const FVector& SourceLoc, bool bAllowUnoccludedBypass)
{
	if (bAllowUnoccludedBypass)
	{
		return 1.0f;
	}
	if (!World) return 1.0f;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(SLAudioOcclusion), false);
	TArray<FHitResult> Hits;
	World->LineTraceMultiByChannel(Hits, ListenerLoc, SourceLoc, ECC_Visibility, Params);

	int32 BlockingCount = 0;
	for (const FHitResult& H : Hits)
	{
		if (H.bBlockingHit)
		{
			BlockingCount++;
		}
	}
	if (BlockingCount == 0) return 1.0f;
	if (BlockingCount == 1) return 0.42f;
	return 0.18f;
}

bool USLAudioEngine::SynthesizeSfxPcm16(ESLProceduralSfx Cue, TArray<int16>& OutPcm, int32& OutPeakAbs, bool bOccludedLpf)
{
	OutPcm.Reset();
	OutPeakAbs = 0;

	float DurationSec = 0.25f;
	switch (Cue)
	{
	case ESLProceduralSfx::FlashlightClick: DurationSec = 0.09f; break;
	case ESLProceduralSfx::DoorCreak:       DurationSec = 0.42f; break;
	case ESLProceduralSfx::FootstepWood:    DurationSec = 0.16f; break;
	case ESLProceduralSfx::FloorboardCreak: DurationSec = 0.34f; break;
	case ESLProceduralSfx::UiTick:          DurationSec = 0.06f; break;
	case ESLProceduralSfx::HouseAmbience:   DurationSec = 2.00f; break;
	case ESLProceduralSfx::HeartbeatPulse:  DurationSec = 0.36f; break;
	}

	const int32 TotalSamples = FMath::Max(64, FMath::RoundToInt(DurationSec * static_cast<float>(SampleRateHz)));
	OutPcm.SetNumUninitialized(TotalSamples);

	uint32 NoiseSeed = 0x51A7BEEFu + static_cast<uint32>(Cue) * 977u;
	auto NextNoise = [&NoiseSeed]() -> float {
		NoiseSeed = NoiseSeed * 1664525u + 1013904223u;
		return (static_cast<float>((NoiseSeed >> 16) & 0xFFFFu) / 32767.5f) - 1.0f;
	};

	const float MaxSampleScale = MaxPeakHeadroomLinear * 32767.0f;

	for (int32 i = 0; i < TotalSamples; ++i)
	{
		const float t = static_cast<float>(i) / static_cast<float>(SampleRateHz);
		const float u = static_cast<float>(i) / static_cast<float>(TotalSamples);
		float Sample = 0.0f;

		switch (Cue)
		{
		case ESLProceduralSfx::FlashlightClick:
		{
			const float Env = FMath::Exp(-t * 62.0f);
			Sample = (FMath::Sin(2.0f * PI * 1450.0f * t) * 0.55f + NextNoise() * 0.45f) * Env;
			break;
		}
		case ESLProceduralSfx::FootstepWood:
		{
			const float Env = FMath::Exp(-t * 28.0f);
			Sample = (FMath::Sin(2.0f * PI * 118.0f * t) * 0.72f + NextNoise() * 0.25f) * Env;
			break;
		}
		case ESLProceduralSfx::DoorCreak:
		{
			const float Env = FMath::Sin(PI * u);
			const float Freq = FMath::Lerp(220.0f, 340.0f, u) + FMath::Sin(t * 22.0f) * 18.0f;
			Sample = (FMath::Sin(2.0f * PI * Freq * t) * 0.65f + FMath::Sin(2.0f * PI * Freq * 2.0f * t) * 0.2f) * Env * 0.65f;
			break;
		}
		case ESLProceduralSfx::FloorboardCreak:
		{
			const float Env = FMath::Sin(PI * u) * FMath::Exp(-t * 3.0f);
			const float Freq = 165.0f + FMath::Sin(t * 14.0f) * 12.0f;
			Sample = FMath::Sin(2.0f * PI * Freq * t) * Env * 0.55f;
			break;
		}
		case ESLProceduralSfx::UiTick:
		{
			const float Env = FMath::Exp(-t * 80.0f);
			Sample = FMath::Sin(2.0f * PI * 880.0f * t) * Env * 0.5f;
			break;
		}
		case ESLProceduralSfx::HouseAmbience:
		{
			// Continuous seamless fridge hum (60 Hz + 120 Hz) + faint rainy air hiss
			const float Phase60 = 2.0f * PI * 60.0f * t;
			Sample = (FMath::Sin(Phase60) * 0.16f + FMath::Sin(Phase60 * 2.0f) * 0.08f + NextNoise() * 0.05f);
			break;
		}
		case ESLProceduralSfx::HeartbeatPulse:
		{
			const float Lub = FMath::Exp(-t * 26.0f) * FMath::Sin(2.0f * PI * 52.0f * t);
			const float T2 = FMath::Max(0.0f, t - 0.14f);
			const float Dub = (t >= 0.14f) ? FMath::Exp(-T2 * 28.0f) * FMath::Sin(2.0f * PI * 48.0f * T2) * 0.72f : 0.0f;
			Sample = (Lub + Dub) * 0.75f;
			break;
		}
		}

		if (!FMath::IsFinite(Sample))
		{
			return false;
		}

		const float Clamped = FMath::Clamp(Sample, -MaxPeakHeadroomLinear, MaxPeakHeadroomLinear);
		const int32 Quantized = FMath::RoundToInt(Clamped * 32767.0f);
		const int32 SafeQuantized = FMath::Clamp(Quantized, -FMath::RoundToInt(MaxSampleScale), FMath::RoundToInt(MaxSampleScale));
		OutPcm[i] = static_cast<int16>(SafeQuantized);
	}

	// Single-pole IIR low-pass filter for muffled wall/closed-door occlusion (Brick 2.3)
	if (bOccludedLpf && OutPcm.Num() > 1)
	{
		constexpr float CutoffHz = 1150.0f;
		const float RC = 1.0f / (2.0f * PI * CutoffHz);
		const float Dt = 1.0f / static_cast<float>(SampleRateHz);
		const float Alpha = Dt / (RC + Dt);
		float Prev = static_cast<float>(OutPcm[0]);
		for (int32 i = 1; i < OutPcm.Num(); ++i)
		{
			Prev = Prev + Alpha * (static_cast<float>(OutPcm[i]) - Prev);
			OutPcm[i] = static_cast<int16>(FMath::Clamp(FMath::RoundToInt(Prev), -FMath::RoundToInt(MaxSampleScale), FMath::RoundToInt(MaxSampleScale)));
		}
	}

	for (int32 i = 0; i < OutPcm.Num(); ++i)
	{
		OutPeakAbs = FMath::Max(OutPeakAbs, FMath::Abs(static_cast<int32>(OutPcm[i])));
	}
	return true;
}

USoundWaveProcedural* USLAudioEngine::BuildProceduralWave(UObject* Outer, ESLProceduralSfx Cue, bool bLooping, bool bOccludedLpf)
{
	TArray<int16> Pcm;
	int32 Peak = 0;
	if (!SynthesizeSfxPcm16(Cue, Pcm, Peak, bOccludedLpf) || Pcm.Num() == 0)
	{
		return nullptr;
	}

	USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(Outer);
	Wave->SetSampleRate(SampleRateHz);
	Wave->NumChannels = 1;
	Wave->Duration = bLooping ? INDEFINITELY_LOOPING_DURATION : (static_cast<float>(Pcm.Num()) / static_cast<float>(SampleRateHz));
	Wave->SoundGroup = SOUNDGROUP_Default;
	Wave->bLooping = bLooping;
	Wave->QueueAudio(reinterpret_cast<const uint8*>(Pcm.GetData()), Pcm.Num() * sizeof(int16));
	if (bLooping)
	{
		Wave->OnSoundWaveProceduralUnderflow.BindLambda([PcmCopy = MoveTemp(Pcm)](USoundWaveProcedural* OwningWave, int32 SamplesNeeded) {
			if (OwningWave && PcmCopy.Num() > 0)
			{
				OwningWave->QueueAudio(reinterpret_cast<const uint8*>(PcmCopy.GetData()), PcmCopy.Num() * sizeof(int16));
			}
		});
	}
	return Wave;
}

void USLAudioEngine::StartHouseAmbience(UWorld* World)
{
	if (!World || AmbienceComp) return;
	AmbienceWave = BuildProceduralWave(this, ESLProceduralSfx::HouseAmbience, true, false);
	if (!AmbienceWave) return;

	AmbienceComp = UGameplayStatics::SpawnSound2D(World, AmbienceWave, GetBusGain(ESLAudioBus::Ambience) * GetBusGain(ESLAudioBus::Master));
}

void USLAudioEngine::PlaySpatialCue(UWorld* World, ESLProceduralSfx Cue, const FVector& SourceLoc, const FVector& ListenerLoc, float VolumeScale)
{
	if (!World) return;
	const float Occlusion = ComputeOcclusionFactor(World, ListenerLoc, SourceLoc);
	const float Master = GetBusGain(ESLAudioBus::Master);
	const float BusGain = (Cue == ESLProceduralSfx::UiTick) ? GetBusGain(ESLAudioBus::UI) : GetBusGain(ESLAudioBus::SFX);
	const float FinalVol = FMath::Clamp(VolumeScale * Occlusion * Master * BusGain, 0.0f, MaxPeakHeadroomLinear);
	if (FinalVol <= 0.001f) return;

	const bool bApplyLpf = (Occlusion < 0.90f);
	USoundWaveProcedural* Wave = BuildProceduralWave(World, Cue, false, bApplyLpf);
	if (!Wave) return;

	const float PitchJitter = (Cue == ESLProceduralSfx::UiTick) ? 1.0f : FMath::FRandRange(0.94f, 1.06f);
	UGameplayStatics::PlaySoundAtLocation(World, Wave, SourceLoc, FinalVol, PitchJitter);
}
