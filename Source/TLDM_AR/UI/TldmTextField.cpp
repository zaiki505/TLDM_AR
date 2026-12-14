#include "UI/TldmTextField.h"
#include "Brushes/SlateColorBrush.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SEditableText.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

void UTldmTextField::Setup(const FText& InHint, int32 InFontSize, const FLinearColor& InTextColor, const FLinearColor& InHintColor,
	const FLinearColor& InCaretColor, const FLinearColor& InSelectionColor)
{
	Hint = InHint;
	FontSize = InFontSize;
	TextColor = InTextColor;
	HintColor = InHintColor;

	Style = FCoreStyle::Get().GetWidgetStyle<FEditableTextStyle>("NormalEditableText");
	Style.SetFont(FCoreStyle::GetDefaultFontStyle("Regular", FontSize));
	Style.SetColorAndOpacity(FSlateColor(TextColor));
	Style.SetCaretImage(FSlateColorBrush(InCaretColor));
	Style.SetBackgroundImageSelected(FSlateColorBrush(InSelectionColor));
}

TSharedRef<SWidget> UTldmTextField::RebuildWidget()
{
	// The hint is drawn as a separate label under the text, so its colour is exactly the palette's
	// muted colour in both themes. It hides as soon as the field holds any text.
	TSharedRef<STextBlock> HintLabel = SNew(STextBlock)
		.Text(Hint)
		.Font(FCoreStyle::GetDefaultFontStyle("Regular", FontSize))
		.ColorAndOpacity(FSlateColor(HintColor))
		.Visibility(EVisibility::HitTestInvisible);
	TWeakPtr<STextBlock> WeakHint = HintLabel;

	MyText = SNew(SEditableText)
		.Style(&Style)
		.Font(FCoreStyle::GetDefaultFontStyle("Regular", FontSize))
		.ColorAndOpacity(FSlateColor(TextColor))
		.ClearKeyboardFocusOnCommit(true)
		.SelectAllTextWhenFocused(false)
		.VirtualKeyboardType(EKeyboardType::Keyboard_Default)
		.OnTextChanged_Lambda([this, WeakHint](const FText& Text)
		{
			if (TSharedPtr<STextBlock> Label = WeakHint.Pin())
			{
				Label->SetVisibility(Text.IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed);
			}
			if (OnChanged)
			{
				OnChanged(Text);
			}
		});

	return SNew(SOverlay)
		+ SOverlay::Slot().VAlign(VAlign_Center)[HintLabel]
		+ SOverlay::Slot().VAlign(VAlign_Center)[MyText.ToSharedRef()];
}

void UTldmTextField::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);
	MyText.Reset();
}
