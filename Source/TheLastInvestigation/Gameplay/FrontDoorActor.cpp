#include "FrontDoorActor.h"
#include "MansionExteriorActor.h"
#include "RoomBuildLibrary.h"
#include "StormWindowActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"

namespace
{
	constexpr float FrontDoorDark = 0.12f;
	/** Black for this long on the other side: the windows, the rain and the fog have to change over behind it. */
	constexpr float FrontDoorHeld = 0.45f;
	constexpr float FrontDoorLight = 0.5f;
	/** How far past the middle of the wall he goes over. Its place at the other door is short of that one's. */
	constexpr float FrontDoorOver = 15.f;

	/** The box of the view behind the opening. */
	constexpr float FrontDoorDepth = 160.f;
	constexpr float FrontDoorHalf = 110.f;
	constexpr float FrontDoorTop = 270.f;

	/** Where the two pictures were taken (door_view_out.png, door_view_in.png), and how far off what matters in each is. */
	const FVector FrontDoorNightFrom(420.f, 440.f, -174.f);
	const FVector FrontDoorHallFrom(-1272.f, 440.f, -174.f);
	constexpr float FrontDoorNightFar = 3000.f;
	constexpr float FrontDoorHallFar = 800.f;
	/** The night is laid lower and to the north than it lies, or from the hall there is no sky over the trees, and no moon. */
	const FVector FrontDoorNightShift(0.f, 200.f, -340.f);
	/** The pictures were taken without the film's curve; laid as they are, neither showed what it was from a few steps off. */
	constexpr float FrontDoorNightGlow = 7.f;
	constexpr float FrontDoorHallGlow = 8.f;

	constexpr float FrontDoorMoonCandelas = 900.f;
}

AFrontDoorActor::AFrontDoorActor()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	RootComponent->SetMobility(EComponentMobility::Movable);
}

void AFrontDoorActor::SpawnBoth(AActor* Owner, const FVector& HallDoorAt, const FVector& PorchDoorAt)
{
	FActorSpawnParameters Params;
	Params.Owner = Owner;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AFrontDoorActor* Out = Owner->GetWorld()->SpawnActor<AFrontDoorActor>(HallDoorAt, FRotator::ZeroRotator, Params))
	{
		Out->Build(true, PorchDoorAt - HallDoorAt);
	}
	if (AFrontDoorActor* In = Owner->GetWorld()->SpawnActor<AFrontDoorActor>(PorchDoorAt, FRotator::ZeroRotator, Params))
	{
		In->Build(false, HallDoorAt - PorchDoorAt);
	}
}

