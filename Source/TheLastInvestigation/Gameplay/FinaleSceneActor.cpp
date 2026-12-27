#include "FinaleSceneActor.h"
#include "InvestigationSettings.h"
#include "DetectiveCharacter.h"
#include "DoorActor.h"
#include "FinaleTVActor.h"
#include "GrandStaircaseActor.h"
#include "HouseSoundActor.h"
#include "InvestigationRoomActor.h"
#include "LivingRoomActor.h"
#include "MasterBedroomActor.h"
#include "RoomBuildLibrary.h"
#include "StormWindowActor.h"
#include "../UI/MenuStyle.h"
#include "../UI/SOpeningFilm.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FileMediaSource.h"
#include "GameFramework/PlayerController.h"
#include "MediaPlayer.h"
#include "MediaSoundComponent.h"
#include "MediaTexture.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	// The report.
	/** Black after the house is loaded, for its textures to come in, then the fade up onto the snow. */
	constexpr float FinaleLoadBlack = 2.5f;
	constexpr float FinaleFadeIn = 1.6f;

	/** Made by Tools/make_finale_whole.py (-- game). */
	const TCHAR* const FinaleFilmPath = TEXT("Movies/finale.mp4");
	/** Seconds the film may stand still before the menu comes without the rest of it. */
	constexpr float FinaleFilmPatience = 8.f;

	// After it: seconds on the scene's clock.
	constexpr float FinaleHeadDrops = 1.8f;
	constexpr float FinaleRises = 5.4f;
	constexpr float FinaleStands = 7.6f;
	constexpr float FinaleTurns = 8.3f;

	/** Footfalls a second. (1.72, a tired man's, was "so slow".) */
	constexpr float FinaleCadence = 1.95f;
	/** Between one footfall and the next on the flat; on the stairs, a tread. */
	constexpr float FinaleStride = 72.f;
	/** Off the middle of the way, each foot to its side. */
	constexpr float FinaleFootOut = 7.f;
	constexpr float FinaleWalkHips = 99.2f;
	/** On the flat: over the standing leg he is nearly at his full height, or he walks in a crouch. */
	constexpr float FinaleFlatHips = 100.2f;
	constexpr float FinaleFlatRise = 2.6f;
	constexpr float FinaleStandHips = 103.4f;
	/** The hip joints over the floor as he sits. */
	constexpr float FinaleSitHips = 56.f;
	/** Hip to knee, and very nearly knee to ankle. */
	constexpr float FinaleThigh = 46.f;

	/** How high the top of the lantern's bail hangs over the floor: his arm's reach, not a tall man's stretch. */
	constexpr float FinaleHangHeight = 188.f;
	/** The lantern in a lamplit room, against the 260 the game's has in the dark. */
	constexpr float FinaleLanternCandelas = 45.f;

	float Ease(float From, float To, float At)
	{
		return FMath::SmoothStep(From, To, At);
	}
	float AngleLerp(float A, float B, float Alpha)
	{
		return A + FMath::FindDeltaAngleDegrees(A, B) * Alpha;
	}
}

AFinaleSceneActor::AFinaleSceneActor()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AFinaleSceneActor::BeginPlay()
{
	Super::BeginPlay();
	const TCHAR* Line = FCommandLine::Get();
	bFromTime = FParse::Value(Line, TEXT("-Finale="), FromTime);
	float ShotSeconds = 0.f;
	bHold = bFromTime && FParse::Value(Line, TEXT("-RoomShot="), ShotSeconds);
	FParse::Value(Line, TEXT("-FinaleFilm="), FilmEvery);
	bClose = FParse::Param(Line, TEXT("FinaleClose"));
	bDirector = FParse::Param(Line, TEXT("FinaleDirector"));
	FParse::Value(Line, TEXT("-FinaleCloseYaw="), CloseYaw);
	FParse::Value(Line, TEXT("-FinaleCloseFar="), CloseFar);
	Fade(1.f);
	UE_LOG(LogTemp, Log, TEXT("Finale: the whole house is up"));
}

// ---------------------------------------------------------------------------------------------
// The way he goes.
// ---------------------------------------------------------------------------------------------

FVector AFinaleSceneActor::FWalk::PointAt(float Distance) const
{
	if (Distance <= 0.f)
	{
		return Points[0];
	}
	if (Distance >= Length())
	{
		return Points.Last();
	}
	const int32 Next = FMath::Clamp(Algo::UpperBound(Along, Distance), 1, Along.Num() - 1);
	const float Alpha = (Distance - Along[Next - 1]) / FMath::Max(Along[Next] - Along[Next - 1], KINDA_SMALL_NUMBER);
	return FMath::Lerp(Points[Next - 1], Points[Next], Alpha);
}

float AFinaleSceneActor::FWalk::YawAt(float Distance) const
{
	const float Middle = FMath::Clamp(Distance, 18.f, FMath::Max(Length() - 18.f, 18.f));
	return (PointAt(Middle + 18.f) - PointAt(Middle - 18.f)).GetSafeNormal2D().Rotation().Yaw;
}

float AFinaleSceneActor::FWalk::DistanceAt(float Q) const
{
	const auto Raw = [this](float At)
	{
		const float In = FMath::Clamp(At, 0.f, static_cast<float>(Last()));
		const int32 Fall = FMath::Min(FMath::FloorToInt(In), Last() - 1);
		return FMath::Lerp(Falls[Fall], Falls[Fall + 1], In - Fall);
	};
	// Averaged over a pace, or his body would jerk where the paces shorten at the stairs.
	return (Raw(Q - 0.5f) + 2.f * Raw(Q) + Raw(Q + 0.5f)) * 0.25f;
}

float AFinaleSceneActor::FWalk::QAt(float Distance) const
{
	int32 Fall = 0;
	while (Fall < Last() - 1 && Falls[Fall + 1] < Distance)
	{
		++Fall;
	}
	return Fall + FMath::Clamp((Distance - Falls[Fall]) / (Falls[Fall + 1] - Falls[Fall]), 0.f, 1.f);
}

FVector AFinaleSceneActor::FWalk::FallAt(int32 Fall) const
{
	const int32 In = FMath::Clamp(Fall, 0, Last());
	const float Yaw = YawAt(Falls[In]);
	const FVector Right = FRotationMatrix(FRotator(0.f, Yaw, 0.f)).GetUnitAxis(EAxis::Y);
	// The parity is the asked-for fall's: before the first and after the last, the other foot stands beside.
	const bool bLeft = (Fall & 1) != 0;
	FVector At = PointAt(Falls[In]) + Right * (bLeft ? -FinaleFootOut : FinaleFootOut);
	At.Z = Heights[In];
	return At;
}

float AFinaleSceneActor::FLeg::QAt(float Time) const
{
	const float Long = To - From;
	const float T = FMath::Clamp(Time - From, 0.f, Long);
	const float In = bStarts ? 0.7f : 0.f;
	const float Out = bStops ? 0.7f : 0.f;
	// Even in the middle, straight up to it and straight down from it.
	const float Rate = 1.f / (Long - (In + Out) * 0.5f);
	float Gone = 0.f;
	if (T < In)
	{
		Gone = Rate * T * T / (2.f * In);
	}
	else if (T <= Long - Out)
	{
		Gone = Rate * (T - In * 0.5f);
	}
	else
	{
		Gone = 1.f - Rate * FMath::Square(Long - T) / (2.f * Out);
	}
	return FMath::Lerp(Q0, Q1, Gone);
}

