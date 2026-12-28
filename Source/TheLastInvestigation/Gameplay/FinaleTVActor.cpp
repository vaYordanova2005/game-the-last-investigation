#include "FinaleTVActor.h"
#include "ExploreMode.h"
#include "RoomBuildLibrary.h"
#include "TimerManager.h"
#include "ImageUtils.h"
#include "DetectiveCharacter.h"
#include "FinaleSceneActor.h"
#include "HouseSoundActor.h"
#include "StormWindowActor.h"
#include "Camera/PlayerCameraManager.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "KeyPickupActor.h"
#include "Components/BoxComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "FileMediaSource.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "MediaPlayer.h"
#include "MediaSoundComponent.h"
#include "MediaTexture.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** The snow and the code screen: a low-resolution picture, which is what a set's own menu is. */
	constexpr int32 FinaleTexW = 320;
	constexpr int32 FinaleTexH = 180;
	/** Repaints of the snow a second. */
	constexpr float FinaleSnowRate = 24.f;
	/** Seconds of snow before the set asks for the code. */
	constexpr float FinaleSnowSeconds = 3.5f;
	/** Seconds of snow between the right code and the recording. */
	constexpr float FinaleTuneSeconds = 2.5f;
	/** After the right code: seconds of snow to the strike, to black, and to loading the finale's house. */
	constexpr float FinaleLeaveStrike = 1.6f;
	constexpr float FinaleLeaveBlack = 1.95f;
	constexpr float FinaleLeaveLoad = 4.5f;
	/** How often the set looks at whether the case file has been taken. */
	constexpr float FinalePollSeconds = 0.25f;
	/** The screen's emission (M_RoomStainedGlass's Intensity) for the painted pictures and for the recording. */
	constexpr float FinaleScreenGlow = 1.6f;
	constexpr float FinaleMovieGlow = 4.5f;
	/** In the whole house the lamps are lit against it. */
	float ScreenLift()
	{
		return RoomRestore::IsActive() ? 9.f : 1.f;
	}
	/** The light the screen throws into the room at full white, in candelas, and how far it reaches. */
	constexpr float FinaleLightCandelas = 60.f;
	constexpr float FinaleLightReach = 1100.f;

	/** A 5 x 7 font, one row per entry with the left pixel in bit 4: only what the set's screen says. */
	struct FFinaleGlyph
	{
		TCHAR Char;
		uint8 Rows[7];
	};
	const FFinaleGlyph FinaleGlyphs[] = {
		{ TEXT('0'), { 0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E } },
		{ TEXT('1'), { 0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E } },
		{ TEXT('2'), { 0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F } },
		{ TEXT('3'), { 0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E } },
		{ TEXT('4'), { 0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02 } },
		{ TEXT('5'), { 0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E } },
		{ TEXT('6'), { 0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E } },
		{ TEXT('7'), { 0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08 } },
		{ TEXT('8'), { 0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E } },
		{ TEXT('9'), { 0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C } },
		{ TEXT('C'), { 0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E } },
		{ TEXT('D'), { 0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C } },
		{ TEXT('E'), { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F } },
		{ TEXT('N'), { 0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11 } },
		{ TEXT('O'), { 0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E } },
		{ TEXT('R'), { 0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11 } },
		{ TEXT('T'), { 0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04 } },
		{ TEXT('-'), { 0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00 } },
	};

	const uint8* FinaleGlyph(TCHAR Char)
	{
		for (const FFinaleGlyph& Glyph : FinaleGlyphs)
		{
			if (Glyph.Char == Char)
			{
				return Glyph.Rows;
			}
		}
		return nullptr;
	}

	void FinaleFill(TArray<FColor>& Pixels, int32 X0, int32 Y0, int32 W, int32 H, const FColor& Colour)
	{
		for (int32 Y = FMath::Max(Y0, 0); Y < FMath::Min(Y0 + H, FinaleTexH); ++Y)
		{
			for (int32 X = FMath::Max(X0, 0); X < FMath::Min(X0 + W, FinaleTexW); ++X)
			{
				Pixels[Y * FinaleTexW + X] = Colour;
			}
		}
	}

	void FinaleText(TArray<FColor>& Pixels, const FString& Text, int32 X0, int32 Y0, int32 Scale, const FColor& Colour)
	{
		int32 X = X0;
		for (const TCHAR Char : Text)
		{
			if (const uint8* Rows = FinaleGlyph(Char))
			{
				for (int32 Row = 0; Row < 7; ++Row)
				{
					for (int32 Col = 0; Col < 5; ++Col)
					{
						if (Rows[Row] & (0x10 >> Col))
						{
							FinaleFill(Pixels, X + Col * Scale, Y0 + Row * Scale, Scale, Scale, Colour);
						}
					}
				}
			}
			X += 6 * Scale;
		}
	}

	int32 FinaleTextWidth(const FString& Text, int32 Scale)
	{
		return Text.Len() * 6 * Scale - Scale;
	}
}

