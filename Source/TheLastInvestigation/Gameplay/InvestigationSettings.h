#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "InvestigationSettings.generated.h"

/** The Graphics setting. It changes resolution, antialiasing and the fog's cells, never the lighting. */
enum class EGraphicsLevel : int32 { Low, Medium, High };

/**
 * What the player sets in Options (SOptionsMenu), kept in GameUserSettings.ini: the window's own settings
 * are the engine's, the rest is here. Named as the engine's class for them in DefaultEngine.ini. The
 * defaults are the game as it is without any of this. A -RoomShot always runs on the defaults, so that
 * two stills can be compared.
 */
UCLASS(Config = GameUserSettings)
class UInvestigationSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	static UInvestigationSettings& Get();

	virtual void LoadSettings(bool bForceReload = false) override;
	virtual void SetToDefaults() override;
	/** Nothing in a -RoomShot: the engine saves by itself too, and would write the defaults over the player's. */
	virtual void SaveSettings() override;

	/** 0 to 1, as the sliders have them. */
	UPROPERTY(Config) float MasterVolume = 1.f;
	UPROPERTY(Config) float StormVolume = 1.f;
	UPROPERTY(Config) float HorrorVolume = 1.f;
	/** 0.5 is the lighting as it was made. */
	UPROPERTY(Config) float Brightness = 0.5f;
	/** Times the mouse's own speed. */
	UPROPERTY(Config) float MouseSensitivity = 1.f;
	UPROPERTY(Config) bool bInvertMouse = false;
	UPROPERTY(Config) bool bHoldToCrouch = false;
	UPROPERTY(Config) bool bLargeThoughts = false;
	/** An EGraphicsLevel, or -1 until the player picks one: by the graphics card's memory. */
	UPROPERTY(Config) int32 GraphicsLevel = -1;

	/** The game has been finished once: the main menu has "Explore the House" from then on. Not an option, and Options never clears it. */
	UPROPERTY(Config) bool bFinaleSeen = false;
	/** Keeps it. */
	void MarkFinaleSeen();
	/** -FinaleSeen says so without its being true, for trying the menu. */
	bool IsHouseOpen() const;

	/** The rain, the wind and the thunder; and the horror moments: what to multiply their volumes by. */
	float GetStormGain() const { return FMath::Square(StormVolume); }
	float GetHorrorGain() const { return FMath::Square(HorrorVolume); }
	/** Stops to add to the exposure. */
	float GetExposureOffset() const { return (Brightness - 0.5f) * 2.4f; }
	EGraphicsLevel GetGraphicsLevel() const;

	/** Master volume and graphics to the engine, and OnChanged to whatever else has to follow. */
	void ApplyGame();
	void ApplyGraphics() const;
	/** Borderless on the whole screen, or a window of Size. At once. */
	void ApplyDisplay(bool bFullscreen, const FIntPoint& Size);
	static bool IsFullscreen();
	/** The window sizes that fit on this screen, smallest first. */
	static TArray<FIntPoint> GetWindowSizes();

	FSimpleMulticastDelegate OnChanged;

private:
	void ResetGame();
};
