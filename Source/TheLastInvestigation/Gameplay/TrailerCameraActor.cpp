#include "TrailerCameraActor.h"
#include "DetectiveCharacter.h"
#include "HallDoorActor.h"
#include "HorrorDirectorActor.h"
#include "HorrorStirComponent.h"
#include "LibraryActor.h"
#include "RoomBuildLibrary.h"
#include "StormWindowActor.h"
#include "StudyActor.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
	constexpr float TrailerFps = 24.f;
	/** Frames before a shot is filmed: for textures, the bounced light and a door that has to swing open first. */
	constexpr int32 TrailerSettle = 84;
	/** And before the first one, for the shaders. */
	constexpr int32 TrailerFirstSettle = 240;
	constexpr float TrailerPassSeconds = 0.8f;
	constexpr float TrailerPassHalf = 150.f;
}

ATrailerCameraActor::ATrailerCameraActor()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

bool ATrailerCameraActor::IsAsked()
{
	FString File;
	return FParse::Value(FCommandLine::Get(), TEXT("-TrailerShots="), File);
}

void ATrailerCameraActor::BeginPlay()
{
	Super::BeginPlay();
	FString File;
	FParse::Value(FCommandLine::Get(), TEXT("-TrailerShots="), File);
	bDraft = FParse::Param(FCommandLine::Get(), TEXT("TrailerDraft"));
	if (!ReadShots(File))
	{
		UE_LOG(LogTemp, Error, TEXT("Trailer: nothing to film in %s"), *File);
		FPlatformMisc::RequestExit(/*Force*/ false);
	}
}

bool ATrailerCameraActor::ReadShots(const FString& File)
{
	TArray<FString> Lines;
	FFileHelper::LoadFileToStringArray(Lines, *File);
	FString OnlyList;
	FParse::Value(FCommandLine::Get(), TEXT("-TrailerOnly="), OnlyList, /*bShouldStopOnSeparator*/ false);
	TArray<FString> Only;
	OnlyList.ParseIntoArray(Only, TEXT(","));

	const auto Place = [](const FString& Text, FVector& Spot, FRotator& Look)
	{
		TArray<FString> P;
		if (Text.ParseIntoArrayWS(P) < 5)
		{
			return false;
		}
		Spot = FVector(FCString::Atof(*P[0]), FCString::Atof(*P[1]), FCString::Atof(*P[2]));
		Look = FRotator(FCString::Atof(*P[4]), FCString::Atof(*P[3]), 0.f);
		return true;
	};
	for (const FString& Line : Lines)
	{
		TArray<FString> Parts;
		if (Line.TrimStart().StartsWith(TEXT("#")) || Line.ParseIntoArray(Parts, TEXT("|"), /*CullEmpty*/ false) < 7)
		{
			continue;
		}
		FShot Shot;
		Shot.Name = Parts[0].TrimStartAndEnd();
		Shot.Seconds = FCString::Atof(*Parts[1]);
		Shot.Lantern = FCString::Atoi(*Parts[2]);
		Shot.Fov = FCString::Atof(*Parts[3]);
		Shot.Shake = FCString::Atof(*Parts[6]);
		if (!Place(Parts[4], Shot.From, Shot.LookFrom) || !Place(Parts[5], Shot.To, Shot.LookTo))
		{
			UE_LOG(LogTemp, Warning, TEXT("Trailer: could not read %s"), *Line);
			continue;
		}
		if (Parts.IsValidIndex(7))
		{
			TArray<FString> Events;
			Parts[7].ParseIntoArrayWS(Events);
			for (const FString& Text : Events)
			{
				TArray<FString> P;
				if (Text.ParseIntoArray(P, TEXT(":")) >= 2)
				{
					FEvent Event;
					Event.At = FCString::Atof(*P[0]);
					Event.What = P[1];
					for (int32 i = 2; i < P.Num(); ++i)
					{
						Event.Args.Add(FCString::Atof(*P[i]));
					}
					Shot.Events.Add(Event);
				}
			}
		}
		if (Only.IsEmpty() || Only.Contains(Shot.Name))
		{
			Shots.Add(Shot);
		}
	}
	return !Shots.IsEmpty();
}

void ATrailerCameraActor::Begin(const FShot& Shot)
{
	Horror->Stage(TEXT(""));
	PasserTime = -1.f;
	if (Figure)
	{
		Figure->DestroyComponent();
		Figure = nullptr;
	}
	Detective->FindComponentByClass<UCameraComponent>()->SetFieldOfView(Shot.Fov);
	Detective->HoldLanternForFilm(Shot.Lantern != 0, Shot.Lantern == 1 || Shot.Lantern == 3);
	LastSpot = Shot.From;
	UE_LOG(LogTemp, Log, TEXT("Trailer: %s"), *Shot.Name);
}