AFinaleSceneActor::FWalk AFinaleSceneActor::MakeWalk(const TArray<FVector>& Corners, const TArray<FFlight>& Flights)
{
	using Hall = AGrandStaircaseActor;
	FWalk Walk;
	const auto Lay = [&Walk](const FVector& To)
	{
		if (Walk.Points.Num() == 0)
		{
			Walk.Points.Add(To);
			Walk.Along.Add(0.f);
			return;
		}
		const FVector From = Walk.Points.Last();
		const float Far = FVector::Dist2D(From, To);
		const int32 Steps = FMath::Max(1, FMath::CeilToInt(Far / 6.f));
		for (int32 i = 1; i <= Steps && Far > 0.01f; ++i)
		{
			Walk.Points.Add(FMath::Lerp(From, To, i / static_cast<float>(Steps)));
			Walk.Along.Add(Walk.Along.Last() + Far / Steps);
		}
	};
	Lay(Corners[0]);
	for (int32 i = 1; i + 1 < Corners.Num(); ++i)
	{
		// A corner is cut by a curve that leaves the way in and joins the way out 60 from it, or half the
		// shorter of the two.
		const FVector In = Corners[i - 1] - Corners[i];
		const FVector Out = Corners[i + 1] - Corners[i];
		const float Cut = FMath::Min3(60.f, static_cast<float>(In.Size()) * 0.5f, static_cast<float>(Out.Size()) * 0.5f);
		const bool bStair = FMath::Abs(In.Z) > 1.f || FMath::Abs(Out.Z) > 1.f;
		if (bStair)
		{
			Lay(Corners[i]);
			continue;
		}
		const FVector A = Corners[i] + In.GetSafeNormal() * Cut;
		const FVector B = Corners[i] + Out.GetSafeNormal() * Cut;
		for (int32 k = 0; k <= 10; ++k)
		{
			const float T = k / 10.f;
			Lay(FMath::Lerp(FMath::Lerp(A, Corners[i], T), FMath::Lerp(Corners[i], B, T), T));
		}
	}
	Lay(Corners.Last());

	// The footfalls. On a flight one to a tread, the ankle nine in from the nosing; between flights, as
	// many even paces as fit.
	const auto Pace = [&Walk](float To, float Z)
	{
		const float From = Walk.Falls.Last();
		const int32 Count = FMath::Max(1, FMath::RoundToInt((To - From) / FinaleStride));
		for (int32 i = 1; i <= Count; ++i)
		{
			Walk.Falls.Add(FMath::Lerp(From, To, i / static_cast<float>(Count)));
			Walk.Heights.Add(Z);
		}
	};
	Walk.Falls.Add(0.f);
	Walk.Heights.Add(Corners[0].Z);
	for (const FFlight& Flight : Flights)
	{
		float Start = 0.f;
		float Best = MAX_FLT;
		for (int32 i = 0; i < Walk.Points.Num(); ++i)
		{
			const float Off = FVector::Dist(Walk.Points[i], Flight.Foot);
			if (Off < Best)
			{
				Best = Off;
				Start = Walk.Along[i];
			}
		}
		Pace(Start + 2.f, Flight.Foot.Z);
		for (int32 Tread = 1; Tread <= Hall::RisersPerFlight; ++Tread)
		{
			Walk.Falls.Add(Start + Tread * Hall::Going + 9.f);
			Walk.Heights.Add(Flight.Foot.Z + Tread * Hall::Rise);
		}
	}
	Pace(Walk.Length(), Corners.Last().Z);
	return Walk;
}

bool AFinaleSceneActor::FindHouse()
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	Detective = PC ? Cast<ADetectiveCharacter>(PC->GetPawn()) : nullptr;
	for (TActorIterator<AFinaleTVActor> It(GetWorld()); It; ++It) { TV = *It; }
	for (TActorIterator<AMasterBedroomActor> It(GetWorld()); It; ++It) { Bedroom = *It; }
	for (TActorIterator<ADoorActor> It(GetWorld()); It; ++It) { Door = *It; }
	for (TActorIterator<AStormWindowActor> It(GetWorld()); It; ++It)
	{
		if (It->IsLead())
		{
			Storm = *It;
		}
	}
	return Detective && TV && Bedroom && Door && Storm;
}

