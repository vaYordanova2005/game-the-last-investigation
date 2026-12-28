#include "HouseSoundActor.h"
#include "ExploreMode.h"
#include "InvestigationSettings.h"
#include "MansionExteriorActor.h"
#include "StormWindowActor.h"
#include "Components/AudioComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstance.h"
#include "Misc/PackageName.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundBase.h"

namespace
{
	const TCHAR* const HouseSoundNames[] = {
		TEXT("house_rain"), TEXT("house_wind"), TEXT("thunder_near"), TEXT("thunder_far"),
		TEXT("step_wood"), TEXT("step_stone"), TEXT("step_carpet"), TEXT("step_grass"), TEXT("step_gravel"), TEXT("run_wood"), TEXT("run_stone"),
		TEXT("door_creak"), TEXT("door_latch"), TEXT("door_shut"), TEXT("door_locked"), TEXT("lock_key"),
		TEXT("drawer_slide"), TEXT("drawer_shut"), TEXT("cupboard_creak"), TEXT("cupboard_shut"),
		TEXT("lock_dial"), TEXT("lock_wrong"), TEXT("lock_open"), TEXT("lock_drop"),
		TEXT("item_key"), TEXT("item_lift"), TEXT("item_put"),
		TEXT("lantern_light"), TEXT("lantern_out"), TEXT("lantern_lift") };

	/** The storm at a window and in the middle of the house. */
	constexpr float HouseRainVolume = 0.24f;
	constexpr float HouseWindVolume = 0.24f;
	constexpr float HouseStormFarLevel = 0.18f;
	constexpr float HouseStormNear = 140.f;
	constexpr float HouseStormFar = 600.f;
	/** Under the ground, and in a room with no window. */
	constexpr float HouseStormCellarLevel = 0.05f;
	constexpr float HouseStormSealedLevel = 0.10f;

	constexpr float HouseThunderVolume = 1.3f;

	/** One step to this many centimetres, walking and crouched. */
	constexpr float HouseStride = 112.f;
	constexpr float HouseStrideCrouched = 82.f;
	constexpr float HouseStepVolume = 0.55f;

	/** The name of the photograph a component wears: its material's, up to the asset it was made from. */
	FString HouseSurfaceName(const UPrimitiveComponent& Part)
	{
		const UMaterialInterface* Mat = Part.GetNumMaterials() > 0 ? Part.GetMaterial(0) : nullptr;
		while (const UMaterialInstance* Instance = Cast<UMaterialInstance>(Mat))
		{
			if (Instance->GetName().StartsWith(TEXT("MI_")))
			{
				return Instance->GetName();
			}
			Mat = Instance->Parent;
		}
		return FString();
	}
}

AHouseSoundActor::AHouseSoundActor()
{
	PrimaryActorTick.bCanEverTick = true;
	// The storm goes on being heard, and following its slider, while the game is paused.
	PrimaryActorTick.bTickEvenWhenPaused = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AHouseSoundActor::BeginPlay()
{
	Super::BeginPlay();
	auto Load = [this](const FString& Name) -> USoundBase*
	{
		const FString Package = TEXT("/Game/Sounds/") + Name;
		if (!FPackageName::DoesPackageExist(Package))
		{
			return nullptr;
		}
		USoundBase* Wave = LoadObject<USoundBase>(nullptr, *(Package + TEXT(".") + Name));
		if (Wave)
		{
			Loaded.Add(Wave);
		}
		return Wave;
	};
	for (const TCHAR* Name : HouseSoundNames)
	{
		FVariants& Set = Sounds.Add(Name);
		if (USoundBase* Only = Load(Name))
		{
			Set.Waves.Add(Only);
		}
		for (int32 i = 1; USoundBase* One = Load(FString::Printf(TEXT("%s_%d"), Name, i)); ++i)
		{
			Set.Waves.Add(One);
		}
		if (Set.Waves.IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("House sounds: no %s (run make_house_sounds.py, then build_art.py -ArtStage=sounds)"), Name);
		}
	}
	Rain = StartLoop(TEXT("house_rain"));
	Wind = StartLoop(TEXT("house_wind"));
	UE_LOG(LogTemp, Log, TEXT("House sounds: %d loaded"), Loaded.Num());
}

