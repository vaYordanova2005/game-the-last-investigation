#include "FinaleEndActor.h"
#include "DetectiveCharacter.h"
#include "InvestigationRoomActor.h"
#include "MasterBedroomActor.h"
#include "StormWindowActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
	// The scene's clock, in seconds. Tools/make_finale_end.py lays its sound by the same numbers.
	constexpr float EndFadeIn = 1.4f;
	/** He has turned all the way round to face the eye. */
	constexpr float EndTurnFrom = 1.6f;
	constexpr float EndTurnTo = 8.6f;
	/** The eye comes up from his chest to his face, and then nearer. */
	constexpr float EndLookFrom = 4.0f;
	constexpr float EndLookTo = 9.4f;
	constexpr float EndNearTo = 14.6f;
	/** Round to the mirror, and up to it. */
	constexpr float EndRoundFrom = 14.7f;
	constexpr float EndRoundTo = 16.1f;
	constexpr float EndGlassTo = 20.4f;
	constexpr float EndOver = 21.0f;
	/** The shot after the black. */
	constexpr float EndLastLong = 5.0f;

	constexpr float EndFps = 24.f;
	constexpr float EndFov = 74.f;
	constexpr float EndFaceFov = 46.f;
	/** Time for the textures and the fog, before the first frame and before every still. */
	constexpr float EndSettle = 12.f;
	constexpr float EndSettleStill = 3.f;

	const FLinearColor EndRed(1.f, 0.035f, 0.018f);

	float EndEase(float From, float To, float Time)
	{
		return FMath::SmoothStep(From, To, Time);
	}

	FString EndFolder()
	{
		return FPaths::ProjectSavedDir() / TEXT("FinaleEnd");
	}
}

AFinaleEndActor::AFinaleEndActor()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

bool AFinaleEndActor::IsAsked()
{
	FString At;
	return FParse::Param(FCommandLine::Get(), TEXT("FinaleEnd")) || FParse::Param(FCommandLine::Get(), TEXT("FinaleEndLast")) || FParse::Value(FCommandLine::Get(), TEXT("-FinaleEndAt="), At);
}

void AFinaleEndActor::BeginPlay()
{
	Super::BeginPlay();
	FString At;
	if (FParse::Value(FCommandLine::Get(), TEXT("-FinaleEndAt="), At))
	{
		TArray<FString> Parts;
		At.ParseIntoArray(Parts, TEXT("+"));
		for (const FString& Part : Parts)
		{
			Stills.Add(Part == TEXT("mirror") ? -1.f : FCString::Atof(*Part));
		}
	}
	else if (FParse::Param(FCommandLine::Get(), TEXT("FinaleEndLast")))
	{
		bLast = true;
	}
	else
	{
		IFileManager::Get().DeleteDirectory(*EndFolder(), false, true);
	}
}

UPointLightComponent* AFinaleEndActor::MakeLight(const TCHAR* Name, const FVector& At, float Radius, bool bShadows, bool bHead)
{
	UPointLightComponent* Light = NewObject<UPointLightComponent>(this, Name);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetupAttachment(RootComponent);
	Light->SetWorldLocation(At);
	Light->SetIntensityUnits(ELightUnits::Candelas);
	Light->SetIntensity(0.f);
	Light->SetAttenuationRadius(Radius);
	Light->SetSourceRadius(6.f);
	Light->SetLightColor(EndRed);
	Light->SetCastShadows(bShadows);
	// The hanged man's head is on channel 2 alone (AMasterBedroomActor::BuildHangedMan).
	Light->SetLightingChannels(true, false, bHead);
	Light->RegisterComponent();
	AddInstanceComponent(Light);
	return Light;
}

