#include "UI/TldmScreen.h"
#include "UI/TldmTouchPad.h"
#include "AR/TldmColors.h"
#include "Core/TldmPlayerController.h"
#include "Core/TldmGameInstance.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SafeZone.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Styling/SlateTypes.h"

namespace
{
	/** Radius at or above this means "pill": fully rounded ends whatever the widget's height. */
	constexpr float PillRadius = 999.f;

	/**
	 * A huge fixed corner radius (larger than half the widget) draws nothing on some mobile GPUs,
	 * which is why pills vanished on the phone. HalfHeightRadius asks Slate for a true pill instead.
	 */
	void MakePill(FSlateBrush& Brush)
	{
		Brush.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
	}

	FSlateBrush MakeBrush(const FLinearColor& Color, float Radius)
	{
		if (Radius <= 0.f)
		{
			return FSlateColorBrush(Color);
		}
		FSlateBrush Brush = FSlateRoundedBoxBrush(Color, Radius >= PillRadius ? 0.f : Radius);
		if (Radius >= PillRadius)
		{
			MakePill(Brush);
		}
		return Brush;
	}

	FLinearColor Darken(const FLinearColor& Color, float Factor)
	{
		return FLinearColor(Color.R * Factor, Color.G * Factor, Color.B * Factor, Color.A);
	}
}

void UTldmScreen::InitScreen(ATldmPlayerController* InController)
{
	AppController = InController;
}

namespace
{
	constexpr float TransitionSeconds = 0.28f;
	constexpr float SlideDistance = 80.f;
	constexpr float RiseDistance = 36.f;

	float EaseOutCubic(float T)
	{
		const float U = 1.f - FMath::Clamp(T, 0.f, 1.f);
		return 1.f - U * U * U;
	}
}

void UTldmScreen::PlayEnter(ETldmTransition Transition)
{
	ActiveTransition = Transition;
	bExiting = false;
	if (Transition == ETldmTransition::None || Transition == ETldmTransition::Auto)
	{
		TransitionTime = -1.f;
		ApplyTransition(1.f);
		return;
	}
	TransitionTime = 0.f;
	ApplyTransition(0.f);
}

void UTldmScreen::PlayExit(ETldmTransition Transition)
{
	// An exiting page must not take taps meant for the page that replaces it.
	SetVisibility(ESlateVisibility::HitTestInvisible);
	ActiveTransition = Transition;
	bExiting = true;
	if (Transition == ETldmTransition::None || Transition == ETldmTransition::Auto)
	{
		RemoveFromParent();
		return;
	}
	TransitionTime = 0.f;
}

void UTldmScreen::ApplyTransition(float Alpha)
{
	// Alpha 0 -> 1 is the progress of the current enter or exit.
	const float Eased = EaseOutCubic(Alpha);
	const float Visible = bExiting ? 1.f - Eased : Eased;
	SetRenderOpacity(Visible);

	FVector2D Offset = FVector2D::ZeroVector;
	switch (ActiveTransition)
	{
	case ETldmTransition::SlideForward:
		// Enter from the right, leave to the left.
		Offset.X = bExiting ? -SlideDistance * 0.5f * Eased : SlideDistance * (1.f - Eased);
		break;
	case ETldmTransition::SlideBack:
		Offset.X = bExiting ? SlideDistance * 0.5f * Eased : -SlideDistance * (1.f - Eased);
		break;
	case ETldmTransition::Rise:
		Offset.Y = bExiting ? 0.f : RiseDistance * (1.f - Eased);
		break;
	default:
		break;
	}
	SetRenderTranslation(Offset);
}

void UTldmScreen::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (TransitionTime < 0.f)
	{
		return;
	}
	TransitionTime += InDeltaTime;
	const float Alpha = TransitionTime / TransitionSeconds;
	ApplyTransition(Alpha);
	if (Alpha >= 1.f)
	{
		TransitionTime = -1.f;
		if (bExiting)
		{
			RemoveFromParent();
		}
	}
}

UTldmGameInstance* UTldmScreen::GetTldmGameInstance() const
{
	return AppController ? AppController->GetTldmGameInstance() : nullptr;
}

TSharedRef<SWidget> UTldmScreen::RebuildWidget()
{
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (!WidgetTree->RootWidget)
	{
		UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
		BuildUI(Root);
	}
	return Super::RebuildWidget();
}