void ATrailerCameraActor::Pose(const FShot& Shot, float Time, float DeltaTime)
{
	// At an even pace: the cut takes its ends, so nobody sees him start or stop.
	const float Alpha = FMath::Clamp(Time / Shot.Seconds, 0.f, 1.f);
	FVector Spot = FMath::Lerp(Shot.From, Shot.To, Alpha);
	FRotator Look;
	Look.Yaw = Shot.LookFrom.Yaw + FMath::FindDeltaAngleDegrees(Shot.LookFrom.Yaw, Shot.LookTo.Yaw) * Alpha;
	Look.Pitch = FMath::Lerp(Shot.LookFrom.Pitch, Shot.LookTo.Pitch, Alpha);
	Look.Roll = 0.f;

	const FVector Speed = Time > 0.f && Time < Shot.Seconds ? (Shot.To - Shot.From) / Shot.Seconds : FVector::ZeroVector;
	Detective->GetCharacterMovement()->Velocity = Speed;
	const float Clock = GetWorld()->GetTimeSeconds();
	const auto Drift = [Clock](float Rate, float Seed) { return FMath::PerlinNoise1D(Clock * Rate + Seed); };
	const float Pace = FMath::Min(Speed.Size2D() / 200.f, 2.f);
	Spot += FVector(Drift(0.31f, 3.7f) * 1.5f, Drift(0.27f, 17.3f) * 1.5f, Drift(0.36f, 29.1f) * 1.2f + FMath::Sin(Clock * 6.2f * (0.7f + Pace)) * 1.6f * Pace) * Shot.Shake;
	Look.Pitch += (Drift(0.42f, 41.9f) * 0.6f + FMath::Sin(Clock * 6.2f * (0.7f + Pace) + 0.8f) * 0.25f * Pace) * Shot.Shake;
	Look.Yaw += Drift(0.34f, 53.3f) * 0.8f * Shot.Shake;

	Detective->SetActorLocation(Detective->GetActorLocation() + Spot - Detective->GetPawnViewLocation());
	if (AController* PC = Detective->GetController())
	{
		PC->SetControlRotation(Look);
	}
	if (Shot.Lantern == 3)
	{
		// It gutters, comes back, and sinks lower every time.
		const float Sink = 1.f - Alpha;
		const float Gutter = FMath::Max(0.f, FMath::PerlinNoise1D(Clock * 5.f + 7.f) * 1.1f + FMath::PerlinNoise1D(Clock * 11.f) * 0.5f);
		const float Level = Alpha > 0.93f ? 0.f : FMath::Clamp(FMath::Pow(Sink, 0.8f) * (1.f - Gutter * FMath::Min(1.f, Alpha * 3.f)), 0.f, 1.f);
		Detective->SetLanternLevel(Level);
	}
	else
	{
		Detective->SetLanternLevel(1.f);
	}
}

void ATrailerCameraActor::Do(const FEvent& Event)
{
	const FString& What = Event.What;
	const auto Arg = [&Event](int32 i) { return Event.Args.IsValidIndex(i) ? Event.Args[i] : 0.f; };
	const FVector Point(Arg(0), Arg(1), Arg(2));
	UE_LOG(LogTemp, Log, TEXT("Trailer: %s at %.2f"), *What, Event.At);

	if (What == TEXT("woman") || What == TEXT("girl") || What == TEXT("hanged") || What == TEXT("nobody"))
	{
		// These are the director's own, where they stand in the game.
		Horror->Stage(What);
	}
	else if (What == TEXT("pass"))
	{
		Passer = Horror->Stage(TEXT("passing"));
		PasserFrom = Passer ? Passer->GetRelativeLocation() : FVector::ZeroVector;
		PasserTime = 0.f;
	}
	else if (What == TEXT("strike"))
	{
		// yaw:elevation:lux
		Storm->StageStrike(Arg(0), Arg(1), Arg(2));
	}
	else if (What == TEXT("figure"))
	{
		// x:y:z:yaw of a black shape's feet.
		FRoomBuilder Build(this, GetRootComponent());
		Figure = AHorrorDirectorActor::BuildFigure(Build, false, Point, Arg(3), Build.Flat(FLinearColor(0.002f, 0.002f, 0.002f), 1.f));
		if (Figure)
		{
			Figure->SetCastShadow(false);
		}
	}
	else if (What == TEXT("open") || What == TEXT("slam"))
	{
		// x:y:z near the door.
		AHallDoorActor* Door = nullptr;
		for (TActorIterator<AHallDoorActor> It(GetWorld()); It; ++It)
		{
			if (!Door || FVector::Dist(It->GetActorLocation(), Point) < FVector::Dist(Door->GetActorLocation(), Point))
			{
				Door = *It;
			}
		}
		if (Door && What == TEXT("open"))
		{
			Door->Unlock();
			Door->Interact(nullptr);
		}
		else if (Door)
		{
			UE_LOG(LogTemp, Log, TEXT("Trailer: the door at %s, open %d"), *Door->GetActorLocation().ToCompactString(), Door->IsOpen());
			Door->Slam();
		}
	}
	else if (What == TEXT("book") || What == TEXT("ladder"))
	{
		for (TActorIterator<ALibraryActor> It(GetWorld()); It; ++It)
		{
			What == TEXT("book") ? It->DropBook() : It->RollLadder();
		}
	}
	else if (What == TEXT("chair"))
	{
		// x:y the study's chair turns to face.
		for (TActorIterator<AStudyActor> It(GetWorld()); It; ++It)
		{
			It->TurnChairTo(Point);
		}
	}
	else if (What.StartsWith(TEXT("stir_")))
	{
		// stir_chair, stir_washer...: the quiet moment whose name has the word.
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			TInlineComponentArray<UHorrorStirComponent*> Stirs(*It);
			for (UHorrorStirComponent* Stir : Stirs)
			{
				if (Stir->Get().Name.Contains(What.RightChop(5)))
				{
					Stir->Start(It->GetActorTransform().InverseTransformPosition(Detective->GetActorLocation()));
				}
			}
		}
	}
	else if (What == TEXT("picture"))
	{
		// x:y:z near the frame, and the floor under it.
		float Best = 200.f;
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
			for (UStaticMeshComponent* Mesh : Meshes)
			{
				const float Away = FVector::Dist(Mesh->Bounds.Origin, Point);
				if (Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetName().Contains(TEXT("picture_frame")) && Away < Best)
				{
					Best = Away;
					Picture = Mesh;
				}
			}
		}
		if (Picture)
		{
			Picture->SetMobility(EComponentMobility::Movable);
			PictureFrom = Picture->GetComponentTransform();
			PictureFloor = Arg(3) + (PictureFrom.GetLocation().Z - (Picture->Bounds.Origin.Z - Picture->Bounds.BoxExtent.Z));
			PictureTime = 0.f;
			UE_LOG(LogTemp, Log, TEXT("Trailer: the frame at %s falls"), *Picture->Bounds.Origin.ToCompactString());
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("Trailer: what is %s?"), *What);
	}
}

