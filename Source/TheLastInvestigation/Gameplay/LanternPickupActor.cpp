#include "LanternPickupActor.h"
#include "DetectiveCharacter.h"
#include "Components/BoxComponent.h"

ALanternPickupActor::ALanternPickupActor()
{
	// The root is on the floor under the lantern; the box stands over it, a little wider than the
	// lantern, so looking at it is enough to find it (the key's lesson).
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Root->SetMobility(EComponentMobility::Movable);

	HitVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("HitVolume"));
	HitVolume->SetupAttachment(Root);
	HitVolume->SetRelativeLocation(FVector(0.f, 0.f, 20.f));
	HitVolume->SetBoxExtent(FVector(16.f, 16.f, 20.f));
	HitVolume->SetMobility(EComponentMobility::Movable);
	HitVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HitVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	HitVolume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	HitVolume->SetHiddenInGame(true);
}

void ALanternPickupActor::Interact(AActor* Interactor)
{
	if (ADetectiveCharacter* Detective = Cast<ADetectiveCharacter>(Interactor))
	{
		Detective->PickUpLantern();
		Destroy();
	}
}

FText ALanternPickupActor::GetInteractPrompt(const AActor* /*Interactor*/) const
{
	return FText::FromString(TEXT("[E] Pick up lantern"));
}