// ---------------------------------------------------------------------------
// Builders
// ---------------------------------------------------------------------------

UTextBlock* UTldmScreen::MakeText(const FString& Text, int32 Size, const FLinearColor& Color, bool bBold, bool bWrap, ETextJustify::Type Justify)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(FText::FromString(Text));
	FSlateFontInfo Font = Block->GetFont();
	Font.Size = Size;
	Font.TypefaceFontName = bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular"));
	Block->SetFont(Font);
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetJustification(Justify);
	Block->SetAutoWrapText(bWrap);
	return Block;
}

UBorder* UTldmScreen::MakeBox(const FLinearColor& Background, float Radius, const FMargin& InPadding, UWidget* Content)
{
	UBorder* Box = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Box->SetBrush(MakeBrush(Background, Radius));
	Box->SetPadding(InPadding);
	if (Content)
	{
		Box->SetContent(Content);
	}
	return Box;
}

UBorder* UTldmScreen::MakeOutlineBox(const FLinearColor& Background, const FLinearColor& Outline, float Radius, const FMargin& InPadding, UWidget* Content)
{
	UBorder* Box = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	FSlateBrush Brush = FSlateRoundedBoxBrush(Background, Radius >= PillRadius ? 0.f : Radius, Outline, 2.f);
	if (Radius >= PillRadius)
	{
		MakePill(Brush);
	}
	Box->SetBrush(Brush);
	Box->SetPadding(InPadding);
	if (Content)
	{
		Box->SetContent(Content);
	}
	return Box;
}

UButton* UTldmScreen::MakeButton(UWidget* Content, const FLinearColor& Background, float Radius, const FMargin& InPadding, TFunction<void()> OnClick)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());

	const FSlateBrush Normal = MakeBrush(Background, Radius);
	const FSlateBrush Pressed = MakeBrush(Background.A > 0.f ? Darken(Background, 0.82f) : FLinearColor(1.f, 1.f, 1.f, 0.08f), Radius);
	FButtonStyle Style;
	Style.SetNormal(Normal);
	Style.SetHovered(Normal);
	Style.SetPressed(Pressed);
	Style.SetDisabled(Normal);
	Style.SetNormalPadding(FMargin(0.f));
	Style.SetPressedPadding(FMargin(0.f));
	Button->SetStyle(Style);

	// PreciseTap: a drag that starts on a button scrolls the page instead of clicking.
	Button->SetTouchMethod(EButtonTouchMethod::PreciseTap);

	if (Content)
	{
		if (UButtonSlot* NewSlot = Cast<UButtonSlot>(Button->AddChild(Content)))
		{
			NewSlot->SetPadding(InPadding);
			NewSlot->SetHorizontalAlignment(HAlign_Fill);
			NewSlot->SetVerticalAlignment(VAlign_Center);
		}
	}

	UTldmClickProxy* Proxy = NewObject<UTldmClickProxy>(this);
	Proxy->OnClick = MoveTemp(OnClick);
	Proxies.Add(Proxy);
	Button->OnClicked.AddDynamic(Proxy, &UTldmClickProxy::HandleClick);
	return Button;
}

UButton* UTldmScreen::MakeTextButton(const FString& Label, int32 Size, const FLinearColor& Background, const FLinearColor& Foreground,
	const FMargin& InPadding, float Radius, TFunction<void()> OnClick)
{
	UTextBlock* Text = MakeText(Label, Size, Foreground, true, false, ETextJustify::Center);
	return MakeButton(Text, Background, Radius, InPadding, MoveTemp(OnClick));
}

UImage* UTldmScreen::MakeIcon(const FString& Icon, float Size, const FLinearColor& Color)
{
	if (Icon.IsEmpty())
	{
		return nullptr;
	}
	UTldmGameInstance* GI = GetTldmGameInstance();
	UTexture2D* Texture = GI ? GI->GetIcon(Icon) : nullptr;
	if (!Texture)
	{
		return nullptr; // An empty brush would draw a white square, so show nothing instead.
	}
	UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	FSlateBrush Brush;
	Brush.SetResourceObject(Texture);
	Brush.ImageSize = FVector2D(Size, Size);
	Brush.TintColor = FSlateColor(Color);
	Image->SetBrush(Brush);
	return Image;
}

