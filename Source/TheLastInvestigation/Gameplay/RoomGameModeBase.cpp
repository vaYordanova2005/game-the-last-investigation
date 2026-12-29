#include "RoomGameModeBase.h"
#include "ExploreMode.h"
#include "HouseSoundActor.h"
#include "InvestigationSettings.h"
#include "ClueActor.h"
#include "ExaminableInterface.h"
#include "DetectiveCharacter.h"
#include "EngineUtils.h"
#include "FinaleEndActor.h"
#include "FinaleSceneActor.h"
#include "TrailerCameraActor.h"
#include "RoomBuildLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "Components/LightComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Character.h"
#include "DetectiveCharacter.h"
#include "RoomHUD.h"
#include "../UI/MenuStyle.h"
#include "../UI/SMainMenu.h"
#include "../UI/SPauseMenu.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameViewportClient.h"
#include "Misc/FileHelper.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "InvestigationRoomActor.h"
#include "StormWindowActor.h"
#include "StormForestActor.h"
#include "MansionExteriorActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Misc/Paths.h"
#include "GameFramework/PlayerController.h"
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
	PrimaryActorTick.bCanEverTick = true;
}

void ARoomGameModeBase::EnsureRoomSpawned()
{
	if (!RoomActor)
	{
		RoomActor = GetWorld()->SpawnActor<AInvestigationRoomActor>(AInvestigationRoomActor::StaticClass(), FTransform::Identity);
	}
}

void ARoomGameModeBase::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	float From = 0.f;
	bFinale = UGameplayStatics::HasOption(Options, AFinaleSceneActor::Option())
		|| FParse::Param(FCommandLine::Get(), AFinaleSceneActor::Option())
		|| FParse::Value(FCommandLine::Get(), TEXT("-Finale="), From);
	RoomRestore::SetActive(bFinale);
	ExploreMode::SetActive(!bFinale && (UGameplayStatics::HasOption(Options, ExploreMode::Option())
		|| FParse::Param(FCommandLine::Get(), ExploreMode::Option())));
}

