#include "OpenableActor.h"
#include "ExploreMode.h"
#include "HouseSoundActor.h"
#include "DetectiveCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Misc/CommandLine.h"
#include "Engine/World.h"

AOpenableActor::AOpenableActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	SetRootComponent(Hinge);
	Hinge->SetMobility(EComponentMobility::Movable);

	// The leaf is a child of the hinge, never the root: the root's relative rotation is its world
	// rotation (the 09-20 door bug).
	Leaf = CreateDefaultSubobject<USceneComponent>(TEXT("Leaf"));
	Leaf->SetupAttachment(Hinge);
	Leaf->SetMobility(EComponentMobility::Movable);

	HitVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("HitVolume"));
	HitVolume->SetupAttachment(Leaf);
	HitVolume->SetMobility(EComponentMobility::Movable);
	HitVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HitVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	HitVolume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	HitVolume->SetHiddenInGame(true);
}

void AOpenableActor::Configure(const FSetup& InSetup)
{
	Setup = InSetup;
	// Dev flag shared with the doors: everything starts open and unlocked, to look inside in a still.
	if (FParse::Param(FCommandLine::Get(), TEXT("OpenDoors")))
	{
		Setup.StartOpen = 1.f;
		Setup.RequiredKey = NAME_None;
		Setup.bLocked = false;
	}
	bLocked = (Setup.RequiredKey != NAME_None || Setup.bLocked) && !ExploreMode::IsActive();
	Alpha = FMath::Clamp(Setup.StartOpen, 0.f, 1.f);
	bOpen = Alpha > 0.f;

	HitVolume->SetRelativeLocation(Setup.HitCentre);
	HitVolume->SetBoxExtent(Setup.HitExtent);
	if (Setup.bBlocksPawn)
	{
		HitVolume->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		HitVolume->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	}
	ApplyAlpha();
}

void AOpenableActor::ApplyAlpha()
{
	// Ease in and out: a drawer starts against its runners' friction and a door is stopped by hand.
	const float Eased = FMath::InterpEaseInOut(0.f, 1.f, Alpha, 2.f);
	FVector Offset = FVector::ZeroVector;
	FRotator Turn = FRotator::ZeroRotator;
	if (Setup.Motion == EOpenMotion::Slide)
	{
		Offset.Y = Setup.OpenAmount * Eased;
	}
	else if (Setup.Motion == EOpenMotion::Lift)
	{
		// A negative roll turns +Y up towards +Z.
		Turn.Roll = -Setup.OpenAmount * Eased;
	}
	else
	{
		Turn.Yaw = Setup.OpenAmount * Eased;
	}

	// The rattle: a locked drawer gives a few millimetres and stops, a locked door a fraction of a degree.
	if (Rattle > 0.f)
	{
		const float Shake = FMath::Sin(Rattle * 70.f) * FMath::Min(Rattle * 4.f, 1.f);
		if (Setup.Motion == EOpenMotion::Slide)
		{
			Offset.Y += 0.25f * (Shake + 1.f);
		}
		else if (Setup.Motion == EOpenMotion::Lift)
		{
			// A locked lid lifts a hair off its box and drops back.
			Turn.Roll -= 0.5f * (Shake + 1.f) * FMath::Sign(Setup.OpenAmount);
		}
		else
		{
			Turn.Yaw += 0.35f * Shake * FMath::Sign(Setup.OpenAmount);
		}
	}
	Leaf->SetRelativeLocationAndRotation(Offset, Turn);
}

void AOpenableActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	const float Target = bOpen ? 1.f : 0.f;
	Alpha = FMath::FInterpConstantTo(Alpha, Target, DeltaTime, 1.f / FMath::Max(Setup.Duration, 0.05f));
	Rattle = FMath::Max(Rattle - DeltaTime, 0.f);
	ApplyAlpha();

	if (bMoving && FMath::IsNearlyEqual(Alpha, Target))
	{
		bMoving = false;
		if (!bOpen)
		{
			AHouseSoundActor::Play(this, Setup.Motion == EOpenMotion::Slide ? TEXT("drawer_shut") : TEXT("cupboard_shut"), SoundSpot(), 0.6f);
		}
	}

	if (FMath::IsNearlyEqual(Alpha, Target) && Rattle <= 0.f)
	{
		SetActorTickEnabled(false);
	}
}

FVector AOpenableActor::SoundSpot() const
{
	return HitVolume->GetComponentLocation();
}

