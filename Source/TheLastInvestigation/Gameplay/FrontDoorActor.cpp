#include "FrontDoorActor.h"
#include "HouseSoundActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

namespace
{
	constexpr float FrontDoorDark = 0.45f;
	/** Black for this long on the other side: the windows, the rain and the fog have to change over behind it. */
	constexpr float FrontDoorHeld = 0.75f;
	constexpr float FrontDoorLight = 0.9f;
}

AFrontDoorActor::AFrontDoorActor()
{
	HitVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("HitVolume"));
	SetRootComponent(HitVolume);
	HitVolume->SetMobility(EComponentMobility::Movable);
	HitVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HitVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	HitVolume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	HitVolume->SetHiddenInGame(true);
}

AFrontDoorActor* AFrontDoorActor::SpawnAt(AActor* Owner, const FVector& At, const FVector& HalfSize, const FVector& To, float Yaw, const FText& Prompt)
{
	FActorSpawnParameters Params;
	Params.Owner = Owner;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AFrontDoorActor* Door = Owner->GetWorld()->SpawnActor<AFrontDoorActor>(At, FRotator::ZeroRotator, Params);
	if (Door)
	{
		Door->HitVolume->SetBoxExtent(HalfSize);
		Door->Destination = To;
		Door->DestinationYaw = Yaw;
		Door->Words = Prompt;
	}
	return Door;
}

void AFrontDoorActor::Interact(AActor* /*Interactor*/)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (bGoing || !PC || !PC->PlayerCameraManager)
	{
		return;
	}
	bGoing = true;
	PC->SetIgnoreMoveInput(true);
	PC->SetIgnoreLookInput(true);
	PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, FrontDoorDark, FLinearColor::Black, /*bShouldFadeAudio*/ false, /*bHoldWhenFinished*/ true);
	AHouseSoundActor::Play(this, TEXT("door_latch"), GetActorLocation(), 0.8f);
	AHouseSoundActor::Play(this, TEXT("door_creak"), GetActorLocation(), 0.6f);
	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer, this, &AFrontDoorActor::Arrive, FrontDoorDark + 0.1f, false);
}

void AFrontDoorActor::Arrive()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (Pawn)
	{
		Pawn->SetActorLocation(Destination, /*bSweep*/ false, nullptr, ETeleportType::TeleportPhysics);
		PC->SetControlRotation(FRotator(0.f, DestinationYaw, 0.f));
		UE_LOG(LogTemp, Log, TEXT("Front door: through to %s"), *Destination.ToCompactString());
	}
	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		bGoing = false;
		if (APlayerController* Through = GetWorld()->GetFirstPlayerController())
		{
			Through->SetIgnoreMoveInput(false);
			Through->SetIgnoreLookInput(false);
			Through->PlayerCameraManager->StartCameraFade(1.f, 0.f, FrontDoorLight, FLinearColor::Black, false, false);
			AHouseSoundActor::PlayHeld(this, TEXT("door_shut"), 0.5f);
		}
	}), FrontDoorHeld, false);
}

FText AFrontDoorActor::GetInteractPrompt(const AActor* /*Interactor*/) const
{
	return bGoing ? FText::GetEmpty() : Words;
}