void ARoomGameModeBase::BeginPlay()
{
	Super::BeginPlay();
	EnsureRoomSpawned();
	UInvestigationSettings::Get().ApplyGraphics();
	UInvestigationSettings::Get().ApplyGame();
	GetWorld()->SpawnActor<AHouseSoundActor>();
	// Every room has built its clues by now; the small ones become things he can pick up and look at.
	GetWorldTimerManager().SetTimerForNextTick([World = GetWorld()]() { AClueActor::MakeSmallCluesExaminable(World); });
	if (bFinale)
	{
		GetWorld()->SpawnActor<AFinaleSceneActor>();
	}
	else if (AFinaleEndActor::IsAsked())
	{
		GetWorld()->SpawnActor<AFinaleEndActor>();
	}
	if (ATrailerCameraActor::IsAsked())
	{
		GetWorld()->SpawnActor<ATrailerCameraActor>();
	}
	ScheduleHeadlessScreenshot();
	ScheduleTour();
	if (FParse::Param(FCommandLine::Get(), TEXT("MenuCamera")))
	{
		StartMenuCamera();
	}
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
		if (bFinale)
		{
			// -Finale=<seconds> holds the scene's own camera there (AFinaleSceneActor).
		}
		else if (Waking && FParse::Value(FCommandLine::Get(), TEXT("-RoomShotWake="), WakeAt))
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
					HideDetective(*Pawn);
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
			// The film is taken from where the menu's camera was left, if it has been anywhere.
			int32 FilmOfMenu = 0;
			if (FParse::Value(FCommandLine::Get(), TEXT("-RoomFilm="), FilmOfMenu))
			{
				GoToMenuCamera();
			}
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
			// -RoomShotPause=<menu|options|controls|leave>: the pause menu over the frame (with -RoomShotUI). The
			// world runs on behind it, or the capture's own timer would stop with it.
			FString PauseShot;
			if (FParse::Value(FCommandLine::Get(), TEXT("-RoomShotPause="), PauseShot))
			{
				if (ARoomHUD* HUD = PC->GetHUD<ARoomHUD>())
				{
					HUD->OpenPauseMenu(PauseShot == TEXT("options") ? SPauseMenu::Options : PauseShot == TEXT("controls") ? SPauseMenu::Controls
						: PauseShot == TEXT("leave") ? SPauseMenu::LeaveToMenu : SPauseMenu::Root, /*bPauseWorld*/ false);
				}
			}
			// -RoomShotCode: open the code screen on the code lock nearest the eye (with -RoomShotUI),
			// the thought line with it. -RoomShotCodeWrong tries it as it stands as well, -RoomShotCodeTry with -RoomShotCodeWrong=<digits> tries those.
			const bool bWrongCode = FParse::Param(FCommandLine::Get(), TEXT("RoomShotCodeWrong")) || FParse::Param(FCommandLine::Get(), TEXT("RoomShotCodeTry"));
			if (bWrongCode || FParse::Param(FCommandLine::Get(), TEXT("RoomShotCode")))
			{
				if (ADetectiveCharacter* Detective = Cast<ADetectiveCharacter>(PC->GetPawn()))
				{
					Detective->OpenNearestCodeEntry(bWrongCode);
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
			int32 FilmFrames = 0;
			if (FParse::Value(FCommandLine::Get(), TEXT("-RoomFilm="), FilmFrames) && FilmFrames > 0)
			{
				if (bTreesCleared)
				{
					ClearFilmView();
				}
				FilmFrame(0, FilmFrames);
				return;
			}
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

void ARoomGameModeBase::ScheduleTour()
{
	FString File;
	TArray<FString> Stops;
	if (!FParse::Value(FCommandLine::Get(), TEXT("-RoomTour="), File))
	{
		return;
	}
	FFileHelper::LoadFileToStringArray(Stops, *File);
	Stops.RemoveAll([](const FString& Line) { return Line.TrimStartAndEnd().IsEmpty() || Line.StartsWith(TEXT("#")); });
	UE_LOG(LogTemp, Log, TEXT("RoomTour: %d stops in %s"), Stops.Num(), *File);
	// The shaders and the first textures.
	FTimerHandle Start;
	GetWorldTimerManager().SetTimer(Start, FTimerDelegate::CreateWeakLambda(this, [this, Stops]() { TourStop(Stops, 0); }), 20.f, false);
}

void ARoomGameModeBase::TourStop(TArray<FString> Stops, int32 Stop)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ACharacter* Character = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	if (!Character || !Stops.IsValidIndex(Stop))
	{
		UE_LOG(LogTemp, Log, TEXT("RoomTour: over"));
		FPlatformMisc::RequestExit(/*Force*/ false);
		return;
	}
	TArray<FString> Parts;
	if (Stops[Stop].ParseIntoArrayWS(Parts) >= 6)
	{
		Character->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
		Character->GetCharacterMovement()->StopMovementImmediately();
		Character->SetActorEnableCollision(false);
		Character->SetActorLocation(FVector(FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2]), FCString::Atof(*Parts[3]))
			- FVector(0.f, 0.f, Character->BaseEyeHeight));
		PC->SetControlRotation(FRotator(FCString::Atof(*Parts[5]), FCString::Atof(*Parts[4]), 0.f));
		PC->SetIgnoreLookInput(true);
		PC->SetIgnoreMoveInput(true);
		for (TActorIterator<AStormWindowActor> It(GetWorld()); It; ++It)
		{
			if (It->IsLead())
			{
				It->PutOffStrikes(1000.f);
			}
		}
	}
	// Time for the streaming, the light and the fog to forget the room before.
	FTimerHandle Look;
	GetWorldTimerManager().SetTimer(Look, FTimerDelegate::CreateWeakLambda(this, [this, Stops, Stop, Parts]()
	{
		if (Parts.Num() >= 6)
		{
			UE_LOG(LogTemp, Log, TEXT("RoomTour: %s"), *Parts[0]);
			FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Tour") / (Parts[0] + TEXT(".png")), /*bShowUI*/ false, /*bAddFilenameSuffix*/ false);
		}
		FTimerHandle Next;
		GetWorldTimerManager().SetTimer(Next, FTimerDelegate::CreateWeakLambda(this, [this, Stops, Stop]() { TourStop(Stops, Stop + 1); }), 0.5f, false);
	}), 4.f, false);
}

namespace
{
	FString MenuCameraFile()
	{
		return FPaths::ProjectSavedDir() / TEXT("MenuCamera.txt");
	}
}

void ARoomGameModeBase::HideDetective(APawn& Pawn)
{
	TInlineComponentArray<USceneComponent*> Parts(&Pawn);
	for (USceneComponent* Part : Parts)
	{
		if (Part->IsA<ULightComponent>() || Part->IsA<UPrimitiveComponent>())
		{
			Part->SetVisibility(false);
		}
	}
}

bool ARoomGameModeBase::GoToMenuCamera()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	FString Text;
	TArray<FString> Parts;
	if (!Pawn || !FFileHelper::LoadFileToString(Text, *MenuCameraFile()) || Text.ParseIntoArrayWS(Parts) < 7)
	{
		return false;
	}
	Pawn->SetActorLocationAndRotation(FVector(FCString::Atof(*Parts[0]), FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2])), FRotator::ZeroRotator);
	PC->SetControlRotation(FRotator(FCString::Atof(*Parts[4]), FCString::Atof(*Parts[3]), 0.f));
	MenuCameraFov = FCString::Atof(*Parts[5]);
	bTreesCleared = FCString::Atoi(*Parts[6]) != 0;
	if (UCameraComponent* Camera = Pawn->FindComponentByClass<UCameraComponent>())
	{
		Camera->SetFieldOfView(MenuCameraFov);
	}
	return true;
}

