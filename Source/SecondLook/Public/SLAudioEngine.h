#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SLAudioEngine.generated.h"

class USoundWaveProcedural;
class UAudioComponent;

UENUM(BlueprintType)
enum class ESLAudioBus : uint8
{
	Master   UMETA(DisplayName = "Master"),
	SFX      UMETA(DisplayName = "SFX"),
	Ambience UMETA(DisplayName = "Ambience"),
	UI       UMETA(DisplayName = "UI"),
	Voice    UMETA(DisplayName = "Voice")
};

UENUM(BlueprintType)
enum class ESLProceduralSfx : uint8
{
	FlashlightClick,
	DoorCreak,
	FootstepWood,
	FloorboardCreak,
	UiTick,
	HouseAmbience,
	HeartbeatPulse
};

/**
 * Spatial procedural audio synthesizer, wall/door occlusion tracer, and perceptual bus mixer (-1 dBTP cap).
 */
UCLASS()
class SECONDLOOK_API USLAudioEngine : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr float MaxPeakHeadroomLinear = 0.89125f; // -1.0 dBTP headroom ceiling
	static constexpr int32 SampleRateHz = 48000;

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Audio")
	void SetBusSlider(ESLAudioBus Bus, float Slider01);

	UFUNCTION(BlueprintPure, Category = "SecondLook|Audio")
	float GetBusGain(ESLAudioBus Bus) const;

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Audio")
	void StartHouseAmbience(UWorld* World);

	UFUNCTION(BlueprintCallable, Category = "SecondLook|Audio")
	void PlaySpatialCue(UWorld* World, ESLProceduralSfx Cue, const FVector& SourceLoc, const FVector& ListenerLoc, float VolumeScale = 1.0f);

	/** Computes spatial occlusion factor in [0.18, 1.0] across world geometry between Listener and Source. */
	static float ComputeOcclusionFactor(const UWorld* World, const FVector& ListenerLoc, const FVector& SourceLoc, bool bAllowUnoccludedBypass = false);

	/** Converts perceptual slider [0,1] using gain*gain curve and clamps to <= -1 dBTP. */
	static float SliderToLinearGain(float Slider01);

	/** Synthesizes bounded 16-bit PCM sample array (zero NaNs, normalized <= -1 dBTP, optional occluded LPF). */
	static bool SynthesizeSfxPcm16(ESLProceduralSfx Cue, TArray<int16>& OutPcm, int32& OutPeakAbs, bool bOccludedLpf = false);

private:
	TMap<ESLAudioBus, float> BusSliders = {
		{ ESLAudioBus::Master, 0.85f },
		{ ESLAudioBus::SFX, 0.90f },
		{ ESLAudioBus::Ambience, 0.72f },
		{ ESLAudioBus::UI, 0.80f },
		{ ESLAudioBus::Voice, 0.90f }
	};

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> AmbienceComp;

	UPROPERTY(Transient)
	TObjectPtr<USoundWaveProcedural> AmbienceWave;

	static USoundWaveProcedural* BuildProceduralWave(UObject* Outer, ESLProceduralSfx Cue, bool bLooping, bool bOccludedLpf = false);
};
