#include "HorrorDirectorActor.h"
#include "HouseSoundActor.h"
#include "InvestigationSettings.h"
#include "CellarActor.h"
#include "DarkroomActor.h"
#include "DetectiveCharacter.h"
#include "HallDoorActor.h"
#include "HorrorStirComponent.h"
#include "KeyPickupActor.h"
#include "LibraryActor.h"
#include "MasterBedroomActor.h"
#include "RoomBuildLibrary.h"
#include "StormWindowActor.h"
#include "StudyActor.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Sound/SoundBase.h"

namespace
{
	const TCHAR* HorrorWomanModel = TEXT("figure_woman");
	/** Her in the darkroom (make_scare_woman.py), and where her eyes are in it. */
	const TCHAR* HorrorScareModel = TEXT("figure_woman_scare");
	const FVector HorrorScareEye(2.2f, 13.4f, 151.1f);
	/** Brought up so they are level with his. */
	constexpr float HorrorScareScale = 164.f / 151.1f;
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
	constexpr float HorrorMelodyVolume = 0.55f;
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

	/** From the library's arch to the book, and the longest the ladder waits to be looked at. */
	constexpr float HorrorBookAfter = 0.5f;
	constexpr float HorrorLadderLatest = 10.f;
	/** From the print on the line to her, and how long she waits for him to turn round. */
	constexpr float HorrorDarkAfter = 0.8f;
	constexpr float HorrorDarkLatest = 7.f;
	/** Short: a glimpse, right in his face (the user, 12-22: over a second was far too long). */
	constexpr float HorrorDarkLook = 0.4f;
	/** The lights out before she is in front of him, if he does not turn. */
	constexpr float HorrorDarkBlink = 0.4f;
	/** This far off the middle of the view she is in frame, and screams (the user, 12-29). */
	constexpr float HorrorScreamView = 40.f;
	/** The lights out as she goes. */
	constexpr float HorrorDarkOut = 0.55f;

	/** From the case file back on its shelf to the chair, and the longest it waits for his back. */
	constexpr float HorrorChairAfter = 1.0f;
	constexpr float HorrorChairLatest = 6.f;
	/** Past the study's door, from east of it to west without a stop, this far either side in this long.
	 *  Stopping in the doorway to look at him was tried twice and taken out (the user, 12-22). */
	constexpr float HorrorPassHalf = 150.f;
	constexpr float HorrorPassSeconds = 0.8f;
	/** It comes only when he is this near, and the doorway this close to the middle of his view. */
	constexpr float HorrorPassNear = 430.f;
	constexpr float HorrorPassView = 15.f;
	constexpr float HorrorPassLight = 45.f;
	/** The hanged one: how near he may be when the sky goes. */
	/** A small thing is only seen from close by: the duck is in the bath's shadow until the lantern is over it. */
	constexpr float HorrorQuietSeen = 150.f;
	constexpr float HorrorHangedNear = 170.f;
	/** From the study's door to the archway is three steps: a look that way, this far off the middle of the view
	 *  and this far up or down, is enough, at once. The slower test everybody else has missed it (12-29). */
	constexpr float HorrorHangedView = 34.f;
	constexpr float HorrorHangedPitch = 40.f;
	constexpr float HorrorHangedLook = 0.12f;

	/** The steps and the laughs come only into a silence this long. */
	constexpr float HorrorSilence = 14.f;
	/** Behind him, running (the user, 12-23: quiet steps were lost in his own): how long he has to have been
	 *  walking, from how far off to how near, in how long, and a foot this often. */
	constexpr float HorrorRunAfter = 1.6f;
	constexpr float HorrorRunFar = 1000.f;
	constexpr float HorrorRunNear = 85.f;
	constexpr float HorrorRunSeconds = 3.1f;
	constexpr float HorrorRunEvery = 0.29f;
	/** In the hall this long before the first laugh, and before the second. */
	constexpr float HorrorLaughFarAfter = 4.f;
	constexpr float HorrorLaughNearAfter = 2.5f;
	constexpr float HorrorHangedLight = 160.f;
}

AHorrorDirectorActor::AHorrorDirectorActor()
{
	PrimaryActorTick.bCanEverTick = true;
	HorrorRoot = CreateDefaultSubobject<USceneComponent>(TEXT("HorrorRoot"));
	SetRootComponent(HorrorRoot);
}

UStaticMeshComponent* AHorrorDirectorActor::BuildFigure(FRoomBuilder& Build, bool bGirl, const FVector& Location, float Yaw, UMaterialInterface* Silhouette)
{
	return BuildFigure(Build, bGirl ? HorrorGirlModel : HorrorWomanModel, bGirl, Location, Yaw, Silhouette);
}

