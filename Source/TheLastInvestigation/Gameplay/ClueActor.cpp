#include "ClueActor.h"
#include "ExploreMode.h"
#include "DetectiveCharacter.h"
#include "RoomBuildLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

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

void AClueActor::WriteOnBack(const FVector4f& Cell, const FVector& Centre, const FVector& Normal, const FVector& Up, float Width, float Height)
{
	UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/MI_photo_backs.MI_photo_backs"));
	if (!Parent)
	{
		return;
	}
	UMaterialInstanceDynamic* Mat = UMaterialInstanceDynamic::Create(Parent, this);
	Mat->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.30f, 0.29f, 0.27f));
	Mat->SetScalarParameterValue(TEXT("RoughnessScale"), 1.f);
	Mat->SetVectorParameterValue(TEXT("TilingXY"), FLinearColor(Cell.Z / 2048.f, Cell.W / 2048.f, 0.f, 1.f));
	Mat->SetVectorParameterValue(TEXT("UVOffset"), FLinearColor(Cell.X / 2048.f, Cell.Y / 2048.f, 0.f, 1.f));
	FRoomBuilder Build(this, RootScene);
	// The engine Plane reads upright with its local -Y at the top (the 10-02 note).
	if (UStaticMeshComponent* Sheet = Build.Add(FRoomShapes::Plane(), Centre, FRotationMatrix::MakeFromZY(Normal, -Up).Rotator(), FVector(Width, Height, 1.f), Mat, false))
	{
		Sheet->SetCastShadow(false);
		Sheet->SetReceivesDecals(false);
		Sheet->SetTextureForceResidentFlag(true);
		bWritingOnBack = true;
	}
}

bool AClueActor::IsTakeable() const
{
	return bTakeable && !ExploreMode::IsActive();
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
	return FText::FromString(IsTakeable() ? TEXT("[E] Pick up") : TEXT("[E] Examine"));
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
		// One thing per place: a pile (letters on one another, frames side by side, a book with glasses
		// on it) is several objects under one clue, and which of them E would lift cannot be told.
		// Two or more loose sheets, or two or more imported models, make a pile.
		int32 Sheets = 0;
		int32 Models = 0;
		for (const UPrimitiveComponent* Part : Parts)
		{
			const UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Part);
			if (!Mesh || Mesh->bHiddenInGame || !Mesh->GetStaticMesh())
			{
				continue;
			}
			const FString Path = Mesh->GetStaticMesh()->GetPathName();
			Sheets += Path.StartsWith(TEXT("/Engine/BasicShapes/Plane")) ? 1 : 0;
			Models += Path.StartsWith(TEXT("/Game/")) ? 1 : 0;
		}
		if (bFurniture || !Body.IsValid || Sheets >= 2 || Models >= 2)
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