void ARoomGameModeBase::StartMenuCamera()
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ACharacter* Character = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	if (!Character || !GEngine || !GEngine->GameViewport)
	{
		return;
	}
	bMenuCamera = true;
	HideDetective(*Character);
	Character->GetCharacterMovement()->DisableMovement();
	Character->SetActorEnableCollision(false);
	Character->SetActorLocation(FVector(3700.f, 3100.f, -200.f));
	PC->SetControlRotation(FRotator(8.f, 192.f, 0.f));
	const bool bBack = GoToMenuCamera();
	bTreesCleared = false;
	UE_LOG(LogTemp, Log, TEXT("MenuCamera: on, %s"), bBack ? TEXT("where it was left") : TEXT("at the start"));

	const auto Word = [](const TCHAR* Text, const FSlateFontInfo& Font)
	{
		return SNew(STextBlock).Text(FText::FromString(Text)).Font(Font).ColorAndOpacity(MenuStyle::TextColor());
	};
	MenuCameraWidget = SNew(SOverlay)
		.Visibility(EVisibility::HitTestInvisible)
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(SMainMenu::FromLeft, 0.f, 0.f, 0.f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)[Word(TEXT("THE LAST"), MenuStyle::TitleSmall())]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 2.f, 0.f, 0.f)[Word(TEXT("INVESTIGATION"), MenuStyle::TitleLarge())]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, SMainMenu::UnderTitle + 4.f, 0.f, 4.f)[Word(TEXT("New Game"), MenuStyle::Cinzel(24.f))]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 10.f, 0.f, 4.f)[Word(TEXT("Options"), MenuStyle::Cinzel(24.f))]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0.f, 10.f, 0.f, 4.f)[Word(TEXT("Quit"), MenuStyle::Cinzel(24.f))]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.f, 24.f, 0.f, 0.f)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.6f))
			.Padding(FMargin(16.f, 8.f))
			[
				SNew(STextBlock)
				.Font(MenuStyle::Cinzel(14.f))
				.ColorAndOpacity(MenuStyle::TextColor())
				.Text_Lambda([this]()
				{
					return FText::FromString(FPlatformTime::Seconds() - MenuCameraKeptAt < 3.0 ? TEXT("SAVED")
						: TEXT("[WASD] Fly   [Q] Down   [E] Up   [Shift] Faster   [Wheel] Zoom   [T] Remove trees in front   [F] Lightning   [Enter] SAVE"));
				})
			]
		];
	GEngine->GameViewport->AddViewportWidgetContent(MenuCameraWidget.ToSharedRef(), 200);
}

void ARoomGameModeBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (bMenuCamera)
	{
		TickMenuCamera(DeltaTime);
	}
}

void ARoomGameModeBase::TickMenuCamera(float DeltaTime)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}
	const auto Held = [PC](const FKey& Key) { return PC->IsInputKeyDown(Key) ? 1.f : 0.f; };
	const FRotator Look = PC->GetControlRotation();
	const FVector Way = Look.Vector() * (Held(EKeys::W) - Held(EKeys::S))
		+ FRotationMatrix(Look).GetUnitAxis(EAxis::Y) * (Held(EKeys::D) - Held(EKeys::A))
		+ FVector::UpVector * (Held(EKeys::E) - Held(EKeys::Q));
	const float Speed = PC->IsInputKeyDown(EKeys::LeftShift) ? 1800.f : 500.f;
	Pawn->SetActorLocation(Pawn->GetActorLocation() + Way.GetClampedToMaxSize(1.f) * Speed * DeltaTime);

	const float Wheel = (PC->WasInputKeyJustPressed(EKeys::MouseScrollUp) ? -1.f : 0.f) + (PC->WasInputKeyJustPressed(EKeys::MouseScrollDown) ? 1.f : 0.f);
	if (Wheel != 0.f)
	{
		MenuCameraFov = FMath::Clamp(MenuCameraFov + Wheel * 3.f, 30.f, 110.f);
		if (UCameraComponent* Camera = Pawn->FindComponentByClass<UCameraComponent>())
		{
			Camera->SetFieldOfView(MenuCameraFov);
		}
	}
	if (PC->WasInputKeyJustPressed(EKeys::T))
	{
		ClearFilmView();
		bTreesCleared = true;
	}
	const bool bStrike = PC->WasInputKeyJustPressed(EKeys::F);
	for (TActorIterator<AStormWindowActor> It(GetWorld()); It; ++It)
	{
		if (It->IsLead())
		{
			It->PutOffStrikes(1000.f);
			if (bStrike)
			{
				It->StageStrike(Look.Yaw + 12.f, 36.f, 60.f);
			}
		}
	}
	if (PC->WasInputKeyJustPressed(EKeys::Enter))
	{
		const FVector At = Pawn->GetActorLocation();
		const FString Line = FString::Printf(TEXT("%.1f %.1f %.1f %.2f %.2f %.1f %d"), At.X, At.Y, At.Z, Look.Yaw, FRotator::NormalizeAxis(Look.Pitch), MenuCameraFov, bTreesCleared ? 1 : 0);
		if (FFileHelper::SaveStringToFile(Line, *MenuCameraFile()))
		{
			MenuCameraKeptAt = FPlatformTime::Seconds();
			UE_LOG(LogTemp, Log, TEXT("MenuCamera: kept %s"), *Line);
		}
	}
}