void AFinaleSceneActor::Plan()
{
	using Hall = AGrandStaircaseActor;
	const FStairHallSetup Stairs;
	const FLivingRoomSetup Living;

	// The living room, off the television: the sofa faces it from the far side of the coffee table.
	const FVector Screen = TV->GetActorLocation();
	const float Hearth = Screen.Y;
	const float Lounge = (Living.WestX + Living.EastX) * 0.5f - 155.f;
	const float F = Living.FloorZ;
	Seat = FVector(Lounge + 230.f, Hearth, F + 2.f);
	const FVector Up(Seat.X - 46.f, Hearth, F + 2.f);

	// The stairs, off their pitch line: it starts a going in front of the first riser (09-27).
	const float LandingEdge = Stairs.EastFace - Hall::HallLength + Hall::LandingDepth;
	const float Run = Hall::Going * Hall::RisersPerFlight;
	const FVector Foot1(LandingEdge + Run, Stairs.CenterY, F);
	const float ReturnY = Stairs.CenterY + Hall::HallWidth * 0.5f - Hall::SideWidth * 0.5f;
	const FVector Foot2(LandingEdge - Hall::Going, ReturnY, Hall::LandingZ);
	const float LandingX = LandingEdge - Hall::LandingDepth * 0.5f - 8.f;
	const float GalleryX = Stairs.EastFace - Hall::EastGalleryDepth * 0.5f;
	const float DoorX = Door->GetActorLocation().X - 53.f;
	const float DoorY = Door->GetActorLocation().Y;

	HookRest = Bedroom->HookRestSpot();
	HangGrip = FVector(HookRest.X, HookRest.Y, FinaleHangHeight);
	BedSpot = Bedroom->LanternRestSpot();
	const FVector AtHook(HookRest.X + 25.f, HookRest.Y + 33.f, 0.f);
	const FVector AtBed(BedSpot.X + 49.f, BedSpot.Y + 10.f, 0.f);

	ToHook = MakeWalk({
		Up,
		FVector(Up.X - 52.f, Hearth - 95.f, F),
		FVector(Up.X - 60.f, Hearth - 225.f, F),
		FVector(Living.DoorX - 110.f, Living.NorthFace + 95.f, F),
		FVector(Living.DoorX - 30.f, Living.NorthFace - 30.f, F),
		FVector(Living.DoorX - 40.f, Stairs.CenterY + 130.f, F),
		FVector(Foot1.X + 110.f, Stairs.CenterY, F),
		Foot1,
		FVector(LandingEdge, Stairs.CenterY, Hall::LandingZ),
		FVector(LandingX, Stairs.CenterY, Hall::LandingZ),
		FVector(LandingX, ReturnY, Hall::LandingZ),
		Foot2,
		FVector(Foot2.X + Run, ReturnY, 0.f),
		FVector(GalleryX, ReturnY, 0.f),
		FVector(GalleryX, Stairs.CenterY, 0.f),
		FVector(DoorX - 15.f, Stairs.CenterY, 0.f),
		FVector(DoorX - 5.f, DoorY, 0.f),
		FVector(DoorX - 25.f, DoorY - 100.f, 0.f),
		AtHook }, { { Foot1, -1.f }, { Foot2, 1.f } });
	ToBed = MakeWalk({ AtHook, FVector(HookRest.X - 40.f, HookRest.Y + 8.f, 0.f), FVector(HookRest.X - 48.f, AtBed.Y + 45.f, 0.f), AtBed }, {});

	// Where along it the film is cut: what lies between one stretch and the next is not shown.
	const auto Find = [this](TFunctionRef<bool(const FVector&)> Is)
	{
		for (int32 i = 0; i < ToHook.Points.Num(); ++i)
		{
			if (Is(ToHook.Points[i]))
			{
				return ToHook.QAt(ToHook.Along[i]);
			}
		}
		return static_cast<float>(ToHook.Last());
	};
	const float OutOfRoom = Find([&](const FVector& P) { return P.Y < Hearth - 330.f; });
	// Not before he is on the line of the stairs, his back to the camera by the front door.
	const float IntoHall = Find([&](const FVector& P) { return P.X < Foot1.X + 80.f && FMath::Abs(P.Y - Stairs.CenterY) < 8.f; });
	const float MidFlight = Find([&](const FVector& P) { return P.Z > F + 95.f; });
	const float OffLanding = Find([&](const FVector& P) { return P.Z > Hall::LandingZ - 1.f && P.Y > Stairs.CenterY + 25.f; });
	const float Flight2 = Find([&](const FVector& P) { return P.Z > Hall::LandingZ + 12.f; });
	const float OnGallery = Find([&](const FVector& P) { return P.Z > -1.f && P.X > Foot2.X + Run + 60.f; });
	const float InCorridor = Find([&](const FVector& P) { return P.Z > -1.f && P.X > -660.f; });
	const float AtDoor = Find([&](const FVector& P) { return P.X > DoorX - 60.f && P.Z > -1.f && P.Y < Stairs.CenterY - 40.f; });
	const float ThroughDoor = Find([&](const FVector& P) { return P.X > DoorX - 80.f && P.Z > -1.f && P.Y < DoorY - 45.f; });
	const float AtEnd = ToHook.Last() + 0.45f;

	float Clock = FinaleTurns;
	const auto Leg = [&](float Q0, float Q1, bool bStarts, bool bStops)
	{
		FLeg& One = Legs.AddDefaulted_GetRef();
		One.From = Clock;
		One.Q0 = Q0;
		One.Q1 = Q1;
		One.bStarts = bStarts;
		One.bStops = bStops;
		One.To = Clock + (Q1 - Q0) / FinaleCadence + (bStarts ? 0.35f : 0.f) + (bStops ? 0.35f : 0.f);
		Clock = One.To;
		return One.From;
	};
	Leg(-0.35f, OutOfRoom, true, false);
	const float CutHall = Leg(IntoHall, MidFlight, false, false);
	const float CutGlass = Leg(MidFlight, OffLanding, false, false);
	const float CutFlight = Leg(Flight2, OnGallery, false, false);
	const float CutCorridor = Leg(InCorridor, AtDoor, false, false);
	DoorTime = Clock - 3.f;
	const float CutBedroom = Leg(ThroughDoor, AtEnd, false, true);

	Reach = Clock + 0.6f;
	Take = Reach + 1.5f;
	Carried = Take + 1.8f;
	BedLeg.From = Carried + 0.5f;
	BedLeg.Q0 = -0.35f;
	BedLeg.Q1 = ToBed.Last() + 0.45f;
	BedLeg.bStarts = BedLeg.bStops = true;
	BedLeg.To = BedLeg.From + (BedLeg.Q1 - BedLeg.Q0) / (FinaleCadence * 0.92f) + 0.7f;
	Lower = BedLeg.To + 0.1f;
	Rest = Lower + 1.5f;
	LetGo = Rest + 0.25f;
	LookUp = LetGo + 2.4f;
	Over = LookUp + 4.1f;

	// The lantern stands as it does when the game begins (ADetectiveCharacter::PutLanternDown).
	float Foot = 36.f;
	if (const UStaticMesh* Shape = Detective->GetLanternMesh()->GetStaticMesh())
	{
		Foot = -Shape->GetBoundingBox().Min.Z;
	}
	BedGrip = BedSpot + FVector(0.f, 0.f, Foot);

	// The cameras, each standing still. Behind him or beside him, never in front.
	Shots = {
		// The report, the strike and his head going down: the whole room, him from behind, and the set
		// (the user's own choice of angle, 2026-12-25).
		{ -MAX_FLT, FVector(Seat.X + 330.f, Hearth - 150.f, F + 205.f), FVector(Seat.X - 60.f, Hearth + 20.f, F + 112.f), 62.f },
		// He gets up and goes, seen whole, from well behind his left shoulder.
		{ FinaleRises - 0.5f, FVector(Seat.X + 175.f, Hearth + 300.f, F + 150.f), FVector(Seat.X - 40.f, Hearth - 40.f, F + 98.f), 60.f },
		// From under the gallery by the front door: the hall, the stair, the glass over it.
		{ CutHall, FVector(Stairs.EastFace - 60.f, Stairs.CenterY + 40.f, F + 120.f), FVector(LandingEdge, Stairs.CenterY + 60.f, F + 215.f), 62.f },
		// From the foot of the stairs: him against the stained glass.
		{ CutGlass, FVector(Foot1.X + 40.f, Stairs.CenterY - 60.f, F + 70.f), FVector(LandingEdge - 150.f, Stairs.CenterY + 55.f, F + 330.f), 58.f },
		// From the landing: up the last flight after him.
		{ CutFlight, FVector(Foot2.X - 110.f, ReturnY - 42.f, Hall::LandingZ + 105.f), FVector(Foot2.X + Run, ReturnY - 5.f, 95.f), 62.f },
		// From the archway: down the length of the corridor.
		{ CutCorridor, FVector(-1130.f, Stairs.CenterY + 28.f, 128.f), FVector(DoorX - 100.f, Stairs.CenterY - 12.f, 108.f), 46.f },
		// From inside the bedroom's door, over his right shoulder: the lantern stands clear of his head.
		{ CutBedroom, FVector(DoorX - 55.f, DoorY - 28.f, 146.f), FVector(HookRest.X - 38.f, HookRest.Y - 60.f, 122.f), 66.f },
		// From beside the bed, past him, up the rope.
		{ LetGo + 1.5f, FVector(AtBed.X + 55.f, AtBed.Y - 140.f, 122.f), FVector(HookRest.X - 8.f, HookRest.Y, 206.f), 62.f },
	};

	UE_LOG(LogTemp, Log, TEXT("Finale: hall %.1f, glass %.1f, flight %.1f, corridor %.1f, door %.1f, bedroom %.1f, reach %.1f, takes %.1f, walks %.1f, lowers %.1f, sets down %.1f, looks up %.1f, over %.1f"),
		CutHall, CutGlass, CutFlight, CutCorridor, DoorTime, CutBedroom, Reach, Take, BedLeg.From, Lower, Rest, LookUp, Over);
}

void AFinaleSceneActor::BuildRope()
{
	// The rope he will hang from is what the lantern hangs on: over the hook, and down to the bail.
	FRoomBuilder Build(this, GetRootComponent());
	UMaterialInterface* Hemp = Build.Flat(FLinearColor(0.05f, 0.036f, 0.022f), 0.95f);
	if (UStaticMeshComponent* Loop = Build.Prop(TEXT("bedroom_hook_rope"), HookRest, FRotator::ZeroRotator, 0.f, false))
	{
		if (Loop->GetMaterialIndex(TEXT("Rope")) != INDEX_NONE)
		{
			Loop->SetMaterialByName(TEXT("Rope"), Hemp);
		}
	}
	const float Drop = HookRest.Z - HangGrip.Z;
	Build.Cyl(HookRest - FVector(0.f, 0.f, Drop * 0.5f), FRotator::ZeroRotator, FVector(1.8f, 1.8f, Drop), Hemp, false);
	// The knot, and the small hook the bail lies in.
	Build.Sph(HangGrip + FVector(0.f, 0.f, 5.5f), 3.6f, Hemp);
	UMaterialInterface* Iron = Build.Flat(FLinearColor(0.03f, 0.028f, 0.026f), 0.6f, 0.8f);
	Build.Cyl(HangGrip + FVector(0.f, 0.f, 2.2f), FRotator::ZeroRotator, FVector(0.7f, 0.7f, 5.f), Iron, false);
	Build.Cyl(HangGrip + FVector(0.f, 0.f, -0.5f), FRotator(0.f, HangYaw + 90.f, 90.f), FVector(0.7f, 0.7f, 3.f), Iron, false);
}

// ---------------------------------------------------------------------------------------------
// The man.
// ---------------------------------------------------------------------------------------------

AFinaleManActor::FPose AFinaleSceneActor::StandAt(const FVector& At, float Yaw) const
{
	AFinaleManActor::FPose Pose;
	Pose.At = At;
	Pose.Yaw = Yaw;
	Pose.HipHeight = FinaleStandHips;
	const FVector Right = FRotationMatrix(FRotator(0.f, Yaw, 0.f)).GetUnitAxis(EAxis::Y);
	Pose.Left.At = At - Right * 10.f;
	Pose.Right.At = At + Right * 10.f;
	Pose.Left.Yaw = Yaw - 7.f;
	Pose.Right.Yaw = Yaw + 7.f;
	Pose.Lean = 2.f;
	Pose.SwingLeft = Pose.SwingRight = 1.f;
	return Pose;
}

