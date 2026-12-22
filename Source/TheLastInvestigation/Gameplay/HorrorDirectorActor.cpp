#include "HorrorDirectorActor.h"
#include "DetectiveCharacter.h"
#include "RoomBuildLibrary.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Sound/SoundBase.h"

namespace
{
	const TCHAR* HorrorWomanModel = TEXT("figure_woman");
	const TCHAR* HorrorGirlModel = TEXT("figure_girl");
	/** Eye heights of the two (make_figures.py: 168 and 148 tall). */
	constexpr float HorrorWomanEye = 156.f;
	/** In the corridor she stands 180 tall: at her own 168 she looked small, her head under his eye line. */
	constexpr float HorrorWomanScale = 180.f / 168.f;
	constexpr float HorrorGirlEye = 134.f;

	/** He is off from her, and she can be back. */
	constexpr float HorrorWomanNear = 260.f;
	/** He is about to walk into her. */
	constexpr float HorrorWomanTouch = 130.f;
	/** The cold light on the corridor behind her. */
	constexpr float HorrorWomanBacklight = 80.f;
	/** And the little on herself, a light only she is on: a dark figure rather than a hole. */
	constexpr float HorrorWomanGlow = 9.f;
	/** How long he may look at her. */
	constexpr float HorrorWomanLook = 2.f;

	/** The melody alone, before she can be there; and when she comes even if he has not turned his back.
	 *  The melody itself plays on until he sees her: it waits for him (the user, 12-22). */
	constexpr float HorrorGirlWait = 5.f;
	constexpr float HorrorGirlLatest = 10.f;
	/** How long he may look at her. */
	constexpr float HorrorGirlLook = 2.f;
	constexpr float HorrorGirlNear = 175.f;
	constexpr float HorrorFaceSeconds = 1.f;
	/** Past this off the middle of the view nothing of her is in frame (90 degrees of view, and her width). */
	constexpr float HorrorOutOfView = 64.f;
	/** Within this of where he looks, up and down too, and for this long, he has seen her: she goes only
	 *  after that, so neither can be missed (the user, 12-22). In the dark it takes longer. */
	constexpr float HorrorInView = 27.f;
	constexpr float HorrorSeenAfter = 0.35f;
	/** And once seen she is there at least this long, whatever he does. */
	constexpr float HorrorLeastSeen = 0.9f;
	constexpr float HorrorSeenAfterDark = 1.2f;
}

AHorrorDirectorActor::AHorrorDirectorActor()
{
	PrimaryActorTick.bCanEverTick = true;
	HorrorRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HorrorRoot"));
	SetRootComponent(HorrorRoot);
}

UStaticMeshComponent* AHorrorDirectorActor::BuildFigure(FRoomBuilder& Build, bool bGirl, const FVector& Location, float Yaw, UMaterialInterface* Silhouette)
{
	UStaticMeshComponent* Mesh = Build.Prop(bGirl ? HorrorGirlModel : HorrorWomanModel, Location, FRotator(0.f, Yaw, 0.f), 0.f, /*bBlockingCollision*/ false);
	if (!Mesh)
	{
		return nullptr;
	}
	Mesh->SetReceivesDecals(false);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (Silhouette)
	{
		for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
		{
			Mesh->SetMaterial(Slot, Silhouette);
		}
		return Mesh;
	}

	// The skirt is the house's linen in the dress's colour (the photograph is blue, so the tint is
	// worked back from its measured mean), on UVs already in repeats.
	const FLinearColor Cloth = bGirl ? FLinearColor(0.33f, 0.023f, 0.013f) : FLinearColor(0.040f, 0.100f, 0.040f);
	if (UMaterialInstanceDynamic* Skirt = Build.Surface(RoomSurfaces::Drapery, Cloth, 1.3f))
	{
		Skirt->SetVectorParameterValue(TEXT("TilingXY"), FLinearColor(1.f, 1.f, 0.f, 1.f));
		Skirt->SetVectorParameterValue(TEXT("UVOffset"), FLinearColor(0.f, 0.f, 0.f, 1.f));
		Mesh->SetMaterialByName(TEXT("Skirt"), Skirt);
	}
	// The rest in their own maps, taken down into the house's dark: a live skin and yellow hair a
	// metre from the lantern are the brightest things in any room.
	struct FDim { const TCHAR* Slot; FLinearColor Tint; float Roughness; };
	const FDim Dims[] = {
		{ TEXT("Skin"), FLinearColor(0.40f, 0.42f, 0.43f), 1.2f },
		{ TEXT("Dress"), FLinearColor(0.42f, 0.42f, 0.42f), 1.4f },
		{ TEXT("Hair"), FLinearColor(0.34f, 0.32f, 0.29f), 1.3f },
		{ TEXT("Brows"), FLinearColor(0.40f, 0.40f, 0.40f), 1.3f },
		{ TEXT("Shoes"), FLinearColor(0.30f, 0.30f, 0.30f), 1.2f },
	};
	for (const FDim& D : Dims)
	{
		const int32 Index = Mesh->GetMaterialIndex(FName(D.Slot));
		if (Index == INDEX_NONE)
		{
			continue;
		}
		if (UMaterialInstanceDynamic* Mat = UMaterialInstanceDynamic::Create(Mesh->GetMaterial(Index), Mesh))
		{
			Mat->SetVectorParameterValue(TEXT("Tint"), D.Tint);
			Mat->SetScalarParameterValue(TEXT("RoughnessScale"), D.Roughness);
			Mesh->SetMaterial(Index, Mat);
		}
	}
	return Mesh;
}

