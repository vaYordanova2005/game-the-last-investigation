#include "InteractionComponent.h"
#include "InteractableInterface.h"
#include "DetectiveCharacter.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"

UInteractionComponent::UInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UInteractionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const AActor* Previous = FocusedActor.Get();
	ON_SCOPE_EXIT
	{
		// What E is on, each time it changes: for checking a placement from a -RoomShot log.
		if (FocusedActor.Get() != Previous)
		{
			UE_LOG(LogTemp, Log, TEXT("Interaction focus: %s at %s"), *GetNameSafe(FocusedActor.Get()),
				FocusedActor.IsValid() ? *FocusedActor->GetActorLocation().ToCompactString() : TEXT("-"));
		}
	};
	FocusedActor = nullptr;

	// Nothing is looked for while he holds something up to his eye.
	if (const ADetectiveCharacter* Detective = Cast<ADetectiveCharacter>(GetOwner()); Detective && Detective->IsExamining())
	{
		return;
	}

	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	const APlayerController* PC = OwnerPawn ? Cast<APlayerController>(OwnerPawn->GetController()) : nullptr;
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}

	const FVector Start = PC->PlayerCameraManager->GetCameraLocation();
	const FVector End = Start + PC->PlayerCameraManager->GetCameraRotation().Vector() * TraceDistance;

	FHitResult Hit;
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(GetOwner());

	// The exact line first; if it lands on nothing usable, a fat sweep along the same line, so a
	// drawer front or a small key is found without lining the eye up to the centimetre.
	const bool bLineHit = GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params);
	if (bLineHit && Hit.GetActor() && Hit.GetActor()->Implements<UInteractableInterface>())
	{
		FocusedActor = Hit.GetActor();
		return;
	}

	// The line stopped on something that is not usable (the top of a bookcase, the wall behind a
	// box, the desk under a key): whatever usable thing is right there by that point, nearest the
	// line of sight, is what he means. A sweep alone stops on the same shelf or wall and never
	// reaches a small lid standing on it (the music box, 12-11).
	if (bLineHit)
	{
		TArray<FOverlapResult> Near;
		if (GetWorld()->OverlapMultiByChannel(Near, Hit.ImpactPoint, FQuat::Identity, ECC_Visibility,
				FCollisionShape::MakeSphere(NearHitRadius), Params))
		{
			AActor* Best = nullptr;
			float BestDist = TNumericLimits<float>::Max();
			for (const FOverlapResult& Overlap : Near)
			{
				AActor* Actor = Overlap.GetActor();
				const UPrimitiveComponent* Component = Overlap.GetComponent();
				if (!Actor || !Component || !Actor->Implements<UInteractableInterface>())
				{
					continue;
				}
				const float Dist = FMath::PointDistToLine(Component->Bounds.Origin, End - Start, Start);
				if (Dist < BestDist)
				{
					BestDist = Dist;
					Best = Actor;
				}
			}
			if (Best)
			{
				FocusedActor = Best;
				return;
			}
		}
	}

	if (GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Visibility,
			FCollisionShape::MakeSphere(AimForgiveness), Params)
		&& Hit.GetActor() && Hit.GetActor()->Implements<UInteractableInterface>())
	{
		FocusedActor = Hit.GetActor();
	}
}

void UInteractionComponent::InteractWithFocusedTarget()
{
	if (AActor* Target = FocusedActor.Get())
	{
		if (IInteractableInterface* Interactable = Cast<IInteractableInterface>(Target))
		{
			Interactable->Interact(GetOwner());
		}
	}
}

FText UInteractionComponent::GetCurrentPromptText() const
{
	if (const AActor* Target = FocusedActor.Get())
	{
		if (const IInteractableInterface* Interactable = Cast<const IInteractableInterface>(Target))
		{
			return Interactable->GetInteractPrompt(GetOwner());
		}
	}
	return FText::GetEmpty();
}