AFinaleManActor::FPose AFinaleSceneActor::SitAt(float Time) const
{
	// Facing the set (west), his feet flat, his hands on his thighs. When the snow comes his head goes down.
	const FVector Forward(-1.f, 0.f, 0.f);
	const FVector Left(0.f, 1.f, 0.f);
	AFinaleManActor::FPose Pose;
	Pose.Yaw = 180.f;
	const float Down = Ease(FinaleHeadDrops, FinaleHeadDrops + 1.8f, Time) * (1.f - Ease(FinaleRises - 0.3f, FinaleRises + 0.7f, Time));
	// Up: the trunk goes forward over the feet, then the legs straighten.
	const float Over1 = Ease(FinaleRises, FinaleRises + 1.f, Time);
	const float Lift = Ease(FinaleRises + 0.65f, FinaleStands - 0.1f, Time);
	Pose.At = Seat + Forward * (7.f * Over1 + 39.f * Lift);
	Pose.HipHeight = FMath::Lerp(FinaleSitHips, FinaleStandHips, Lift);
	Pose.Lean = FMath::Lerp(-5.f, 2.f, Lift) + 13.f * Down + 36.f * Over1 * (1.f - Lift);
	Pose.HeadDown = 2.f + 34.f * Down;
	Pose.Left.At = Seat + Forward * 46.f + Left * 13.f;
	Pose.Right.At = Seat + Forward * 46.f - Left * 13.f;
	Pose.Left.Yaw = 180.f - 8.f;
	Pose.Right.Yaw = 180.f + 8.f;
	// His hands lie on his thighs, go to his knees as he leans, push there, and slide up his thighs to
	// his sides as his legs straighten under them.
	const FVector Hip = Pose.At + FVector(0.f, 0.f, Pose.HipHeight);
	const FVector Ankle = Seat + Forward * 46.f + FVector(0.f, 0.f, 9.f);
	const float Leg = FMath::Min(FVector::Dist(Hip, Ankle) * 0.5f, FinaleThigh);
	const FVector Line = (Ankle - Hip).GetSafeNormal();
	const FVector Out = (Forward - Line * FVector::DotProduct(Forward, Line)).GetSafeNormal();
	const FVector Knee = (Hip + Ankle) * 0.5f + Out * FMath::Sqrt(FMath::Max(FinaleThigh * FinaleThigh - Leg * Leg, 0.f));
	const FVector Thigh = (Knee - Hip).GetSafeNormal();
	const FVector Top = (FVector::UpVector - Thigh * Thigh.Z + Forward * 0.001f).GetSafeNormal();
	const float Down1 = FMath::Lerp(FMath::Lerp(0.66f, 0.84f, Over1), 0.35f, Ease(0.15f, 0.8f, Lift));
	Pose.GripLeft = Pose.GripRight = 1.f - Ease(0.3f, 1.f, Lift);
	Pose.GripLeftAt = Hip + Thigh * FinaleThigh * Down1 + Top * 9.f + Left * 15.f;
	Pose.GripRightAt = Pose.GripLeftAt - Left * 30.f;
	return Pose;
}

AFinaleManActor::FPose AFinaleSceneActor::WalkAt(const FWalk& Walk, float Q) const
{
	const float Distance = Walk.DistanceAt(Q);
	AFinaleManActor::FPose Pose;
	Pose.At = Walk.PointAt(Distance);
	Pose.Yaw = Walk.YawAt(Distance);
	// How much of a walk it is: nothing where he starts and where he stops.
	const float Going = Ease(-0.35f, 0.9f, Q) * (1.f - Ease(Walk.Last() - 0.9f, Walk.Last() + 0.45f, Q));

	// The floor under his weight: from one footfall's height to the next one's.
	const auto Height = [&Walk](int32 Fall) { return Walk.Heights[FMath::Clamp(Fall, 0, Walk.Last())]; };
	const int32 Under = FMath::FloorToInt(Q);
	Pose.At.Z = FMath::Lerp(Height(Under), Height(Under + 1), Ease(0.f, 1.f, Q - Under));
	const bool bStairs = Height(Under + 2) - Height(Under - 1) > 1.f;

	const float LeftLeg = FMath::Sin(UE_PI * Q);
	Pose.HipHeight = FMath::Lerp(FinaleStandHips, (bStairs ? FinaleWalkHips : FinaleFlatHips) + (bStairs ? 1.5f : FinaleFlatRise) * FMath::Cos(UE_TWO_PI * Q), Going);
	Pose.HipShift.X = -1.9f * FMath::Cos(UE_PI * Q) * Going;
	Pose.HipTurn = -4.f * LeftLeg * Going;
	Pose.ChestTurn = 5.f * LeftLeg * Going;
	Pose.Lean = FMath::Lerp(2.f, bStairs ? 9.f : 4.f, Going);
	Pose.HeadDown = FMath::Lerp(0.f, 9.f, Going);
	const float Arm = bStairs ? 10.f : 19.f;
	Pose.SwingLeft = 1.f - Arm * LeftLeg * Going;
	Pose.SwingRight = 1.f + Arm * LeftLeg * Going;
	Pose.BendLeft = 16.f - 7.f * LeftLeg * Going;
	Pose.BendRight = 16.f + 7.f * LeftLeg * Going;

	for (const bool bLeft : { false, true })
	{
		// The fall this foot is on, or has left for the one after next.
		int32 Fall = FMath::FloorToInt(Q + 0.55f);
		if (((Fall & 1) != 0) != bLeft)
		{
			--Fall;
		}
		AFinaleManActor::FFoot& Foot = bLeft ? Pose.Left : Pose.Right;
		const float Since = Q - Fall;
		const auto YawOf = [&Walk, bLeft](int32 One) { return Walk.YawAt(Walk.Falls[FMath::Clamp(One, 0, Walk.Last())]) + (bLeft ? -6.f : 6.f); };
		const bool bMoves = FMath::Clamp(Fall, 0, Walk.Last()) != FMath::Clamp(Fall + 2, 0, Walk.Last());
		const float HeelOff = bStairs ? 24.f : 34.f;
		if (Since <= 0.65f || !bMoves)
		{
			Foot.At = Walk.FallAt(Fall);
			Foot.Yaw = YawOf(Fall);
			const float ToesUp = Fall <= 0 || bStairs ? 0.f : 17.f;
			Foot.Heel = (HeelOff * Ease(0.2f, 0.65f, Since) * (bMoves ? 1.f : 0.f)) - ToesUp * (1.f - Ease(-0.55f, -0.38f, Since));
		}
		else
		{
			const float U = (Since - 0.65f) / 0.8f;
			const FVector A = Walk.FallAt(Fall);
			const FVector B = Walk.FallAt(Fall + 2);
			Foot.At = FMath::Lerp(A, B, Ease(0.f, 1.f, U) * 0.7f + U * 0.3f);
			const float Climb = B.Z - A.Z;
			Foot.At.Z = FMath::Lerp(A.Z, B.Z, Ease(0.f, Climb > 1.f ? 0.55f : 1.f, U)) + (Climb > 1.f ? 8.f : 4.f) * FMath::Sin(UE_PI * U);
			Foot.Yaw = AngleLerp(YawOf(Fall), YawOf(Fall + 2), U);
			Foot.Heel = HeelOff * (1.f - Ease(0.f, 0.5f, U)) - (bStairs ? 0.f : 17.f) * Ease(0.55f, 1.f, U);
		}
		if (Fall < 0)
		{
			// The first step is taken off a foot that stood flat.
			Foot.Heel *= Ease(-0.35f, 0.05f, Q);
		}
	}
	return Pose;
}