void AHorrorDirectorActor::BeginPlay()
{
	Super::BeginPlay();

	FRoomBuilder Build(this, HorrorRoot);

	// Four and a half metres down from the bedroom's door, on the runner: at the archway itself she was too far
	// off to be made out. The stained glass is still straight behind her. Facing down the corridor (+X: local +Y
	// is her front, so a quarter turn back).
	WomanSpot = FVector(Setup.Corridor.Min.X + 1000.f, Setup.Corridor.GetCenter().Y + 12.f, 3.f);
	WomanMesh = BuildFigure(Build, false, WomanSpot, -90.f);
	if (WomanMesh)
	{
		// No light in the corridor is on her channel, the lantern's least of all: she is a dark shape
		// against the stained glass, never a lit woman (the user's choice).
		WomanMesh->SetLightingChannels(false, false, true);
		WomanMesh->SetCastShadow(false);
		WomanMesh->SetRelativeScale3D(WomanMesh->GetRelativeScale3D() * HorrorWomanScale);
		// Black on black she was not there at all, so the corridor behind her is faintly lit, cold as
		// the window past it, and she stands out against that. Only while he is out there with her
		// (TickWoman), and it goes when she goes.
		WomanBacklight = NewObject<UPointLightComponent>(this, TEXT("WomanBacklight"));
		WomanBacklight->SetMobility(EComponentMobility::Movable);
		WomanBacklight->AttachToComponent(HorrorRoot, FAttachmentTransformRules::KeepRelativeTransform);
		WomanBacklight->SetRelativeLocation(WomanSpot + FVector(-230.f, 0.f, 120.f));
		WomanBacklight->SetIntensityUnits(ELightUnits::Candelas);
		WomanBacklight->SetIntensity(HorrorWomanBacklight);
		WomanBacklight->SetAttenuationRadius(620.f);
		WomanBacklight->SetSourceRadius(20.f);
		WomanBacklight->SetSpecularScale(0.2f);
		WomanBacklight->SetLightColor(FLinearColor(0.55f, 0.70f, 1.f));
		WomanBacklight->SetCastShadows(true);
		WomanBacklight->SetVolumetricScatteringIntensity(2.f);
		WomanBacklight->SetVisibility(false);
		WomanBacklight->RegisterComponent();
		AddInstanceComponent(WomanBacklight);

		UPointLightComponent* Glow = NewObject<UPointLightComponent>(this, TEXT("WomanGlow"));
		Glow->SetMobility(EComponentMobility::Movable);
		Glow->AttachToComponent(WomanMesh, FAttachmentTransformRules::KeepRelativeTransform);
		Glow->SetRelativeLocation(FVector(70.f, 90.f, 215.f));
		Glow->SetLightingChannels(false, false, true);
		Glow->SetIntensityUnits(ELightUnits::Candelas);
		Glow->SetIntensity(HorrorWomanGlow);
		Glow->SetAttenuationRadius(260.f);
		Glow->SetSourceRadius(10.f);
		Glow->SetLightColor(FLinearColor(0.70f, 0.80f, 1.f));
		Glow->SetCastShadows(false);
		Glow->SetVolumetricScatteringIntensity(0.f);
		Glow->SetIndirectLightingIntensity(0.f);
		Glow->RegisterComponent();
		AddInstanceComponent(Glow);
	}

	// The corner past the bookcase, between her ukulele and the toy shelf, her face to the corner
	// and the basket of soft toys in it (ANurseryActor::BuildToys) at her feet, clear of them.
	GirlSpot = FVector(Setup.Nursery.Min.X + 76.f, Setup.Nursery.Max.Y - 90.f, 1.f);
	GirlMesh = BuildFigure(Build, true, GirlSpot, 45.f);
	if (GirlMesh)
	{
		GirlMesh->SetVisibility(false);
	}

	FaceSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sounds/horror_face.horror_face"));
	if (FaceSound)
	{
		UGameplayStatics::PrimeSound(FaceSound);
	}

	FString Held;
	FParse::Value(FCommandLine::Get(), TEXT("-HorrorShot="), Held);
	if (Held == TEXT("face") || Held == TEXT("notebook"))
	{
		bFaceForShot = Held == TEXT("face");
		Woman.Enter(EPhase::Done);
		Girl.Enter(EPhase::Done);
		if (WomanMesh)
		{
			WomanMesh->SetVisibility(false, /*bPropagateToChildren*/ true);
		}
	}
	else if (!Held.IsEmpty())
	{
		bHeldForShot = true;
		if (GirlMesh)
		{
			GirlMesh->SetVisibility(Held == TEXT("girl"));
		}
		if (WomanMesh)
		{
			WomanMesh->SetVisibility(Held == TEXT("woman"), /*bPropagateToChildren*/ true);
			WomanBacklight->SetVisibility(Held == TEXT("woman"));
		}
	}
}

