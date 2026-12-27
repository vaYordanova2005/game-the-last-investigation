#include "DustMotesComponent.h"
#include "RoomBuildLibrary.h"
#include "DetectiveCharacter.h"
#include "Components/PointLightComponent.h"
#include "GameFramework/Actor.h"
#include "Components/SceneComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	/** How far round the eye it is laid, across and up and down. */
	constexpr float DustReach = 320.f;
	constexpr float DustReachUp = 180.f;
	/** The width of a speck's card, cm: what is seen of it is about half. */
	constexpr float DustFinest = 0.17f;
	constexpr float DustCoarsest = 0.34f;
	/** How much of the lantern's light a speck catches. */
	constexpr float DustGlow = 0.6f;
	/** Nearer than this a speck is out of focus, and by how much right at the eye, cm. */
	constexpr float DustSharpFrom = 130.f;
	constexpr float DustBlur = 1.6f;
	/** One in so many is a fibre. */
	constexpr float DustFibres = 0.015f;
	/** The narrowest a card is drawn, for each centimetre of its distance: about three pixels, one of them bright. */
	constexpr float DustLeastAngle = 0.0040f;
	/** The engine's plane, whose face is +Z, turned to face back along +X. */
	const FQuat DustCard = FRotationMatrix::MakeFromZX(-FVector::ForwardVector, FVector::RightVector).ToQuat();
}

UDustMotesComponent::UDustMotesComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UDustMotesComponent::ConfigureVolume(const FVector& InExtent, const FVector& InCenter)
{
	Extent = InExtent;
	Center = InCenter;
}

void UDustMotesComponent::BeginPlay()
{
	Super::BeginPlay();

	// The finale's house has been dusted.
	if (RoomRestore::IsActive())
	{
		SetComponentTickEnabled(false);
		return;
	}

	Random.Initialize(771402);

	AActor* Owner = GetOwner();
	USceneComponent* Parent = Owner ? Owner->GetRootComponent() : nullptr;
	if (!Parent)
	{
		return;
	}

	UMaterialInterface* Speck = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_RoomDust.M_RoomDust"));
	if (!Speck)
	{
		UE_LOG(LogTemp, Warning, TEXT("Dust: no M_RoomDust (build_art.py -ArtStage=dust)"));
		SetComponentTickEnabled(false);
		return;
	}
	FRoomBuilder Build(Owner, Parent);
	// How much of the light they catch; -DustGlow=<value> tries another without a build.
	Glow = DustGlow;
	FParse::Value(FCommandLine::Get(), TEXT("DustGlow="), Glow);
	Lit = UMaterialInstanceDynamic::Create(Speck, this);
	Lit->SetScalarParameterValue(TEXT("Opacity"), 1.f);
	Motes = Build.Instances(FRoomShapes::Plane(), Lit);
	if (!Motes)
	{
		return;
	}
	Motes->SetCastShadow(false); // hundreds of shadow-casting specks would be pure cost for nothing
	Motes->SetReceivesDecals(false);
	Motes->SetNumCustomDataFloats(1);

	Positions.Reserve(MoteCount);
	Phases.Reserve(MoteCount);
	Sizes.Reserve(MoteCount);
	Lengths.Reserve(MoteCount);
	Turns.Reserve(MoteCount);
	TArray<FTransform> Start;
	for (int32 i = 0; i < MoteCount; ++i)
	{
		const float X = Random.FRandRange(-DustReach, DustReach);
		const float Y = Random.FRandRange(-DustReach, DustReach);
		const float Z = Random.FRandRange(-DustReachUp, DustReachUp);
		Positions.Add(FVector(X, Y, Z));
		Phases.Add(Random.FRandRange(0.f, 200.f));
		// Most of it is as fine as can be seen at all, a few specks are three times that.
		const float Coarse = FMath::Pow(Random.FRand(), 4.f);
		Sizes.Add(FMath::Lerp(DustFinest, DustCoarsest, Coarse));
		const float Fibre = Random.FRand();
		const float Long = Random.FRandRange(2.f, 4.f);
		Lengths.Add(Fibre < DustFibres ? Long : 1.f);
		Turns.Add(Random.FRandRange(0.f, 2.f * PI));
		Start.Add(FTransform(FQuat::Identity, Center, FVector::ZeroVector));
	}
	Motes->AddInstances(Start, false);
	Strengths.SetNumZeroed(MoteCount);
}

void UDustMotesComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Motes || Positions.Num() == 0 || !PC || !PC->PlayerCameraManager)
	{
		return;
	}
	ElapsedTime += DeltaTime;

	// Rooms too far off for their dust to be seen do nothing at all.
	const FTransform& Room = Motes->GetComponentTransform();
	const FVector Eye = Room.InverseTransformPosition(PC->PlayerCameraManager->GetCameraLocation());
	const FBox Volume(Center - Extent, Center + Extent);
	const bool bNear = Volume.ComputeSquaredDistanceToPoint(Eye) < FMath::Square(DustReach);
	if (Motes->IsVisible() != bNear)
	{
		Motes->SetVisibility(bNear);
	}
	if (!bNear)
	{
		return;
	}
	// The lantern, as it burns this frame.
	const ADetectiveCharacter* Detective = Cast<ADetectiveCharacter>(PC->GetPawn());
	const UPointLightComponent* Flame = Detective ? Detective->GetLanternLight() : nullptr;
	FLinearColor Burning = FLinearColor::Black;
	if (Flame && Flame->IsVisible())
	{
		Burning = Flame->GetLightColor() * (Flame->Intensity * Glow);
		Lit->SetVectorParameterValue(TEXT("LanternAt"), FLinearColor(Flame->GetComponentLocation()));
	}
	Lit->SetVectorParameterValue(TEXT("LanternGlow"), Burning);

	const FQuat Look = Room.InverseTransformRotation(PC->PlayerCameraManager->GetCameraRotation().Quaternion());

	// Wind coming through the broken window pushes the air along -Y.
	const float Gust = FMath::Clamp(WindStrength, 0.f, 1.f);
	const float T = ElapsedTime;
	const float Pace = 1.f + 2.2f * Gust;
	const auto Round = [](double& Value, double Middle, float Reach)
	{
		Value -= 2.0 * Reach * FMath::FloorToDouble((Value - Middle + Reach) / (2.0 * Reach));
	};

	// Reused rather than rebuilt every frame. Reset keeps the slack it already has.
	Transforms.Reset(Positions.Num());
	for (int32 i = 0; i < Positions.Num(); ++i)
	{
		FVector& P = Positions[i];
		const float Phase = Phases[i];

		// The room's air: slow, wide currents that belong to the place and not to the mote, so that
		// neighbours go the same way. Each speck on a path of its own looked like molecules.
		const FVector Air(
			2.1f * FMath::Sin(P.Y * 0.017f + T * 0.11f) + 1.3f * FMath::Sin(P.Z * 0.031f - T * 0.17f),
			2.1f * FMath::Sin(P.Z * 0.019f + T * 0.13f + 2.f) + 1.3f * FMath::Sin(P.X * 0.029f - T * 0.10f),
			1.3f * FMath::Sin(P.X * 0.021f + T * 0.09f + 4.f) + 0.8f * FMath::Sin(P.Y * 0.033f + T * 0.15f));
		P += Air * (Pace * DeltaTime);
		P.Y -= 7.f * Gust * DeltaTime;
		P.Z -= FallSpeed * (0.6f + 6.f * Sizes[i]) * DeltaTime;
		Round(P.X, Eye.X, DustReach);
		Round(P.Y, Eye.Y, DustReach);
		Round(P.Z, Eye.Z, DustReachUp);

		const FVector Off = P - Eye;
		const float Far = Off.Size();
		float Strength = 0.f;
		float Width = 0.f;
		if (Volume.IsInsideOrOn(P))
		{
			// Never narrower than the screen can draw without its flickering, and fainter by as much.
			const float Least = DustLeastAngle * Far;
			Width = FMath::Max(Sizes[i], Least);
			Strength = Sizes[i] / Width;
			// Too near to be in focus: wide and faint. Sharp, it was a ball in front of his face.
			const float Blurred = Width + DustBlur * FMath::Square(FMath::Clamp(1.f - Far / DustSharpFrom, 0.f, 1.f));
			Strength *= FMath::Cube(Width / Blurred);
			Width = Blurred;
			// Turning over as it goes, it catches the light and loses it.
			Strength *= 0.55f + 0.45f * FMath::Sin(T * (0.35f + 0.004f * Phase) + Phase);
			// In and out at the edge of what is laid, so that none appears.
			Strength *= FMath::Clamp((DustReach - Far) / 120.f, 0.f, 1.f);
			Strength *= FMath::Clamp((DustReachUp - FMath::Abs(Off.Z)) / 30.f, 0.f, 1.f);
		}
		Strengths[i] = Strength;
		// The card faces back along the look; a fibre lies across it at an angle that slowly turns.
		const FQuat Facing = Look * FQuat(FVector::ForwardVector, Turns[i] + 0.10f * T * FMath::Sin(Phase)) * DustCard;
		Transforms.Add(FTransform(Facing, P, FVector(Width / 100.f, Width * Lengths[i] / 100.f, 1.f) * (Strength > 0.004f ? 1.f : 0.f)));
	}

	Motes->SetCustomData(0, Positions.Num() - 1, Strengths, /*bMarkRenderStateDirty*/ false);
	Motes->BatchUpdateInstancesTransforms(0, Transforms, /*bWorldSpace*/ false, /*bMarkRenderStateDirty*/ true, /*bTeleport*/ true);
}