AFinaleManActor::FPose AFinaleSceneActor::StepAcross(const AFinaleManActor::FPose& From, const AFinaleManActor::FPose& To, float Alpha)
{
	const float A = Ease(0.f, 1.f, Alpha);
	AFinaleManActor::FPose Pose = To;
	Pose.At = FMath::Lerp(From.At, To.At, A);
	Pose.Yaw = AngleLerp(From.Yaw, To.Yaw, A);
	Pose.HipHeight = FMath::Lerp(From.HipHeight, To.HipHeight, A) - 0.5f * FMath::Sin(UE_PI * Alpha);
	Pose.HipShift = FMath::Lerp(From.HipShift, To.HipShift, A);
	Pose.Lean = FMath::Lerp(From.Lean, To.Lean, A);
	Pose.HeadDown = FMath::Lerp(From.HeadDown, To.HeadDown, A);
	Pose.HeadLeft = FMath::Lerp(From.HeadLeft, To.HeadLeft, A);
	Pose.SwingLeft = FMath::Lerp(From.SwingLeft, To.SwingLeft, A);
	Pose.SwingRight = FMath::Lerp(From.SwingRight, To.SwingRight, A);
	Pose.BendLeft = FMath::Lerp(From.BendLeft, To.BendLeft, A);
	Pose.BendRight = FMath::Lerp(From.BendRight, To.BendRight, A);
	const auto Step = [](const AFinaleManActor::FFoot& F, const AFinaleManActor::FFoot& T, float U)
	{
		const float E = Ease(0.f, 1.f, U);
		AFinaleManActor::FFoot Foot;
		Foot.At = FMath::Lerp(F.At, T.At, E) + FVector(0.f, 0.f, 1.6f * FMath::Sin(UE_PI * FMath::Clamp(U, 0.f, 1.f)));
		Foot.Yaw = AngleLerp(F.Yaw, T.Yaw, E);
		Foot.Heel = FMath::Lerp(F.Heel, T.Heel, E) + 5.f * FMath::Sin(UE_PI * FMath::Clamp(U, 0.f, 1.f));
		return Foot;
	};
	Pose.Left = Step(From.Left, To.Left, Alpha * 2.f);
	Pose.Right = Step(From.Right, To.Right, Alpha * 2.f - 1.f);
	return Pose;
}

FVector AFinaleSceneActor::CarriedAt(const AFinaleManActor::FPose& Pose)
{
	const FTransform Him(FRotator(0.f, Pose.Yaw - 90.f, 0.f), Pose.At);
	return Him.TransformPosition(FVector(27.f, 6.f + Pose.SwingLeft * 0.25f, Pose.HipHeight - 14.f));
}

AFinaleManActor::FPose AFinaleSceneActor::PoseAt(float Time) const
{
	if (Time < FinaleStands)
	{
		return SitAt(Time);
	}
	if (Time < FinaleTurns)
	{
		return StepAcross(SitAt(FinaleStands), WalkAt(ToHook, Legs[0].Q0), (Time - FinaleStands) / (FinaleTurns - FinaleStands));
	}
	for (const FLeg& Leg : Legs)
	{
		if (Time < Leg.To)
		{
			return WalkAt(ToHook, Leg.QAt(Time));
		}
	}

	// At the hook, with his face to it.
	const FVector Hook2D(HookRest.X, HookRest.Y, 0.f);
	const FVector AtHook = ToHook.Points.Last();
	const AFinaleManActor::FPose Here = StandAt(AtHook, (Hook2D - AtHook).Rotation().Yaw);
	AFinaleManActor::FPose Pose;
	if (Time < BedLeg.From - 0.9f)
	{
		Pose = StepAcross(WalkAt(ToHook, Legs.Last().Q1), Here, FMath::Clamp((Time - Legs.Last().To) / 0.9f, 0.f, 1.f));
	}
	else if (Time < BedLeg.From)
	{
		Pose = StepAcross(Here, WalkAt(ToBed, BedLeg.Q0), (Time - BedLeg.From + 0.9f) / 0.9f);
	}
	else if (Time < BedLeg.To)
	{
		Pose = WalkAt(ToBed, BedLeg.QAt(Time));
	}
	else
	{
		// At the bed, and at the last turned round to the rope.
		const FVector AtBed = ToBed.Points.Last();
		const AFinaleManActor::FPose Bed = StandAt(AtBed, (FVector(BedSpot.X, BedSpot.Y, 0.f) - AtBed).Rotation().Yaw + 8.f);
		const AFinaleManActor::FPose Rope = StandAt(AtBed + FVector(10.f, 4.f, 0.f), (Hook2D - AtBed).Rotation().Yaw);
		Pose = StepAcross(WalkAt(ToBed, BedLeg.Q1), Bed, FMath::Clamp((Time - BedLeg.To) / 0.8f, 0.f, 1.f));
		if (Time > LetGo + 1.2f)
		{
			Pose = StepAcross(Bed, Rope, FMath::Clamp((Time - LetGo - 1.2f) / 1.6f, 0.f, 1.f));
		}
	}

	// The left hand: up to the bail, down with the lantern to his side, out over the bed, and empty.
	Pose.HeadDown -= 20.f * Ease(Reach - 0.6f, Reach + 0.5f, Time) * (1.f - Ease(Take + 0.5f, Carried, Time));
	FVector Side = CarriedAt(Pose);
	// Coming up to the bed he lifts it, so that its foot goes in over the edge and not through it.
	const float Ready = Ease(BedLeg.To - 1.2f, BedLeg.To - 0.2f, Time);
	Side.Z = FMath::Lerp(Side.Z, BedGrip.Z + 7.f, Ready);
	Side += FRotator(0.f, Pose.Yaw, 0.f).Vector() * (16.f * Ready);
	const float Up = Ease(Reach, Take, Time);
	const float Bring = Ease(Take + 0.45f, Carried, Time);
	const float Out = Ease(Lower, Rest - 0.45f, Time);
	const float Set = Ease(Rest - 0.6f, Rest, Time);
	const float Back = Ease(LetGo, LetGo + 1.1f, Time);
	Pose.Lean += 5.f * Up * (1.f - Bring) + 17.f * Out * (1.f - Back);
	Pose.HipShift.Y -= 2.f * Out * (1.f - Back);
	Pose.HeadDown += 16.f * Out * (1.f - Back) + 10.f * Ease(BedLeg.To - 1.2f, BedLeg.To, Time) * (1.f - Back);
	Pose.GripLeftAt = FMath::Lerp(HangGrip + FVector(0.f, 0.f, 4.f * Ease(Take + 0.1f, Take + 0.45f, Time)), Side, Bring);
	Pose.GripLeftAt = FMath::Lerp(Pose.GripLeftAt, BedGrip + FVector(0.f, 0.f, 7.f * (1.f - Set)), Out);
	Pose.GripLeft = Up * (1.f - Back);
	Pose.Carry = Bring;
	// The little finger away from him over his head and behind him at his side: the one hand, not turned.
	Pose.Knuckles = FMath::Lerp(FMath::Lerp(40.f, 165.f, Bring), 175.f, Out);
	Pose.Fist = Ease(Reach + 0.5f, Take, Time) * (1.f - Ease(LetGo - 0.1f, LetGo + 0.4f, Time));
	// And he looks up.
	Pose.HeadDown -= 40.f * Ease(LookUp + 0.9f, LookUp + 3.2f, Time);
	Pose.Lean -= 6.f * Ease(LookUp + 0.9f, LookUp + 3.2f, Time);
	return Pose;
}

// ---------------------------------------------------------------------------------------------
// The clock.
// ---------------------------------------------------------------------------------------------