float AHorrorDirectorActor::AngleOff(const FVector& Eye, const FVector& Look, const FVector& Point)
{
	const FVector2D To = FVector2D(Point - Eye).GetSafeNormal();
	const FVector2D Way = FVector2D(Look).GetSafeNormal();
	return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(static_cast<float>(FVector2D::DotProduct(To, Way)), -1.f, 1.f)));
}

bool AHorrorDirectorActor::HasLineTo(const FVector& Eye, const FVector& Point) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(HorrorSight), false, this);
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		Params.AddIgnoredActor(PC->GetPawn());
	}
	const FTransform& Frame = GetActorTransform();
	return !GetWorld()->LineTraceTestByChannel(Frame.TransformPosition(Eye), Frame.TransformPosition(Point), ECC_Visibility, Params);
}

UAudioComponent* AHorrorDirectorActor::PlayAt(const TCHAR* Sound, const FVector& Location, float Volume, float Inner, float Falloff)
{
	USoundBase* Wave = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Sounds/%s.%s"), Sound, Sound));
	if (!Wave)
	{
		UE_LOG(LogTemp, Warning, TEXT("Horror: no sound %s (run build_art.py -ArtStage=sounds)"), Sound);
		return nullptr;
	}
	UAudioComponent* Audio = NewObject<UAudioComponent>(this);
	Audio->bAutoActivate = false;
	Audio->SetSound(Wave);
	Audio->SetVolumeMultiplier(Volume);
	Audio->bOverrideAttenuation = true;
	Audio->AttenuationOverrides.bAttenuate = true;
	Audio->AttenuationOverrides.bSpatialize = true;
	Audio->AttenuationOverrides.AttenuationShape = EAttenuationShape::Sphere;
	Audio->AttenuationOverrides.AttenuationShapeExtents = FVector(Inner, 0.f, 0.f);
	Audio->AttenuationOverrides.FalloffDistance = Falloff;
	Audio->AttachToComponent(HorrorRoot, FAttachmentTransformRules::KeepRelativeTransform);
	Audio->SetRelativeLocation(Location);
	Audio->RegisterComponent();
	Audio->Play();
	return Audio;
}

void AHorrorDirectorActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ADetectiveCharacter* Detective = PC ? Cast<ADetectiveCharacter>(PC->GetPawn()) : nullptr;
	if (bHeldForShot || !Detective || Detective->IsWakingUp())
	{
		return;
	}
	FVector Eye;
	FRotator View;
	PC->GetPlayerViewPoint(Eye, View);
	const FTransform& Frame = GetActorTransform();
	const FVector LocalEye = Frame.InverseTransformPosition(Eye);
	const FVector LocalLook = Frame.InverseTransformVectorNoScale(View.Vector());
	const FVector LocalFeet = Frame.InverseTransformPosition(Detective->GetActorLocation());

	TickWoman(DeltaTime, LocalEye, LocalLook, LocalFeet, Detective);
	TickGirl(DeltaTime, LocalEye, LocalLook, LocalFeet, Detective);
	TickFace(Detective);
}

void AHorrorDirectorActor::TickFace(ADetectiveCharacter* Detective)
{
	if (bFaceShown)
	{
		return;
	}
	if (bFaceForShot)
	{
		// By itself, for a still: open at four seconds, shut at six.
		const float Now = GetWorld()->GetTimeSeconds();
		if (Now > 4.f && Now < 6.f && !Detective->IsNotebookOpen())
		{
			Detective->OpenNotebookAt(0);
		}
		else if (Now >= 6.f)
		{
			Detective->CloseNotebook();
		}
	}
	const bool bOpen = Detective->IsNotebookOpen();
	// Only once the girl has been and gone (12-22, the user's order), and only once.
	if (bNotebookWasOpen && !bOpen && IsGirlGone())
	{
		bFaceShown = true;
		Detective->ShowScareFace(bFaceForShot ? 1000.f : HorrorFaceSeconds);
		if (FaceSound)
		{
			UGameplayStatics::PlaySound2D(this, FaceSound, 0.9f);
		}
		UE_LOG(LogTemp, Log, TEXT("Horror: the face"));
	}
	bNotebookWasOpen = bOpen;
}

void AHorrorDirectorActor::TickWoman(float DeltaTime, const FVector& Eye, const FVector& Look, const FVector& Feet, const ADetectiveCharacter* Detective)
{
	if (Woman.Phase == EPhase::Done)
	{
		return;
	}
	Woman.Time += DeltaTime;
	const FVector Face = WomanSpot + FVector(0.f, 0.f, HorrorWomanEye * HorrorWomanScale);

	// Upstairs only: the hall below and the gallery behind her see nothing.
	const bool bInCorridor = Setup.Corridor.IsInside(FVector2D(Feet)) && Feet.Z > -50.f;
	const float Distance = FVector::Dist2D(Feet, WomanSpot);
	if (Woman.Phase == EPhase::Waiting)
	{
		// Until he has seen her she does not go: the girl's door is two steps from where she stands,
		// and he can be at it without having looked down the corridor. Only if he is about to walk into
		// her is she not there, and she is back once he is off and turned away.
		const bool bThere = WomanMesh && WomanMesh->IsVisible();
		if (bThere && Distance < HorrorWomanTouch)
		{
			ShowWoman(false);
		}
		else if (!bThere && Distance > HorrorWomanNear && AngleOff(Eye, Look, Face) > HorrorOutOfView)
		{
			ShowWoman(true);
		}
		else if (bThere && bInCorridor && HasBeenSeen(Woman, DeltaTime, Eye, Look, Face, Detective))
		{
			Woman.Enter(EPhase::Seen);
			UE_LOG(LogTemp, Log, TEXT("Horror: the woman is seen"));
		}
	}
	else if (Woman.Time > HorrorWomanLook || (Distance < HorrorWomanTouch && Woman.Time > HorrorLeastSeen))
	{
		ShowWoman(false);
		Woman.Enter(EPhase::Done);
		UE_LOG(LogTemp, Log, TEXT("Horror: the woman is gone"));
	}
	const bool bLit = bInCorridor && WomanMesh && WomanMesh->IsVisible();
	if (WomanBacklight && WomanBacklight->IsVisible() != bLit)
	{
		WomanBacklight->SetVisibility(bLit);
	}
}

void AHorrorDirectorActor::ShowWoman(bool bShow)
{
	if (WomanMesh)
	{
		WomanMesh->SetVisibility(bShow, /*bPropagateToChildren*/ true);
	}
}