void AOpenableActor::SoundMove()
{
	bMoving = true;
	AHouseSoundActor::Play(this, Setup.Motion == EOpenMotion::Slide ? TEXT("drawer_slide") : TEXT("cupboard_creak"), SoundSpot(), 0.6f);
}

void AOpenableActor::Interact(AActor* Interactor)
{
	if (bLocked)
	{
		const ADetectiveCharacter* Detective = Cast<ADetectiveCharacter>(Interactor);
		if (Setup.RequiredKey == NAME_None || !Detective || !Detective->HasKey(Setup.RequiredKey))
		{
			RattleAgainstLock();
			if (Setup.LockedThought != NAME_None)
			{
				if (ADetectiveCharacter* Thinker = Cast<ADetectiveCharacter>(Interactor))
				{
					Thinker->Think(Setup.LockedThought);
				}
			}
			return;
		}
		bLocked = false;
		if (ADetectiveCharacter* Holder = Cast<ADetectiveCharacter>(Interactor))
		{
			Holder->UseUpKey(Setup.RequiredKey);
		}
		AHouseSoundActor::Play(this, TEXT("lock_key"), SoundSpot(), 0.7f);
	}
	bOpen = !bOpen;
	SoundMove();
	SetActorTickEnabled(true);
	UpdateContents();
}

void AOpenableActor::AddContents(AActor* Inside)
{
	if (Inside)
	{
		Contents.Add(Inside);
		UpdateContents();
	}
}

bool AOpenableActor::Holds(const AActor* Thing) const
{
	return Thing && (Thing->IsAttachedTo(this) || Contents.ContainsByPredicate([Thing](const TWeakObjectPtr<AActor>& Inside) { return Inside.Get() == Thing; }));
}

void AOpenableActor::UpdateContents()
{
	// Found only once it is open; shut again, it is out of reach again.
	for (const TWeakObjectPtr<AActor>& Inside : Contents)
	{
		// A hidden one is in his pocket (ADetectiveCharacter::Carry), not in here any more.
		if (AActor* Actor = Inside.Get(); Actor && !Actor->IsHidden())
		{
			Actor->SetActorEnableCollision(bOpen);
		}
	}
}

void AOpenableActor::Unlock(bool bOpenNow)
{
	bLocked = false;
	if (bOpenNow && !bOpen)
	{
		bOpen = true;
		SoundMove();
	}
	SetActorTickEnabled(true);
	UpdateContents();
}

void AOpenableActor::RattleAgainstLock()
{
	Rattle = 0.3f;
	AHouseSoundActor::Play(this, TEXT("lock_wrong"), SoundSpot(), 0.5f);
	SetActorTickEnabled(true);
}

FText AOpenableActor::GetInteractPrompt(const AActor* Interactor) const
{
	// No words beyond what the key does (the 09-30 decision): a locked drawer says "Open" like any
	// other and rattles against its lock when tried.
	if (bLocked)
	{
		const ADetectiveCharacter* Detective = Cast<ADetectiveCharacter>(Interactor);
		if (Detective && Setup.RequiredKey != NAME_None && Detective->HasKey(Setup.RequiredKey))
		{
			return FText::FromString(TEXT("[E] Unlock"));
		}
	}
	return FText::FromString(bOpen ? TEXT("[E] Close") : TEXT("[E] Open"));
}

AOpenableActor* AOpenableActor::SpawnAt(AActor* Owner, const FTransform& World, const FSetup& Args)
{
	UWorld* W = Owner ? Owner->GetWorld() : nullptr;
	if (!W)
	{
		return nullptr;
	}
	AOpenableActor* Openable = W->SpawnActorDeferred<AOpenableActor>(AOpenableActor::StaticClass(), World, Owner, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Openable)
	{
		return nullptr;
	}
	Openable->Configure(Args);
	Openable->FinishSpawning(World);
	return Openable;
}

AOpenableActor::FSetup AOpenableActor::DrawerSetup(float Slide, float Width, float Height, float FrontY, float FrontZ0, float StartOpen)
{
	FSetup Args;
	Args.Motion = EOpenMotion::Slide;
	Args.OpenAmount = Slide;
	Args.StartOpen = StartOpen;
	Args.HitCentre = FVector(0.f, FrontY - 1.f, FrontZ0 + Height * 0.5f);
	Args.HitExtent = FVector(Width * 0.5f - 0.4f, 1.3f, Height * 0.5f - 0.4f);
	return Args;
}