void AFinaleSceneActor::Show(float Time)
{
	AFinaleManActor::FPose Pose = PoseAt(Time);
	// He breathes, moving or not.
	Pose.Lean += FMath::Sin(GetWorld()->GetTimeSeconds() * 1.6f) * 0.5f;
	Man->SetPose(Pose);

	int32 Now = 0;
	while (Now + 1 < Shots.Num() && Time >= Shots[Now + 1].From)
	{
		++Now;
	}
	const FShot& Shot = Shots[Now];
	if (Now != ShotNow)
	{
		ShotNow = Now;
		UE_LOG(LogTemp, Verbose, TEXT("Finale camera %.2f %.0f %.0f %.0f"), Time, Shot.Eye.X, Shot.Eye.Y, Shot.Eye.Z);
		const APlayerController* PC = GetWorld()->GetFirstPlayerController();
		if (PC && PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->SetGameCameraCutThisFrame();
		}
	}
	// Held, not bolted down: a slow drift of a centimetre and a third of a degree.
	const float Clock = GetWorld()->GetTimeSeconds();
	const auto Drift = [Clock](float Rate, float Seed) { return FMath::PerlinNoise1D(Clock * Rate + Seed); };
	const FVector Sway(Drift(0.31f, 3.7f) * 1.2f, Drift(0.27f, 17.3f) * 1.2f, Drift(0.36f, 29.1f) * 1.f);
	FRotator Look = (Shot.At - Shot.Eye).Rotation();
	Look.Pitch += Drift(0.42f, 41.9f) * 0.35f;
	Look.Yaw += Drift(0.34f, 53.3f) * 0.45f;
	if (bFreeCamera)
	{
		Detective->PoseForScene(FreeEye, Detective->GetControlRotation(), FreeFov);
	}
	else
	{
		Detective->PoseForScene(Shot.Eye + Sway, Look, Shot.Fov);
	}
	if (bClose)
	{
		// On his left hand, from his left and a little ahead.
		const FVector Off = FRotator(0.f, Pose.Yaw - CloseYaw, 0.f).RotateVector(FVector(CloseFar, 0.f, 12.f));
		Detective->PoseForScene(Man->GetHeldAt() + Off, (-Off).Rotation(), 50.f);
	}

	FVector At = HangGrip;
	float Yaw = HangYaw;
	FRotator Tilt = FRotator::ZeroRotator;
	if (Time > Take)
	{
		// In his fist, whatever the fist does, and turned with the wire that lies in it.
		At = Time < Rest ? Man->GetHeldAt() : BedGrip;
		Yaw = Man->GetHeldYaw() + 180.f;
		Yaw = AngleLerp(Yaw, Bedroom->GetActorRotation().Yaw + ADetectiveCharacter::LanternBedYaw, Ease(Lower, Rest, Time));
		// It swings from the fist, and is still by the time it stands.
		const float Loose = Ease(Take + 0.3f, Take + 0.8f, Time) * (1.f - Ease(Lower, Rest - 0.3f, Time));
		Tilt.Pitch = FMath::Sin((Time - Take) * 5.6f) * 5.f * Loose;
		Tilt.Roll = FMath::Sin((Time - Take) * 4.7f + 1.f) * 3.f * Loose;
	}
	Detective->GetLanternMesh()->SetWorldLocationAndRotation(At, FRotator(Tilt.Pitch, Yaw, Tilt.Roll));
}

void AFinaleSceneActor::Fade(float Black) const
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (PC && PC->PlayerCameraManager)
	{
		PC->PlayerCameraManager->SetManualCameraFade(FMath::Clamp(Black, 0.f, 1.f), FLinearColor::Black, false);
	}
}

void AFinaleSceneActor::Cues(float From, float To)
{
	const auto Passed = [From, To](float At) { return From < At && To >= At; };
	if (Passed(KINDA_SMALL_NUMBER))
	{
		Storm->StrikeNow();
		AHouseSoundActor::PlayHeld(this, TEXT("thunder_near"), 1.f);
	}
	if (Passed(DoorTime))
	{
		Door->SwingOpen();
	}
	if (Passed(Take) || Passed(Rest))
	{
		UE_LOG(LogTemp, Log, TEXT("Finale: his fist is %.1f cm from the lantern's place"), FVector::Dist(Man->GetHeldAt(), To >= Rest ? BedGrip : HangGrip));
	}
	if (Passed(Take))
	{
		AHouseSoundActor::Play(this, TEXT("lantern_lift"), HangGrip, 0.8f);
	}
	if (Passed(Rest))
	{
		AHouseSoundActor::Play(this, TEXT("lantern_lift"), BedSpot, 0.5f);
	}

	// A footstep as each foot comes down, from where it does.
	const auto Steps = [this, From, To](const FWalk& Walk, const FLeg& Leg)
	{
		if (To <= Leg.From || From >= Leg.To)
		{
			return;
		}
		const int32 Before = FMath::FloorToInt(Leg.QAt(From) + 0.55f);
		const int32 After = FMath::FloorToInt(Leg.QAt(To) + 0.55f);
		if (After > Before && After > 0 && After <= Walk.Last() + 1)
		{
			const FVector At = Walk.FallAt(After);
			const bool bHall = At.Z < -200.f && At.Y < 950.f;
			AHouseSoundActor::Play(this, bHall && At.Z < -330.f ? TEXT("step_stone") : TEXT("step_wood"), At, 0.7f, 2200.f);
		}
	};
	for (const FLeg& Leg : Legs)
	{
		Steps(ToHook, Leg);
	}
	Steps(ToBed, BedLeg);
}

void AFinaleSceneActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bReady)
	{
		Fade(1.f);
		if (!FindHouse())
		{
			return;
		}
		bReady = true;
		Plan();
		Man = GetWorld()->SpawnActor<AFinaleManActor>();
		// The bail hangs the way his hand will take it.
		Man->SetPose(PoseAt(Take));
		HangYaw = Man->GetHeldYaw() + 180.f;
		BuildRope();
		Detective->BeginScene();
		Detective->SetSceneLanternLit(true, FinaleLanternCandelas);
		Storm->PutOffStrikes(1000.f);
		if (!bFromTime && !bDirector && FilmEvery <= 0.f)
		{
			PrepareFilm();
		}
		if (FParse::Param(FCommandLine::Get(), TEXT("FinaleCheck")))
		{
			CheckWay();
		}
		if (bFromTime)
		{
			Stage = EStage::Scene;
			SceneTime = FromTime;
			TV->ShowSnow();
			if (SceneTime > DoorTime)
			{
				Door->SwingOpen();
			}
		}
		Show(SceneTime);
		if (bDirector)
		{
			StartDirector();
		}
		return;
	}

	if (bDirector)
	{
		TickDirector(DeltaTime);
	}
	// A long frame (a texture coming in, a shader) must not throw him across the room.
	const float Step = bDirectorPaused ? 0.f : FMath::Min(DeltaTime, 0.1f);
	StageTime += Step;
	switch (Stage)
	{
	case EStage::Loading:
		Show(0.f);
		Fade(1.f - (StageTime - FinaleLoadBlack) / FinaleFadeIn);
		if (StageTime >= FinaleLoadBlack && TV->GetState() == EFinaleTVState::Off)
		{
			TV->PlayReport();
		}
		if (StageTime >= FinaleLoadBlack + FinaleFadeIn)
		{
			Stage = EStage::Report;
			StageTime = 0.f;
		}
		break;

	case EStage::Report:
		Show(0.f);
		if (FilmPlayer && (FilmShots != INDEX_NONE || FParse::Param(FCommandLine::Get(), TEXT("FinaleMovie"))))
		{
			TV->SkipReport();
		}
		if (FilmEvery > 0.f && StageTime >= NextFilm)
		{
			NextFilm = StageTime + (FilmEvery < 0.5f ? FilmEvery : 5.f);
			FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("FinaleFilm/r%06.2f.jpg"), StageTime), false, false);
		}
		if (TV->GetState() == EFinaleTVState::After)
		{
			UE_LOG(LogTemp, Log, TEXT("Finale: the report is over"));
			Stage = EStage::Scene;
			StageTime = 0.f;
			NextFilm = 0.f;
			if (FilmPlayer)
			{
				StartFilm();
			}
		}
		break;

	case EStage::Film:
		TickFilm(DeltaTime);
		break;

	case EStage::Scene:
		if (FilmEvery > 0.f && bFromTime && SceneTime <= FromTime && StageTime < 8.f)
		{
			// The film's first frame waits for its textures.
			Show(SceneTime);
			break;
		}
		if (SceneTime <= FromTime)
		{
			UE_LOG(LogTemp, Verbose, TEXT("Finale starts %.3f"), GetWorld()->GetTimeSeconds() - SceneTime);
		}
		if (!bHold)
		{
			Cues(SceneTime, SceneTime + Step);
			SceneTime += Step;
		}
		Show(SceneTime);
		Fade(bFromTime && FilmEvery <= 0.f ? FMath::Min(1.f - StageTime / 1.f, 1.f) : 0.f);
		if (FilmEvery > 0.f && SceneTime >= NextFilm)
		{
			NextFilm = SceneTime + FilmEvery;
			FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("FinaleFilm/t%06.2f.jpg"), SceneTime), false, false);
		}
		if (bDirector && SceneTime >= Over)
		{
			// Held on the last of it: she may go back.
			Cut();
			SceneTime = Over - 0.05f;
			bDirectorPaused = true;
		}
		if (!bHold && SceneTime >= Over)
		{
			// The lantern goes out with the light: it is gone out when the game begins.
			Detective->SetSceneLanternLit(false, 0.f);
			Fade(1.f);
			Stage = EStage::Done;
			StageTime = 0.f;
			UE_LOG(LogTemp, Log, TEXT("Finale: black"));
		}
		break;

	case EStage::Done:
		Fade(1.f);
		if (StageTime > 3.f)
		{
			Finish();
		}
		break;
	}
	if (bFilming)
	{
		KeepSample();
	}
}

