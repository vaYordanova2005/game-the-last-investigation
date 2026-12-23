#include "RoomGameModeBase.h"
#include "HouseSoundActor.h"
#include "ClueActor.h"
#include "ExaminableInterface.h"
#include "DetectiveCharacter.h"
#include "EngineUtils.h"
#include "Components/LightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "DetectiveCharacter.h"
#include "RoomHUD.h"
#include "InvestigationRoomActor.h"
#include "GameFramework/PlayerController.h"
#include "DynamicRHI.h"
#include "RHIStats.h"
#include "Engine/Engine.h"
#include "UnrealClient.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "GameFramework/Pawn.h"

ARoomGameModeBase::ARoomGameModeBase()
{
	DefaultPawnClass = ADetectiveCharacter::StaticClass();
	HUDClass = ARoomHUD::StaticClass();
}

void ARoomGameModeBase::EnsureRoomSpawned()
{
	if (!RoomActor)
	{
		RoomActor = GetWorld()->SpawnActor<AInvestigationRoomActor>(AInvestigationRoomActor::StaticClass(), FTransform::Identity);
	}
}

void ARoomGameModeBase::BeginPlay()
{
	Super::BeginPlay();
	EnsureRoomSpawned();
	// A small graphics card (three gigabytes of its own or less) gets what costs most and shows least
	// taken down: coarser fog cells, the cheaper antialiasing, and three quarters of the resolution scaled
	// back up. On the user's MX250 that and the windows' portals (AStormWindowActor::ChoosePortals) take the
	// kitchen from 8 frames a second to 21. -FullQuality leaves everything up.
	FTextureMemoryStats Card;
	RHIGetTextureMemoryStats(Card);
	if (Card.DedicatedVideoMemory > 0 && Card.DedicatedVideoMemory <= 3ll * 1024 * 1024 * 1024 && !FParse::Param(FCommandLine::Get(), TEXT("FullQuality")))
	{
		for (const TCHAR* Command : { TEXT("sg.AntiAliasingQuality 1"), TEXT("r.ScreenPercentage 75"), TEXT("r.VolumetricFog.GridPixelSize 10"), TEXT("r.VolumetricFog.GridSizeZ 96") })
		{
			GEngine->Exec(GetWorld(), Command);
		}
		UE_LOG(LogTemp, Log, TEXT("Small graphics card (%lld MB): lighter settings"), Card.DedicatedVideoMemory / (1024 * 1024));
	}
	GetWorld()->SpawnActor<AHouseSoundActor>();
	// Every room has built its clues by now; the small ones become things he can pick up and look at.
	GetWorldTimerManager().SetTimerForNextTick([World = GetWorld()]() { AClueActor::MakeSmallCluesExaminable(World); });
	ScheduleHeadlessScreenshot();
}