// ---------------------------------------------------------------------------------------------
// The television.
// ---------------------------------------------------------------------------------------------

AFinaleTVActor::AFinaleTVActor()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Root->SetMobility(EComponentMobility::Movable);

	Screen = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Screen"));
	Screen->SetupAttachment(Root);
	Screen->SetMobility(EComponentMobility::Movable);
	Screen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Screen->SetCastShadow(false);
	Screen->SetReceivesDecals(false);
	Screen->SetVisibility(false);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (PlaneMesh.Succeeded())
	{
		Screen->SetStaticMesh(PlaneMesh.Object);
	}

	// A rectangle of light the size of the glass, a hand in front of it, aimed into the room. It
	// casts shadows: the set is over the mantel, and a screen lighting the room should throw the
	// furniture's shadows back across the floor, the way a television in a dark room does.
	ScreenLight = CreateDefaultSubobject<URectLightComponent>(TEXT("ScreenLight"));
	ScreenLight->SetupAttachment(Root);
	ScreenLight->SetMobility(EComponentMobility::Movable);
	ScreenLight->SetRelativeLocation(FVector(4.f, 0.f, 0.f));
	ScreenLight->SetIntensityUnits(ELightUnits::Candelas);
	ScreenLight->SetIntensity(0.f);
	ScreenLight->SetAttenuationRadius(FinaleLightReach);
	ScreenLight->SetLightColor(FLinearColor(0.72f, 0.80f, 1.f));
	ScreenLight->SetCastShadows(true);
	ScreenLight->SetVisibility(false);

	Sound = CreateDefaultSubobject<UMediaSoundComponent>(TEXT("Sound"));
	Sound->SetupAttachment(Root);
	Sound->bAutoActivate = false;
	// The news comes out of the set, not out of the detective's head: full in the room, gone two
	// rooms away.
	Sound->bAllowSpatialization = true;
	Sound->bOverrideAttenuation = true;
	Sound->AttenuationOverrides.bAttenuate = true;
	Sound->AttenuationOverrides.bSpatialize = true;
	Sound->AttenuationOverrides.AttenuationShape = EAttenuationShape::Sphere;
	Sound->AttenuationOverrides.AttenuationShapeExtents = FVector(500.f, 0.f, 0.f);
	Sound->AttenuationOverrides.FalloffDistance = 2200.f;
}

void AFinaleTVActor::Configure(const FVector2D& InScreenSize)
{
	ScreenSize = InScreenSize;
	// The engine plane is 100 x 100 facing its +Z, its UVs upright with local X to the viewer's
	// right and local -Y up (the 10-02 nursery note). Turned so its +Z is the screen's +X (out of
	// the glass), its +X the viewer's right (-Y here, for somebody at +X looking -X) and its -Y up.
	const FRotator Face = FRotationMatrix::MakeFromXZ(FVector(0.f, -1.f, 0.f), FVector(1.f, 0.f, 0.f)).Rotator();
	Screen->SetRelativeRotation(Face);
	Screen->SetRelativeLocation(FVector(0.05f, 0.f, 0.f));
	Screen->SetRelativeScale3D(FVector(ScreenSize.X / 100.f, ScreenSize.Y / 100.f, 1.f));
	ScreenLight->SetSourceWidth(ScreenSize.X);
	ScreenLight->SetSourceHeight(ScreenSize.Y);
	// A screen is a panel that lights forward, not a lamp: the barn doors keep it off the stone above.
	ScreenLight->SetBarnDoorAngle(70.f);
	ScreenLight->SetBarnDoorLength(10.f);
}

