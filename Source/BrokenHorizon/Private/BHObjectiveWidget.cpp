#include "BHObjectiveWidget.h"

#include "BHUIStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"

namespace
{
void ApplyCompactObjectiveLayout(UBHObjectiveWidget& Widget, UTextBlock* Text)
{
    if (!IsValid(Text))
    {
        return;
    }

    constexpr float PanelWidth = 420.0f;
    constexpr float TextWidth = PanelWidth - 32.0f;
    // Measure with the actual padded width. An automatic second wrap
    // after the prepass would put later objectives outside their panel.
    Text->SetAutoWrapText(false);
    Text->SetWrapTextAt(TextWidth);
    Text->SetJustification(ETextJustify::Left);
    FSlateFontInfo Font = Text->GetFont();
    Font.Size = 16;
    Text->SetFont(Font);
    Text->ForceLayoutPrepass();
    const float Height = FMath::Max(140.0f, FMath::CeilToFloat(Text->GetDesiredSize().Y) + 24.0f);
    Widget.SetDesiredSizeInViewport(FVector2D(460.0f, FMath::Max(190.0f, Height)));
    if (UCanvasPanelSlot* TextSlot =
            Cast<UCanvasPanelSlot>(Text->Slot))
    {
        TextSlot->SetPosition(FVector2D(16.0f, 12.0f));
        TextSlot->SetSize(FVector2D(TextWidth, Height - 24.0f));
    }

    if (IsValid(Widget.WidgetTree))
    {
        Widget.WidgetTree->ForEachWidget([Height](UWidget* Child)
        {
            if (UBorder* Border = Cast<UBorder>(Child))
            {
                FLinearColor Color = Border->GetBrushColor();
                Color.A = FMath::Min(Color.A, 0.58f);
                Border->SetBrushColor(Color);
                Border->SetPadding(FMargin(16.0f, 12.0f));
                if (UCanvasPanelSlot* BorderSlot =
                        Cast<UCanvasPanelSlot>(Border->Slot))
                {
                    BorderSlot->SetSize(FVector2D(PanelWidth, Height));
                }
            }
            else if (USizeBox* SizeBox = Cast<USizeBox>(Child))
            {
                SizeBox->SetWidthOverride(PanelWidth);
                SizeBox->SetHeightOverride(Height);
            }
        });
    }
}
}

void UBHObjectiveWidget::NativeConstruct()
{
    Super::NativeConstruct();

    BHUIStyle::Apply(*this, EBHUIStyleContext::Gameplay);
    ApplyCompactObjectiveLayout(*this, ObjectiveText);
}


void UBHObjectiveWidget::SetObjectiveText(const FText& NewText)
{
    BHUIStyle::Apply(*this, EBHUIStyleContext::Gameplay);

    if (ObjectiveText)
    {
        ObjectiveText->SetText(NewText);
        ApplyCompactObjectiveLayout(*this, ObjectiveText);
    }
}


void UBHObjectiveWidget::SetObjectiveList(
    const TArray<FText>& Completed,
    const FText& Current
)
{
    BHUIStyle::Apply(*this, EBHUIStyleContext::Gameplay);

    if (!ObjectiveText)
    {
        return;
    }

    FString DisplayText = TEXT("OBJECTIVE\n");

    for (const FText& Objective : Completed)
    {
        DisplayText += TEXT("✓ ");
        DisplayText += Objective.ToString();
        DisplayText += TEXT("\n");
    }

    if (!Current.IsEmpty())
    {
        DisplayText += TEXT("→ ");
        DisplayText += Current.ToString();
    }

    ObjectiveText->SetText(
        FText::FromString(DisplayText)
    );
    ApplyCompactObjectiveLayout(*this, ObjectiveText);
}