// ---------------------------------------------------------------------------------------------
// -FinaleDirector.
// ---------------------------------------------------------------------------------------------

namespace
{
	FString FinaleTakesFile()
	{
		return FPaths::ProjectSavedDir() / TEXT("FinaleTakes.txt");
	}
}

void AFinaleSceneActor::StartDirector()
{
	// The takes of an earlier run are kept beside the new ones.
	if (IFileManager::Get().FileExists(*FinaleTakesFile()))
	{
		IFileManager::Get().Move(*(FPaths::ProjectSavedDir() / FString::Printf(TEXT("FinaleTakes_%s.txt"), *FDateTime::Now().ToString())), *FinaleTakesFile());
	}
	Detective->bSceneLook = true;
	UE_LOG(LogTemp, Log, TEXT("Finale director: on"));
	if (!GEngine || !GEngine->GameViewport)
	{
		return;
	}
	const auto Line = [](float Size, TFunction<FString()> Text, TFunction<FLinearColor()> Colour)
	{
		return SNew(STextBlock)
			.Font(MenuStyle::Cinzel(Size))
			.Text_Lambda([Text]() { return FText::FromString(Text()); })
			.ColorAndOpacity_Lambda([Colour]() { return FSlateColor(Colour()); });
	};
	const auto Pale = []() { return FLinearColor(0.85f, 0.83f, 0.78f); };
	DirectorWidget = SNew(SOverlay)
		.Visibility(EVisibility::HitTestInvisible)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.f, 0.f, 0.f, 14.f)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.65f))
			.Padding(FMargin(16.f, 8.f))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					Line(20.f, [this]()
					{
						const float At = Stage == EStage::Scene ? SceneTime : StageTime;
						const TCHAR* Part = Stage == EStage::Scene ? TEXT("SCENE") : TEXT("REPORT");
						return FString::Printf(TEXT("%s      %s %.0f s      takes: %d      camera: %s%s"),
							bFilming ? TEXT("FILMING - SPACE TO CUT") : TEXT("SPACE TO FILM"), Part, At, Takes.Num(),
							bFreeCamera ? TEXT("yours") : TEXT("Claude's"), bDirectorPaused ? TEXT("      PAUSED") : TEXT(""));
					}, [this]() { return bFilming ? FLinearColor(1.f, 0.08f, 0.05f) : FLinearColor(0.85f, 0.83f, 0.78f); })
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f, 0.f, 0.f)
				[
					Line(12.f, []() { return FString(TEXT("[WASD] Move   [Q] [E] Down, up   [Shift] Faster   [Wheel] Zoom   [C] My camera / Claude's")); }, Pale)
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 2.f, 0.f, 0.f)
				[
					Line(12.f, []() { return FString(TEXT("[P] Pause   [Left] [Right] 3 s back, forward   [N] Skip the report   [Backspace] Delete last take   [Esc] Quit")); }, Pale)
				]
			]
		];
	GEngine->GameViewport->AddViewportWidgetContent(DirectorWidget.ToSharedRef(), 40);
}

void AFinaleSceneActor::EndPlay(const EEndPlayReason::Type Reason)
{
	Cut();
	if (DirectorWidget.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(DirectorWidget.ToSharedRef());
	}
	DirectorWidget.Reset();
	if (GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->bDisableWorldRendering = false;
		if (FilmWidget.IsValid())
		{
			GEngine->GameViewport->RemoveViewportWidgetContent(FilmWidget.ToSharedRef());
		}
	}
	FilmWidget.Reset();
	if (FilmPlayer)
	{
		FilmPlayer->Close();
	}
	Super::EndPlay(Reason);
}

void AFinaleSceneActor::TickDirector(float DeltaTime)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || (Stage != EStage::Report && Stage != EStage::Scene))
	{
		return;
	}
	const auto Pressed = [PC](const FKey& Key) { return PC->WasInputKeyJustPressed(Key); };
	const auto Held = [PC](const FKey& Key) { return PC->IsInputKeyDown(Key) ? 1.f : 0.f; };

	const FRotator Look = PC->GetControlRotation();
	const FVector Way = Look.Vector() * (Held(EKeys::W) - Held(EKeys::S))
		+ FRotationMatrix(Look).GetUnitAxis(EAxis::Y) * (Held(EKeys::D) - Held(EKeys::A))
		+ FVector::UpVector * (Held(EKeys::E) - Held(EKeys::Q));
	// Moving takes the camera over, from wherever it is.
	if (Pressed(EKeys::C) || (!bFreeCamera && !Way.IsNearlyZero()))
	{
		bFreeCamera = !bFreeCamera;
		FreeEye = PC->PlayerCameraManager->GetCameraLocation();
		FreeFov = PC->PlayerCameraManager->GetFOVAngle();
		FreeSpeed = FVector::ZeroVector;
		ShotNow = INDEX_NONE;
	}
	if (bFreeCamera)
	{
		FreeSpeed = FMath::VInterpTo(FreeSpeed, Way.GetClampedToMaxSize(1.f) * (Held(EKeys::LeftShift) > 0.f ? 520.f : 170.f), DeltaTime, 5.f);
		FreeEye += FreeSpeed * DeltaTime;
		const float Wheel = (Pressed(EKeys::MouseScrollDown) ? 1.f : 0.f) - (Pressed(EKeys::MouseScrollUp) ? 1.f : 0.f);
		FreeFov = FMath::Clamp(FreeFov + Wheel * 3.f, 20.f, 110.f);
	}

	if (Pressed(EKeys::P))
	{
		bDirectorPaused = !bDirectorPaused;
		TV->HoldRecording(bDirectorPaused);
	}
	if (Pressed(EKeys::N) && Stage == EStage::Report)
	{
		bDirectorPaused = false;
		TV->SkipReport();
	}
	const float Hop = (Pressed(EKeys::Right) ? 3.f : 0.f) - (Pressed(EKeys::Left) ? 3.f : 0.f);
	if (Hop != 0.f && Stage == EStage::Scene)
	{
		Cut();
		SceneTime = FMath::Clamp(SceneTime + Hop, 0.f, Over - 0.05f);
		if (SceneTime > DoorTime)
		{
			Door->SwingOpen();
		}
	}
	if (Pressed(EKeys::BackSpace))
	{
		if (bFilming)
		{
			bFilming = false;
		}
		if (Takes.Num() > 0)
		{
			Takes.Pop();
		}
		UE_LOG(LogTemp, Log, TEXT("Finale director: last take thrown away, %d left"), Takes.Num());
		Cut();
	}
	if (Pressed(EKeys::SpaceBar))
	{
		if (bFilming)
		{
			Cut();
		}
		else
		{
			bFilming = true;
			bDirectorPaused = false;
			TV->HoldRecording(false);
			Takes.AddDefaulted();
			UE_LOG(LogTemp, Log, TEXT("Finale director: filming take %d"), Takes.Num());
		}
	}
}