UButton* UTldmScreen::MakeIconButton(const FString& Icon, const FString& Label, int32 FontSize, float IconSize,
	const FLinearColor& Background, const FLinearColor& Foreground, const FMargin& InPadding, float Radius,
	TFunction<void()> OnClick, bool bStacked)
{
	UImage* IconImage = MakeIcon(Icon, IconSize, Foreground);
	UTextBlock* Text = Label.IsEmpty() ? nullptr : MakeText(Label, FontSize, Foreground, true, false, ETextJustify::Center);

	UWidget* Content = nullptr;
	if (bStacked)
	{
		UVerticalBox* Box = MakeVBox();
		if (IconImage) { AddV(Box, IconImage, FMargin(0.f), HAlign_Center); }
		if (Text) { AddV(Box, Text, FMargin(0.f, IconImage ? 6.f : 0.f, 0.f, 0.f), HAlign_Center); }
		Content = Box;
	}
	else
	{
		UHorizontalBox* Box = MakeHBox();
		if (IconImage) { AddH(Box, IconImage); }
		if (Text) { AddH(Box, Text, FMargin(IconImage ? 12.f : 0.f, 0.f, 0.f, 0.f)); }
		Content = Box;
	}

	UButton* Button = MakeButton(Content, Background, Radius, InPadding, MoveTemp(OnClick));
	if (UButtonSlot* ButtonSlot = Cast<UButtonSlot>(Content->Slot))
	{
		ButtonSlot->SetHorizontalAlignment(HAlign_Center);
	}
	return Button;
}

UVerticalBox* UTldmScreen::MakeVBox()
{
	return WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
}

UHorizontalBox* UTldmScreen::MakeHBox()
{
	return WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
}

USizeBox* UTldmScreen::MakeSizeBox(UWidget* Content, float Width, float Height)
{
	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	if (Width > 0.f) { Box->SetWidthOverride(Width); }
	if (Height > 0.f) { Box->SetHeightOverride(Height); }
	if (Content) { Box->AddChild(Content); }
	return Box;
}

USpacer* UTldmScreen::MakeSpacer(float Width, float Height)
{
	USpacer* Spacer = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass());
	Spacer->SetSize(FVector2D(Width, Height));
	return Spacer;
}

UOverlay* UTldmScreen::MakeOverlay()
{
	return WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
}

UTldmTouchPad* UTldmScreen::MakeTouchPad()
{
	return CreateWidget<UTldmTouchPad>(this, UTldmTouchPad::StaticClass());
}

UVerticalBoxSlot* UTldmScreen::AddV(UVerticalBox* Box, UWidget* Child, const FMargin& InPadding, EHorizontalAlignment HAlign, bool bFill)
{
	UVerticalBoxSlot* NewSlot = Box->AddChildToVerticalBox(Child);
	NewSlot->SetPadding(InPadding);
	NewSlot->SetHorizontalAlignment(HAlign);
	if (bFill)
	{
		NewSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	return NewSlot;
}

UHorizontalBoxSlot* UTldmScreen::AddH(UHorizontalBox* Box, UWidget* Child, const FMargin& InPadding, bool bFill, EVerticalAlignment VAlign)
{
	UHorizontalBoxSlot* NewSlot = Box->AddChildToHorizontalBox(Child);
	NewSlot->SetPadding(InPadding);
	NewSlot->SetVerticalAlignment(VAlign);
	if (bFill)
	{
		NewSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}
	return NewSlot;
}

UCanvasPanelSlot* UTldmScreen::AddToCanvas(UCanvasPanel* Canvas, UWidget* Child, const FAnchors& Anchors, const FMargin& Offsets,
	const FVector2D& Alignment, bool bAutoSize)
{
	UCanvasPanelSlot* NewSlot = Canvas->AddChildToCanvas(Child);
	NewSlot->SetAnchors(Anchors);
	NewSlot->SetOffsets(Offsets);
	NewSlot->SetAlignment(Alignment);
	NewSlot->SetAutoSize(bAutoSize);
	return NewSlot;
}

void UTldmScreen::AddToOverlay(UOverlay* Overlay, UWidget* Child, EHorizontalAlignment HAlign, EVerticalAlignment VAlign, const FMargin& InPadding)
{
	UOverlaySlot* NewSlot = Overlay->AddChildToOverlay(Child);
	NewSlot->SetHorizontalAlignment(HAlign);
	NewSlot->SetVerticalAlignment(VAlign);
	NewSlot->SetPadding(InPadding);
}

// ---------------------------------------------------------------------------
// Page scaffolding
// ---------------------------------------------------------------------------

UVerticalBox* UTldmScreen::MakePageColumn(UCanvasPanel* Root, const FLinearColor& Background)
{
	UBorder* BackgroundBox = MakeBox(Background, 0.f, FMargin(0.f));
	AddToCanvas(Root, BackgroundBox, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));

	// Safe zone keeps content clear of notches, punch-hole cameras and gesture bars.
	USafeZone* Safe = WidgetTree->ConstructWidget<USafeZone>(USafeZone::StaticClass());
	AddToCanvas(Root, Safe, FAnchors(0.f, 0.f, 1.f, 1.f), FMargin(0.f));

	UVerticalBox* Column = MakeVBox();
	Safe->AddChild(Column);
	return Column;
}

