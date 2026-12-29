#include "CodeLockActor.h"
#include "ExploreMode.h"
#include "HouseSoundActor.h"
#include "DetectiveCharacter.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "CollisionQueryParams.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	/** Seconds the shackle takes to spring before the padlock lets go of the staple. */
	constexpr float CodeLockSpring = 0.18f;
	/** Seconds after opening that the hasp starts to fold, and how long it takes. */
	constexpr float CodeLockFoldDelay = 0.7f;
	constexpr float CodeLockFoldTime = 0.55f;
	/** How far a fallen padlock lies off the floor: half its thickness lying on its face. */
	constexpr float CodeLockLyingHalf = 1.6f;

	bool CodeLockStartsOpen()
	{
		return ExploreMode::IsActive() || FParse::Param(FCommandLine::Get(), TEXT("OpenDoors"));
	}
}

ACodeLockActor::ACodeLockActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Root->SetMobility(EComponentMobility::Movable);

	// Children of the root, never the root itself: the root's relative transform is its world one
	// (the 09-20 door bug), and both of these move.
	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetMobility(EComponentMobility::Movable);

	Hasp = CreateDefaultSubobject<USceneComponent>(TEXT("Hasp"));
	Hasp->SetupAttachment(Root);
	Hasp->SetMobility(EComponentMobility::Movable);

	HitVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("HitVolume"));
	HitVolume->SetupAttachment(Root);
	HitVolume->SetMobility(EComponentMobility::Movable);
	HitVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HitVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	HitVolume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	HitVolume->SetHiddenInGame(true);
}

void ACodeLockActor::Configure(const FSetup& InSetup)
{
	Setup = InSetup;
	if (Setup.Code.IsEmpty())
	{
		Setup.Code = { 0, 0, 0, 0 };
	}
	Digits = Setup.StartDigits;
	if (!Setup.bKeypad)
	{
		Digits.SetNumZeroed(Setup.Code.Num());
	}
	HitVolume->SetRelativeLocation(Setup.HitCentre);
	HitVolume->SetBoxExtent(Setup.HitExtent);

	// -OpenDoors and exploring open every lock too, on the first tick: the owner binds OnOpened after the spawn.
	if (CodeLockStartsOpen())
	{
		Digits = Setup.Code;
		OpenTime = -2.f;
		PrimaryActorTick.bStartWithTickEnabled = true;
	}
}

ACodeLockActor* ACodeLockActor::SpawnAt(AActor* Owner, const FTransform& World, const FSetup& Args)
{
	UWorld* W = Owner ? Owner->GetWorld() : nullptr;
	if (!W)
	{
		return nullptr;
	}
	ACodeLockActor* Lock = W->SpawnActorDeferred<ACodeLockActor>(ACodeLockActor::StaticClass(), World, Owner, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Lock)
	{
		return nullptr;
	}
	Lock->Configure(Args);
	Lock->FinishSpawning(World);
	return Lock;
}

void ACodeLockActor::Interact(AActor* Interactor)
{
	ADetectiveCharacter* Detective = Cast<ADetectiveCharacter>(Interactor);
	if (bOpened || !Detective)
	{
		return;
	}
	if (bTried && !Setup.ThoughtAgain.IsNone())
	{
		Detective->Think(Setup.ThoughtAgain, /*bEvenIfHad*/ true);
	}
	else
	{
		Detective->Think(Setup.Thought);
	}
	bTried = true;
	Detective->BeginCodeEntry(this);
}

FText ACodeLockActor::GetInteractPrompt(const AActor* /*Interactor*/) const
{
	return bOpened ? FText::GetEmpty() : Setup.Prompt;
}

void ACodeLockActor::SetCodeDigits(const TArray<int32>& InDigits)
{
	if (Setup.bKeypad)
	{
		// A keypad keeps nothing: every try starts from an empty field.
		Digits.Reset();
		return;
	}
	Digits = InDigits;
	Digits.SetNumZeroed(Setup.Code.Num());
}

bool ACodeLockActor::SubmitCode(const TArray<int32>& InDigits, ADetectiveCharacter* By)
{
	SetCodeDigits(InDigits);
	if (bOpened)
	{
		return true;
	}
	if (InDigits == Setup.Code || (!Setup.CodeToo.IsEmpty() && InDigits == Setup.CodeToo))
	{
		Open();
		return true;
	}
	// A padlock jerks on its shackle; a keypad on a door does not move (the door rattles instead).
	Rattle = Setup.bKeypad ? 0.f : 0.45f;
	SetActorTickEnabled(true);
	if (!Setup.bKeypad)
	{
		AHouseSoundActor::Play(this, TEXT("lock_wrong"), GetActorLocation(), 0.6f);
	}
	if (By)
	{
		By->Think(Setup.ThoughtAgain);
	}
	OnWrongCode.Broadcast();
	return false;
}

