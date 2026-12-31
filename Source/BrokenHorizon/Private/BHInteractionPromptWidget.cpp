#include "BHInteractionPromptWidget.h"

#include "BHFieldKitLayout.h"
#include "BHUIStyle.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SWidget.h"

TSharedRef<SWidget> UBHInteractionPromptWidget::RebuildWidget()
{
    if (!WidgetTree || !WidgetTree->RootWidget || !InteractionText)
    {
        BuildNativeLayout();
    }

    return Super::RebuildWidget();
}

void UBHInteractionPromptWidget::NativeConstruct()
{
    Super::NativeConstruct();

    const FText PendingText = ActiveText;
    const bool bHadPendingText = bHasActiveText && !PendingText.IsEmpty();

    if (!WidgetTree || !WidgetTree->RootWidget || !InteractionText)
    {
        BuildNativeLayout();
    }

    BHUIStyle::Apply(*this, EBHUIStyleContext::Gameplay);
    if (bHadPendingText)
    {
        ActiveText = PendingText;
        bHasActiveText = true;

        if (InteractionText)
        {
            InteractionText->SetText(PendingText);
            InteractionText->SetVisibility(ESlateVisibility::Visible);
            InteractionText->SetRenderOpacity(1.0f);
        }

        SetVisibility(ESlateVisibility::Visible);
        SetRenderOpacity(1.0f);
        Invalidate(EInvalidateWidgetReason::Paint);
    }
    else
    {
        ActiveText = FText::GetEmpty();
        bHasActiveText = false;

        if (InteractionText)
        {
            InteractionText->SetText(FText::GetEmpty());
        }

        SetVisibility(ESlateVisibility::Collapsed);
    }

    UE_LOG(
        LogTemp,
        Display,
        TEXT(
            "BH_INTERACTION_PROMPT_READY_NATIVE text_widget=%d"
        ),
        InteractionText != nullptr ? 1 : 0
    );
}

void UBHInteractionPromptWidget::BuildNativeLayout()
{
    if (!WidgetTree)
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("BH_INTERACTION_PROMPT_LAYOUT_FAILED widget_tree=0")
        );
        return;
    }

    UCanvasPanel* NativeRoot = WidgetTree->ConstructWidget<UCanvasPanel>(
        UCanvasPanel::StaticClass(),
        TEXT("NativeInteractionPromptRoot")
    );
    UBorder* NativeBorder = WidgetTree->ConstructWidget<UBorder>(
        UBorder::StaticClass(),
        TEXT("NativeInteractionPromptBorder")
    );
    UTextBlock* NativeText = WidgetTree->ConstructWidget<UTextBlock>(
        UTextBlock::StaticClass(),
        TEXT("NativeInteractionPromptText")
    );

    if (!NativeRoot || !NativeBorder || !NativeText)
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT(
                "BH_INTERACTION_PROMPT_LAYOUT_FAILED "
                "root=%d border=%d text=%d"
            ),
            NativeRoot != nullptr ? 1 : 0,
            NativeBorder != nullptr ? 1 : 0,
            NativeText != nullptr ? 1 : 0
        );
        return;
    }

    const bool bField = IsValid(GetWorld()) && GetWorld()->GetMapName().EndsWith(TEXT("L_FirstLight_Graybox"));
    bFitFieldPrompt = bField;
    NativeBorder->SetPadding(bField ? FMargin(15.0f, 6.0f) : FMargin(24.0f, 14.0f));
    if (bField)
    {
        NativeBorder->SetBrushColor(FLinearColor(0.24f, 0.26f, 0.25f, 0.96f));
    }
    NativeBorder->SetHorizontalAlignment(HAlign_Fill);
    NativeBorder->SetVerticalAlignment(VAlign_Center);

    FSlateBrush BackgroundBrush =
        *FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
    BackgroundBrush.TintColor = FSlateColor(FLinearColor(
        0.018f,
        0.024f,
        0.026f,
        0.94f
    ));
    NativeBorder->SetBrush(BackgroundBrush);

    FSlateFontInfo Font = NativeText->GetFont();
    Font.TypefaceFontName = TEXT("Bold");
    Font.Size = bField ? 18 : 20;
    NativeText->SetFont(Font);
    NativeText->SetJustification(ETextJustify::Center);
    NativeText->SetWrapTextAt(bField ? 600.0f : 712.0f);
    NativeText->SetAutoWrapText(!bField);
    NativeText->SetColorAndOpacity(FSlateColor(BHUIStyle::Gold));
    NativeText->SetShadowOffset(FVector2D(2.0f, 2.0f));
    NativeText->SetShadowColorAndOpacity(
        FLinearColor(0.0f, 0.0f, 0.0f, 0.9f)
    );

    NativeBorder->SetContent(NativeText);
    UCanvasPanelSlot* PromptSlot = NativeRoot->AddChildToCanvas(
        NativeBorder
    );
    if (!PromptSlot)
    {
        UE_LOG(
            LogTemp,
            Error,
            TEXT("BH_INTERACTION_PROMPT_LAYOUT_FAILED canvas_slot=0")
        );
        return;
    }

    PromptSlot->SetAnchors(FAnchors(0.5f, bField ? 0.5f : 0.42f));
    PromptSlot->SetAlignment(FVector2D(0.5f, 0.5f));
    PromptSlot->SetPosition(FVector2D::ZeroVector);
    if (bField) { PromptSlot->SetAutoSize(true); }
    else { PromptSlot->SetSize(FVector2D(760.0f, 96.0f)); }

    WidgetTree->RootWidget = NativeRoot;
    InteractionText = NativeText;
}

