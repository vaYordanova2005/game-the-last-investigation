#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "DustMotesComponent.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * The dust hanging in the air: soft specks a millimetre or so across, and now and then a fibre, carried
 * all together by the slow currents of the room's air. They are invisible until something lights them,
 * which is exactly the point: the lantern and each lightning flash pick them out and the air stops
 * reading as empty. They are laid round the eye and kept to the room's volume, since nobody can see a
 * speck like that across a room; as he walks, the ones he leaves behind come round in front of him.
 *
 * Instanced meshes rather than Niagara because particle systems are Content Browser assets and
 * this project is built entirely from code.
 */
UCLASS(ClassGroup = (Gameplay), meta = (BlueprintSpawnableComponent))
class UDustMotesComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDustMotesComponent();

	/**
	 * Volume the motes fill, in the owner's local space.
	 *
	 * Must be called before the owner's BeginPlay, not from inside it: AActor::BeginPlay
	 * dispatches BeginPlay to every registered component before it returns, so by the time an
	 * owner's own BeginPlay body runs, the motes have already been scattered. The owner is
	 * spawned deferred, so Configure() is the place.
	 */
	void ConfigureVolume(const FVector& InExtent, const FVector& InCenter);

	/** Pushed in each frame by the storm so a gust visibly stirs the room's air. */
	void SetWindStrength(float InWind) { WindStrength = InWind; }

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Motes;

	/** Its light: the lantern's place and glow are given to it every frame. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Lit;
	float Glow = 1.f;

	TArray<FVector> Positions;
	TArray<float> Phases;
	/** Its width, how long it is for that width, and which way a fibre lies. */
	TArray<float> Sizes;
	TArray<float> Lengths;
	TArray<float> Turns;

	/** Scratch buffer for the per-frame instance update, kept alive so the tick allocates nothing. */
	TArray<FTransform> Transforms;
	TArray<float> Strengths;

	FVector Extent = FVector(400.f, 325.f, 170.f);
	FVector Center = FVector(0.f, 0.f, 170.f);

	FRandomStream Random;
	float ElapsedTime = 0.f;
	float WindStrength = 0.f;

	UPROPERTY(EditAnywhere, Category = "Dust")
	int32 MoteCount = 1500;

	/** Baseline sink rate, cm a second. Dust this fine hangs; the currents carry it more than it falls. */
	UPROPERTY(EditAnywhere, Category = "Dust")
	float FallSpeed = 0.5f;
};