UVerticalBox* UTldmScreen::MakeScrollContent(UVerticalBox* Column, const FMargin& InPadding)
{
	UScrollBox* Scroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	Scroll->SetScrollBarVisibility(ESlateVisibility::Collapsed);
	AddV(Column, Scroll, FMargin(0.f), HAlign_Fill, true);

	UVerticalBox* Content = MakeVBox();
	if (UScrollBoxSlot* NewSlot = Cast<UScrollBoxSlot>(Scroll->AddChild(Content)))
	{
		NewSlot->SetPadding(InPadding);
	}
	return Content;
}

UWidget* UTldmScreen::MakeTabBar(ETldmScreen Active)
{
	UHorizontalBox* Row = MakeHBox();

	auto AddTab = [this, Row, Active](const FString& Icon, const FString& Label, ETldmScreen Target)
	{
		const bool bActive = (Active == Target);
		const FLinearColor Color = bActive ? TldmColors::Heading() : TldmColors::Muted();

		// The active tab gets a soft pill behind its icon, which reads faster than an underline.
		UWidget* IconWidget = nullptr;
		if (UImage* IconImage = MakeIcon(Icon, 40.f, Color))
		{
			UBorder* Pill = MakeBox(bActive ? TldmColors::BrassTint() : TldmColors::Clear(), 999.f, FMargin(26.f, 6.f), IconImage);
			IconWidget = Pill;
		}
		UVerticalBox* Tab = MakeVBox();
		if (IconWidget)
		{
			AddV(Tab, IconWidget, FMargin(0.f), HAlign_Center);
		}
		AddV(Tab, MakeText(Label, 20, Color, bActive, false, ETextJustify::Center), FMargin(0.f, 6.f, 0.f, 0.f), HAlign_Center);

		ATldmPlayerController* PC = AppController;
		UButton* Button = MakeButton(Tab, TldmColors::Clear(), 0.f, FMargin(0.f, 14.f, 0.f, 12.f),
			[PC, Target]() { if (PC) { PC->ShowScreen(Target); } });
		AddH(Row, Button, FMargin(0.f), true, VAlign_Fill);
	};

	AddTab(TEXT("home"), TEXT("Home"), ETldmScreen::Home);
	AddTab(TEXT("collection"), TEXT("Collection"), ETldmScreen::Collection);
	AddTab(TEXT("info"), TEXT("About"), ETldmScreen::About);

	UVerticalBox* Bar = MakeVBox();
	AddV(Bar, MakeSizeBox(MakeBox(TldmColors::Line(), 0.f, FMargin(0.f)), 0.f, 2.f));
	AddV(Bar, MakeBox(TldmColors::Paper(), 0.f, FMargin(16.f, 0.f), Row));
	return Bar;
}

UWidget* UTldmScreen::MakeChip(const FString& Label, const FLinearColor& Background, const FLinearColor& Foreground, int32 Size)
{
	return MakeBox(Background, 999.f, FMargin(18.f, 8.f), MakeText(Label, Size, Foreground, true, false));
}

UWidget* UTldmScreen::MakeIconChip(const FString& Icon, const FString& Label, const FLinearColor& Background, const FLinearColor& Foreground, int32 Size)
{
	UHorizontalBox* Row = MakeHBox();
	if (UImage* IconImage = MakeIcon(Icon, Size * 1.3f, Foreground))
	{
		AddH(Row, IconImage, FMargin(0.f, 0.f, 8.f, 0.f));
	}
	AddH(Row, MakeText(Label, Size, Foreground, true, false));
	return MakeBox(Background, 999.f, FMargin(16.f, 8.f, 20.f, 8.f), Row);
}

