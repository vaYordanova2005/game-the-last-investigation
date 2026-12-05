#include "ClueActor.h"
#include "DetectiveCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "EngineUtils.h"

AClueActor::AClueActor()
{
	PrimaryActorTick.bCanEverTick = false;

	RootScene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	SetRootComponent(RootScene);
	RootScene->SetMobility(EComponentMobility::Movable);
}

void AClueActor::MakeExaminable(bool bInTakeable, FName InKeyId)
{
	bExaminable = true;
	bTakeable = bInTakeable;
	KeyId = InKeyId;

	// The body's box in the actor's own frame. A phone lying flat is a centimetre thick, and a box
	// that thin is a target nobody hits without a crosshair (the key on the sill, 11-06): the volume
	// is at least a hand across and a few centimetres high round it.
	FBox Body(ForceInit);
	TInlineComponentArray<UPrimitiveComponent*> Parts(this);
	for (const UPrimitiveComponent* Part : Parts)
	{
		if (Part && Part->IsRegistered() && !Part->bHiddenInGame)
		{
			const FTransform ToActor = Part->GetComponentTransform().GetRelativeTransform(GetActorTransform());
			Body += Part->CalcBounds(ToActor).GetBox();
		}
	}
	if (!Body.IsValid)
	{
		return;
	}
	FVector Extent = Body.GetExtent();
	Extent.X = FMath::Max(Extent.X, 6.f);
	Extent.Y = FMath::Max(Extent.Y, 6.f);
	Extent.Z = FMath::Max(Extent.Z, 3.f);

	HitVolume = NewObject<UBoxComponent>(this, TEXT("HitVolume"));
	HitVolume->SetMobility(EComponentMobility::Movable);
	HitVolume->SetupAttachment(RootScene);
	HitVolume->SetRelativeLocation(Body.GetCenter());
	HitVolume->SetBoxExtent(Extent);
	HitVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HitVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	HitVolume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	HitVolume->SetHiddenInGame(true);
	HitVolume->RegisterComponent();
	AddInstanceComponent(HitVolume);
}

void AClueActor::Interact(AActor* Interactor)
{
	if (!bExaminable)
	{
		return;
	}
	if (ADetectiveCharacter* Detective = Cast<ADetectiveCharacter>(Interactor))
	{
		Detective->BeginExamine(this);
	}
}

FText AClueActor::GetInteractPrompt(const AActor* /*Interactor*/) const
{
	if (!bExaminable)
	{
		return FText::GetEmpty();
	}
	return FText::FromString(bTakeable ? TEXT("[E] Pick up") : TEXT("[E] Examine"));
}

void AClueActor::OnTaken(ADetectiveCharacter* Detective)
{
	if (Detective && KeyId != NAME_None)
	{
		Detective->AddKey(KeyId);
	}
}

void AClueActor::MakeSmallCluesExaminable(UWorld* World, float MaxHalfSize)
{
	if (!World)
	{
		return;
	}
	int32 Made = 0;
	for (TActorIterator<AClueActor> It(World); It; ++It)
	{
		AClueActor* Clue = *It;
		if (Clue->bExaminable || Clue->bNeverExamine)
		{
			continue;
		}
		FBox Body(ForceInit);
		bool bFurniture = false;
		TInlineComponentArray<UPrimitiveComponent*> Parts(Clue);
		for (const UPrimitiveComponent* Part : Parts)
		{
			if (!Part || !Part->IsRegistered() || Part->bHiddenInGame)
			{
				continue;
			}
			if (Part->IsCollisionEnabled() && Part->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block)
			{
				bFurniture = true;
				break;
			}
			const FTransform ToActor = Part->GetComponentTransform().GetRelativeTransform(Clue->GetActorTransform());
			Body += Part->CalcBounds(ToActor).GetBox();
		}
		if (bFurniture || !Body.IsValid)
		{
			continue;
		}
		const FVector Extent = Body.GetExtent() * Clue->GetActorScale3D().GetAbs();
		if (Extent.GetMax() > MaxHalfSize)
		{
			continue;
		}
		Clue->MakeExaminable(false);
		++Made;
	}
	UE_LOG(LogTemp, Log, TEXT("MakeSmallCluesExaminable: %d clues made examinable"), Made);
}