AFinaleTVActor* AFinaleTVActor::SpawnAt(AActor* Owner, const FTransform& World, const FVector2D& InScreenSize)
{
	UWorld* W = Owner ? Owner->GetWorld() : nullptr;
	if (!W)
	{
		return nullptr;
	}
	AFinaleTVActor* TV = W->SpawnActorDeferred<AFinaleTVActor>(AFinaleTVActor::StaticClass(), World, Owner, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!TV)
	{
		return nullptr;
	}
	TV->Configure(InScreenSize);
	TV->FinishSpawning(World);
	return TV;
}

void AFinaleTVActor::BeginPlay()
{
	Super::BeginPlay();

	Random.Initialize(20261220);
	Pixels.SetNumZeroed(FinaleTexW * FinaleTexH);

	SnowTexture = UTexture2D::CreateTransient(FinaleTexW, FinaleTexH, PF_B8G8R8A8);
	if (SnowTexture)
	{
		SnowTexture->SRGB = true;
		SnowTexture->Filter = TF_Bilinear;
		SnowTexture->AddressX = TA_Clamp;
		SnowTexture->AddressY = TA_Clamp;
		SnowTexture->NeverStream = true;
		SnowTexture->UpdateResource();
	}

	// The stair window's glass: unlit, its colour straight from a texture times an intensity. That
	// is what a screen is too; its mask is the texture's alpha, which is opaque in both pictures.
	if (UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_RoomStainedGlass.M_RoomStainedGlass")))
	{
		ScreenMat = UMaterialInstanceDynamic::Create(Parent, this);
		ScreenMat->SetScalarParameterValue(TEXT("Intensity"), FinaleScreenGlow * ScreenLift());
		Screen->SetMaterial(0, ScreenMat);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("FinaleTV: M_RoomStainedGlass not found; the screen cannot light up"));
	}

	MediaPlayer = NewObject<UMediaPlayer>(this, TEXT("NewsPlayer"));
	// Opened behind the snow (Tune) and started by Play, so the screen never waits on the file.
	MediaPlayer->PlayOnOpen = false;
	MediaPlayer->OnEndReached.AddDynamic(this, &AFinaleTVActor::HandleEndReached);
	MediaPlayer->OnMediaOpenFailed.AddDynamic(this, &AFinaleTVActor::HandleOpenFailed);

	MediaTexture = NewObject<UMediaTexture>(this, TEXT("NewsTexture"));
	MediaTexture->NewStyleOutput = true;
	MediaTexture->AutoClear = true;
	MediaTexture->ClearColor = FLinearColor::Black;
	MediaTexture->SetMediaPlayer(MediaPlayer);
	MediaTexture->UpdateResource();

	Sound->SetMediaPlayer(MediaPlayer);

	// -FinaleTV=on | playing | once | code (the right code typed after four seconds, and so the finale): the set in that state from the start, for a -RoomShot.
	FString Shot;
	if (FParse::Value(FCommandLine::Get(), TEXT("FinaleTV="), Shot))
	{
		const bool bOnce = Shot.Equals(TEXT("once"), ESearchCase::IgnoreCase);
		if (bOnce || Shot.Equals(TEXT("playing"), ESearchCase::IgnoreCase))
		{
			bLoopMovie = !bOnce;
			TurnOn();
			Tune();
		}
		else if (Shot.Equals(TEXT("on"), ESearchCase::IgnoreCase))
		{
			TurnOn();
		}
		else if (Shot.Equals(TEXT("code"), ESearchCase::IgnoreCase) && !RoomRestore::IsActive())
		{
			TurnOn();
			FTimerHandle Typed;
			GetWorldTimerManager().SetTimer(Typed, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				State = EFinaleTVState::AskingCode;
				SubmitCode(TArray<int32>(FinaleTV::CaseNumber, UE_ARRAY_COUNT(FinaleTV::CaseNumber)));
			}), 4.f, false);
		}
	}
}

