#include "InteractionComponent.h"
#include "InteractableInterface.h"
#include "ExaminableInterface.h"
#include "OpenableActor.h"
#include "DetectiveCharacter.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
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
	if (const ADetectiveCharacter* Detective = Cast<ADetectiveCharacter>(GetOwner()); Detective && (Detective->IsExamining() || Detective->IsInScene()))
	{
		return;
	}

	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	const APlayerController* PC = OwnerPawn ? Cast<APlayerController>(OwnerPawn->GetController()) : nullptr;
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}

	ScanClock -= DeltaTime;
	if (ScanClock <= 0.f)
	{
		ScanClock = 1.f;
		Usables.Reset();
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (It->Implements<UInteractableInterface>())
			{
				Usables.Add(*It);
			}
		}
	}

	FocusedActor = FindTarget(PC->PlayerCameraManager->GetCameraLocation(), PC->PlayerCameraManager->GetCameraRotation().Vector(), Previous);
}

bool UInteractionComponent::IsUsable(const AActor* Actor) const
{
	const IInteractableInterface* Interactable = Cast<const IInteractableInterface>(Actor);
	if (!Interactable || Interactable->GetInteractPrompt(GetOwner()).IsEmpty())
	{
		return false;
	}
	if (Actor->Implements<UExaminableInterface>())
	{
		// Much of the furniture stops no trace, so a photograph could be had through the top of a
		// nightstand.
		for (const AActor* Holder = Actor->GetAttachParentActor(); Holder; Holder = Holder->GetAttachParentActor())
		{
			if (const AOpenableActor* Drawer = Cast<AOpenableActor>(Holder); Drawer && !Drawer->IsOpen())
			{
				return false;
			}
		}
	}
	return true;
}

AActor* UInteractionComponent::FindTarget(const FVector& Eye, const FVector& Look, const AActor* Current) const
{
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(GetOwner());

	// What the middle of the screen is exactly on is what he means.
	FHitResult Hit;
	GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Look * TraceDistance, ECC_Visibility, Params);
	AActor* Exact = Hit.GetActor();
	const bool bExactUsable = Exact && IsUsable(Exact);
	if (bExactUsable && Exact->Implements<UExaminableInterface>())
	{
		return Exact;
	}

	const AOpenableActor* Container = bExactUsable ? Cast<AOpenableActor>(Exact) : nullptr;

	AActor* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (const TWeakObjectPtr<AActor>& Weak : Usables)
	{
		AActor* Actor = Weak.Get();
		if (!Actor || Actor == Exact)
		{
			continue;
		}
		TInlineComponentArray<UPrimitiveComponent*> Parts(Actor);
		for (const UPrimitiveComponent* Part : Parts)
		{
			if (!Part || !Part->IsQueryCollisionEnabled() || Part->GetCollisionResponseToChannel(ECC_Visibility) != ECR_Block)
			{
				continue;
			}
			// The point of it nearest the line of sight, and how far off the middle of the view that is.
			const FBox Box = Part->Bounds.GetBox();
			const FVector Middle = Box.GetCenter();
			const float Along = FMath::Clamp(FVector::DotProduct(Middle - Eye, Look), 0.f, TraceDistance);
			const FVector Point = Box.GetClosestPointTo(Eye + Look * Along);
			const float Distance = FVector::Dist(Eye, Point);
			if (Distance > TraceDistance)
			{
				continue;
			}
			const bool bSmall = Part->Bounds.SphereRadius < 40.f;
			const float Away = FMath::Clamp((Distance - NearDistance) / (TraceDistance - NearDistance), 0.f, 1.f);
			const float Allowed = FMath::Lerp(bSmall ? AngleNear : AngleNearBig, AngleFar, Away);
			const float Angle = Distance < 1.f ? 0.f
				: FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct((Point - Eye) / Distance, Look), -1.f, 1.f)));
			// With the middle on something else that can be used (a drawer), only a thing right beside it
			// comes first, and with more room if it lies inside: E takes the key out of the open box
			// before it shuts the lid.
			const bool bItem = Actor->Implements<UExaminableInterface>();
			const float Limit = !bExactUsable ? Allowed : (Container && Container->Holds(Actor)) ? 18.f : 6.f;
			if (Angle > Limit || (bExactUsable && !bItem))
			{
				continue;
			}
			// Nearer the middle first, nearer to him on a tie, and what is already chosen keeps it
			// unless another is clearly better, so that it does not flicker between two. A thing to pick
			// up goes a little before a drawer or a door.
			const float Score = Angle + Distance * 0.02f + (bItem ? 0.f : 4.f) - (Actor == Current ? 2.f : 0.f);
			if (Score >= BestScore || !IsUsable(Actor))
			{
				continue;
			}
			// And he has to see it: nothing in front of that point or of its middle.
			auto Seen = [&](const FVector& At)
			{
				FHitResult Block;
				return !GetWorld()->LineTraceSingleByChannel(Block, Eye, At, ECC_Visibility, Params) || Block.GetActor() == Actor
					|| Block.Distance > FVector::Dist(Eye, At) - 2.f;
			};
			if (Seen(Point) || Seen(Middle))
			{
				Best = Actor;
				BestScore = Score;
			}
		}
	}
	if (Best)
	{
		return Best;
	}
	// A locked door says nothing and still rattles when tried.
	return Exact && Exact->Implements<UInteractableInterface>() && !Exact->Implements<UExaminableInterface>() ? Exact : nullptr;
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