void ARoomGameModeBase::ClearFilmView()
{
	// The camera stands back in the wood to have the whole house in: no tree between the two.
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const FVector Eye = PC && PC->PlayerCameraManager ? PC->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
	const FVector2D Ahead(PC ? PC->GetControlRotation().Vector() : FVector::ForwardVector);
	for (TActorIterator<AStormForestActor> It(GetWorld()); It; ++It)
	{
		TInlineComponentArray<UInstancedStaticMeshComponent*> Trees(*It);
		for (UInstancedStaticMeshComponent* Kind : Trees)
		{
			if (!Kind->GetStaticMesh() || !Kind->GetStaticMesh()->GetName().StartsWith(TEXT("forest_")))
			{
				continue;
			}
			TArray<int32> InTheWay;
			for (int32 i = 0; i < Kind->GetInstanceCount(); ++i)
			{
				FTransform At;
				Kind->GetInstanceTransform(i, At, /*bWorldSpace*/ true);
				const FVector2D To(At.GetLocation() - Eye);
				if (To.Size() < 4200.f && FVector2D::DotProduct(To, Ahead) > -600.f)
				{
					InTheWay.Add(i);
				}
			}
			Kind->RemoveInstances(InTheWay);
		}
	}
}

void ARoomGameModeBase::FilmFrame(int32 Frame, int32 Frames)
{
	if (Frame >= Frames)
	{
		FPlatformMisc::RequestExit(/*Force*/ false);
		return;
	}
	for (TActorIterator<AStormWindowActor> It(GetWorld()); It; ++It)
	{
		if (!It->IsLead())
		{
			continue;
		}
		It->PutOffStrikes(1000.f);
		// Where the lightning is in the film: -RoomFilmStrikes=<frame>:<yaw>:<elevation>:<lux>+<frame>:... The first
		// two seconds are for the rain to fill the air; make_menu_film.py cuts them off.
		FString List;
		FParse::Value(FCommandLine::Get(), TEXT("-RoomFilmStrikes="), List);
		TArray<FString> Strikes;
		List.ParseIntoArray(Strikes, TEXT("+"));
		for (const FString& Strike : Strikes)
		{
			TArray<FString> Parts;
			Strike.ParseIntoArray(Parts, TEXT(":"));
			if (Parts.Num() == 4 && FCString::Atoi(*Parts[0]) == Frame)
			{
				It->StageStrike(FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2]), FCString::Atof(*Parts[3]));
			}
		}
	}
	FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / FString::Printf(TEXT("RoomFilm/frame_%05d.png"), Frame), /*bShowUI*/ false, /*bAddFilenameSuffix*/ false);
	GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this, Frame, Frames]() { FilmFrame(Frame + 1, Frames); }));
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
		if (ExploreMode::IsActive())
		{
			// Come in by the front door, with the hall and the stairs before him.
			AMansionExteriorActor::GetInsideFrontDoor(Start, Facing);
			if (NewPlayer->PlayerCameraManager)
			{
				NewPlayer->PlayerCameraManager->StartCameraFade(1.f, 0.f, 3.f, FLinearColor::Black, false, false);
			}
		}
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
		const bool bWake = !bMoved && !bFinale && !ExploreMode::IsActive() && !AFinaleEndActor::IsAsked() && !FParse::Param(FCommandLine::Get(), TEXT("NoWake"))
			&& !FParse::Value(FCommandLine::Get(), TEXT("-RoomShot="), ShotSeconds);
		if (bWake)
		{
			Start = AInvestigationRoomActor::GetFirstWakeLocation();
			Facing = AInvestigationRoomActor::GetFirstWakeRotation();
		}

		if (ACharacter* Walker = ExploreMode::IsActive() ? Cast<ACharacter>(Pawn) : nullptr)
		{
			// The side of the bank west of the house is a little steeper than a floor may be.
			Walker->GetCharacterMovement()->SetWalkableFloorAngle(55.f);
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