void AFinaleTVActor::EndPlay(const EEndPlayReason::Type Reason)
{
	if (MediaPlayer)
	{
		MediaPlayer->Close();
	}
	Super::EndPlay(Reason);
}

void AFinaleTVActor::TurnOn()
{
	if (State != EFinaleTVState::Off)
	{
		return;
	}
	State = EFinaleTVState::Static;
	StateTime = 0.f;
	PaintClock = 0.f;
	Screen->SetVisibility(true);
	ScreenLight->SetVisibility(true);
	ShowOnScreen(SnowTexture);
	UE_LOG(LogTemp, Log, TEXT("FinaleTV: on"));
}

bool AFinaleTVActor::SubmitCode(const TArray<int32>& Digits)
{
	if (State != EFinaleTVState::AskingCode)
	{
		return false;
	}
	bool bRight = Digits.Num() == UE_ARRAY_COUNT(FinaleTV::CaseNumber);
	for (int32 i = 0; bRight && i < Digits.Num(); ++i)
	{
		bRight = Digits[i] == FinaleTV::CaseNumber[i];
	}
	if (!bRight)
	{
		WrongFlash = 0.8f;
		return false;
	}
	LeaveForFinale();
	return true;
}

void AFinaleTVActor::PlayReport()
{
	TurnOn();
	Tune();
}

void AFinaleTVActor::ShowSnow()
{
	TurnOn();
	State = EFinaleTVState::After;
}

void AFinaleTVActor::SkipReport()
{
	if (State == EFinaleTVState::Playing && MediaPlayer)
	{
		Stop();
	}
}

void AFinaleTVActor::LeaveForFinale()
{
	UE_LOG(LogTemp, Log, TEXT("FinaleTV: the right code"));
	State = EFinaleTVState::Leaving;
	StateTime = 0.f;
	PaintClock = 0.f;
	if (ADetectiveCharacter* Detective = Cast<ADetectiveCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		Detective->HoldForScene();
	}
}

void AFinaleTVActor::TickLeaving(float Before)
{
	const auto Passed = [this, Before](float At) { return Before < At && StateTime >= At; };
	if (Passed(FinaleLeaveStrike))
	{
		for (TActorIterator<AStormWindowActor> It(GetWorld()); It; ++It)
		{
			if (It->IsLead())
			{
				It->StrikeNow();
			}
		}
		AHouseSoundActor::PlayHeld(this, TEXT("thunder_near"), 1.f);
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (StateTime >= FinaleLeaveBlack && PC && PC->PlayerCameraManager)
	{
		PC->PlayerCameraManager->SetManualCameraFade(1.f, FLinearColor::Black, false);
	}
	if (Passed(FinaleLeaveLoad))
	{
		// The same level again, built as the house was before anything happened in it.
		UGameplayStatics::OpenLevel(this, FName(TEXT("Room01")), true, AFinaleSceneActor::Option());
	}
}

void AFinaleTVActor::ShowStill()
{
	const int32 Wanted = 1 + FMath::FloorToInt(StateTime * 24.f + 0.01f);
	if (Wanted == StillShown)
	{
		return;
	}
	StillShown = Wanted;
	UTexture2D* Next = FImageUtils::ImportFileAsTexture2D(StillsFolder / FString::Printf(TEXT("news_%04d.jpg"), Wanted));
	if (!Next)
	{
		HandleEndReached();
		return;
	}
	ShowOnScreen(Next);
	if (Still)
	{
		// Eight hundred of these would push the house's own textures off the card.
		Still->ReleaseResource();
		Still->MarkAsGarbage();
	}
	Still = Next;
}

void AFinaleTVActor::Tune()
{
	if (FParse::Value(FCommandLine::Get(), TEXT("FinaleNews="), StillsFolder))
	{
		State = EFinaleTVState::Tuning;
		StateTime = 0.f;
		PaintClock = 0.f;
		ShowOnScreen(SnowTexture);
		return;
	}
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir() / FinaleTV::MoviePath);
	if (!IFileManager::Get().FileExists(*Path))
	{
		UE_LOG(LogTemp, Warning, TEXT("FinaleTV: no recording at %s; the set stays on snow"), *Path);
		State = EFinaleTVState::After;
		StateTime = 0.f;
		ShowOnScreen(SnowTexture);
		return;
	}
	MediaSource = NewObject<UFileMediaSource>(this, TEXT("NewsSource"));
	MediaSource->SetFilePath(Path);
	// Before OpenSource: a file that cannot be opened reports back through HandleOpenFailed, which
	// goes by the state.
	State = EFinaleTVState::Tuning;
	StateTime = 0.f;
	PaintClock = 0.f;
	ShowOnScreen(SnowTexture);
	UE_LOG(LogTemp, Log, TEXT("FinaleTV: snow before the recording"));
	if (!MediaPlayer->OpenSource(MediaSource))
	{
		HandleOpenFailed(Path);
	}
}

