#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "StoppedClockComponent.generated.h"

/**
 * Marks the dial of a stopped clock whose hands can be read (every one in the house stands at half
 * past three, the study safe's code). It sits at the middle of the dial with its +X out of the face.
 * The detective's eye finds it (ADetectiveCharacter::UpdateClockGlance): looked at squarely from
 * near enough, with nothing in between, for a moment, and he thinks a line about the time. Faces
 * that cannot be read (face down, hands fallen off) get none.
 */
UCLASS()
class THELASTINVESTIGATION_API UStoppedClockComponent : public USceneComponent
{
	GENERATED_BODY()

public:
	/** Puts a marker on Parent, in its own frame (its scale applies to Location and Radius). */
	static UStoppedClockComponent* AddTo(USceneComponent* Parent, const FVector& Location, const FRotator& Rotation, float DialRadius);

	/** Every marker registered now. */
	static const TArray<TWeakObjectPtr<UStoppedClockComponent>>& All();

	/** The dial's radius in world centimetres. */
	float GetWorldRadius() const { return DialRadius * GetComponentScale().GetAbsMax(); }

	/** The dial's radius in the parent's units. */
	float DialRadius = 10.f;

protected:
	virtual void OnRegister() override;
	virtual void OnUnregister() override;
};