void UBHInteractionPromptWidget::SetInteractionText(
    const FText& NewText
)
{
    if (NewText.IsEmpty())
    {
        ClearInteractionText();
        return;
    }

    // Size the active prompt in viewport units. Its own canvas has a fixed
    // width, and the parent scales the border when the HUD setting changes.
    if (bFitFieldPrompt && IsValid(InteractionText))
    {
        const float DPI = FMath::Max(0.01f, UWidgetLayoutLibrary::GetViewportScale(this));
        const float ViewWidth = UWidgetLayoutLibrary::GetViewportSize(this).X / DPI;
        const float Wrap = FBHFieldKitLayout::PromptWidth(ViewWidth, BHUIStyle::GetHUDScale(*this));
        if (ViewWidth > 0.f && !FMath::IsNearlyEqual(InteractionText->GetWrapTextAt(), Wrap))
        {
            InteractionText->SetWrapTextAt(Wrap);
        }
    }

    // The trace runs every frame. Formatted prompts can have different
    // FText histories but the same displayed action. Repaint if the action
    // changes or the HUD was hidden while the player kept aiming at it.
    if (bHasActiveText && IsValid(InteractionText) &&
        GetVisibility() == ESlateVisibility::Visible && InteractionText->GetVisibility() == ESlateVisibility::Visible &&
        GetRenderOpacity() == 1.0f && InteractionText->GetRenderOpacity() == 1.0f &&
        ActiveText.ToString().Equals(NewText.ToString(), ESearchCase::CaseSensitive))
    {
        return;
    }

    ActiveText = NewText;
    bHasActiveText = true;

    if (!InteractionText)
    {
        BuildNativeLayout();
    }

    if (!InteractionText)
    {
        return;
    }

    InteractionText->SetText(NewText);
    InteractionText->SetVisibility(ESlateVisibility::Visible);
    InteractionText->SetRenderOpacity(1.0f);
    SetVisibility(ESlateVisibility::Visible);
    SetRenderOpacity(1.0f);
    Invalidate(EInvalidateWidgetReason::Paint);

    UE_LOG(
        LogTemp,
        Display,
        TEXT("BH_INTERACTION_PROMPT_TEXT text=%s"),
        *NewText.ToString()
    );
}

void UBHInteractionPromptWidget::ClearInteractionText()
{
    if (!bHasActiveText && GetVisibility() == ESlateVisibility::Collapsed) { return; }

    ActiveText = FText::GetEmpty();
    bHasActiveText = false;

    if (InteractionText)
    {
        InteractionText->SetText(FText::GetEmpty());
    }

    SetVisibility(ESlateVisibility::Collapsed);
    Invalidate(EInvalidateWidgetReason::Paint);
}