void AFinaleTVActor::Play()
{
	MediaPlayer->SetLooping(bLoopMovie);
	MediaPlayer->Play();
	State = EFinaleTVState::Playing;
	StateTime = 0.f;
	if (StillsFolder.IsEmpty())
	{
		ShowOnScreen(MediaTexture);
	}
	if (ScreenMat)
	{
		ScreenMat->SetScalarParameterValue(TEXT("Intensity"), FinaleMovieGlow * ScreenLift());
	}
	Sound->Start();
	UE_LOG(LogTemp, Log, TEXT("FinaleTV: playing %s"), FinaleTV::MoviePath);
}

void AFinaleTVActor::Stop()
{
	MediaPlayer->Close();
	Sound->Stop();
	State = EFinaleTVState::After;
	StateTime = 0.f;
	PaintClock = 0.f;
	ShowOnScreen(SnowTexture);
	if (ScreenMat)
	{
		ScreenMat->SetScalarParameterValue(TEXT("Intensity"), FinaleScreenGlow * ScreenLift());
	}
}

void AFinaleTVActor::HandleEndReached()
{
	if (!bLoopMovie && State == EFinaleTVState::Playing)
	{
		UE_LOG(LogTemp, Log, TEXT("FinaleTV: the recording ended; back to snow"));
		Stop();
	}
}

void AFinaleTVActor::HandleOpenFailed(FString FailedUrl)
{
	UE_LOG(LogTemp, Warning, TEXT("FinaleTV: could not open %s; the set stays on snow"), *FailedUrl);
	if (State == EFinaleTVState::Playing || State == EFinaleTVState::Tuning)
	{
		Stop();
	}
}

void AFinaleTVActor::ShowOnScreen(UTexture* Texture)
{
	if (ScreenMat && Texture)
	{
		ScreenMat->SetTextureParameterValue(TEXT("GlassMap"), Texture);
	}
}

void AFinaleTVActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (State == EFinaleTVState::Off)
	{
		// It comes on the moment the case file leaves the safe, wherever the detective is then.
		PollClock -= DeltaTime;
		if (PollClock <= 0.f)
		{
			PollClock = FinalePollSeconds;
			const ADetectiveCharacter* Detective = Cast<ADetectiveCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
			if (Detective && Detective->HasKey(HouseKeys::CaseFile) && !ExploreMode::IsActive())
			{
				TurnOn();
			}
		}
		return;
	}

	const float Before = StateTime;
	StateTime += DeltaTime;
	if (State == EFinaleTVState::Leaving)
	{
		TickLeaving(Before);
	}
	WrongFlash = FMath::Max(WrongFlash - DeltaTime, 0.f);
	if (State == EFinaleTVState::Static && StateTime >= FinaleSnowSeconds)
	{
		State = EFinaleTVState::AskingCode;
		StateTime = 0.f;
	}
	else if (State == EFinaleTVState::Tuning && StateTime >= FinaleTuneSeconds && (!StillsFolder.IsEmpty() || MediaPlayer->IsReady()))
	{
		Play();
	}

	if (State == EFinaleTVState::Playing && !StillsFolder.IsEmpty())
	{
		ShowStill();
	}
	if (State != EFinaleTVState::Playing)
	{
		PaintClock -= DeltaTime;
		if (PaintClock <= 0.f)
		{
			PaintClock = 1.f / FinaleSnowRate;
			PaintScreen();
			UploadScreen();
		}
	}
	UpdateLight(DeltaTime);
}

