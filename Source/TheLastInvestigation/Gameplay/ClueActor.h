#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InteractableInterface.h"
#include "ExaminableInterface.h"
#include "ClueActor.generated.h"

class USceneComponent;
class UBoxComponent;

/**
 * An object that will be one of the investigation's clues: a photograph, a letter, the stopped
 * clock, the scratched wall. It carries no mesh of its own — the room builds its body out of
 * primitives and props under RootScene — so one class covers every such object without a
 * Blueprint per object.
 *
 * By default it is set dressing and nothing else: no prompt, no text. MakeExaminable turns a small
 * one into something the detective can pick up and turn over in front of his eyes (and, if
 * takeable, keep). Still no clue text (the 09-30 decision): what there is to see is the object.
 */
UCLASS()
class AClueActor : public AActor, public IInteractableInterface, public IExaminableInterface
{
	GENERATED_BODY()

public:
	AClueActor();

	USceneComponent* GetRootScene() const { return RootScene; }

	/**
	 * Call once the body is built: fits an invisible hit volume round it (Visibility only) so the
	 * interaction trace finds it. bTakeable: E keeps it. KeyId: taking it gives the detective that key;
	 * on one that is not takeable, looking at it and putting it back does (the case file, 12-20).
	 */
	void MakeExaminable(bool bInTakeable, FName InKeyId = NAME_None);

	bool IsExaminable() const { return bExaminable; }

	/** MakeSmallCluesExaminable leaves this one as set dressing, however small it is. */
	void SetNeverExamine() { bNeverExamine = true; }

	/** What the inventory calls it and says about it, once taken. */
	void SetItem(const FText& Name, const FText& Line) { ItemName = Name; ItemLine = Line; }

	/**
	 * Writing on its back: a cell of the photo_backs atlas (Tools/make_photo_backs.py, X Y W H in its
	 * 2048 pixels) on a sheet Width x Height at Centre, facing Normal, its top towards Up. Before
	 * MakeExaminable.
	 */
	void WriteOnBack(const FVector4f& Cell, const FVector& Centre, const FVector& Normal, const FVector& Up, float Width, float Height);

	/**
	 * Every clue in the house that is small enough to hold in one hand (its visible bounds under
	 * MaxHalfSize on every axis) and is not furniture (no visible part blocks the pawn) becomes
	 * examinable, not takeable. Rooms that set their own (Room01) are left as they are.
	 */
	static void MakeSmallCluesExaminable(UWorld* World, float MaxHalfSize = 32.f);

	virtual void Interact(AActor* Interactor) override;
	virtual FText GetInteractPrompt(const AActor* Interactor) const override;
	/** Nothing is taken while the house is explored (ExploreMode): it goes back where it was. */
	virtual bool IsTakeable() const override;
	virtual void OnTaken(ADetectiveCharacter* Detective) override;
	virtual FText GetItemName() const override { return ItemName; }
	virtual FText GetItemLine() const override { return ItemLine; }
	virtual bool HasWritingOnBack() const override { return bWritingOnBack; }
	virtual FName GetKeyOnExamine() const override { return bTakeable ? NAME_None : KeyId; }

private:
	UPROPERTY(VisibleAnywhere, Category = "Clue")
	TObjectPtr<USceneComponent> RootScene;

	UPROPERTY()
	TObjectPtr<UBoxComponent> HitVolume;

	bool bExaminable = false;
	bool bTakeable = false;
	bool bNeverExamine = false;
	FName KeyId = NAME_None;
	FText ItemName;
	FText ItemLine;
	bool bWritingOnBack = false;
};