void AFinaleSceneActor::KeepSample()
{
	if (bDirectorPaused || Takes.Num() == 0)
	{
		return;
	}
	const UCameraComponent* Camera = Detective->FindComponentByClass<UCameraComponent>();
	const FVector Eye = Camera->GetComponentLocation();
	const FRotator Look = Detective->GetControlRotation();
	const bool bScene = Stage == EStage::Scene;
	Takes.Last().Add(FString::Printf(TEXT("%s %.3f %.2f %.2f %.2f %.3f %.3f %.2f %d"), bScene ? TEXT("S") : TEXT("R"), bScene ? SceneTime : StageTime,
		Eye.X, Eye.Y, Eye.Z, FRotator::NormalizeAxis(Look.Pitch), FRotator::NormalizeAxis(Look.Yaw), Camera->FieldOfView, bFreeCamera ? -1 : ShotNow));
}

void AFinaleSceneActor::Cut()
{
	if (!bDirector)
	{
		return;
	}
	if (bFilming)
	{
		bFilming = false;
		UE_LOG(LogTemp, Log, TEXT("Finale director: cut, take %d, %d frames"), Takes.Num(), Takes.Last().Num());
	}
	// Written at every cut, so that nothing filmed is lost however the game ends.
	TArray<FString> Lines;
	for (int32 i = 0; i < Takes.Num(); ++i)
	{
		Lines.Add(FString::Printf(TEXT("take %d"), i + 1));
		Lines.Append(Takes[i]);
	}
	FFileHelper::SaveStringArrayToFile(Lines, *FinaleTakesFile());
}

// ---------------------------------------------------------------------------------------------
// The film.
// ---------------------------------------------------------------------------------------------
void AFinaleSceneActor::PrepareFilm()
{
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / FinaleFilmPath);
	if (!IFileManager::Get().FileExists(*Path))
	{
		UE_LOG(LogTemp, Warning, TEXT("Finale: no film at %s (Tools/make_finale_whole.py -- game); the game plays the walk itself"), *Path);
		return;
	}
	FilmPlayer = NewObject<UMediaPlayer>(this, TEXT("FilmPlayer"));
	FilmPlayer->PlayOnOpen = false;
	FilmPlayer->SetLooping(false);
	FilmPlayer->OnEndReached.AddDynamic(this, &AFinaleSceneActor::Finish);
	FilmPlayer->OnMediaOpenFailed.AddDynamic(this, &AFinaleSceneActor::HandleFilmFailed);
	FilmTexture = NewObject<UMediaTexture>(this, TEXT("FilmTexture"));
	FilmTexture->NewStyleOutput = true;
	FilmTexture->AutoClear = true;
	FilmTexture->ClearColor = FLinearColor::Black;
	FilmTexture->SetMediaPlayer(FilmPlayer);
	FilmTexture->UpdateResource();
	FilmBrush.SetResourceObject(FilmTexture);
	FilmBrush.ImageSize = FVector2f(1280.f, 720.f);
	FilmBrush.DrawAs = ESlateBrushDrawType::Image;
	FilmSound = NewObject<UMediaSoundComponent>(this, TEXT("FilmSound"));
	FilmSound->bAllowSpatialization = false;
	FilmSound->SetMediaPlayer(FilmPlayer);
	FilmSound->RegisterComponent();
	FilmSound->Start();
	FilmSource = NewObject<UFileMediaSource>(this, TEXT("FilmSource"));
	FilmSource->SetFilePath(Path);
	FilmPlayer->OpenSource(FilmSource);
	FilmShots = FParse::Param(FCommandLine::Get(), TEXT("FinaleMovieShots")) ? 0 : INDEX_NONE;
}

void AFinaleSceneActor::HandleFilmFailed(FString Url)
{
	UE_LOG(LogTemp, Warning, TEXT("Finale: could not open %s"), *Url);
	FilmPlayer = nullptr;
	if (Stage == EStage::Film)
	{
		Finish();
	}
}

void AFinaleSceneActor::StartFilm()
{
	Stage = EStage::Film;
	SAssignNew(FilmWidget, SOpeningFilm)
		.Film(&FilmBrush)
		.FilmTime(TAttribute<float>::CreateWeakLambda(this, [this]() { return GetFilmTime(); }))
		.bLines(false)
		.bOverGame(true)
		.OnSkipped(FSimpleDelegate::CreateUObject(this, &AFinaleSceneActor::Finish));
	GEngine->GameViewport->AddViewportWidgetContent(FilmWidget.ToSharedRef(), 40);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(FilmWidget);
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(InputMode);
		PC->SetShowMouseCursor(false);
	}
	FilmPlayer->Play();
}

float AFinaleSceneActor::GetFilmTime() const
{
	// Before its first picture the texture is a couple of pixels of black.
	return FilmPlayer && FilmPlayer->IsPlaying() && FilmTexture->GetWidth() > 64 ? static_cast<float>(FilmPlayer->GetTime().GetTotalSeconds()) : -1.f;
}

void AFinaleSceneActor::TickFilm(float DeltaTime)
{
	if (!FilmPlayer)
	{
		return;
	}
	if (FilmPlayer->IsReady() && !FilmPlayer->IsPlaying() && FilmPlayer->GetTime() == FTimespan::Zero())
	{
		FilmPlayer->Play();
	}
	const float Now = GetFilmTime();
	FilmWaited = Now > 0.f ? 0.f : FilmWaited + DeltaTime;
	FilmSound->SetVolumeMultiplier(1.f - FilmWidget->GetDark());
	if (!bFilmShown)
	{
		Show(0.f);
		if (Now >= 0.f)
		{
			// The film has its own rain, and hides the house: nothing of it is heard or drawn from here on.
			bFilmShown = true;
			UE_LOG(LogTemp, Log, TEXT("Finale: the film is up, %.2f s after the report"), StageTime);
			for (TActorIterator<AHouseSoundActor> It(GetWorld()); It; ++It)
			{
				It->Destroy();
			}
			GEngine->GameViewport->bDisableWorldRendering = true;
		}
	}
	const float ShotsAt[] = { 0.1f, 1.5f, 10.f, 18.f, 42.f, 47.8f, 51.f };
	if (FilmShots >= 0 && FilmShots < UE_ARRAY_COUNT(ShotsAt) && Now >= ShotsAt[FilmShots])
	{
		++FilmShots;
		FScreenshotRequest::RequestScreenshot(/*bShowUI*/ true);
	}
	if (FilmWaited > FinaleFilmPatience)
	{
		UE_LOG(LogTemp, Warning, TEXT("Finale: the film has stopped; on to the menu"));
		Finish();
	}
}

void AFinaleSceneActor::Finish()
{
	if (!IsActorTickEnabled())
	{
		return;
	}
	SetActorTickEnabled(false);
	UE_LOG(LogTemp, Log, TEXT("Finale: over, to the main menu"));
	if (FilmEvery > 0.f || FilmShots != INDEX_NONE)
	{
		FPlatformMisc::RequestExit(/*Force*/ false);
		return;
	}
	UInvestigationSettings::Get().MarkFinaleSeen();
	UGameplayStatics::OpenLevel(this, FName(TEXT("MainMenu")));
}

void AFinaleSceneActor::CheckWay() const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(FinaleWay), false, Detective);
	const FCollisionShape Body = FCollisionShape::MakeCapsule(26.f, 74.f);
	for (const FWalk* Walk : { &ToHook, &ToBed })
	{
		FString Last;
		for (int32 i = 0; i < Walk->Points.Num(); ++i)
		{
			// Lifted off the floor and the stairs' ramps.
			const FVector At = Walk->Points[i] + FVector(0.f, 0.f, 74.f + 24.f);
			TArray<FOverlapResult> Hits;
			GetWorld()->OverlapMultiByChannel(Hits, At, FQuat::Identity, ECC_Pawn, Body, Params);
			for (const FOverlapResult& Hit : Hits)
			{
				if (!Hit.bBlockingHit || !Hit.GetComponent())
				{
					continue;
				}
				const FString Name = FString::Printf(TEXT("%s.%s %s"), *GetNameSafe(Hit.GetActor()), *Hit.GetComponent()->GetName(), *Hit.GetComponent()->Bounds.GetBox().ToString());
				if (Name != Last)
				{
					Last = Name;
					UE_LOG(LogTemp, Log, TEXT("Finale way: at %s in %s"), *Walk->Points[i].ToCompactString(), *Name);
				}
			}
		}
	}
	UE_LOG(LogTemp, Log, TEXT("Finale way: checked"));
}