UStaticMeshComponent* AHorrorDirectorActor::BuildFigure(FRoomBuilder& Build, const TCHAR* Model, bool bGirl, const FVector& Location, float Yaw, UMaterialInterface* Silhouette)
{
	UStaticMeshComponent* Mesh = Build.Prop(Model, Location, FRotator(0.f, Yaw, 0.f), 0.f, /*bBlockingCollision*/ false);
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

	DarkWomanMesh = BuildFigure(Build, HorrorScareModel, false, FVector::ZeroVector, 0.f, nullptr);
	if (DarkWomanMesh)
	{
		// The drowned grey, the white eyes and the teeth as they are baked; the hair black with wet.
		const TPair<const TCHAR*, FLinearColor> Tints[] = {
			{ TEXT("Skin"), FLinearColor(0.80f, 0.80f, 0.80f) }, { TEXT("Eyes"), FLinearColor(1.f, 1.f, 1.f) },
			{ TEXT("Teeth"), FLinearColor(0.35f, 0.31f, 0.24f) }, { TEXT("Hair"), FLinearColor(0.03f, 0.03f, 0.03f) },
			{ TEXT("Dress"), FLinearColor(0.20f, 0.20f, 0.20f) } };
		for (const TPair<const TCHAR*, FLinearColor>& Tint : Tints)
		{
			const int32 Slot = DarkWomanMesh->GetMaterialIndex(FName(Tint.Key));
			UMaterialInstanceDynamic* Mat = Slot == INDEX_NONE ? nullptr : Cast<UMaterialInstanceDynamic>(DarkWomanMesh->GetMaterial(Slot));
			if (!Mat && Slot != INDEX_NONE)
			{
				Mat = UMaterialInstanceDynamic::Create(DarkWomanMesh->GetMaterial(Slot), DarkWomanMesh);
				DarkWomanMesh->SetMaterial(Slot, Mat);
			}
			if (Mat)
			{
				Mat->SetVectorParameterValue(TEXT("Tint"), Tint.Value);
			}
		}
		DarkWomanMesh->SetRelativeScale3D(DarkWomanMesh->GetRelativeScale3D() * HorrorScareScale);
		DarkWomanMesh->SetTextureForceResidentFlag(true);
		// Her own light, whatever he holds and wherever he turned: a flame's from low on one side, and
		// the safelight's red from behind her shoulders. The lantern itself burned her white.
		DarkWomanMesh->SetLightingChannels(false, false, true);
		// Shadowed by her alone (nothing else but his hand is on the channel): without it the red behind
		// her came through her head and lit the inside of the mouth.
		DarkWomanMesh->SetCastShadow(true);
		struct FOwnLight { const TCHAR* Name; FVector Off; float Candelas; FLinearColor Colour; };
		const FOwnLight Lights[] = {
			{ TEXT("DarkWomanFlame"), FVector(-26.f, 40.f, -30.f), 6.f, FLinearColor(1.f, 0.55f, 0.28f) },
			{ TEXT("DarkWomanRedEast"), FVector(55.f, -20.f, 35.f), 40.f, FLinearColor(1.f, 0.03f, 0.02f) },
			{ TEXT("DarkWomanRedWest"), FVector(-50.f, 10.f, 45.f), 14.f, FLinearColor(1.f, 0.03f, 0.02f) } };
		for (const FOwnLight& L : Lights)
		{
			UPointLightComponent* Light = NewObject<UPointLightComponent>(this, L.Name);
			Light->SetMobility(EComponentMobility::Movable);
			Light->AttachToComponent(DarkWomanMesh, FAttachmentTransformRules::KeepRelativeTransform);
			Light->SetRelativeLocation(HorrorScareEye + L.Off);
			Light->SetLightingChannels(false, false, true);
			Light->SetIntensityUnits(ELightUnits::Candelas);
			Light->SetIntensity(L.Candelas);
			Light->SetAttenuationRadius(170.f);
			Light->SetSourceRadius(4.f);
			Light->SetLightColor(L.Colour);
			Light->SetCastShadows(true);
			Light->SetVolumetricScatteringIntensity(0.f);
			Light->SetIndirectLightingIntensity(0.f);
			Light->RegisterComponent();
			AddInstanceComponent(Light);
		}
		DarkWomanMesh->SetVisibility(false, /*bPropagateToChildren*/ true);
	}

	BuildStudyShapes(Build);

	FaceSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sounds/horror_face.horror_face"));
	if (FaceSound)
	{
		UGameplayStatics::PrimeSound(FaceSound);
	}

	ScreamSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sounds/horror_scream.horror_scream"));
	if (ScreamSound)
	{
		UGameplayStatics::PrimeSound(ScreamSound);
	}

	FString Held;
	FParse::Value(FCommandLine::Get(), TEXT("-HorrorShot="), Held);
	if (Held == TEXT("face") || Held == TEXT("inventory"))
	{
		bFaceForShot = Held == TEXT("face");
		Woman.Enter(EPhase::Done);
		Girl.Enter(EPhase::Done);
		if (WomanMesh)
		{
			WomanMesh->SetVisibility(false, /*bPropagateToChildren*/ true);
		}
	}
	else if (Held == TEXT("library") || Held == TEXT("cellar") || Held == TEXT("darkroom") || Held == TEXT("study") || Held == TEXT("quiet") || Held == TEXT("turn")
		|| Held == TEXT("leave") || Held == TEXT("laugh") || Held == TEXT("steps") || Held == TEXT("giggle"))
	{
		ShotStep = Held;
	}
	else if (!Held.IsEmpty())
	{
		bHeldForShot = true;
		if (Held == TEXT("passing") && PasserMesh)
		{
			PasserMesh->SetVisibility(true);
			PasserLight->SetVisibility(true);
		}
		if (Held == TEXT("hanged") && HangedRoot)
		{
			HangedRoot->SetVisibility(true, true);
		}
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

UStaticMeshComponent* AHorrorDirectorActor::Stage(const FString& What)
{
	bHeldForShot = true;
	const bool bWoman = What == TEXT("woman");
	const bool bGirl = What == TEXT("girl");
	const bool bPassing = What == TEXT("passing");
	if (WomanMesh)
	{
		WomanMesh->SetVisibility(bWoman, /*bPropagateToChildren*/ true);
		WomanBacklight->SetVisibility(bWoman);
	}
	if (GirlMesh)
	{
		GirlMesh->SetVisibility(bGirl);
	}
	if (PasserMesh)
	{
		PasserMesh->SetVisibility(bPassing);
		PasserLight->SetVisibility(bPassing);
	}
	if (HangedRoot)
	{
		HangedRoot->SetVisibility(What == TEXT("hanged"), true);
	}
	return bWoman ? WomanMesh : bGirl ? GirlMesh : bPassing ? PasserMesh : nullptr;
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
	Audio->SetVolumeMultiplier(Volume * UInvestigationSettings::Get().GetHorrorGain());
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
	SinceSound = 0.f;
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

	FindRooms();
	SetOffForShot(Detective);
	WalkOutForShot(DeltaTime, LocalFeet, Detective);
	const FVector OnFloor = LocalFeet - FVector(0.f, 0.f, Detective->GetSimpleCollisionHalfHeight());
	TickLibrary(DeltaTime, LocalEye, LocalLook, OnFloor, Detective);
	TickCellar(OnFloor, Detective);
	TickDarkroom(DeltaTime, LocalEye, LocalLook, OnFloor, Detective);
	TickStudy(DeltaTime, LocalEye, LocalLook, OnFloor, Detective);
	TickHanged(DeltaTime, LocalEye, LocalLook, OnFloor, Detective);
	TickQuiet(DeltaTime, LocalEye, LocalLook, OnFloor, Detective);
	SinceSound += DeltaTime;
	TickSteps(DeltaTime, LocalLook, OnFloor, Detective);
	TickLaughs(DeltaTime, LocalLook, OnFloor, Detective);
}

bool AHorrorDirectorActor::IsDownInHall(const FVector& Feet) const
{
	// West of the corridor's archway, between the rooms either side, below the half-landing.
	return Feet.X < Setup.Corridor.Min.X && Feet.X > Setup.Corridor.Min.X - 1020.f && Feet.Y > Setup.Corridor.Min.Y - 360.f
		&& Feet.Y < Setup.Corridor.Max.Y + 400.f && Feet.Z > -360.f && Feet.Z < -200.f;
}

void AHorrorDirectorActor::TickSteps(float DeltaTime, const FVector& Look, const FVector& Feet, ADetectiveCharacter* Detective)
{
	const bool bForced = ShotStep == TEXT("steps");
	if (Steps.Phase == EPhase::Done)
	{
		return;
	}
	if (bForced && GetWorld()->GetTimeSeconds() < 12.f)
	{
		Detective->AddMovementInput(GetActorTransform().TransformVectorNoScale(FVector(Look.X, Look.Y, 0.f).GetSafeNormal()));
	}
	const FVector Going = GetActorTransform().InverseTransformVectorNoScale(Detective->GetVelocity()).GetSafeNormal2D();
	const bool bWalking = Detective->GetVelocity().Size2D() > 90.f;
	// Towards where he looks: walking backwards he would be looking at whoever it is.
	const bool bAhead = bWalking && FVector::DotProduct(Going, Look.GetSafeNormal2D()) > 0.5f;

	if (Steps.Phase == EPhase::Waiting)
	{
		// The cellar's corridor and stair, or the hall over it: on his way up with the print's number.
		const bool bHere = IsDownInHall(Feet) || (Feet.Z < -360.f && Dark.Phase == EPhase::Done && Darkroom
			&& FVector::Dist2D(GetActorTransform().TransformPosition(Feet), Darkroom->GetActorLocation()) > 450.f);
		const bool bDue = Dark.Phase == EPhase::Done && bHere && SinceSound > HorrorSilence;
		Steps.Time = (bDue || bForced) && bAhead ? Steps.Time + DeltaTime : 0.f;
		if (Steps.Time > HorrorRunAfter)
		{
			Steps.Enter(EPhase::Playing);
			StepsWay = Going;
			StepsNext = 0.f;
			UE_LOG(LogTemp, Log, TEXT("Horror: somebody runs up behind him"));
		}
		return;
	}
	Steps.Time += FMath::Min(DeltaTime, 0.1f);
	// Whether he walks on or stops, they come; only if he looks round is there nobody.
	const bool bTurned = FVector::DotProduct(Look.GetSafeNormal2D(), StepsWay) < 0.25f;
	if (bTurned || Steps.Time > HorrorRunSeconds)
	{
		UE_LOG(LogTemp, Log, TEXT("Horror: the running stops (%.1f s%s)"), Steps.Time, bTurned ? TEXT(", he has turned round") : TEXT(""));
		Steps.Enter(EPhase::Done);
		return;
	}
	StepsNext -= DeltaTime;
	if (StepsNext > 0.f)
	{
		return;
	}
	const float Near = Steps.Time / HorrorRunSeconds;
	const FVector At = Feet - StepsWay * FMath::Lerp(HorrorRunFar, HorrorRunNear, Near) + FVector(0.f, 0.f, 10.f);
	AHouseSoundActor::PlayRunning(*Detective, GetActorTransform().TransformPosition(At), FMath::Lerp(0.45f, 0.75f, Near));
	SinceSound = 0.f;
	StepsNext = HorrorRunEvery * FMath::FRandRange(0.95f, 1.05f);
}

void AHorrorDirectorActor::TickLaughs(float DeltaTime, const FVector& Look, const FVector& Feet, const ADetectiveCharacter* Detective)
{
	if (Detective->IsInventoryOpen() || Detective->IsCodeEntryOpen() || Detective->IsExamining())
	{
		return;
	}
	const bool bHall = IsDownInHall(Feet) && SinceSound > HorrorSilence;
	if (LaughFar.Phase != EPhase::Done)
	{
		// Before the cellar only: once he has been down there the next one is the near one.
		const bool bDue = bHall && Girl.Phase == EPhase::Done && Slam.Phase != EPhase::Done && Detective->HasKey(HouseKeys::Cellar);
		LaughFar.Time = bDue || ShotStep == TEXT("laugh") ? LaughFar.Time + DeltaTime : 0.f;
		if (LaughFar.Time > HorrorLaughFarAfter)
		{
			// From the corridor he has come down out of.
			PlayAt(TEXT("horror_laugh_far"), FVector(Setup.Corridor.Min.X + 160.f, Setup.Corridor.GetCenter().Y, 130.f), 0.9f, 700.f, 2600.f);
			LaughFar.Enter(EPhase::Done);
			UE_LOG(LogTemp, Log, TEXT("Horror: a child laughs upstairs"));
		}
	}
	if (LaughNear.Phase != EPhase::Done)
	{
		const bool bDue = bHall && Hanged.Phase == EPhase::Done;
		LaughNear.Time = bDue || ShotStep == TEXT("giggle") ? LaughNear.Time + DeltaTime : 0.f;
		if (LaughNear.Time > HorrorLaughNearAfter)
		{
			const FVector Back = -Look.GetSafeNormal2D();
			PlayAt(TEXT("horror_laugh_near"), Feet + Back * 90.f + FVector(0.f, 0.f, 125.f), 0.85f, 150.f, 900.f);
			LaughNear.Enter(EPhase::Done);
			UE_LOG(LogTemp, Log, TEXT("Horror: a child laughs behind him"));
		}
	}
}

void AHorrorDirectorActor::FindRooms()
{
	if (Library && Cellar && CellarDoor && Darkroom && Study && StudyDoor)
	{
		return;
	}
	for (TActorIterator<ALibraryActor> It(GetWorld()); It; ++It)
	{
		Library = *It;
	}
	for (TActorIterator<ACellarActor> It(GetWorld()); It; ++It)
	{
		Cellar = *It;
	}
	for (TActorIterator<AStudyActor> It(GetWorld()); It; ++It)
	{
		Study = *It;
	}
	for (TActorIterator<ADarkroomActor> It(GetWorld()); It; ++It)
	{
		Darkroom = *It;
	}
	for (TActorIterator<AHallDoorActor> It(GetWorld()); It; ++It)
	{
		if (It->GetRequiredKey() == HouseKeys::Cellar)
		{
			CellarDoor = *It;
		}
		// The study's needs no key, so it is known by where it hangs: in the corridor's north wall.
		const FVector At = GetActorTransform().InverseTransformPosition(It->GetActorLocation());
		if (FVector::Dist2D(At, FVector(Setup.StudyDoorX, Setup.Corridor.Min.Y, 0.f)) < 90.f && FMath::Abs(At.Z) < 60.f)
		{
			StudyDoor = *It;
		}
	}
}

void AHorrorDirectorActor::SetOffForShot(ADetectiveCharacter* Detective)
{
	if (ShotStep.IsEmpty() || bShotSetOff || GetWorld()->GetTimeSeconds() < 4.f)
	{
		return;
	}
	bShotSetOff = true;
	if (ShotStep == TEXT("library"))
	{
		Detective->AddKey(HouseKeys::MusicBox);
	}
	else if ((ShotStep == TEXT("study") || ShotStep == TEXT("leave")) && StudyDoor)
	{
		StudyDoor->Unlock();
		StudyDoor->Interact(Detective);
		Detective->AddKey(HouseKeys::CaseFile);
	}
	else if (ShotStep == TEXT("cellar") && CellarDoor)
	{
		Detective->AddKey(HouseKeys::Cellar);
		CellarDoor->Interact(Detective);
	}
}

void AHorrorDirectorActor::WalkOutForShot(float DeltaTime, const FVector& Feet, ADetectiveCharacter* Detective)
{
	if (ShotStep != TEXT("leave") || !bShotSetOff)
	{
		return;
	}
	// -HorrorLeaveAfter: seconds he stays in the study first; -HorrorLeavePitch: how far up or down he looks as he goes.
	float After = 0.f;
	float Pitch = 0.f;
	FParse::Value(FCommandLine::Get(), TEXT("-HorrorLeaveAfter="), After);
	FParse::Value(FCommandLine::Get(), TEXT("-HorrorLeavePitch="), Pitch);
	LeaveTime += DeltaTime;
	const float MidY = Setup.Corridor.GetCenter().Y;
	// Round the open door, through it, across the corner of the corridor, and under the archway.
	const FVector2D Way[] = { FVector2D(Setup.StudyDoorX + 270.f, Setup.Corridor.Min.Y - 215.f), FVector2D(Setup.StudyDoorX, Setup.Corridor.Min.Y - 190.f), FVector2D(Setup.StudyDoorX, Setup.Corridor.Min.Y - 70.f), FVector2D(Setup.StudyDoorX - 25.f, Setup.Corridor.Min.Y + 60.f),
		FVector2D(Setup.Corridor.Min.X - 60.f, MidY) };
	if (LeaveTime < After || LeaveStep >= UE_ARRAY_COUNT(Way))
	{
		return;
	}
	const FVector2D To = Way[LeaveStep] - FVector2D(Feet);
	if (To.Size() < 25.f)
	{
		++LeaveStep;
		UE_LOG(LogTemp, Log, TEXT("Horror: walking out, corner %d at %.1f s"), LeaveStep, LeaveTime);
		return;
	}
	const FVector Dir = GetActorTransform().TransformVectorNoScale(FVector(To.GetSafeNormal(), 0.f));
	Detective->AddMovementInput(Dir);
	if (AController* Control = Detective->GetController())
	{
		// He looks where he goes, and takes a moment to turn.
		const FRotator Want(Pitch, Dir.Rotation().Yaw, 0.f);
		Control->SetControlRotation(FMath::RInterpConstantTo(Control->GetControlRotation().GetNormalized(), Want, DeltaTime, 200.f));
	}
}

void AHorrorDirectorActor::TickLibrary(float DeltaTime, const FVector& Eye, const FVector& Look, const FVector& Feet, const ADetectiveCharacter* Detective)
{
	if (Books.Phase == EPhase::Done || !Library || Detective->IsExamining())
	{
		return;
	}
	// The book from outside, so it is what brings him in; the ladder only once he is there to see it.
	const bool bInside = Library->Contains(Feet);
	if (Books.Phase == EPhase::Waiting ? !Library->IsAtArch(Feet) : !bInside)
	{
		return;
	}
	Books.Time += DeltaTime;
	if (Books.Phase == EPhase::Waiting)
	{
		if (Books.Time > HorrorBookAfter)
		{
			Library->DropBook();
			PlayAt(TEXT("horror_book"), Library->BookLanding(), 1.f, 550.f, 1600.f);
			Books.Enter(EPhase::Standing);
			UE_LOG(LogTemp, Log, TEXT("Horror: a book falls in the library"));
		}
	}
	// Once the book has landed and he has looked round, so he sees it go.
	else if (Books.Time > ALibraryActor::BookSlide + ALibraryActor::BookFall + 0.4f
		&& (HasBeenSeen(Books, DeltaTime, Eye, Look, Library->LadderMiddle(), Detective) || Books.Time > HorrorLadderLatest))
	{
		UE_LOG(LogTemp, Log, TEXT("Horror: the ladder rolls (%.1f s after the book)"), Books.Time);
		Library->RollLadder();
		PlayAt(TEXT("horror_ladder"), Library->LadderMiddle(), 0.9f, 250.f, 1400.f);
		Books.Enter(EPhase::Done);
	}
}

UPointLightComponent* AHorrorDirectorActor::ColdLight(const TCHAR* Name, const FVector& Location, float Candelas, float Radius)
{
	UPointLightComponent* Light = NewObject<UPointLightComponent>(this, Name);
	Light->SetMobility(EComponentMobility::Movable);
	Light->AttachToComponent(HorrorRoot, FAttachmentTransformRules::KeepRelativeTransform);
	Light->SetRelativeLocation(Location);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(Candelas);
	Light->SetAttenuationRadius(Radius);
	Light->SetSourceRadius(12.f);
	Light->SetSpecularScale(0.2f);
	Light->SetLightColor(FLinearColor(0.55f, 0.70f, 1.f));
	Light->SetCastShadows(true);
	Light->SetVisibility(false);
	Light->RegisterComponent();
	AddInstanceComponent(Light);
	return Light;
}

void AHorrorDirectorActor::BuildStudyShapes(FRoomBuilder& Build)
{
	UMaterialInterface* Shadow = Build.Flat(FLinearColor(0.002f, 0.002f, 0.002f), 1.f);
	const float MidY = Setup.Corridor.GetCenter().Y;

	// Past the study's door, going west (local +Y is the front, so a quarter turn), black against the
	// corridor's far wall: the light stands between it and the wall, and throws its shadow into the room.
	PasserMesh = BuildFigure(Build, false, FVector(Setup.StudyDoorX, MidY - 25.f, 3.f), 90.f, Shadow);
	if (PasserMesh)
	{
		PasserMesh->SetRelativeScale3D(PasserMesh->GetRelativeScale3D() * HorrorWomanScale);
		PasserMesh->SetVisibility(false);
	}
	PasserLight = ColdLight(TEXT("PasserLight"), FVector(Setup.StudyDoorX, Setup.Corridor.Max.Y - 45.f, 235.f), HorrorPassLight, 520.f);

	// The man off the bedroom's hook, all shadow, on a rope from the ceiling just inside the archway.
	HangedRoot = NewObject<USceneComponent>(this, TEXT("HangedRoot"));
	HangedRoot->SetMobility(EComponentMobility::Movable);
	HangedRoot->AttachToComponent(HorrorRoot, FAttachmentTransformRules::KeepRelativeTransform);
	HangedRoot->SetRelativeLocation(FVector(Setup.Corridor.Min.X + 70.f, MidY, AMasterBedroomActor::HangedManDrop + 34.f));
	HangedRoot->RegisterComponent();
	AddInstanceComponent(HangedRoot);
	FRoomBuilder Hang(this, HangedRoot);
	for (const TCHAR* Model : { TEXT("bedroom_hanged_man"), TEXT("bedroom_hanged_man_head") })
	{
		if (UStaticMeshComponent* Part = Hang.Prop(Model, FVector::ZeroVector, FRotator(0.f, -78.f, 0.f), 0.f, /*bBlockingCollision*/ false))
		{
			for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
			{
				Part->SetMaterial(Slot, Shadow);
			}
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetReceivesDecals(false);
		}
	}
	const float Up = Setup.CorridorHeight - HangedRoot->GetRelativeLocation().Z;
	if (UStaticMeshComponent* Rope = Hang.Add(FRoomShapes::Cylinder(), FVector(0.f, 0.f, Up * 0.5f), FRotator::ZeroRotator, FVector(3.f, 3.f, Up + 4.f), Shadow, false))
	{
		Rope->SetReceivesDecals(false);
	}
	HangedLight = ColdLight(TEXT("HangedLight"), FVector(Setup.Corridor.Min.X - 60.f, MidY, 215.f), HorrorHangedLight, 900.f);
	HangedLight->AttachToComponent(HangedRoot, FAttachmentTransformRules::KeepWorldTransform);
	HangedRoot->SetVisibility(false, true);
}

void AHorrorDirectorActor::TickQuiet(float DeltaTime, const FVector& Eye, const FVector& Look, const FVector& Feet, const ADetectiveCharacter* Detective)
{
	SinceQuiet += DeltaTime;
	if (Quiet.IsEmpty())
	{
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			TInlineComponentArray<UHorrorStirComponent*> Found(*It);
			Quiet.Append(Found);
		}
		return;
	}
	if (Detective->IsInventoryOpen() || Detective->IsCodeEntryOpen() || Detective->IsExamining())
	{
		return;
	}
	const bool bForced = ShotStep == TEXT("quiet");
	const FTransform& Frame = GetActorTransform();
	for (UHorrorStirComponent* Stir : Quiet)
	{
		if (!Stir || Stir->IsDone())
		{
			continue;
		}
		const FHorrorStir& What = Stir->Get();
		const FTransform& Room = Stir->GetOwner()->GetActorTransform();
		const FVector InRoom = Room.InverseTransformPosition(Frame.TransformPosition(Feet));
		if (!What.Room.IsInsideOrOn(InRoom))
		{
			// Counted from when he last came in; what he has seen stays seen.
			Stir->InRoom = 0.f;
			continue;
		}
		Stir->InRoom += DeltaTime;
		const FVector Point = Frame.InverseTransformPosition(Room.TransformPosition(What.Point));
		const float Off = AngleOff(Eye, Look, Point);
		if (What.bAfterSeen && !Stir->bSeen)
		{
			const float Full = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(static_cast<float>(FVector::DotProduct((Point - Eye).GetSafeNormal(), Look.GetSafeNormal())), -1.f, 1.f)));
			Stir->LookedAt = Full < HorrorInView && FVector::Dist2D(Feet, Point) < HorrorQuietSeen ? Stir->LookedAt + FMath::Min(DeltaTime, 0.1f) : 0.f;
			Stir->bSeen = Stir->LookedAt > 0.6f;
		}
		if (Stir->InRoom < What.Dwell || (!bForced && SinceQuiet < 20.f))
		{
			continue;
		}
		if (What.bInView)
		{
			const float Full = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(static_cast<float>(FVector::DotProduct((Point - Eye).GetSafeNormal(), Look.GetSafeNormal())), -1.f, 1.f)));
			Stir->LookedAt = Full < HorrorInView ? Stir->LookedAt + FMath::Min(DeltaTime, 0.1f) : 0.f;
			if (Stir->LookedAt < HorrorSeenAfter)
			{
				continue;
			}
		}
		if (!bForced && ((!What.bAnywhere && !What.bInView && Off < HorrorOutOfView) || (What.bAfterSeen && !Stir->bSeen)
			|| FVector::Dist2D(Feet, Point) < What.MinDistance))
		{
			continue;
		}
		if (Stir->Start(InRoom))
		{
			SinceQuiet = 0.f;
			PlayAt(*What.Sound, Point, What.Volume, 220.f, 1000.f);
			UE_LOG(LogTemp, Log, TEXT("Horror: %s (%.0f cm off, %.0f degrees from where he looks)"), *What.Name, FVector::Dist2D(Feet, Point), Off);
			return;
		}
	}
}