bool AHorrorDirectorActor::HasBeenSeen(FMoment& Moment, float DeltaTime, const FVector& Eye, const FVector& Look, const FVector& Face,
	const ADetectiveCharacter* Detective) const
{
	const float Off = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(static_cast<float>(FVector::DotProduct((Face - Eye).GetSafeNormal(), Look.GetSafeNormal())), -1.f, 1.f)));
	const bool bBusy = Detective->IsNotebookOpen() || Detective->IsCodeEntryOpen() || Detective->IsExamining();
	if (bBusy || Off > HorrorInView || !HasLineTo(Eye, Face))
	{
		Moment.LookedAt = 0.f;
		return false;
	}
	// A long frame is still one glimpse.
	Moment.LookedAt += FMath::Min(DeltaTime, 0.1f);
	return Moment.LookedAt >= (Detective->IsLanternLit() ? HorrorSeenAfter : HorrorSeenAfterDark);
}

void AHorrorDirectorActor::TickGirl(float DeltaTime, const FVector& Eye, const FVector& Look, const FVector& Feet, ADetectiveCharacter* Detective)
{
	if (Girl.Phase == EPhase::Done)
	{
		return;
	}
	const bool bInRoom = Setup.Nursery.IsInside(FVector2D(Feet)) && Feet.Z > -50.f;
	const FVector Head = GirlSpot + FVector(0.f, 0.f, HorrorGirlEye);
	const float Off = AngleOff(Eye, Look, Head);
	const float Distance = FVector::Dist2D(Feet, GirlSpot);
	const bool bBusy = Detective->IsNotebookOpen() || Detective->IsCodeEntryOpen() || Detective->IsExamining();

	if (Girl.Phase == EPhase::Waiting)
	{
		if (bInRoom)
		{
			Melody = PlayAt(TEXT("horror_music_box"), Setup.MusicBox, 0.55f, 250.f, 900.f);
			Girl.Enter(EPhase::Playing);
			UE_LOG(LogTemp, Log, TEXT("Horror: the music box plays"));
		}
		return;
	}
	// Out of the room it stops where it is and goes on when he is back.
	if (Melody)
	{
		Melody->SetPaused(!bInRoom);
	}
	if (!bInRoom || bBusy)
	{
		// He walked out on her: she is not there when he comes back.
		if (Girl.Phase == EPhase::Seen && !bInRoom)
		{
			GirlMesh->SetVisibility(false);
			Girl.Enter(EPhase::Done);
		}
		return;
	}
	Girl.Time += DeltaTime;

	switch (Girl.Phase)
	{
	case EPhase::Playing:
	{
		const bool bUnseen = Off > HorrorOutOfView;
		const bool bLate = Girl.Time >= HorrorGirlLatest;
		if (Girl.Time > HorrorGirlWait && (bUnseen || bLate) && Distance > HorrorGirlNear + 60.f && GirlMesh)
		{
			if (!bUnseen)
			{
				// He has not turned his back on the corner: she comes with the dark.
				Detective->BlinkLantern(0.35f);
			}
			GirlMesh->SetVisibility(true);
			Girl.Enter(EPhase::Standing);
			UE_LOG(LogTemp, Log, TEXT("Horror: the girl is in the corner"));
		}
		break;
	}
	case EPhase::Standing:
		if (HasBeenSeen(Girl, DeltaTime, Eye, Look, Head, Detective))
		{
			// Between one note and the next.
			if (Melody)
			{
				Melody->Stop();
				Melody = nullptr;
			}
			Girl.Enter(EPhase::Seen);
			UE_LOG(LogTemp, Log, TEXT("Horror: the girl is seen, the music box stops"));
		}
		else if (Distance < HorrorGirlNear && Off > HorrorOutOfView)
		{
			// Backing into the corner without having seen her: not there yet after all.
			GirlMesh->SetVisibility(false);
			Girl.Enter(EPhase::Playing);
		}
		break;
	case EPhase::Seen:
	{
		const bool bLookedAway = Off > HorrorOutOfView;
		const bool bNear = Distance < HorrorGirlNear;
		if (((bLookedAway || bNear) && Girl.Time > HorrorLeastSeen) || Girl.Time > HorrorGirlLook)
		{
			if (!bLookedAway)
			{
				// In front of his eyes it takes the dark to do it: the lantern goes out for a breath.
				Detective->BlinkLantern(0.45f);
			}
			GirlMesh->SetVisibility(false);
			UE_LOG(LogTemp, Log, TEXT("Horror: the girl is gone (%.1f s seen, %.0f degrees off, %.0f cm away)"), Girl.Time, Off, Distance);
			Girl.Enter(EPhase::Done);
		}
		break;
	}
	default:
		break;
	}
}