void ATrailerCameraActor::Move(float DeltaTime)
{
	if (Picture && PictureTime >= 0.f)
	{
		// One side of the cord goes, it swings down on the other, and then that goes too.
		PictureTime += DeltaTime;
		constexpr float Hangs = 0.28f;
		const float Swing = FMath::Min(PictureTime / Hangs, 1.f);
		const float Falling = FMath::Max(0.f, PictureTime - Hangs);
		FVector At = PictureFrom.GetLocation();
		At.Z = FMath::Max(At.Z - 490.f * Falling * Falling, PictureFloor);
		const FQuat Tilt(PictureFrom.GetRotation().GetAxisY(), FMath::DegreesToRadians(17.f * Swing * Swing + 26.f * Falling));
		Picture->SetWorldLocationAndRotation(At, At.Z > PictureFloor ? Tilt * PictureFrom.GetRotation() : Picture->GetComponentQuat());
	}
	if (Passer && PasserTime >= 0.f)
	{
		PasserTime += DeltaTime;
		const float A = PasserTime / TrailerPassSeconds;
		FVector At = PasserFrom;
		At.X += FMath::Lerp(TrailerPassHalf, -TrailerPassHalf, A);
		Passer->SetRelativeLocation(At);
		if (A >= 1.f)
		{
			Passer->SetRelativeLocation(PasserFrom);
			Passer = nullptr;
			Horror->Stage(TEXT(""));
		}
	}
}

void ATrailerCameraActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!Detective)
	{
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		Detective = PC ? Cast<ADetectiveCharacter>(PC->GetPawn()) : nullptr;
		for (TActorIterator<AHorrorDirectorActor> It(GetWorld()); It; ++It) { Horror = *It; }
		for (TActorIterator<AStormWindowActor> It(GetWorld()); It; ++It)
		{
			if (It->IsLead())
			{
				Storm = *It;
			}
		}
		if (!Detective || !Horror || !Storm)
		{
			Detective = nullptr;
			return;
		}
		PC->SetIgnoreLookInput(true);
		PC->SetIgnoreMoveInput(true);
		Detective->GetCharacterMovement()->DisableMovement();
		Detective->SetActorEnableCollision(false);
	}
	Storm->PutOffStrikes(1000.f);
	Move(DeltaTime);

	if (Now == INDEX_NONE || Frame >= FMath::RoundToInt(Shots[Now].Seconds * TrailerFps))
	{
		if (++Now >= Shots.Num())
		{
			UE_LOG(LogTemp, Log, TEXT("Trailer: all filmed"));
			SetActorTickEnabled(false);
			FPlatformMisc::RequestExit(/*Force*/ false);
			return;
		}
		Frame = Now == 0 ? -TrailerFirstSettle : -TrailerSettle;
		Begin(Shots[Now]);
	}
	FShot& Shot = Shots[Now];
	const float Time = Frame / TrailerFps;
	for (FEvent& Event : Shot.Events)
	{
		if (!Event.bDone && Time >= Event.At)
		{
			Event.bDone = true;
			Do(Event);
		}
	}
	Pose(Shot, FMath::Max(Time, 0.f), DeltaTime);

	if (Frame >= 0 && (!bDraft || Frame % 4 == 0))
	{
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("Trailer/%s/f%04d.jpg"), *Shot.Name, Frame), /*bShowUI*/ false, /*bAddFilenameSuffix*/ false);
	}
	++Frame;
}