bool AFinaleEndActor::FindRoom()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	Detective = PC ? Cast<ADetectiveCharacter>(PC->GetPawn()) : nullptr;
	for (TActorIterator<AMasterBedroomActor> It(GetWorld()); It; ++It) { Bedroom = *It; }
	if (!Detective || !Bedroom)
	{
		return false;
	}
	Detective->BeginScene();
	Detective->SetSceneLanternLit(false, 0.f);
	UStaticMeshComponent* Lantern = Detective->GetLanternMesh();
	const float Foot = Lantern->GetStaticMesh() ? -Lantern->GetStaticMesh()->GetBoundingBox().Min.Z : 0.f;
	Lantern->SetWorldLocationAndRotation(Bedroom->LanternRestSpot() + FVector(0.f, 0.f, Foot), FRotator(0.f, ADetectiveCharacter::LanternBedYaw, 0.f));

	for (TActorIterator<AStormWindowActor> It(GetWorld()); It; ++It)
	{
		if (It->IsLead())
		{
			It->PutOffStrikes(1000.f);
		}
	}

	// The room's own air, red and thick: volumetric, so it glows round every light in it.
	for (TActorIterator<AInvestigationRoomActor> It(GetWorld()); It; ++It)
	{
		if (UExponentialHeightFogComponent* Fog = It->FindComponentByClass<UExponentialHeightFogComponent>())
		{
			Fog->SetFogDensity(0.16f);
			Fog->SetFogInscatteringColor(FLinearColor(0.030f, 0.0010f, 0.0006f));
			Fog->SetVolumetricFogAlbedo(FColor(235, 60, 48));
			Fog->SetVolumetricFogExtinctionScale(5.f);
		}
	}
	Grade = NewObject<UPostProcessComponent>(this, TEXT("Grade"));
	Grade->SetupAttachment(RootComponent);
	Grade->bUnbound = true;
	Grade->Priority = 5.f;
	FPostProcessSettings& PP = Grade->Settings;
	PP.bOverride_ColorSaturation = true;
	PP.ColorSaturation = FVector4(1.f, 1.f, 1.f, 1.f);
	// The room's shadows drift blue; not here.
	PP.bOverride_ColorGainShadows = true;
	PP.ColorGainShadows = FVector4(1.f, 0.45f, 0.25f, 1.f);
	PP.bOverride_ColorGain = true;
	PP.ColorGain = FVector4(1.f, 0.50f, 0.28f, 1.f);
	PP.bOverride_VignetteIntensity = true;
	PP.VignetteIntensity = 0.85f;
	PP.bOverride_SceneFringeIntensity = true;
	PP.SceneFringeIntensity = 1.6f;
	Grade->RegisterComponent();
	AddInstanceComponent(Grade);

	GiveHimHisFace();

	const FVector Hook = Bedroom->HookRestSpot();
	Behind = MakeLight(TEXT("Behind"), FVector(Hook.X - 60.f, Hook.Y - 150.f, 175.f), 700.f, true, true);
	Face = MakeLight(TEXT("Face"), FVector(Hook.X - 46.f, Hook.Y + 78.f, 142.f), 420.f, true, true);
	// Not as red as the rest, so that his face stands out of it as pale as he is.
	Face->SetLightColor(FLinearColor(1.f, 0.24f, 0.19f));
	Glass = MakeLight(TEXT("Glass"), FVector(Hook.X - 80.f, Hook.Y + 110.f, 215.f), 420.f, false, false);
	return true;
}

void AFinaleEndActor::GiveHimHisFace()
{
	// The detective's own head (Tools/make_finale_head.py) in place of the one nobody may know him by: the same
	// neck, pose and noose. Its hidden copy, which casts the shadow, is changed with it.
	UStaticMesh* Head = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Meshes/finale_hanged_head.finale_hanged_head"));
	if (!Head)
	{
		UE_LOG(LogTemp, Warning, TEXT("Finale: no finale_hanged_head, he keeps the old one"));
		return;
	}
	TInlineComponentArray<UStaticMeshComponent*> Parts(Bedroom);
	for (UStaticMeshComponent* Part : Parts)
	{
		if (!Part->GetStaticMesh() || Part->GetStaticMesh()->GetName() != TEXT("bedroom_hanged_man_head"))
		{
			continue;
		}
		UMaterialInterface* Rope = Part->GetMaterial(Part->GetMaterialIndex(TEXT("Rope")));
		Part->EmptyOverrideMaterials();
		Part->SetStaticMesh(Head);
		Part->SetMaterialByName(TEXT("Rope"), Rope);
	}
}