void ARoomGameModeBase::ScheduleHeadlessScreenshot()
{
	// The project has no Editor GUI in its workflow, which leaves no way to *look* at the room
	// while working on it — and the room is almost entirely a lighting and dressing problem, so
	// not looking at it is not an option. This runs the game for real, waits for the shader
	// compiler and Lumen to settle (the first frames are the default material and a black
	// screen), takes a full-resolution shot and quits:
	//
	//     UnrealEditor-Cmd.exe <uproject> Room01 -game -windowed -resx=1600 -resy=900 -RoomShot=25
	//
	// Does nothing at all without the switch, so it cannot affect a normal run.
	float ShotDelay = 0.f;
	if (!FParse::Value(FCommandLine::Get(), TEXT("-RoomShot="), ShotDelay) || ShotDelay <= 0.f)
	{
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("Room01: headless screenshot in %.1fs"), ShotDelay);

	FTimerHandle ShotTimer;
	// How fast it runs over the last six seconds before the shot, for comparing graphics settings.
	const TSharedRef<TPair<uint64, double>> From = MakeShared<TPair<uint64, double>>(0, 0.0);
	FTimerHandle FromTimer;
	FTimerHandle ToTimer;
	// -RoomShotGPU: where the graphics card's time goes in one frame, pass by pass, into the log.
	if (FParse::Param(FCommandLine::Get(), TEXT("RoomShotGPU")))
	{
		FTimerHandle ProfileTimer;
		GetWorldTimerManager().SetTimer(ProfileTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			GEngine->Exec(GetWorld(), TEXT("r.ProfileGPU.ShowUI 0"));
			GEngine->Exec(GetWorld(), TEXT("ProfileGPU"));
		}), FMath::Max(ShotDelay - 8.f, 0.1f), false);
	}
	GetWorldTimerManager().SetTimer(FromTimer, FTimerDelegate::CreateWeakLambda(this, [From]()
	{
		*From = TPair<uint64, double>(GFrameCounter, FPlatformTime::Seconds());
	}), FMath::Max(ShotDelay - 6.5f, 0.1f), false);
	GetWorldTimerManager().SetTimer(ToTimer, FTimerDelegate::CreateWeakLambda(this, [From]()
	{
		const double Took = FPlatformTime::Seconds() - From->Value;
		UE_LOG(LogTemp, Log, TEXT("RoomShot: %.1f frames a second"), (GFrameCounter - From->Key) / FMath::Max(Took, 0.001));
	}), FMath::Max(ShotDelay - 0.5f, 0.2f), false);

	GetWorldTimerManager().SetTimer(ShotTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		// Put the camera back where the detective woke up. The window has been taking mouse input
		// for the whole delay, so without this the shot is of whatever the desk mouse last did.
		APlayerController* WakePC = GetWorld()->GetFirstPlayerController();
		float WakeAt = 0.f;
		ADetectiveCharacter* Waking = WakePC ? Cast<ADetectiveCharacter>(WakePC->GetPawn()) : nullptr;
		if (Waking && FParse::Value(FCommandLine::Get(), TEXT("-RoomShotWake="), WakeAt))
		{
			// -RoomShotWake=<seconds>: a still of the opening, held that far into the waking.
			Waking->SetActorLocationAndRotation(AInvestigationRoomActor::GetFirstWakeLocation(), FRotator::ZeroRotator);
			// -RoomShotYaw turns it, as it turns every other shot.
			float WakeShotYaw = 0.f;
			FParse::Value(FCommandLine::Get(), TEXT("-RoomShotYaw="), WakeShotYaw);
			WakePC->SetControlRotation(AInvestigationRoomActor::GetFirstWakeRotation() + FRotator(0.f, WakeShotYaw, 0.f));
			Waking->BeginWakeUp(WakeAt, /*bHold*/ true);
		}
		else if (APlayerController* PC = WakePC)
		{
			// -RoomShotX/-RoomShotY/-RoomShotZ stand the camera somewhere else in the room, one
			// axis each because a single comma-separated vector argument has to survive the shell,
			// FParse and FVector::InitFromString, and quietly falling back to the waking pose when
			// one of those does not like it looks exactly like a camera that did not move.
			//
			// The waking pose is the right place to judge the composition from and the wrong place
			// to judge anything the detective has to walk up to: the door is four metres away in
			// that frame and sixty pixels wide, which is no use for deciding whether it reads as
			// rotten.
			FVector Spot = AInvestigationRoomActor::GetWakeLocation();
			FParse::Value(FCommandLine::Get(), TEXT("-RoomShotX="), Spot.X);
			FParse::Value(FCommandLine::Get(), TEXT("-RoomShotY="), Spot.Y);
			FParse::Value(FCommandLine::Get(), TEXT("-RoomShotZ="), Spot.Z);
			UE_LOG(LogTemp, Log, TEXT("Room01: shot camera at %s"), *Spot.ToString());

			if (APawn* Pawn = PC->GetPawn())
			{
				// -RoomShotFly holds the camera where it is put: outside the house nothing collides
				// (AMansionExteriorActor), and a pawn standing on nothing falls for the half second
				// before the capture.
				if (FParse::Param(FCommandLine::Get(), TEXT("RoomShotFly")))
				{
					if (ACharacter* Character = Cast<ACharacter>(Pawn))
					{
						Character->GetCharacterMovement()->GravityScale = 0.f;
						Character->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
						Character->GetCharacterMovement()->StopMovementImmediately();
					}
				}
				Pawn->SetActorLocationAndRotation(Spot, FRotator::ZeroRotator);
				// -RoomShotNoLantern puts the lantern out and hides the hand: for judging the house
				// from outside by the light out there, not by a flame at the lens.
				if (FParse::Param(FCommandLine::Get(), TEXT("RoomShotNoLantern")))
				{
					TArray<USceneComponent*> Parts;
					Pawn->GetComponents<USceneComponent>(Parts);
					for (USceneComponent* Part : Parts)
					{
						if (Part->IsA<ULightComponent>() || Part->IsA<UPrimitiveComponent>())
						{
							Part->SetVisibility(false);
						}
					}
				}
			}

			// -RoomShotYaw=<degrees> turns the camera off the waking pose, for looking at one wall
			// rather than at the composition.
			FRotator Pose = AInvestigationRoomActor::GetWakeRotation();
			float YawOffset = 0.f;
			if (FParse::Value(FCommandLine::Get(), TEXT("-RoomShotYaw="), YawOffset))
			{
				Pose.Yaw += YawOffset;
			}
			// And up, for the ceiling: the waking pose looks seven degrees down, so nothing above
			// eye level can be checked at all without this.
			float PitchOffset = 0.f;
			if (FParse::Value(FCommandLine::Get(), TEXT("-RoomShotPitch="), PitchOffset))
			{
				Pose.Pitch += PitchOffset;
			}
			PC->SetControlRotation(Pose);
			// And keep it there. The capture is half a second later, and a mouse nudged on the
			// desk in between turned one stair-hall shot a full quarter turn off its mark.
			PC->SetIgnoreLookInput(true);
			PC->SetIgnoreMoveInput(true);

			// -RoomShotInventory=<n>: everything that can be taken, taken, and the inventory open on the
			// nth (1-based); -RoomShotBack turns it over (with -RoomShotUI).
			int32 InventoryShot = 0;
			if (FParse::Value(FCommandLine::Get(), TEXT("-RoomShotInventory="), InventoryShot))
			{
				if (ADetectiveCharacter* Detective = Cast<ADetectiveCharacter>(PC->GetPawn()))
				{
					Detective->ShowInventoryForShot(InventoryShot - 1, FParse::Param(FCommandLine::Get(), TEXT("RoomShotBack")));
				}
			}
			// -RoomShotExamine: lift the examinable thing nearest the eye up to it, for checking
			// how a held object looks (it is lifted in the 0.35 s before the capture).
			if (FParse::Param(FCommandLine::Get(), TEXT("RoomShotExamine")))
			{
				if (ADetectiveCharacter* Detective = Cast<ADetectiveCharacter>(PC->GetPawn()))
				{
					AActor* Nearest = nullptr;
					float Best = 300.f;
					for (TActorIterator<AActor> It(GetWorld()); It; ++It)
					{
						const AClueActor* AsClue = Cast<AClueActor>(*It);
						if (It->Implements<UExaminableInterface>() && (!AsClue || AsClue->IsExaminable()))
						{
							const float Away = FVector::Dist(It->GetActorLocation(), Detective->GetPawnViewLocation());
							if (Away < Best)
							{
								Best = Away;
								Nearest = *It;
							}
						}
					}
					Detective->BeginExamine(Nearest);
				}
			}
			// -RoomShotCode: open the code screen on the code lock nearest the eye (with -RoomShotUI),
			// the thought line with it.
			if (FParse::Param(FCommandLine::Get(), TEXT("RoomShotCode")))
			{
				if (ADetectiveCharacter* Detective = Cast<ADetectiveCharacter>(PC->GetPawn()))
				{
					Detective->OpenNearestCodeEntry();
				}
			}
		}

		// Not in the same frame as the move. Occlusion culling decides what to draw from the
		// previous frames' depth, and the previous frames were the waking view from inside the
		// bedroom: a camera teleported out into the corridor and shot at once found every wall in
		// front of it culled as hidden behind the bedroom's, and came back as a black frame with
		// only the dust in it. Half a second lets the queries catch up with where the camera is.
		FTimerHandle CaptureTimer;
		GetWorldTimerManager().SetTimer(CaptureTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			// FScreenshotRequest, not GEngine->Exec("HighResShot"): that console command is handled
			// by the game viewport client, and an Exec routed through GEngine never reaches it — it
			// is swallowed silently, which looks exactly like a screenshot that was taken and lost.
			// -RoomShotUI keeps the HUD in the frame, for checking what the interaction prompt says.
			FScreenshotRequest::RequestScreenshot(/*bShowUI*/ FParse::Param(FCommandLine::Get(), TEXT("RoomShotUI")));
			// A screenshot is written at the end of the frame after the one that requested it, so
			// the quit has to wait a beat or the file is truncated or never written at all.
			FTimerHandle QuitTimer;
			GetWorldTimerManager().SetTimer(QuitTimer, FTimerDelegate::CreateWeakLambda(this, []()
			{
				FPlatformMisc::RequestExit(/*Force*/ false);
			}), 3.f, false);
		}), 0.5f, false);
	}), ShotDelay, false);
}