void AFrontDoorActor::Build(bool bFromHall, const FVector& Through)
{
	Shift = Through;
	Way = bFromHall ? 1.f : -1.f;
	FRoomBuilder Builder(this, RootComponent);

	// The floor goes on behind the sill, for the step or two he takes before the black.
	UMaterialInterface* Boards = Builder.Surface(RoomSurfaces::RoughWood, FLinearColor(0.10f, 0.095f, 0.09f));
	const float Face = 10.f;
	Builder.Box(FVector(Way * FrontDoorDepth * 0.5f, 0.f, -5.f), FRotator(0.f, 90.f, 0.f), FVector(FrontDoorHalf * 2.f, FrontDoorDepth + Face * 2.f, 10.f), Boards, true);

	UMaterialInterface* Master = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_RoomDoorView.M_RoomDoorView"));
	const TCHAR* Map = bFromHall ? TEXT("/Game/Textures/T_door_view_out.T_door_view_out") : TEXT("/Game/Textures/T_door_view_in.T_door_view_in");
	UTexture* Picture = LoadObject<UTexture>(nullptr, Map);
	UStaticMesh* Plane = FRoomShapes::Plane();
	if (!Master || !Picture || !Plane)
	{
		UE_LOG(LogTemp, Warning, TEXT("M_RoomDoorView not found: run Tools/build_art.py -ArtStage=doorview"));
		return;
	}
	View = UMaterialInstanceDynamic::Create(Master, this);
	View->SetTextureParameterValue(TEXT("ViewMap"), Picture);
	// Where the picture was taken from, as it lies from this door.
	const FVector From = (bFromHall ? FrontDoorNightFrom + FrontDoorNightShift : FrontDoorHallFrom) - Shift;
	View->SetVectorParameterValue(TEXT("From"), FLinearColor(From.X, From.Y, From.Z, 1.f));
	View->SetScalarParameterValue(TEXT("Way"), Way);
	View->SetScalarParameterValue(TEXT("Far"), bFromHall ? FrontDoorNightFar : FrontDoorHallFar);

	auto Sheet = [&](const FVector& At, const FVector& Normal, float Wide, float High, const FVector& Up, UMaterialInterface* Mat)
	{
		UStaticMeshComponent* Card = NewObject<UStaticMeshComponent>(this);
		Card->SetupAttachment(RootComponent);
		Card->SetStaticMesh(Plane);
		Card->SetMaterial(0, Mat);
		Card->SetRelativeLocationAndRotation(At, FRotationMatrix::MakeFromZY(Normal, -Up).Rotator());
		Card->SetRelativeScale3D(FVector(Wide, High, 1.f) / FVector(100.f, 100.f, 1.f));
		Card->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Card->SetCastShadow(false);
		Card->SetReceivesDecals(false);
		Card->RegisterComponent();
	};
	const FVector Back(-Way, 0.f, 0.f);
	Sheet(FVector(Way * FrontDoorDepth, 0.f, FrontDoorTop * 0.5f), Back, FrontDoorHalf * 2.f, FrontDoorTop, FVector::UpVector, View);
	for (const float Side : { -1.f, 1.f })
	{
		Sheet(FVector(Way * FrontDoorDepth * 0.5f, Side * FrontDoorHalf, FrontDoorTop * 0.5f), FVector(0.f, -Side, 0.f), FrontDoorDepth, FrontDoorTop, FVector::UpVector, View);
	}
	Sheet(FVector(Way * FrontDoorDepth * 0.5f, 0.f, FrontDoorTop), FVector(0.f, 0.f, -1.f), FrontDoorHalf * 2.f, FrontDoorDepth, FVector(1.f, 0.f, 0.f), View);

	if (!bFromHall)
	{
		return;
	}
	// The rain in front of the picture, which stands still.
	UMaterialInterface* RainMaster = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_RoomRain.M_RoomRain"));
	UTexture* RainSheet = LoadObject<UTexture>(nullptr, TEXT("/Game/Textures/T_rain_sheet.T_rain_sheet"));
	if (RainMaster && RainSheet)
	{
		Rain = UMaterialInstanceDynamic::Create(RainMaster, this);
		Rain->SetTextureParameterValue(TEXT("StreakMap"), RainSheet);
		Rain->SetScalarParameterValue(TEXT("Opacity"), 0.42f);
		Rain->SetVectorParameterValue(TEXT("FadeNear"), FLinearColor(20.f, 60.f, 0.f, 1.f));
		Rain->SetVectorParameterValue(TEXT("FadeFar"), FLinearColor(2600.f, 3400.f, 0.f, 1.f));
		Rain->SetVectorParameterValue(TEXT("TilingXY"), FLinearColor(1.5f, 1.5f * FrontDoorTop / (FrontDoorHalf * 2.f), 0.f, 1.f));
		Rain->SetVectorParameterValue(TEXT("Pan"), FLinearColor(0.f, 1.6f, 0.f, 1.f));
		// Its top is the sheet's foot, as on the curtains outside: the pan runs towards the map's top, and the other way up it rained upwards.
		Sheet(FVector(Way * (FrontDoorDepth - 12.f), 0.f, FrontDoorTop * 0.5f), Back, FrontDoorHalf * 2.f, FrontDoorTop, -FVector::UpVector, Rain);
	}

	// The moon stands over the drive a little to the south, low (the storm's sky, StormForestActor).
	Moon = NewObject<USpotLightComponent>(this);
	Moon->SetupAttachment(RootComponent);
	Moon->SetRelativeLocationAndRotation(FVector(350.f, 81.f, 235.f), FRotator(-17.f, 193.f, 0.f));
	Moon->SetIntensityUnits(ELightUnits::Candelas);
	Moon->SetIntensity(FrontDoorMoonCandelas);
	Moon->SetLightColor(FLinearColor(0.55f, 0.68f, 1.f));
	Moon->SetOuterConeAngle(28.f);
	Moon->SetInnerConeAngle(20.f);
	Moon->SetAttenuationRadius(1500.f);
	Moon->SetSourceRadius(6.f);
	Moon->SetSpecularScale(0.3f);
	Moon->SetCastShadows(true);
	Moon->SetVolumetricScatteringIntensity(0.6f);
	Moon->RegisterComponent();
}

void AFrontDoorActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn || !PC->PlayerCameraManager)
	{
		return;
	}
	float Flash = 0.f;
	for (TActorIterator<AStormWindowActor> It(GetWorld()); It; ++It)
	{
		Flash = FMath::Max(Flash, It->GetFlashAlpha());
	}
	const bool bFromHall = Way > 0.f;
	if (View)
	{
		View->SetScalarParameterValue(TEXT("Intensity"), bFromHall ? FrontDoorNightGlow * (1.f + Flash * 6.f) : FrontDoorHallGlow * (1.f + Flash * 3.f));
	}
	if (Rain)
	{
		Rain->SetScalarParameterValue(TEXT("Intensity"), 4.f * (1.f + Flash * 7.f));
	}
	if (Moon)
	{
		// Only for the hall it shines into.
		const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
		const bool bSeen = AMansionExteriorActor::IsInHouse(Eye.X, Eye.Y) && Eye.X < GetActorLocation().X + 200.f && FVector::Dist(Eye, GetActorLocation()) < 1700.f;
		if (Moon->IsVisible() != bSeen)
		{
			Moon->SetVisibility(bSeen);
		}
		Moon->SetIntensity(FrontDoorMoonCandelas * (1.f + Flash * 8.f));
	}

	const FVector Off = Pawn->GetActorLocation() - GetActorLocation();
	if (!bGoing && Off.X * Way > FrontDoorOver && Off.X * Way < FrontDoorDepth && FMath::Abs(Off.Y) < FrontDoorHalf && Off.Z > 0.f && Off.Z < FrontDoorTop)
	{
		Leave();
	}
}

void AFrontDoorActor::Leave()
{
	bGoing = true;
	GetWorld()->GetFirstPlayerController()->PlayerCameraManager->StartCameraFade(0.f, 1.f, FrontDoorDark, FLinearColor::Black, /*bShouldFadeAudio*/ false, /*bHoldWhenFinished*/ true);
	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer, this, &AFrontDoorActor::Arrive, FrontDoorDark + 0.03f, false);
}

void AFrontDoorActor::Arrive()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (Pawn)
	{
		// The same step at the other door, going the way he was going and looking where he looked. Never
		// short of its sill: turned round in the black, he would be sent straight back.
		FVector To = Pawn->GetActorLocation() + Shift;
		const FVector Other = GetActorLocation() + Shift;
		To.X = Other.X + Way * FMath::Max((To.X - Other.X) * Way, FrontDoorOver);
		To.Y = Other.Y + FMath::Clamp(To.Y - Other.Y, -40.f, 40.f);
		Pawn->SetActorLocation(To, /*bSweep*/ false, nullptr, ETeleportType::TeleportPhysics);
		PC->SetIgnoreMoveInput(true);
		UE_LOG(LogTemp, Log, TEXT("Front door: through to %s"), *To.ToCompactString());
	}
	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		bGoing = false;
		if (APlayerController* Through = GetWorld()->GetFirstPlayerController())
		{
			Through->SetIgnoreMoveInput(false);
			Through->PlayerCameraManager->StartCameraFade(1.f, 0.f, FrontDoorLight, FLinearColor::Black, false, false);
		}
	}), FrontDoorHeld, false);
}