void ACodeLockActor::ForceOpen()
{
	Digits = Setup.Code;
	Open();
}

void ACodeLockActor::Open()
{
	if (bOpened)
	{
		return;
	}
	bOpened = true;
	Rattle = 0.f;
	HitVolume->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	OpenTime = 0.f;
	SetActorTickEnabled(true);

	if (Setup.bBodyDrops)
	{
		// Off the staple and into the world: it falls where it hung, whatever it was hung on.
		Body->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
		DropStart = Body->GetComponentLocation();
		DropStartRotation = Body->GetComponentRotation();
		// It lands on its back, face up (the lock's +X is its face), turned a little off the way it hung.
		DropEndRotation = FRotator(DropStartRotation.Pitch + 88.f, DropStartRotation.Yaw + 28.f, DropStartRotation.Roll);
		DropDrift = 7.f;
		DropFloorZ = DropStart.Z - 200.f;
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(CodeLockDrop), false, this);
		if (AActor* Parent = GetAttachParentActor())
		{
			Params.AddIgnoredActor(Parent);
		}
		if (GetWorld()->LineTraceSingleByChannel(Hit, DropStart, DropStart - FVector(0.f, 0.f, 400.f), ECC_Visibility, Params))
		{
			DropFloorZ = Hit.ImpactPoint.Z;
		}
	}
	if (!CodeLockStartsOpen())
	{
		AHouseSoundActor::Play(this, TEXT("lock_open"), GetActorLocation(), 0.8f);
	}
	OnOpened.Broadcast();
}

void ACodeLockActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (OpenTime <= -2.f)
	{
		// CodeLockStartsOpen: open on the first tick, and skip to where everything comes to rest.
		Open();
		OpenTime = 100.f;
	}

	if (!bOpened)
	{
		// A wrong code: the body jerks on its shackle and swings back.
		Rattle = FMath::Max(Rattle - DeltaTime, 0.f);
		const float Swing = FMath::Sin(Rattle * 48.f) * FMath::Min(Rattle * 6.f, 1.f) * 4.f;
		Body->SetRelativeRotation(FRotator(0.f, 0.f, Swing));
		if (Rattle <= 0.f)
		{
			SetActorTickEnabled(false);
		}
		return;
	}

	OpenTime += DeltaTime;
	if (Setup.bBodyDrops)
	{
		UpdateDrop(DeltaTime);
	}
	if (!FMath::IsNearlyZero(Setup.HaspFoldYaw))
	{
		const float Fold = FMath::Clamp((OpenTime - CodeLockFoldDelay) / CodeLockFoldTime, 0.f, 1.f);
		Hasp->SetRelativeRotation(FRotator(0.f, Setup.HaspFoldYaw * FMath::InterpEaseInOut(0.f, 1.f, Fold, 2.f), 0.f));
	}
	if (OpenTime > CodeLockFoldDelay + CodeLockFoldTime + 0.1f)
	{
		SetActorTickEnabled(false);
	}
}

void ACodeLockActor::UpdateDrop(float DeltaTime)
{
	if (OpenTime < CodeLockSpring)
	{
		// The shackle springs: the body gives a centimetre and twists against the staple.
		const float Spring = OpenTime / CodeLockSpring;
		Body->SetWorldLocationAndRotation(DropStart - FVector(0.f, 0.f, 0.8f * Spring), DropStartRotation + FRotator(0.f, 6.f * Spring, 0.f));
		return;
	}
	const float T = OpenTime - CodeLockSpring;
	const float Fall = 0.5f * 980.f * T * T;
	const float Ground = DropFloorZ + CodeLockLyingHalf;
	const float Height = FMath::Max(DropStart.Z - Ground, 1.f);
	const float Along = FMath::Clamp(Fall / Height, 0.f, 1.f);
	if (Along >= 1.f && !bLanded)
	{
		bLanded = true;
		AHouseSoundActor::Play(this, TEXT("lock_drop"), FVector(DropStart.X, DropStart.Y, Ground), OpenTime < 50.f ? 0.8f : 0.f);
	}
	const FVector Out = GetActorForwardVector() * DropDrift * Along;
	FVector At = DropStart + Out;
	At.Z = FMath::Max(DropStart.Z - Fall, Ground);
	const FQuat Turn = FQuat::Slerp(DropStartRotation.Quaternion(), DropEndRotation.Quaternion(), FMath::Min(Along * 1.15f, 1.f));
	Body->SetWorldLocationAndRotation(At, Turn);
}
