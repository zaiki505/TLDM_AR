#pragma once

#include "CoreMinimal.h"
#include "Components/Widget.h"
#include "Styling/SlateTypes.h"
#include "TldmTextField.generated.h"

class SEditableText;

/**
 * Single-line text input with no box of its own, styled from the app palette.
 *
 * The stock UEditableTextBox draws a light grey field and picks its own text colours, which is why the
 * search field looked wrong in dark mode and its text was hard to read. This widget wraps Slate's
 * SEditableText directly, so the page's own rounded box is the only background and the text,
 * hint and caret colours come from TldmColors. It still opens the phone keyboard like any text field.
 */
UCLASS()
class TLDM_AR_API UTldmTextField : public UWidget
{
	GENERATED_BODY()

public:
	/** Set these before the widget is first shown. */
	void Setup(const FText& InHint, float InPx, const FLinearColor& InTextColor, const FLinearColor& InHintColor,
		const FLinearColor& InCaretColor, const FLinearColor& InSelectionColor);

	/** Empties the field. OnChanged is called, as if the visitor had deleted the text. */
	void Clear();

	TFunction<void(const FText&)> OnChanged;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;

private:
	FText Hint;
	float Px = 16.f;   // letter size as on the design sheets
	FLinearColor TextColor = FLinearColor::White;
	FLinearColor HintColor = FLinearColor::Gray;
	FEditableTextStyle Style;
	TSharedPtr<SEditableText> MyText;
};