void AFinaleTVActor::PaintScreen()
{
	if (Pixels.Num() != FinaleTexW * FinaleTexH)
	{
		return;
	}
	const bool bAsking = State == EFinaleTVState::AskingCode;
	// Snow: every grain its own grey, a faint roll of brighter rows creeping down the screen, and a
	// torn line now and then where the picture tries to lock and cannot.
	const float Roll = StateTime * 0.35f;
	const int32 Tear = Random.FRand() < 0.3f ? Random.RandRange(0, FinaleTexH - 1) : -1;
	double Sum = 0.0;
	for (int32 Y = 0; Y < FinaleTexH; ++Y)
	{
		const float Band = 0.82f + 0.18f * FMath::Sin((Y / float(FinaleTexH) - Roll) * 2.f * PI);
		const float Scan = (Y & 1) ? 0.88f : 1.f;
		const float RowGain = (Y == Tear || Y == Tear + 1) ? 1.35f : 1.f;
		for (int32 X = 0; X < FinaleTexW; ++X)
		{
			const float Grain = FMath::Pow(Random.FRand(), 1.4f);
			float V = Grain * Band * Scan * RowGain;
			FColor Colour;
			if (bAsking)
			{
				// The set's own screen over the snow: a deep blue with the snow faint through it.
				Colour = FColor(uint8(10 + V * 14.f), uint8(16 + V * 16.f), uint8(42 + V * 20.f), 255);
			}
			else
			{
				V = FMath::Clamp(V, 0.f, 1.f) * 235.f;
				Colour = FColor(uint8(V * 0.92f), uint8(V * 0.95f), uint8(V), 255);
			}
			Pixels[Y * FinaleTexW + X] = Colour;
			Sum += Colour.B;
		}
	}

	if (bAsking)
	{
		const FColor Ink(218, 224, 236, 255);
		const FColor Frame = WrongFlash > 0.f ? FColor(205, 46, 34, 255) : FColor(140, 152, 186, 255);
		const FColor Picked(250, 250, 255, 255);
		const FString Title = TEXT("ENTER CODE");
		FinaleText(Pixels, Title, (FinaleTexW - FinaleTextWidth(Title, 3)) / 2, 38, 3, Ink);

		// The four boxes, with what is keyed on the remote now (if the code screen is open on it),
		// the dial being turned drawn brighter.
		TArray<int32> Shown;
		int32 Slot = -1;
		if (const ADetectiveCharacter* Detective = Cast<ADetectiveCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
		{
			if (Remote.IsValid() && Detective->GetCodeEntryTarget() == Remote.Get())
			{
				Shown = Detective->GetCodeEntryDigits();
				Slot = Detective->GetCodeEntrySlot();
			}
		}
		const int32 BoxW = 36, BoxH = 48, Gap = 12;
		const int32 X0 = (FinaleTexW - (4 * BoxW + 3 * Gap)) / 2;
		const int32 Y0 = 92;
		for (int32 i = 0; i < 4; ++i)
		{
			const int32 BX = X0 + i * (BoxW + Gap);
			const FColor Edge = (i == Slot && WrongFlash <= 0.f) ? Picked : Frame;
			FinaleFill(Pixels, BX, Y0, BoxW, 2, Edge);
			FinaleFill(Pixels, BX, Y0 + BoxH - 2, BoxW, 2, Edge);
			FinaleFill(Pixels, BX, Y0, 2, BoxH, Edge);
			FinaleFill(Pixels, BX + BoxW - 2, Y0, 2, BoxH, Edge);
			const FString Char = Shown.IsValidIndex(i) ? FString::FromInt(Shown[i]) : FString(TEXT("-"));
			FinaleText(Pixels, Char, BX + (BoxW - FinaleTextWidth(Char, 5)) / 2, Y0 + (BoxH - 35) / 2, 5, WrongFlash > 0.f ? Frame : Ink);
		}
		ScreenLevel = 0.16f;
	}
	else
	{
		ScreenLevel = float(Sum / (255.0 * Pixels.Num()));
	}
}

void AFinaleTVActor::UploadScreen()
{
	if (!SnowTexture || Pixels.Num() != FinaleTexW * FinaleTexH)
	{
		return;
	}
	// The upload gets its own copy of the pixels and of the region, freed when the render thread is
	// done with them (the 09-23 menu fog note: UpdateResource at this rate recreated the texture).
	const int32 Bytes = Pixels.Num() * sizeof(FColor);
	uint8* Copy = static_cast<uint8*>(FMemory::Malloc(Bytes));
	FMemory::Memcpy(Copy, Pixels.GetData(), Bytes);
	FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, FinaleTexW, FinaleTexH);
	SnowTexture->UpdateTextureRegions(0, 1, Region, FinaleTexW * sizeof(FColor), sizeof(FColor), Copy,
		[](uint8* Data, const FUpdateTextureRegion2D* Regions)
		{
			FMemory::Free(Data);
			delete Regions;
		});
}