bool AHorrorDirectorActor::IsStudyDoorOpen()
{
	return StudyDoor && StudyDoor->IsOpen();
}

void AHorrorDirectorActor::TickStudy(float DeltaTime, const FVector& Eye, const FVector& Look, const FVector& Feet, const ADetectiveCharacter* Detective)
{
	if (Chair.Phase == EPhase::Done || !Study || !PasserMesh || !Detective->HasKey(HouseKeys::CaseFile) || Detective->IsExamining())
	{
		return;
	}
	const bool bInRoom = Study->Contains(Feet);
	if (Chair.Phase == EPhase::Playing)
	{
		// It is on its way past, whatever he does.
		// A long frame does not eat it.
		Chair.Time += FMath::Min(DeltaTime, 0.1f);
		const float A = FMath::Min(Chair.Time / HorrorPassSeconds, 1.f);
		FVector At = PasserMesh->GetRelativeLocation();
		At.X = Setup.StudyDoorX + FMath::Lerp(HorrorPassHalf, -HorrorPassHalf, A);
		PasserMesh->SetRelativeLocation(At);
		if (A >= 1.f)
		{
			PasserMesh->SetVisibility(false);
			PasserLight->SetVisibility(false);
			Chair.Enter(EPhase::Done);
			UE_LOG(LogTemp, Log, TEXT("Horror: it has gone past the study's door"));
		}
		return;
	}
	if (!bInRoom)
	{
		// Out in the corridor with the chair turned: there is nobody there.
		if (Chair.Phase == EPhase::Standing && Setup.Corridor.IsInside(FVector2D(Feet)))
		{
			PasserLight->SetVisibility(false);
			Chair.Enter(EPhase::Done);
		}
		return;
	}
	Chair.Time += DeltaTime;
	if (Chair.Phase == EPhase::Waiting)
	{
		// Behind his back if it can be: he hears it, and turns round to the end of it.
		const bool bUnseen = AngleOff(Eye, Look, Study->ChairMiddle()) > HorrorOutOfView;
		if (Chair.Time > HorrorChairAfter && (bUnseen || Chair.Time > HorrorChairLatest)
			&& FVector::Dist2D(Feet, Study->ChairMiddle()) > 170.f)
		{
			Study->TurnChairTo(Feet);
			PlayAt(TEXT("horror_chair"), Study->ChairMiddle(), 0.9f, 250.f, 1400.f);
			Chair.Enter(EPhase::Standing);
			UE_LOG(LogTemp, Log, TEXT("Horror: the chair in the study turns to him"));
		}
		return;
	}
	if (!bChairTurned)
	{
		if (Chair.Time < AStudyActor::ChairSeconds + 0.3f)
		{
			return;
		}
		bChairTurned = true;
	}
	// The corridor behind the open door is faintly lit, or there would be nothing to be black against.
	const bool bOpen = IsStudyDoorOpen();
	if (PasserLight->IsVisible() != bOpen)
	{
		PasserLight->SetVisibility(bOpen);
	}
	const FVector Doorway(Setup.StudyDoorX, PasserMesh->GetRelativeLocation().Y, 140.f);
	// The whole width of it in his sight, past the leaf, or she would go by behind the door.
	const bool bSquare = FVector::Dist2D(Feet, Doorway) < HorrorPassNear && AngleOff(Eye, Look, Doorway) < HorrorPassView
		&& HasLineTo(Eye, Doorway + FVector(40.f, 0.f, 0.f)) && HasLineTo(Eye, Doorway - FVector(40.f, 0.f, 0.f));
	if (!bSquare)
	{
		Chair.LookedAt = 0.f;
	}
	if (bOpen && bSquare && HasBeenSeen(Chair, DeltaTime, Eye, Look, Doorway, Detective))
	{
		PasserMesh->SetRelativeLocation(FVector(Setup.StudyDoorX + HorrorPassHalf, Doorway.Y, 3.f));
		PasserMesh->SetVisibility(true);
		Chair.Enter(EPhase::Playing);
		UE_LOG(LogTemp, Log, TEXT("Horror: something goes past the study's door, he is %.0f cm off"), FVector::Dist2D(Feet, Doorway));
	}
}