void AFinaleEndActor::Show(float Time)
{
	const FVector Hook = Bedroom->HookRestSpot();
	const FVector Mirror = Bedroom->MirrorSpot();

	// He turns to face the eye, past it a little and back, as a rope does.
	const float Turn = EndEase(EndTurnFrom, EndTurnTo, Time);
	const float Past = 7.f * FMath::Sin(FMath::Max(Time - EndTurnTo + 1.2f, 0.f) * 1.1f) * EndEase(EndTurnTo - 1.2f, EndTurnTo, Time);
	Bedroom->HoldHangedMan(FMath::Lerp(168.f, 0.f, Turn) + Past);

	// The eye: before the body, nearer to the face, then round (by the dark side of the room) to the glass.
	const float Near = EndEase(EndLookTo - 1.f, EndNearTo, Time);
	const float Round = EndEase(EndRoundFrom, EndRoundTo, Time);
	const float ToGlass = EndEase(EndRoundTo - 0.5f, EndGlassTo, Time);
	FVector Eye(Hook.X + 4.f, Hook.Y + FMath::Lerp(142.f, 96.f, Near), 163.f);
	Eye = FMath::Lerp(Eye, FVector(Mirror.X + 3.f, Mirror.Y - 112.f, 163.f), Round);
	Eye.Y = FMath::Lerp(Eye.Y, Mirror.Y - 74.f, ToGlass);

	const FVector FaceAt(Hook.X, Hook.Y + 8.f, Bedroom->HangedManFaceHeight());
	const float Up = EndEase(EndLookFrom, EndLookTo, Time);
	const FVector At = FMath::Lerp(FVector(Hook.X, Hook.Y, 118.f), FaceAt, Up);
	FRotator Look = (At - Eye).Rotation();
	if (Round > 0.f)
	{
		const float FromYaw = -90.f;
		const float GlassYaw = 90.f - 360.f + FMath::RadiansToDegrees(FMath::Atan2(Eye.X - Mirror.X, Mirror.Y - Eye.Y));
		Look.Yaw = FMath::Lerp(FromYaw, GlassYaw, Round);
		Look.Pitch = FMath::Lerp(Look.Pitch, -2.f, Round) - 9.f * FMath::Sin(Round * UE_PI);
	}

	// It all trembles, more and more.
	const float Grows = 0.35f + 0.65f * FMath::Clamp(Time / 13.f, 0.f, 1.f);
	const auto Shake = [Time](float Rate, float Seed) { return FMath::PerlinNoise1D(Time * Rate + Seed); };
	Look.Pitch += (Shake(7.f, 3.1f) * 0.62f + Shake(0.7f, 8.2f) * 1.1f) * Grows;
	Look.Yaw += (Shake(6.3f, 21.7f) * 0.62f + Shake(0.6f, 33.4f) * 1.2f) * Grows;
	Look.Roll = (Shake(5.1f, 47.9f) * 0.5f + Shake(0.5f, 61.3f) * 1.8f) * Grows;
	Eye += FVector(Shake(5.7f, 71.f), Shake(6.1f, 83.f), Shake(6.6f, 97.f)) * 0.9f * Grows;
	// He cannot look away from the face: the rest of the room goes.
	const float Fov = FMath::Lerp(EndFov, EndFaceFov, Near * (1.f - EndEase(EndRoundFrom, EndRoundTo - 0.5f, Time)));
	Detective->PoseForScene(Eye, Look, Fov);

	// The light breathes with a heart.
	const float Beat = 1.f + 0.16f * FMath::Sin(Time * 6.1f) + 0.12f * Shake(3.3f, 5.f);
	Behind->SetIntensity(170.f * Beat * EndEase(0.f, 3.f, Time) * (1.f - 0.6f * Round));
	Face->SetIntensity(72.f * Beat * EndEase(EndLookFrom, EndLookTo + 1.f, Time) * (1.f - Round));
	Glass->SetIntensity(60.f * Beat * Round);
	// The glass is the smoothest thing in the room: the lamps would stand in it as white dots.
	Behind->SetSpecularScale(0.4f * (1.f - Round));
	Face->SetSpecularScale(0.4f * (1.f - Round));
	Glass->SetSpecularScale(0.f);

	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->PlayerCameraManager->SetManualCameraFade(1.f - EndEase(0.f, EndFadeIn, Time), FLinearColor::Black, false);
	}
	Log = FString::Printf(TEXT("%.4f %.3f %.3f %.3f %.4f %.4f %.4f %.2f"), Time, Eye.X, Eye.Y, Eye.Z, Look.Pitch, Look.Yaw, Look.Roll, Fov);
}