void AFinaleTVActor::UpdateLight(float DeltaTime)
{
	float Level = ScreenLevel;
	if (State == EFinaleTVState::Playing)
	{
		// The recording is not read back off the GPU: the light breathes the way a picture's
		// brightness does, cut to cut.
		Level = 0.32f + 0.08f * FMath::Sin(StateTime * 1.7f) + 0.05f * FMath::Sin(StateTime * 5.3f + 1.f);
	}
	else if (State != EFinaleTVState::AskingCode)
	{
		Level *= 0.9f + 0.2f * Random.FRand();
	}
	ScreenLight->SetIntensity(FinaleLightCandelas * Level);
}

// ---------------------------------------------------------------------------------------------
// The remote.
// ---------------------------------------------------------------------------------------------

ATVRemoteActor::ATVRemoteActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	Root->SetMobility(EComponentMobility::Movable);

	Body = CreateDefaultSubobject<USceneComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetMobility(EComponentMobility::Movable);

	HitVolume = CreateDefaultSubobject<UBoxComponent>(TEXT("HitVolume"));
	HitVolume->SetupAttachment(Root);
	HitVolume->SetMobility(EComponentMobility::Movable);
	HitVolume->SetRelativeLocation(FVector(0.f, 0.f, 4.f));
	HitVolume->SetBoxExtent(FVector(7.f, 12.f, 5.f));
	HitVolume->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HitVolume->SetCollisionResponseToAllChannels(ECR_Ignore);
	HitVolume->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	HitVolume->SetHiddenInGame(true);
}

void ATVRemoteActor::Interact(AActor* Interactor)
{
	ADetectiveCharacter* Detective = Cast<ADetectiveCharacter>(Interactor);
	if (Detective && TV.IsValid() && TV->IsAskingForCode())
	{
		Detective->BeginCodeEntry(this);
	}
}

FText ATVRemoteActor::GetInteractPrompt(const AActor* /*Interactor*/) const
{
	// A tool, not a puzzle: nothing to do with it until the set asks for something.
	if (TV.IsValid() && TV->IsAskingForCode())
	{
		return NSLOCTEXT("FinaleTV", "RemotePrompt", "[E] Use the remote");
	}
	return FText::GetEmpty();
}

void ATVRemoteActor::SetCodeDigits(const TArray<int32>& InDigits)
{
	Digits = InDigits;
	Digits.SetNumZeroed(4);
}

bool ATVRemoteActor::SubmitCode(const TArray<int32>& InDigits, ADetectiveCharacter* /*By*/)
{
	SetCodeDigits(InDigits);
	return TV.IsValid() && TV->SubmitCode(Digits);
}

void AFinaleTVActor::HoldRecording(bool bHold)
{
	if (State != EFinaleTVState::Playing || !MediaPlayer)
	{
		return;
	}
	if (bHold)
	{
		MediaPlayer->Pause();
	}
	else
	{
		MediaPlayer->Play();
	}
}