void AHorrorDirectorActor::TickHanged(float DeltaTime, const FVector& Eye, const FVector& Look, const FVector& Feet, const ADetectiveCharacter* Detective)
{
	AStormWindowActor* Storm = Setup.Storm.Get();
	// The case file is all it takes. It used to wait for the chair in the study as well, and whoever went
	// straight out never met either (the user, 12-29).
	if (Hanged.Phase == EPhase::Done || !Storm || !HangedRoot || !Detective->HasKey(HouseKeys::CaseFile))
	{
		return;
	}
	bHangingDue = true;
	Hanged.Time += DeltaTime;
	const FVector Spot = HangedRoot->GetRelativeLocation();
	if (Hanged.Phase == EPhase::Waiting)
	{
		// In the corridor, or past the archway already and looking back at it from the gallery or the stairs.
		const bool bInCorridor = Setup.Corridor.IsInside(FVector2D(Feet)) && FMath::Abs(Feet.Z) < 60.f;
		const bool bPastIt = Feet.X < Setup.Corridor.Min.X && Feet.X > Setup.Corridor.Min.X - 1020.f && Feet.Z > -200.f && Feet.Z < 60.f;
		const bool bBusy = Detective->IsInventoryOpen() || Detective->IsCodeEntryOpen() || Detective->IsExamining();
		const float Pitch = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(static_cast<float>(Look.Z), -1.f, 1.f)));
		const bool bLooking = !bBusy && (bInCorridor || bPastIt) && Chair.Phase != EPhase::Playing
			&& FVector::Dist2D(Feet, Spot) > HorrorHangedNear && FMath::Abs(Pitch) < HorrorHangedPitch
			&& AngleOff(Eye, Look, Spot) < HorrorHangedView && HasLineTo(Eye, FVector(Spot.X, Spot.Y, 150.f));
		Hanged.LookedAt = bLooking ? Hanged.LookedAt + FMath::Min(DeltaTime, 0.1f) : 0.f;
		if (Hanged.LookedAt >= HorrorHangedLook)
		{
			// Behind it, from wherever he is.
			HangedLight->SetWorldLocation(GetActorTransform().TransformPosition(FVector(bPastIt ? Spot.X + 130.f : Setup.Corridor.Min.X - 60.f, Spot.Y, 215.f)));
			// Whatever the sky was doing: a strike of its own does not hold this one up.
			Storm->StrikeNow();
			HangedStrike = Storm->GetStrikeCount();
			PlayAt(TEXT("horror_thunder"), Spot, 1.f, 1500.f, 3000.f);
			Hanged.Enter(EPhase::Standing);
			UE_LOG(LogTemp, Log, TEXT("Horror: a strike, and somebody hangs in the archway, %.0f cm off"), FVector::Dist2D(Feet, Spot));
		}
		return;
	}
	if (Hanged.Phase == EPhase::Standing)
	{
		// There while the sky is lit, stroke by stroke, and for this one strike only.
		const float Flash = Storm->GetFlashAlpha();
		const bool bShow = Flash > 0.08f;
		if (HangedRoot->IsVisible() != bShow)
		{
			HangedRoot->SetVisibility(bShow, true);
		}
		HangedLight->SetIntensity(HorrorHangedLight * Flash);
		if (Hanged.Time > 0.3f && (!Storm->IsStriking() || Storm->GetStrikeCount() != HangedStrike) && Flash < 0.05f)
		{
			HangedRoot->SetVisibility(false, true);
			PlayAt(TEXT("horror_rope"), Spot, 0.8f, 250.f, 1200.f);
			UE_LOG(LogTemp, Log, TEXT("Horror: the archway is empty (%.1f s)"), Hanged.Time);
			Hanged.Enter(EPhase::Done);
		}
	}
}

