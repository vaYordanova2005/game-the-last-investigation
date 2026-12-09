#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"

class ADetectiveCharacter;
class UTexture2D;

/**
 * The notebook lying open in front of him (Tab), after Silent Hill f's journal: an ink drawing of
 * the person on the left page, their name between red corner marks and the page about them in a
 * hand on the right. One spread per page found, in the order found. A readout only: the character
 * turns the pages.
 */
class SNotebook : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SNotebook) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ADetectiveCharacter>, Character)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TWeakObjectPtr<ADetectiveCharacter> Character;

	/** The baked spread (Tools/make_notebook_art.py), loaded off disk like the fonts. */
	TStrongObjectPtr<UTexture2D> SpreadTexture;
	FSlateBrush SpreadBrush;

	/** The drawings, loaded off disk the first time their page is shown. */
	struct FDrawing
	{
		TStrongObjectPtr<UTexture2D> Texture;
		FSlateBrush Brush;
	};
	TMap<FString, TSharedPtr<FDrawing>> Drawings;
	const FSlateBrush* DrawingFor(const TCHAR* Name);
};
