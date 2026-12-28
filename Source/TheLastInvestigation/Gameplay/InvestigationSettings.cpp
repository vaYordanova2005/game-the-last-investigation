#include "InvestigationSettings.h"
#include "AudioDevice.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "RHIStats.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"

namespace
{
	bool SettingsForShot()
	{
		FString Seconds;
		return FParse::Value(FCommandLine::Get(), TEXT("-RoomShot="), Seconds);
	}

	void SettingsConsole(const TCHAR* Name, float Value)
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Var->Set(Value, ECVF_SetByConsole);
		}
	}
}

UInvestigationSettings& UInvestigationSettings::Get()
{
	UInvestigationSettings* Settings = GEngine ? Cast<UInvestigationSettings>(GEngine->GetGameUserSettings()) : nullptr;
	return Settings ? *Settings : *GetMutableDefault<UInvestigationSettings>();
}

void UInvestigationSettings::ResetGame()
{
	MasterVolume = StormVolume = HorrorVolume = 1.f;
	Brightness = 0.5f;
	MouseSensitivity = 1.f;
	bInvertMouse = bHoldToCrouch = bLargeThoughts = false;
	GraphicsLevel = -1;
}

void UInvestigationSettings::SetToDefaults()
{
	Super::SetToDefaults();
	ResetGame();
}

void UInvestigationSettings::LoadSettings(bool bForceReload)
{
	Super::LoadSettings(bForceReload);
	if (SettingsForShot())
	{
		ResetGame();
	}
	// The file can be edited by hand.
	MasterVolume = FMath::Clamp(MasterVolume, 0.f, 1.f);
	StormVolume = FMath::Clamp(StormVolume, 0.f, 1.f);
	HorrorVolume = FMath::Clamp(HorrorVolume, 0.f, 1.f);
	Brightness = FMath::Clamp(Brightness, 0.f, 1.f);
	MouseSensitivity = FMath::Clamp(MouseSensitivity, 0.25f, 4.f);
	GraphicsLevel = FMath::Clamp(GraphicsLevel, -1, 2);
}

EGraphicsLevel UInvestigationSettings::GetGraphicsLevel() const
{
	// -FullQuality leaves everything up, -Graphics=<0|1|2> tries a level: neither is kept.
	int32 Level = GraphicsLevel;
	if (FParse::Param(FCommandLine::Get(), TEXT("FullQuality")))
	{
		Level = static_cast<int32>(EGraphicsLevel::High);
	}
	else if (Level < 0 && !FParse::Value(FCommandLine::Get(), TEXT("-Graphics="), Level))
	{
		// A small graphics card (three gigabytes of its own or less) starts a level down.
		FTextureMemoryStats Card;
		RHIGetTextureMemoryStats(Card);
		const bool bSmall = Card.DedicatedVideoMemory > 0 && Card.DedicatedVideoMemory <= 3ll * 1024 * 1024 * 1024;
		Level = static_cast<int32>(bSmall ? EGraphicsLevel::Medium : EGraphicsLevel::High);
	}
	return static_cast<EGraphicsLevel>(FMath::Clamp(Level, 0, 2));
}

void UInvestigationSettings::ApplyGraphics() const
{
	// What costs most and shows least: the resolution the frame is made at before it is scaled up, the
	// antialiasing, and the fog's cells. Lights, shadows and the bounce are the same on every level.
	// High is the engine's and DefaultEngine.ini's own; Medium takes the kitchen from 8 frames a
	// second to 21 on the user's MX250, with the windows' portals (AStormWindowActor::ChoosePortals).
	struct FLevel { float Antialiasing, Resolution, FogPixels, FogSlices; };
	static const FLevel Levels[] = { { 1.f, 58.f, 14.f, 72.f }, { 1.f, 75.f, 10.f, 96.f }, { 3.f, 0.f, 6.f, 160.f } };
	const int32 Index = static_cast<int32>(GetGraphicsLevel());
	const FLevel& Level = Levels[Index];
	SettingsConsole(TEXT("sg.AntiAliasingQuality"), Level.Antialiasing);
	SettingsConsole(TEXT("r.ScreenPercentage"), Level.Resolution);
	SettingsConsole(TEXT("r.VolumetricFog.GridPixelSize"), Level.FogPixels);
	SettingsConsole(TEXT("r.VolumetricFog.GridSizeZ"), Level.FogSlices);
	UE_LOG(LogTemp, Log, TEXT("Settings: graphics level %d"), Index);
}

void UInvestigationSettings::ApplyGame()
{
	if (GEngine)
	{
		if (FAudioDeviceHandle Audio = GEngine->GetMainAudioDevice())
		{
			Audio->SetTransientPrimaryVolume(FMath::Square(MasterVolume));
		}
	}
	OnChanged.Broadcast();
}

bool UInvestigationSettings::IsFullscreen()
{
	// The window's own word for it: the command line can have opened it otherwise than the file says.
	const TSharedPtr<SWindow> Window = GEngine && GEngine->GameViewport ? GEngine->GameViewport->GetWindow() : nullptr;
	return Window.IsValid() && Window->GetWindowMode() != EWindowMode::Windowed;
}

TArray<FIntPoint> UInvestigationSettings::GetWindowSizes()
{
	const FIntPoint Desktop = Get().GetDesktopResolution();
	TArray<FIntPoint> Sizes;
	for (const FIntPoint& Size : { FIntPoint(1280, 720), FIntPoint(1366, 768), FIntPoint(1600, 900), FIntPoint(1920, 1080), FIntPoint(2560, 1440) })
	{
		if (Sizes.IsEmpty() || (Size.X < Desktop.X && Size.Y < Desktop.Y))
		{
			Sizes.Add(Size);
		}
	}
	return Sizes;
}

void UInvestigationSettings::ApplyDisplay(bool bFullscreen, const FIntPoint& Size)
{
	SetFullscreenMode(bFullscreen ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
	SetScreenResolution(bFullscreen ? GetDesktopResolution() : Size);
	ApplyResolutionSettings(/*bCheckForCommandLineOverrides*/ false);
	ConfirmVideoMode();
}

void UInvestigationSettings::MarkFinaleSeen()
{
	if (!bFinaleSeen)
	{
		bFinaleSeen = true;
		SaveSettings();
		UE_LOG(LogTemp, Log, TEXT("Settings: the game is finished, the house is open"));
	}
}

bool UInvestigationSettings::IsHouseOpen() const
{
	return bFinaleSeen || FParse::Param(FCommandLine::Get(), TEXT("FinaleSeen"));
}

void UInvestigationSettings::SaveSettings()
{
	if (!SettingsForShot())
	{
		Super::SaveSettings();
	}
}