void AHorrorDirectorActor::TickCellar(const FVector& Feet, ADetectiveCharacter* Detective)
{
	if (Slam.Phase == EPhase::Done || !Cellar || !CellarDoor || !CellarDoor->IsOpen() || !Cellar->IsWellDownTheStair(Feet))
	{
		return;
	}
	const FVector Door = GetActorTransform().InverseTransformPosition(CellarDoor->GetActorLocation()) + FVector(0.f, 40.f, 100.f);
	CellarDoor->Slam();
	PlayAt(TEXT("horror_door_slam"), Door, 1.f, 500.f, 2200.f);
	Detective->PutOutLantern();
	Slam.Enter(EPhase::Done);
	UE_LOG(LogTemp, Log, TEXT("Horror: the cellar door slams, the lantern goes out"));
}

bool AHorrorDirectorActor::PlaceBehind(const FVector& Eye, const FVector& Look, const FVector& Feet, bool bInFront)
{
	const FVector Room = GetActorTransform().InverseTransformPosition(Darkroom->GetActorLocation());
	const float Way = FMath::RadiansToDegrees(FMath::Atan2(Look.Y, Look.X)) + (bInFront ? 0.f : 180.f);
	const float Side = Feet.Y - Room.Y - ADarkroomActor::LineY;
	// Close and straight behind both count: a hand further back rather than out to one side.
	TArray<FVector2f> Tries;
	for (const float Away : { 64.f, 78.f, 95.f, 120.f })
	{
		for (const float Turn : { 0.f, 15.f, -15.f, 30.f, -30.f, 45.f, -45.f, 60.f, -60.f })
		{
			Tries.Emplace(Away, Turn);
		}
	}
	Tries.StableSort([](const FVector2f& A, const FVector2f& B) { return A.X + FMath::Abs(A.Y) < B.X + FMath::Abs(B.Y); });
	{
		for (const FVector2f& Try : Tries)
		{
			const float Away = Try.X;
			const float Turn = Try.Y;
			if (bInFront && FMath::Abs(Turn) > 15.f)
			{
				continue;
			}
			const FVector Spot = FVector(Feet.X, Feet.Y, Room.Z) + FRotator(0.f, Way + Turn, 0.f).Vector() * Away;
			const FVector In = Spot - Room;
			// On his side of the line of prints, clear of it; clear of the walls and the furniture.
			if (FMath::Abs(In.X) > ADarkroomActor::HalfX - 32.f || FMath::Abs(In.Y) > ADarkroomActor::HalfY - 32.f
				|| (In.Y - ADarkroomActor::LineY) * Side < 0.f || FMath::Abs(In.Y - ADarkroomActor::LineY) < 28.f)
			{
				continue;
			}
			const FVector Middle = GetActorTransform().TransformPosition(Spot + FVector(0.f, 0.f, 95.f));
			if (GetWorld()->OverlapAnyTestByChannel(Middle, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(26.f, 84.f))
				|| !HasLineTo(Eye, Spot + FVector(0.f, 0.f, HorrorScareEye.Z * HorrorScareScale)))
			{
				continue;
			}
			DarkWomanSpot = Spot;
			// Local +Y is her front: turned to him.
			const FVector To = Feet - Spot;
			DarkWomanMesh->SetRelativeLocationAndRotation(Spot, FRotator(0.f, FMath::RadiansToDegrees(FMath::Atan2(To.Y, To.X)) - 90.f, 0.f));
			DarkWomanMesh->SetVisibility(true, true);
			UE_LOG(LogTemp, Log, TEXT("Horror: the woman at %s, he at %s looking %.0f"), *Spot.ToCompactString(), *Feet.ToCompactString(), FMath::RadiansToDegrees(FMath::Atan2(Look.Y, Look.X)));
			return true;
		}
	}
	return false;
}

