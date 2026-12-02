#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/SlateWrapperTypes.h"
#include "Layout/Margin.h"
#include "Widgets/Layout/Anchors.h"
#include "Types/SlateEnums.h"
#include "Framework/Text/TextLayout.h"
#include "Core/TldmTypes.h"
#include "TldmScreen.generated.h"

class ATldmPlayerController;
class UTldmGameInstance;
class UTextBlock;
class UBorder;
class UButton;
class UVerticalBox;
class UHorizontalBox;
class UVerticalBoxSlot;
class UHorizontalBoxSlot;
class UCanvasPanel;
class UCanvasPanelSlot;
class USizeBox;
class USpacer;
class UOverlay;
class UScrollBox;
class UImage;
class UTldmTouchPad;

/**
 * UMG buttons only accept UFUNCTION delegates, which cannot capture data.
 * This proxy turns a C++ lambda into a UFUNCTION target, so one card button
 * can say "open exhibit 2" without writing a separate handler per button.
 */
UCLASS()
class TLDM_AR_API UTldmClickProxy : public UObject
{
	GENERATED_BODY()

public:
	TFunction<void()> OnClick;
	TFunction<void(const FText&)> OnText;

	UFUNCTION() void HandleClick() { if (OnClick) { OnClick(); } }
	UFUNCTION() void HandleTextChanged(const FText& Text) { if (OnText) { OnText(Text); } }
};

/**
 * Base for every page. Each page builds its UMG widget tree in C++ (BuildUI)
 * instead of a Widget Blueprint. That keeps all UI in text files, so the team can
 * review and merge UI changes in Git without binary .uasset conflicts.
 */
UCLASS(Abstract)
class TLDM_AR_API UTldmScreen : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Must be called before AddToViewport. */
	void InitScreen(ATldmPlayerController* InController);

	/**
	 * Page transitions, animated in NativeTick with an ease-out curve (no Widget Blueprint animations needed).
	 * PlayExit removes the page from the viewport when it finishes.
	 */
	void PlayEnter(ETldmTransition Transition);
	void PlayExit(ETldmTransition Transition);
	bool IsExiting() const { return bExiting; }

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Fill the root canvas. Called once, the first time the widget is shown. */
	virtual void BuildUI(UCanvasPanel* Root) {}

	ATldmPlayerController* GetAppController() const { return AppController; }
	UTldmGameInstance* GetTldmGameInstance() const;

	// ---- Builders -------------------------------------------------------
	UTextBlock* MakeText(const FString& Text, int32 Size, const FLinearColor& Color, bool bBold = false, bool bWrap = true,
		ETextJustify::Type Justify = ETextJustify::Left);
	UBorder* MakeBox(const FLinearColor& Background, float Radius, const FMargin& InPadding, UWidget* Content = nullptr);
	UBorder* MakeOutlineBox(const FLinearColor& Background, const FLinearColor& Outline, float Radius, const FMargin& InPadding, UWidget* Content = nullptr);
	UButton* MakeButton(UWidget* Content, const FLinearColor& Background, float Radius, const FMargin& InPadding, TFunction<void()> OnClick);
	UButton* MakeTextButton(const FString& Label, int32 Size, const FLinearColor& Background, const FLinearColor& Foreground,
		const FMargin& InPadding, float Radius, TFunction<void()> OnClick);
	/** White PNG icon from Content/UI/Icons, tinted. Returns null if the icon file is missing. */
	UImage* MakeIcon(const FString& Icon, float Size, const FLinearColor& Color);
	/**
	 * Button with an icon and an optional label. bStacked puts the icon above the label (dock, tab bar);
	 * otherwise the icon sits left of the label.
	 */
	UButton* MakeIconButton(const FString& Icon, const FString& Label, int32 FontSize, float IconSize,
		const FLinearColor& Background, const FLinearColor& Foreground, const FMargin& InPadding, float Radius,
		TFunction<void()> OnClick, bool bStacked = false);
	UVerticalBox* MakeVBox();
	UHorizontalBox* MakeHBox();
	USizeBox* MakeSizeBox(UWidget* Content, float Width = 0.f, float Height = 0.f);
	USpacer* MakeSpacer(float Width, float Height);
	UOverlay* MakeOverlay();
	UTldmTouchPad* MakeTouchPad();

	UVerticalBoxSlot* AddV(UVerticalBox* Box, UWidget* Child, const FMargin& InPadding = FMargin(0.f),
		EHorizontalAlignment HAlign = HAlign_Fill, bool bFill = false);
	UHorizontalBoxSlot* AddH(UHorizontalBox* Box, UWidget* Child, const FMargin& InPadding = FMargin(0.f),
		bool bFill = false, EVerticalAlignment VAlign = VAlign_Center);
	UCanvasPanelSlot* AddToCanvas(UCanvasPanel* Canvas, UWidget* Child, const FAnchors& Anchors, const FMargin& Offsets,
		const FVector2D& Alignment = FVector2D::ZeroVector, bool bAutoSize = false);
	void AddToOverlay(UOverlay* Overlay, UWidget* Child, EHorizontalAlignment HAlign, EVerticalAlignment VAlign,
		const FMargin& InPadding = FMargin(0.f));

	// ---- Page scaffolding ----------------------------------------------
	/** Full-screen background plus a safe-area column. Returns the column. */
	UVerticalBox* MakePageColumn(UCanvasPanel* Root, const FLinearColor& Background);
	/** Scroll area that fills the column. Returns the inner column for content. */
	UVerticalBox* MakeScrollContent(UVerticalBox* Column, const FMargin& InPadding);
	/** Bottom navigation: Home, Collection, About. */
	UWidget* MakeTabBar(ETldmScreen Active);
	UWidget* MakeChip(const FString& Label, const FLinearColor& Background, const FLinearColor& Foreground, int32 Size = 20);
	UWidget* MakeIconChip(const FString& Icon, const FString& Label, const FLinearColor& Background, const FLinearColor& Foreground, int32 Size = 20);
	/** Icon centred in a rounded square (Radius = BoxSize / 2 gives a circle). */
	UWidget* MakeIconBadge(const FString& Icon, float IconSize, float BoxSize, float Radius, const FLinearColor& Background, const FLinearColor& Foreground);
	/** Small brass overline above a bold title. Optional action link on the right. */
	UWidget* MakeSectionHeader(const FString& Overline, const FString& Title, const FString& ActionLabel = FString(), TFunction<void()> OnAction = nullptr);
	/**
	 * Segmented control: equal-width options inside one outlined bar, hairline dividers between them,
	 * the selected option filled. Icons are optional (pass an empty string).
	 */
	UWidget* MakeSegmented(const TArray<FString>& Icons, const TArray<FString>& Labels, int32 Selected, TFunction<void(int32)> OnSelect);
	/** Icon badge + title + body, used for tips and how-to rows. */
	UWidget* MakeInfoRow(const FString& Icon, const FString& Title, const FString& Body);

	UPROPERTY()
	TObjectPtr<ATldmPlayerController> AppController;

	UPROPERTY()
	TArray<TObjectPtr<UTldmClickProxy>> Proxies;

private:
	void ApplyTransition(float Alpha);

	ETldmTransition ActiveTransition = ETldmTransition::None;
	float TransitionTime = -1.f;   // < 0 means no transition running
	bool bExiting = false;
};
