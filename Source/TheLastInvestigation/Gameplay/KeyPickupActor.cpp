#include "KeyPickupActor.h"
#include "ExploreMode.h"
#include "DetectiveCharacter.h"
#include "RoomBuildLibrary.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/World.h"

AKeyPickupActor::AKeyPickupActor()
{
	// The trace has to find a key seven centimetres long and under one thick, from a man standing
	// at the sill, with no crosshair on the screen. Testing the mesh itself, it found it only when
	// the middle of the screen was exactly on it, which in play was never: the detective stood at
	// the window, looked straight at the key and could not pick it up. A box a hand across round it
	// is what "looking at the key" means.
	//
	// The root is the key's underside, where it lies on the sill; the box stands five over it.
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Root->SetMobility(EComponentMobility::Movable);

	HitVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("HitVolume"));
	HitVolume->SetupAttachment(Root);
	HitVolume->SetRelativeLocation(FVector(0.f, 0.f, 5.f));
	HitVolume->SetBoxExtent(FVector(9.f, 6.f, 5.f));
	HitVolume->SetMobility(EComponentMobility::Movable);
	HitVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HitVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	HitVolume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	HitVolume->SetHiddenInGame(true);

	KeyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("KeyMesh"));
	KeyMesh->SetupAttachment(Root);
	KeyMesh->SetMobility(EComponentMobility::Movable);
	KeyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> KeyFinder(TEXT("/Game/Meshes/bedroom_key.bedroom_key"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (KeyFinder.Succeeded())
	{
		KeyMesh->SetStaticMesh(KeyFinder.Object);
	}
	else if (CubeFinder.Succeeded())
	{
		KeyMesh->SetStaticMesh(CubeFinder.Object);
		KeyMesh->SetRelativeLocation(FVector(0.f, 0.f, 1.f));
		KeyMesh->SetRelativeScale3D(FVector(0.076f, 0.03f, 0.02f));
	}
}

void AKeyPickupActor::BeginPlay()
{
	Super::BeginPlay();

	// Old brass, dulled: the bedroom's brass (AMasterBedroomActor), a shade brighter so a key on a
	// pale sill in the storm light still reads as metal rather than as a stick of chalk, which is
	// what the untextured placeholder box was.
	FRoomBuilder Build(this, GetRootComponent());
	if (UMaterialInstanceDynamic* Brass = Build.Flat(MetalTint, MetalRoughness, 1.f))
	{
		for (int32 Slot = 0; Slot < KeyMesh->GetNumMaterials(); ++Slot)
		{
			KeyMesh->SetMaterial(Slot, Brass);
		}
	}
	// The note cut into the small key's bow: tarnish in the engraving, the metal round it rubbed bright.
	const int32 Engraving = KeyMesh->GetMaterialIndex(TEXT("Engraving"));
	if (Engraving != INDEX_NONE)
	{
		KeyMesh->SetMaterial(Engraving, Build.Flat(MetalTint * 0.18f, 0.75f, 0.5f));
	}
}

void AKeyPickupActor::SetLook(UStaticMesh* Mesh, float Scale, const FLinearColor& Metal, float Roughness)
{
	if (Mesh)
	{
		KeyMesh->SetStaticMesh(Mesh);
		KeyMesh->SetRelativeLocation(FVector::ZeroVector);
		KeyMesh->SetRelativeScale3D(FVector(Scale));
	}
	MetalTint = Metal;
	MetalRoughness = Roughness;
}

AKeyPickupActor* AKeyPickupActor::SpawnKey(AActor* Owner, FName InKeyId, const FTransform& World, const TCHAR* MeshName,
	float Scale, const FLinearColor& Metal, float Roughness)
{
	UWorld* W = Owner ? Owner->GetWorld() : nullptr;
	if (!W)
	{
		return nullptr;
	}
	AKeyPickupActor* Key = W->SpawnActorDeferred<AKeyPickupActor>(AKeyPickupActor::StaticClass(), World, Owner, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Key)
	{
		return nullptr;
	}
	Key->KeyId = InKeyId;
	Key->SetLook(MeshName ? FRoomShapes::Prop(MeshName) : nullptr, Scale, Metal, Roughness);
	Key->FinishSpawning(World);
	// Where it went, for placing a -RoomShot camera on it.
	UE_LOG(LogTemp, Log, TEXT("Key %s at %s"), *InKeyId.ToString(), *World.GetLocation().ToCompactString());
	return Key;
}

void AKeyPickupActor::Interact(AActor* Interactor)
{
	if (ADetectiveCharacter* Detective = Cast<ADetectiveCharacter>(Interactor))
	{
		Detective->BeginExamine(this);
	}
}

void AKeyPickupActor::OnTaken(ADetectiveCharacter* Detective)
{
	if (Detective)
	{
		Detective->AddKey(KeyId);
	}
}

bool AKeyPickupActor::IsTakeable() const
{
	return !ExploreMode::IsActive();
}

FText AKeyPickupActor::GetInteractPrompt(const AActor* /*Interactor*/) const
{
	return FText::FromString(IsTakeable() ? FString::Printf(TEXT("[E] Pick up %s"), *GetItemName().ToString().ToLower()) : TEXT("[E] Examine"));
}

FText AKeyPickupActor::GetItemName() const
{
	if (KeyId == HouseKeys::MusicBox)
	{
		return NSLOCTEXT("Items", "MusicBoxKeyName", "Special key");
	}
	return KeyId == HouseKeys::Cellar ? NSLOCTEXT("Items", "CellarKeyName", "Basement key") : NSLOCTEXT("Items", "RoomKeyName", "Bedroom key");
}

FText AKeyPickupActor::GetItemLine() const
{
	// Where it was or what is on it; what it opens is in its name (the user, 12-29).
	if (KeyId == HouseKeys::MusicBox)
	{
		return NSLOCTEXT("Items", "MusicBoxKeyLine", "A music note is engraved on it.");
	}
	return KeyId == HouseKeys::Cellar ? NSLOCTEXT("Items", "CellarKeyLine", "A heavy door key. It was hidden in the music box.")
		: NSLOCTEXT("Items", "RoomKeyLine", "It was on the window sill.");
}