void AFinaleEndActor::ShowLast(float Time)
{
	// After the cut and the black: the room from where the mirror stands, the whole of him in the middle of it, and
	// nobody else there. Nothing trembles any more; he turns a little on the rope.
	Show(EndOver);
	Bedroom->HoldHangedMan(-9.f + 3.2f * Time);
	const FVector Hook = Bedroom->HookRestSpot();
	const FVector Eye(Hook.X, Bedroom->MirrorSpot().Y - 16.f, 150.f);
	const FRotator Look((FVector(Hook.X, Hook.Y, 166.f) - Eye).Rotation());
	const float Fov = 93.f - 0.9f * Time;
	Detective->PoseForScene(Eye, Look, Fov);
	Behind->SetIntensity(170.f);
	Face->SetIntensity(34.f);
	Glass->SetIntensity(0.f);
	Log = FString::Printf(TEXT("%.4f %.3f %.3f %.3f %.4f %.4f 0 %.2f"), Time, Eye.X, Eye.Y, Eye.Z, Look.Pitch, Look.Yaw, Fov);
}

void AFinaleEndActor::ShowFromMirror()
{
	// The room at the end of the scene, but looked at out of the glass.
	Show(EndOver);
	const FVector Mirror = Bedroom->MirrorSpot();
	const FVector Eye(Mirror.X + 3.f, Mirror.Y - 6.f, 163.f);
	const FRotator Look(0.f, -90.f, 0.f);
	Detective->PoseForScene(Eye, Look, 100.f);
	Behind->SetIntensity(170.f);
	Face->SetIntensity(60.f);
	Glass->SetIntensity(0.f);
	Log = FString::Printf(TEXT("-1 %.3f %.3f %.3f 0 -90 0 100"), Eye.X, Eye.Y, Eye.Z);
}

void AFinaleEndActor::Keep(const FString& Name)
{
	FScreenshotRequest::RequestScreenshot(EndFolder() / Name + TEXT(".jpg"), false, false);
	FFileHelper::SaveStringToFile(Name + TEXT(" ") + Log + LINE_TERMINATOR, *(EndFolder() / TEXT("camera.txt")), FFileHelper::EEncodingOptions::ForceAnsi, &IFileManager::Get(), FILEWRITE_Append);
}

void AFinaleEndActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bReady)
	{
		bReady = FindRoom();
		return;
	}
	Waited += DeltaTime;
	if (Stills.Num() > 0)
	{
		const float At = Stills[FMath::Min(StillNow, Stills.Num() - 1)];
		if (At < 0.f)
		{
			ShowFromMirror();
		}
		else
		{
			Show(At);
		}
		if (Waited < (StillNow == 0 ? EndSettle : EndSettleStill))
		{
			return;
		}
		if (StillNow >= Stills.Num())
		{
			FPlatformMisc::RequestExit(false);
			return;
		}
		Keep(At < 0.f ? FString(TEXT("mirror")) : FString::Printf(TEXT("still_%05.2f"), At));
		++StillNow;
		Waited = 0.f;
		return;
	}
	if (Waited < EndSettle)
	{
		// The body is looked at while everything comes in; the fade hides nothing from the film.
		bLast ? ShowLast(0.f) : Show(EndFadeIn);
		return;
	}
	const float Time = Frame / EndFps;
	if (bLast && Time <= EndLastLong)
	{
		ShowLast(Time);
		Keep(FString::Printf(TEXT("g%04d"), Frame));
		++Frame;
		return;
	}
	if (!bLast && Time > EndOver)
	{
		bLast = true;
		Frame = 0;
		Waited = EndSettle - EndSettleStill;
		return;
	}
	if (bLast)
	{
		// Last, what the mirror gives back.
		Stills.Add(-1.f);
		Waited = EndSettle - EndSettleStill;
		return;
	}
	Show(Time);
	Keep(FString::Printf(TEXT("f%04d"), Frame));
	++Frame;
}