AHouseSoundActor* AHouseSoundActor::Find(const UObject* Context)
{
	const UWorld* World = Context ? Context->GetWorld() : nullptr;
	static TWeakObjectPtr<AHouseSoundActor> Known;
	if (World && (!Known.IsValid() || Known->GetWorld() != World))
	{
		Known.Reset();
		for (TActorIterator<AHouseSoundActor> It(World); It; ++It)
		{
			Known = *It;
			break;
		}
	}
	return World ? Known.Get() : nullptr;
}

USoundBase* AHouseSoundActor::Pick(const TCHAR* Name)
{
	FVariants* Set = Sounds.Find(Name);
	if (!Set || Set->Waves.IsEmpty())
	{
		return nullptr;
	}
	int32 Index = FMath::RandHelper(Set->Waves.Num());
	if (Index == Set->Last)
	{
		Index = (Index + 1) % Set->Waves.Num();
	}
	Set->Last = Index;
	return Set->Waves[Index];
}

void AHouseSoundActor::Play(const UObject* Context, const TCHAR* Name, const FVector& At, float Volume, float Falloff)
{
	AHouseSoundActor* House = Find(Context);
	USoundBase* Wave = House ? House->Pick(Name) : nullptr;
	if (!Wave)
	{
		return;
	}
	UAudioComponent* Audio = NewObject<UAudioComponent>(House);
	Audio->bAutoActivate = false;
	Audio->bAutoDestroy = true;
	Audio->SetSound(Wave);
	Audio->SetVolumeMultiplier(Volume);
	Audio->SetPitchMultiplier(FMath::FRandRange(0.95f, 1.05f));
	Audio->bOverrideAttenuation = true;
	Audio->AttenuationOverrides.bAttenuate = true;
	Audio->AttenuationOverrides.bSpatialize = true;
	Audio->AttenuationOverrides.AttenuationShape = EAttenuationShape::Sphere;
	Audio->AttenuationOverrides.AttenuationShapeExtents = FVector(200.f, 0.f, 0.f);
	Audio->AttenuationOverrides.FalloffDistance = Falloff;
	UE_LOG(LogTemp, Verbose, TEXT("House sound %s %.3f %.0f %.0f %.0f %.2f %.0f"), *Wave->GetName(), House->GetWorld()->GetTimeSeconds(), At.X, At.Y, At.Z, Volume, Falloff);
	Audio->SetWorldLocation(At);
	Audio->RegisterComponent();
	Audio->Play();
}

void AHouseSoundActor::PlayHeld(const UObject* Context, const TCHAR* Name, float Volume)
{
	AHouseSoundActor* House = Find(Context);
	if (USoundBase* Wave = House ? House->Pick(Name) : nullptr)
	{
		UGameplayStatics::PlaySound2D(House, Wave, Volume, FMath::FRandRange(0.96f, 1.04f));
	}
}

void AHouseSoundActor::PlayRunning(const ACharacter& Walker, const FVector& At, float Volume)
{
	if (AHouseSoundActor* House = Find(&Walker))
	{
		const bool bStone = FCString::Strcmp(House->FloorUnder(Walker), TEXT("step_stone")) == 0;
		Play(&Walker, bStone ? TEXT("run_stone") : TEXT("run_wood"), At, Volume * UInvestigationSettings::Get().GetHorrorGain(), 2400.f);
	}
}

UAudioComponent* AHouseSoundActor::StartLoop(const TCHAR* Name)
{
	USoundBase* Wave = Pick(Name);
	if (!Wave)
	{
		return nullptr;
	}
	UAudioComponent* Audio = NewObject<UAudioComponent>(this);
	Audio->bAutoActivate = false;
	Audio->bAllowSpatialization = false;
	Audio->bIsUISound = true;
	Audio->SetSound(Wave);
	Audio->SetVolumeMultiplier(0.01f);
	Audio->SetLowPassFilterEnabled(true);
	Audio->SetLowPassFilterFrequency(StormCutoff);
	Audio->SetupAttachment(GetRootComponent());
	Audio->RegisterComponent();
	Audio->Play();
	return Audio;
}