void AHorrorDirectorActor::TickDarkroom(float DeltaTime, const FVector& Eye, const FVector& Look, const FVector& Feet, ADetectiveCharacter* Detective)
{
	if (Dark.Phase == EPhase::Done || !Darkroom || !DarkWomanMesh || !Detective->HasKey(HouseKeys::DevelopedPrint))
	{
		return;
	}
	const FVector In = Darkroom->GetActorTransform().InverseTransformPosition(GetActorTransform().TransformPosition(Feet));
	const bool bInRoom = FMath::Abs(In.X) < ADarkroomActor::HalfX && FMath::Abs(In.Y) < ADarkroomActor::HalfY && FMath::Abs(In.Z) < 60.f;
	const bool bBusy = Detective->IsInventoryOpen() || Detective->IsCodeEntryOpen() || Detective->IsExamining();
	if (!bInRoom)
	{
		// He is out: she is not standing there for an empty room, and she is over if he saw her.
		if (Dark.Phase == EPhase::Standing || Dark.Phase == EPhase::Seen)
		{
			DarkWomanMesh->SetVisibility(false, true);
			Dark.Enter(Dark.Phase == EPhase::Seen ? EPhase::Done : EPhase::Waiting);
		}
		return;
	}
	if (bBusy)
	{
		return;
	}
	Dark.Time += DeltaTime;
	const float Turning = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(static_cast<float>(FVector::DotProduct(Look, DarkLook)), -1.f, 1.f))) / FMath::Max(DeltaTime, 0.001f);
	DarkStill = Turning > 12.f ? 0.f : DarkStill + DeltaTime;
	DarkLook = Look;
	const FVector Face = DarkWomanSpot + FVector(0.f, 0.f, HorrorScareEye.Z * HorrorScareScale);
	const float Off = AngleOff(Eye, Look, Face);

	// The moment she is in his view, not once he has made her out: a scream that comes late is only loud.
	if (Dark.Phase == EPhase::Standing && !bDarkScreamed && Dark.Time > DarkScreamFrom && Off < HorrorScreamView && HasLineTo(Eye, Face))
	{
		bDarkScreamed = true;
		PlayAt(TEXT("horror_scream"), Face, 1.f, 250.f, 1400.f);
		UE_LOG(LogTemp, Log, TEXT("Horror: she screams"));
	}

	switch (Dark.Phase)
	{
	case EPhase::Waiting:
		if (Dark.Time > HorrorDarkAfter && PlaceBehind(Eye, Look, Feet, false))
		{
			Dark.Enter(EPhase::Standing);
			UE_LOG(LogTemp, Log, TEXT("Horror: the woman is behind him, %.0f cm"), FVector::Dist2D(Feet, DarkWomanSpot));
		}
		break;
	case EPhase::Standing:
	{
		if (HasBeenSeen(Dark, DeltaTime, Eye, Look, Face, Detective))
		{
			Dark.Enter(EPhase::Seen);
			UE_LOG(LogTemp, Log, TEXT("Horror: the woman in the darkroom is seen"));
			break;
		}
		if (ShotStep == TEXT("turn") && Dark.Time > 1.5f)
		{
			AController* Controller = Detective->GetController();
			Controller->SetControlRotation(Controller->GetControlRotation() + FRotator(0.f, 130.f * DeltaTime, 0.f));
		}
		const float Distance = FVector::Dist2D(Feet, DarkWomanSpot);
		if (Dark.Time > HorrorDarkLatest && ShotStep != TEXT("darkroom"))
		{
			// He does not turn round: the lights go, and she is where he is looking.
			if (PlaceBehind(Eye, Look, Feet, true))
			{
				Darkroom->BlinkSafelight(HorrorDarkBlink);
				Detective->BlinkLantern(HorrorDarkBlink);
				// With the light on her, not in the dark before it.
				DarkScreamFrom = HorrorDarkBlink;
				PlayAt(TEXT("horror_lamp_pop"), Face, 0.8f, 200.f, 900.f);
				Dark.Enter(EPhase::Standing);
				UE_LOG(LogTemp, Log, TEXT("Horror: the woman is in front of him"));
			}
		}
		else if (Off > HorrorOutOfView && (Distance < 45.f || Distance > 170.f || (Off < 145.f && DarkStill > 0.5f)))
		{
			// He has moved off, or turned part of the way and stopped: at his back again, or nowhere
			// until there is room. Never while he is turning: it took her out from in front of him as
			// he came round, and he had to turn twice (the user, 12-22).
			DarkStill = 0.f;
			const float Waited = Dark.Time;
			DarkWomanMesh->SetVisibility(false, true);
			if (!PlaceBehind(Eye, Look, Feet, false))
			{
				Dark.Enter(EPhase::Waiting);
			}
			Dark.Time = Waited;
		}
		break;
	}
	case EPhase::Seen:
		if (Dark.Time > HorrorDarkLook && ShotStep != TEXT("darkroom"))
		{
			Darkroom->BlinkSafelight(HorrorDarkOut);
			Detective->BlinkLantern(HorrorDarkOut);
			PlayAt(TEXT("horror_lamp_pop"), Face, 0.8f, 200.f, 900.f);
			DarkWomanMesh->SetVisibility(false, true);
			Dark.Enter(EPhase::Done);
			UE_LOG(LogTemp, Log, TEXT("Horror: the woman in the darkroom is gone"));
		}
		break;
	default:
		break;
	}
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
		if (Now > 4.f && Now < 6.f && !Detective->IsInventoryOpen())
		{
			Detective->OpenInventory();
		}
		else if (Now >= 6.f)
		{
			Detective->CloseInventory();
		}
	}
	const bool bOpen = Detective->IsInventoryOpen();
	// Only once the girl has been and gone (12-22, the user's order), and only once.
	if (bInventoryWasOpen && !bOpen && IsGirlGone())
	{
		bFaceShown = true;
		Detective->ShowScareFace(bFaceForShot ? 1000.f : HorrorFaceSeconds);
		if (FaceSound)
		{
			UGameplayStatics::PlaySound2D(this, FaceSound, 0.9f * UInvestigationSettings::Get().GetHorrorGain());
		}
		UE_LOG(LogTemp, Log, TEXT("Horror: the face"));
	}
	bInventoryWasOpen = bOpen;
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
	const bool bBusy = Detective->IsInventoryOpen() || Detective->IsCodeEntryOpen() || Detective->IsExamining();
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
	const bool bBusy = Detective->IsInventoryOpen() || Detective->IsCodeEntryOpen() || Detective->IsExamining();

	if (Girl.Phase == EPhase::Waiting)
	{
		if (bInRoom)
		{
			Melody = PlayAt(TEXT("horror_music_box"), Setup.MusicBox, HorrorMelodyVolume, 250.f, 900.f);
			Girl.Enter(EPhase::Playing);
			UE_LOG(LogTemp, Log, TEXT("Horror: the music box plays"));
		}
		return;
	}
	// Out of the room it stops where it is and goes on when he is back.
	if (Melody)
	{
		Melody->SetPaused(!bInRoom);
		// The one long enough for its slider to be moved while it plays.
		Melody->SetVolumeMultiplier(HorrorMelodyVolume * UInvestigationSettings::Get().GetHorrorGain());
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