void ARoomGameModeBase::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	// The room must exist before the pawn is positioned: PostLogin (and so this) runs before the
	// GameMode's own BeginPlay, so spawning the room only there left the player briefly standing
	// on nothing — long enough to start falling and end up under the floor once it appeared.
	EnsureRoomSpawned();

	Super::HandleStartingNewPlayer_Implementation(NewPlayer);

	// The main menu leaves the viewport in UI-only mode (input ignored, mouse uncaptured), and the
	// viewport client survives OpenLevel — so without this, New Game drops the detective into a
	// room where he can neither walk nor look. -RoomShot never saw it: it opens Room01 directly.
	if (NewPlayer)
	{
		NewPlayer->SetInputMode(FInputModeGameOnly());
		NewPlayer->SetShowMouseCursor(false);
	}

	// The room is always built at the world origin, so the player is placed relative to it
	// directly — this makes correct spawn placement independent of wherever the level's
	// PlayerStart was hand-dragged to, which is otherwise an easy thing to get wrong. The room
	// owns the spot and the facing, because the whole layout is composed around that one view.
	if (APawn* Pawn = NewPlayer ? NewPlayer->GetPawn() : nullptr)
	{
		// -StartX/-StartY/-StartZ/-StartYaw start the detective somewhere else, for walking round the
		// rest of the house without solving the bedroom first. One axis each, as with -RoomShotX.
		FVector Start = AInvestigationRoomActor::GetWakeLocation();
		FRotator Facing = AInvestigationRoomActor::GetWakeRotation();
		bool bMoved = FParse::Value(FCommandLine::Get(), TEXT("-StartX="), Start.X);
		bMoved |= FParse::Value(FCommandLine::Get(), TEXT("-StartY="), Start.Y);
		bMoved |= FParse::Value(FCommandLine::Get(), TEXT("-StartZ="), Start.Z);
		if (FParse::Value(FCommandLine::Get(), TEXT("-StartYaw="), Facing.Yaw) || bMoved)
		{
			Facing.Pitch = 0.f;
			bMoved = true;
		}
		// The game begins with him coming to on the floor under the hanged man. Not when he is
		// started elsewhere, nor in a -RoomShot (which shows the waking only with -RoomShotWake).
		float ShotSeconds = 0.f;
		const bool bWake = !bMoved && !FParse::Param(FCommandLine::Get(), TEXT("NoWake"))
			&& !FParse::Value(FCommandLine::Get(), TEXT("-RoomShot="), ShotSeconds);
		if (bWake)
		{
			Start = AInvestigationRoomActor::GetFirstWakeLocation();
			Facing = AInvestigationRoomActor::GetFirstWakeRotation();
		}

		Pawn->SetActorLocationAndRotation(Start, FRotator::ZeroRotator);
		// bUseControllerRotationYaw drives facing from this, not the actor's own rotation. The
		// slight downward pitch is a man opening his eyes on the floor, not a camera on a tripod.
		NewPlayer->SetControlRotation(Facing);
		UE_LOG(LogTemp, Log, TEXT("Room01: player placed at %s"), *Pawn->GetActorLocation().ToString());
		if (bWake)
		{
			if (ADetectiveCharacter* Detective = Cast<ADetectiveCharacter>(Pawn))
			{
				Detective->BeginWakeUp();
			}
		}

		// -Fly: no gravity, for looking at the house from outside, where nothing collides
		// (AMansionExteriorActor). The detective moves at the height he was started at.
		if (FParse::Param(FCommandLine::Get(), TEXT("Fly")))
		{
			if (ACharacter* Character = Cast<ACharacter>(Pawn))
			{
				Character->GetCharacterMovement()->GravityScale = 0.f;
				Character->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
				Character->GetCharacterMovement()->MaxFlySpeed = 600.f;
				Character->GetCharacterMovement()->BrakingDecelerationFlying = 2000.f;
			}
		}
	}
}