void AHouseSoundActor::FindHouse()
{
	bFoundHouse = true;
	for (TActorIterator<AStormWindowActor> It(GetWorld()); It; ++It)
	{
		const FStormWindowSetup& Opening = It->GetSetup();
		Windows.Add(It->GetActorLocation() + FVector(0.f, 0.f, (Opening.SillHeight + Opening.TopHeight) * 0.5f));
		if (It->IsLead())
		{
			Storm = *It;
			HeardStrike = It->GetStrikeCount();
		}
	}
	// Explored, the front door stands open on the storm.
	if (ExploreMode::IsActive())
	{
		Windows.Add(FVector(AMansionExteriorActor::BlockEastFace, AMansionExteriorActor::FrontDoorY, AMansionExteriorActor::GroundFloorZ + 110.f));
	}
	// The carpets and runners are all flat sheets of cloth (FRoomBuilder::Cloth) with nothing to
	// stand on: he walks on the floor under them.
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		TInlineComponentArray<UProceduralMeshComponent*> Sheets(*It);
		for (const UProceduralMeshComponent* Sheet : Sheets)
		{
			const FBox Box = Sheet->Bounds.GetBox();
			const FVector Size = Box.GetSize();
			if (Size.Z > 12.f || Size.X < 80.f || Size.Y < 80.f || Sheet->bHiddenInGame)
			{
				continue;
			}
			const FString Surface = HouseSurfaceName(*Sheet);
			if (Surface.Contains(TEXT("linen")) || Surface.Contains(TEXT("jacquard")) || Surface.Contains(TEXT("_rug")))
			{
				Rugs.Add(Box);
			}
		}
	}
	UE_LOG(LogTemp, Log, TEXT("House sounds: %d windows, storm %s, %d rugs"), Windows.Num(), Storm.IsValid() ? TEXT("found") : TEXT("missing"), Rugs.Num());
}

void AHouseSoundActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bFoundHouse)
	{
		FindHouse();
	}
	TickStorm(DeltaTime);
	if (GetWorld()->IsPaused())
	{
		return;
	}
	TickThunder(DeltaTime);
	TickSteps(DeltaTime);
}

void AHouseSoundActor::TickStorm(float DeltaTime)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}
	// Loud and clear at a window, a wash through the walls away from one, a murmur in the cellar.
	float Level = HouseStormFarLevel;
	float Cutoff = 900.f;
	if (AStormWindowActor::IsViewOutside())
	{
		Level = 1.3f;
		Cutoff = 16000.f;
	}
	else if (AStormWindowActor::IsViewUnderground())
	{
		Level = HouseStormCellarLevel;
		Cutoff = 420.f;
	}
	else if (AStormWindowActor::IsViewSealed())
	{
		Level = HouseStormSealedLevel;
		Cutoff = 800.f;
	}
	else
	{
		const FVector Eye = PC->PlayerCameraManager->GetCameraLocation();
		float Nearest = HouseStormFar;
		for (const FVector& Window : Windows)
		{
			// A storey is a floor away as well as three metres.
			const FVector Away = Window - Eye;
			Nearest = FMath::Min(Nearest, static_cast<float>(FVector(Away.X, Away.Y, Away.Z * 2.5f).Size()));
		}
		const float Close = FMath::Square(1.f - FMath::Clamp((Nearest - HouseStormNear) / (HouseStormFar - HouseStormNear), 0.f, 1.f));
		Level = FMath::Lerp(HouseStormFarLevel, 1.f, Close);
		Cutoff = FMath::Lerp(900.f, 7000.f, Close);
	}
	StormLevel = FMath::FInterpTo(StormLevel, Level, DeltaTime, 1.8f);
	StormCutoff = FMath::FInterpTo(StormCutoff, Cutoff, DeltaTime, 1.8f);
	const float Gain = UInvestigationSettings::Get().GetStormGain();
	const float Gust = Storm.IsValid() ? Storm->GetWindGust() : 0.5f;
	if (Rain)
	{
		Rain->SetVolumeMultiplier(HouseRainVolume * Gain * StormLevel * FMath::Lerp(0.85f, 1.15f, Gust));
		Rain->SetLowPassFilterFrequency(StormCutoff);
	}
	if (Wind)
	{
		Wind->SetVolumeMultiplier(HouseWindVolume * Gain * StormLevel * FMath::Lerp(0.35f, 1.35f, Gust));
		Wind->SetLowPassFilterFrequency(StormCutoff);
	}
}