UWidget* UTldmScreen::MakeIconBadge(const FString& Icon, float IconSize, float BoxSize, float Radius, const FLinearColor& Background, const FLinearColor& Foreground)
{
	UBorder* Box = MakeBox(Background, Radius, FMargin(0.f), MakeIcon(Icon, IconSize, Foreground));
	Box->SetHorizontalAlignment(HAlign_Center);
	Box->SetVerticalAlignment(VAlign_Center);
	return MakeSizeBox(Box, BoxSize, BoxSize);
}

UWidget* UTldmScreen::MakeSectionHeader(const FString& Overline, const FString& Title, const FString& ActionLabel, TFunction<void()> OnAction)
{
	UVerticalBox* Text = MakeVBox();
	AddV(Text, MakeText(Overline.ToUpper(), 17, TldmColors::BrassDark(), true, false));
	AddV(Text, MakeText(Title, 32, TldmColors::Heading(), true), FMargin(0.f, 4.f, 0.f, 0.f));

	UHorizontalBox* Row = MakeHBox();
	AddH(Row, Text, FMargin(0.f), true, VAlign_Bottom);
	if (!ActionLabel.IsEmpty() && OnAction)
	{
		UHorizontalBox* Link = MakeHBox();
		AddH(Link, MakeText(ActionLabel, 21, TldmColors::BrassDark(), true, false));
		if (UImage* Arrow = MakeIcon(TEXT("arrow"), 26.f, TldmColors::BrassDark()))
		{
			AddH(Link, Arrow, FMargin(6.f, 0.f, 0.f, 0.f));
		}
		AddH(Row, MakeButton(Link, TldmColors::Clear(), 999.f, FMargin(12.f, 8.f), MoveTemp(OnAction)), FMargin(0.f), false, VAlign_Bottom);
	}
	return Row;
}

UWidget* UTldmScreen::MakeInfoRow(const FString& Icon, const FString& Title, const FString& Body)
{
	UHorizontalBox* Row = MakeHBox();
	AddH(Row, MakeIconBadge(Icon, 34.f, 64.f, 20.f, TldmColors::BrassTint(), TldmColors::BrassDark()), FMargin(0.f), false, VAlign_Top);
	UVerticalBox* Text = MakeVBox();
	AddV(Text, MakeText(Title, 25, TldmColors::Heading(), true));
	AddV(Text, MakeText(Body, 22, TldmColors::Muted()), FMargin(0.f, 4.f, 0.f, 0.f));
	AddH(Row, Text, FMargin(22.f, 0.f, 0.f, 0.f), true, VAlign_Top);
	return Row;
}

UWidget* UTldmScreen::MakeSegmented(const TArray<FString>& Icons, const TArray<FString>& Labels, int32 Selected, TFunction<void(int32)> OnSelect)
{
	UHorizontalBox* Row = MakeHBox();
	for (int32 i = 0; i < Labels.Num(); ++i)
	{
		const bool bActive = (i == Selected);
		const FString Icon = Icons.IsValidIndex(i) ? Icons[i] : FString();
		TFunction<void(int32)> Callback = OnSelect;
		UButton* Segment = MakeIconButton(Icon, Labels[i], 21, 30.f,
			bActive ? TldmColors::Navy() : TldmColors::Clear(), bActive ? TldmColors::White() : TldmColors::Heading(),
			FMargin(8.f, 16.f), 24.f, [Callback, i]() { if (Callback) { Callback(i); } });
		AddH(Row, Segment, FMargin(0.f), true, VAlign_Fill);

		if (i < Labels.Num() - 1)
		{
			const bool bHidden = bActive || (i + 1 == Selected);
			AddH(Row, MakeSizeBox(MakeBox(bHidden ? TldmColors::Clear() : TldmColors::Line(), 0.f, FMargin(0.f)), 2.f, 40.f),
				FMargin(4.f, 0.f), false, VAlign_Center);
		}
	}
	return MakeOutlineBox(TldmColors::Paper(), TldmColors::Line(), 30.f, FMargin(6.f), Row);
}
