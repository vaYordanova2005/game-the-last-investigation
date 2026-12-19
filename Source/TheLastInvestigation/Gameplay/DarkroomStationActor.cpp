#include "DarkroomStationActor.h"
#include "DetectiveCharacter.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"

ADarkroomStationActor::ADarkroomStationActor()
{
	PrimaryActorTick.bCanEverTick = false;

	// Visibility only, like every hit volume in the house: the interaction trace finds it, the
	// pawn walks through it (the benches carry their own pawn blockers).
	HitVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("HitVolume"));
	SetRootComponent(HitVolume);
	HitVolume->SetMobility(EComponentMobility::Movable);
	HitVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HitVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	HitVolume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	HitVolume->SetHiddenInGame(true);
}

ADarkroomStationActor* ADarkroomStationActor::SpawnAt(ADarkroomActor* InRoom, EDarkroomStation InStation, int32 InSlot,
	const FVector& LocalCentre, const FVector& Extent, float Yaw)
{
	UWorld* World = InRoom ? InRoom->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	const FTransform At(InRoom->GetActorRotation() + FRotator(0.f, Yaw, 0.f), InRoom->GetActorTransform().TransformPosition(LocalCentre));
	ADarkroomStationActor* Station = World->SpawnActorDeferred<ADarkroomStationActor>(ADarkroomStationActor::StaticClass(), At, InRoom,
		nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Station)
	{
		return nullptr;
	}
	Station->Room = InRoom;
	Station->Station = InStation;
	Station->Slot = InSlot;
	Station->HitVolume->SetBoxExtent(Extent);
	Station->FinishSpawning(At);
	return Station;
}

void ADarkroomStationActor::Interact(AActor* Interactor)
{
	if (ADarkroomActor* R = Room.Get())
	{
		R->UseStation(Station, Slot, Cast<ADetectiveCharacter>(Interactor));
	}
}

FText ADarkroomStationActor::GetInteractPrompt(const AActor* /*Interactor*/) const
{
	const ADarkroomActor* R = Room.Get();
	return R ? R->StationPrompt(Station, Slot) : FText::GetEmpty();
}

void ADarkroomStationActor::ShowOutline(bool bShow)
{
	for (const TWeakObjectPtr<UPrimitiveComponent>& Weak : OutlineParts)
	{
		UPrimitiveComponent* Part = Weak.Get();
		if (Part && Part->bRenderCustomDepth != bShow)
		{
			Part->SetRenderCustomDepth(bShow);
		}
	}
}

void ADarkroomStationActor::SetUsable(bool bUsable)
{
	HitVolume->SetCollisionEnabled(bUsable ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}