void AHouseSoundActor::TickThunder(float DeltaTime)
{
	if (Storm.IsValid() && Storm->GetStrikeCount() != HeardStrike)
	{
		HeardStrike = Storm->GetStrikeCount();
		// The hanged man's strike brings its own (horror_thunder).
		if (!Storm->HasOwnThunder())
		{
			// To ground, close by: a second or so behind the light. In the cloud: further, softer, later.
			const bool bNear = Storm->IsGroundStrike();
			Coming.Add({ bNear ? FMath::FRandRange(0.5f, 1.7f) : FMath::FRandRange(1.8f, 4.5f), bNear,
				bNear ? FMath::FRandRange(0.75f, 1.f) : FMath::FRandRange(0.35f, 0.65f) });
		}
	}
	for (int32 i = Coming.Num() - 1; i >= 0; --i)
	{
		Coming[i].In -= DeltaTime;
		if (Coming[i].In > 0.f)
		{
			continue;
		}
		if (USoundBase* Wave = Pick(Coming[i].bNear ? TEXT("thunder_near") : TEXT("thunder_far")))
		{
			// Thunder goes through walls better than rain does.
			const float Through = FMath::Lerp(0.55f, 1.f, FMath::Clamp(StormLevel, 0.f, 1.f));
			if (UAudioComponent* Audio = UGameplayStatics::SpawnSound2D(this, Wave, HouseThunderVolume * Coming[i].Volume * Through * UInvestigationSettings::Get().GetStormGain(), FMath::FRandRange(0.92f, 1.06f)))
			{
				Audio->SetLowPassFilterEnabled(true);
				Audio->SetLowPassFilterFrequency(FMath::Max(StormCutoff, 600.f));
			}
		}
		Coming.RemoveAt(i);
	}
}

const TCHAR* AHouseSoundActor::FloorUnder(const ACharacter& Walker)
{
	const FVector Feet = Walker.GetActorLocation() - FVector(0.f, 0.f, Walker.GetSimpleCollisionHalfHeight());
	for (const FBox& Rug : Rugs)
	{
		if (Feet.X > Rug.Min.X && Feet.X < Rug.Max.X && Feet.Y > Rug.Min.Y && Feet.Y < Rug.Max.Y && FMath::Abs(Feet.Z - Rug.Max.Z) < 14.f)
		{
			return TEXT("step_carpet");
		}
	}
	// What the walking itself found: the stairs are ramps that no trace of ours would hit, and theirs is wood.
	if (const UPrimitiveComponent* Floor = Walker.GetCharacterMovement()->CurrentFloor.HitResult.GetComponent())
	{
		const FString Surface = HouseSurfaceName(*Floor);
		for (const TCHAR* Stone : { TEXT("tiles"), TEXT("mosaic"), TEXT("marble"), TEXT("brick"), TEXT("blocks"), TEXT("concrete") })
		{
			if (Surface.Contains(Stone))
			{
				return TEXT("step_stone");
			}
		}
		// Outside (ExploreMode).
		if (Surface.Contains(TEXT("gravel")))
		{
			return TEXT("step_gravel");
		}
		if (Surface.Contains(TEXT("forrest_ground")))
		{
			return TEXT("step_grass");
		}
	}
	return TEXT("step_wood");
}

void AHouseSoundActor::TickSteps(float DeltaTime)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const ACharacter* Walker = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	const float Speed = Walker ? Walker->GetVelocity().Size2D() : 0.f;
	if (!Walker || Speed < 20.f || !Walker->GetCharacterMovement()->IsMovingOnGround())
	{
		bWasMoving = false;
		return;
	}
	const bool bLow = Walker->IsCrouched();
	const float Stride = bLow ? HouseStrideCrouched : HouseStride;
	if (!bWasMoving)
	{
		// The first foot comes down soon after he sets off, not a whole stride later.
		bWasMoving = true;
		Walked = Stride * 0.55f;
	}
	Walked += Speed * DeltaTime;
	if (Walked >= Stride)
	{
		Walked = 0.f;
		PlayHeld(this, FloorUnder(*Walker), HouseStepVolume * (bLow ? 0.45f : 1.f) * FMath::FRandRange(0.8f, 1.f));
	}
}
