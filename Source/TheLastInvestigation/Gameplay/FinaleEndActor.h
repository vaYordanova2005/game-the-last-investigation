#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FinaleEndActor.generated.h"

class ADetectiveCharacter;
class AMasterBedroomActor;
class UPointLightComponent;
class UPostProcessComponent;

/**
 * Part two of the finale, through his own eyes, filmed out of the old house: red fog, the dark, the room
 * trembling; the hanged man turns to face him; he looks up into the face; he turns round to the black
 * mirror behind him. Then the cut. Short on purpose (the user, 2026-12-27).
 *
 * The voices, the reflection in the glass and the sound are laid in by Tools/make_finale_end.py, which
 * reads where the camera was in every frame out of Saved/FinaleEnd/camera.txt.
 *
 *   -FinaleEnd                every frame of it into Saved/FinaleEnd/, then the mirror's still, and quits. Run it with
 *                             -usefixedtimestep -fps=24.
 *   -FinaleEndLast            only the shot after the black, beside what is already there.
 *   -FinaleEndAt=<s>+<s>+...  a still held at each of those moments instead; "mirror" for what the
 *                             glass gives back, seen from the glass (the reflection's background).
 */
UCLASS()
class AFinaleEndActor : public AActor
{
	GENERATED_BODY()

public:
	AFinaleEndActor();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;

	/** The command line asks for it. */
	static bool IsAsked();

private:
	bool FindRoom();
	void GiveHimHisFace();
	/** Everything in the scene as it is at Time. */
	void Show(float Time);
	/** The shot after the black: only him. */
	void ShowLast(float Time);
	void ShowFromMirror();
	UPointLightComponent* MakeLight(const TCHAR* Name, const FVector& At, float Radius, bool bShadows, bool bHead);
	void Keep(const FString& Name);

	UPROPERTY(Transient) TObjectPtr<ADetectiveCharacter> Detective;
	UPROPERTY(Transient) TObjectPtr<AMasterBedroomActor> Bedroom;
	UPROPERTY(Transient) TObjectPtr<UPostProcessComponent> Grade;
	/** Behind him, over the bed: the shape of him against the fog. */
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Behind;
	/** Low in front of him: finds the face as the eye comes up to it. */
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Face;
	/** Between him and the glass, for the turn. */
	UPROPERTY(Transient) TObjectPtr<UPointLightComponent> Glass;

	bool bReady = false;
	float Waited = 0.f;
	int32 Frame = 0;
	bool bLast = false;
	TArray<float> Stills;
	int32 StillNow = 0;
	FString Log;
};
