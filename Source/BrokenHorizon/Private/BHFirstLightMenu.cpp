#include "BHMainMenuWidget.h"

#include "BHFirstLightBackdrop.h"
#include "BHSaveSubsystem.h"
#include "BHUserSettingsSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/NativeWidgetHost.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Styling/CoreStyle.h"

namespace
{
FLinearColor MenuInk(uint32 RGB, float Alpha = 1.f)
{
    auto Color = FLinearColor::FromSRGBColor(FColor(0xff000000 | RGB));
    Color.A = Alpha;
    return Color;
}

void StyleMenuType(UTextBlock& Label, int32 Size, FLinearColor Color, int32 Tracking = 0)
{
    auto Font = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Size);
    Font.LetterSpacing = Tracking;
    Label.SetFont(Font);
    Label.SetShadowOffset(FVector2D::ZeroVector);
    Label.SetColorAndOpacity(FSlateColor(Color));
    Label.SetJustification(ETextJustify::Left);
    Label.SetVisibility(ESlateVisibility::HitTestInvisible);
}

void StyleMenuAction(UButton& Button, bool bPrimary)
{
    const auto Brush = [](FLinearColor Color)
    {
        FSlateBrush Fill = *FCoreStyle::Get().GetBrush(TEXT("WhiteBrush"));
        Fill.TintColor = FSlateColor(Color);
        return Fill;
    };
    FButtonStyle Style = Button.GetStyle();
    Style.Normal = Brush(bPrimary ? MenuInk(0xf5b746) : MenuInk(0x243339, 0.94f));
    Style.Hovered = Brush(bPrimary ? MenuInk(0xffd17b) : MenuInk(0x41555a));
    Style.Pressed = Brush(bPrimary ? MenuInk(0xd39633) : MenuInk(0x15232a));
    Style.Disabled = Brush(bPrimary ? MenuInk(0xa1b0aa) : MenuInk(0x243339, 0.62f));
    Style.NormalPadding = FMargin(24, 0);
    Style.PressedPadding = FMargin(24, 2, 24, 0);
    Button.SetStyle(Style);
    Button.SetBackgroundColor(FLinearColor::White);
    Button.SetColorAndOpacity(FLinearColor::White);
    if (auto* Label = Cast<UTextBlock>(Button.GetContent()))
    {
        StyleMenuType(*Label, bPrimary ? 19 : 16, bPrimary ? MenuInk(0x111b1d) : MenuInk(0xf0f1e8), 60);
        if (auto* Slot = Cast<UButtonSlot>(Label->Slot))
        {
            Slot->SetHorizontalAlignment(HAlign_Left);
            Slot->SetVerticalAlignment(VAlign_Center);
            Slot->SetPadding(FMargin(0));
        }
    }
}
}

void UBHMainMenuWidget::BuildCampaignMenu()
{
    if (!IsValid(WidgetTree) || IsValid(SoloCampaignButton) || !IsValid(ContinueButton) ||
        !IsValid(NewGameButton) || !IsValid(JoinCampaignButton) || !IsValid(SettingsButton) ||
        !IsValid(QuitButton) || !IsValid(SessionStatusText)) { return; }
    auto* Root = Cast<UCanvasPanel>(ContinueButton->GetParent());
    if (!IsValid(Root)) { return; }

    // Preserve the Blueprint's button instances and delegates. Scale the
    // actual controls and their hit areas together on smaller windows.
    auto* Art = WidgetTree->ConstructWidget<UNativeWidgetHost>();
    Art->SetContent(SNew(SBHFirstLightBackdrop));
    Art->SetVisibility(ESlateVisibility::HitTestInvisible);
    auto* Cover = Root->AddChildToCanvas(Art);
    Cover->SetAnchors(FAnchors(0, 0, 1, 1));
    Cover->SetOffsets(FMargin(0));
    Cover->SetZOrder(20);

    auto* Scale = WidgetTree->ConstructWidget<UScaleBox>();
    Scale->SetStretch(EStretch::ScaleToFit);
    Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
    auto* Bounds = WidgetTree->ConstructWidget<USizeBox>();
    Bounds->SetWidthOverride(1600);
    Bounds->SetHeightOverride(900);
    auto* Surface = WidgetTree->ConstructWidget<UCanvasPanel>();
    Bounds->SetContent(Surface);
    auto* Scaled = CastChecked<UScaleBoxSlot>(Scale->AddChild(Bounds));
    Scaled->SetHorizontalAlignment(HAlign_Center);
    Scaled->SetVerticalAlignment(VAlign_Center);

    const auto Place = [Surface](UWidget* Control, double X, double Y, double Width, double Height)
    {
        if (Control->GetParent()) { Control->RemoveFromParent(); }
        auto* Cell = Surface->AddChildToCanvas(Control);
        Cell->SetPosition({X, Y});
        Cell->SetSize({Width, Height});
    };
    const auto Text = [this, &Place](const FText& Words, double X, double Y, double Width,
        double Height, int32 Size, uint32 RGB, int32 Tracking = 0)
    {
        auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
        Label->SetText(Words);
        StyleMenuType(*Label, Size, MenuInk(RGB), Tracking);
        Place(Label, X, Y, Width, Height);
        return Label;
    };
    const auto Rule = [this, &Place](double X, double Y, double Width, double Height, uint32 RGB, float Opacity = 1.f)
    {
        auto* Mark = WidgetTree->ConstructWidget<UImage>();
        Mark->SetBrush(*FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")));
        Mark->SetColorAndOpacity(MenuInk(RGB, Opacity));
        Mark->SetVisibility(ESlateVisibility::HitTestInvisible);
        Place(Mark, X, Y, Width, Height);
    };

    constexpr uint32 Gold = 0xf5b746;
    constexpr uint32 Paper = 0xf2f2e8;
    constexpr uint32 Muted = 0xb3c3bf;
    Rule(96, 68, 100, 7, Gold);
    Rule(203, 68, 19, 7, Gold);
    Rule(229, 68, 7, 7, Gold);
    Text(NSLOCTEXT("BrokenHorizon", "TitleBroken", "BROKEN"), 90, 85, 510, 106, 65, Paper, 22);
    Text(NSLOCTEXT("BrokenHorizon", "TitleHorizon", "HORIZON"), 90, 162, 530, 106, 65, Paper, 22);

    SoloCampaignButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("SoloCampaignButton"));
    auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
    SoloCampaignButton->SetContent(Label);
    SoloCampaignButton->OnClicked.AddUniqueDynamic(this, &UBHMainMenuWidget::HandleSoloClicked);
    const auto Action = [&Place](UButton* Button, double Y, bool bPrimary = false)
    {
        StyleMenuAction(*Button, bPrimary);
        Place(Button, 96, Y, 410, bPrimary ? 75 : 56);
    };
    Action(SoloCampaignButton, 293, true);
    Text(NSLOCTEXT("BrokenHorizon", "MenuMultiplayer", "MULTIPLAYER"), 96, 401, 215, 30, 13, Muted, 170);
    Rule(265, 413, 241, 1, Muted, 0.38f);
    Action(NewGameButton, 436);
    Action(ContinueButton, 500);
    Action(JoinCampaignButton, 564);
    Rule(96, 661, 410, 1, Muted, 0.38f);
    Action(SettingsButton, 701);
    Action(QuitButton, 765);

    Rule(748, 663, 4, 146, Gold);
    SoloCaption = Text(NSLOCTEXT("BrokenHorizon", "CampaignCaption", "SOLO CAMPAIGN"), 780, 656, 720, 30, 13, Gold, 170);
    SoloHeading = Text(NSLOCTEXT("BrokenHorizon", "FirstLightTitle", "FIRST LIGHT"), 778, 686, 720, 58, 30, Paper, 34);
    SoloDetails = Text(FText::GetEmpty(), 780, 748, 720, 110, 16, Muted);
    SoloDetails->SetAutoWrapText(true);
    SoloDetails->SetWrapTextAt(720);

    if (auto* Panel = Cast<UBorder>(SessionStatusText->GetParent()))
    {
        Panel->SetVisibility(ESlateVisibility::Collapsed);
    }
    StyleMenuType(*SessionStatusText, 17, MenuInk(Paper));
    SessionStatusText->SetWrapTextAt(720);
    Place(SessionStatusText, 780, 695, 720, 160);

    auto* Layout = Root->AddChildToCanvas(Scale);
    Layout->SetAnchors(FAnchors(0, 0, 1, 1));
    Layout->SetOffsets(FMargin(0));
    Layout->SetZOrder(21);
}

void UBHMainMenuWidget::RefreshSoloEntry()
{
    if (!IsValid(SoloCampaignButton) || !IsValid(SoloDetails)) { return; }
    auto* Instance = GetGameInstance();
    const auto* Save = Instance ? Instance->GetSubsystem<UBHSaveSubsystem>() : nullptr;
    const auto Info = IsValid(Save) ? Save->GetSoloCampaignSummary() : FBHSoloCampaignSummary();
    bSoloContinue = Info.bExists;
    SoloCampaignButton->SetIsEnabled(!bMenuBusy && Info.bAvailable && IsValid(Save) && !Save->IsSoloCampaign());
    if (auto* Label = Cast<UTextBlock>(SoloCampaignButton->GetContent()))
    {
        Label->SetText(!Info.bAvailable ? NSLOCTEXT("BrokenHorizon", "SoloUnavailable", "SOLO UNAVAILABLE") :
            bSoloContinue ? NSLOCTEXT("BrokenHorizon", "SoloContinue", "CONTINUE SOLO") :
            NSLOCTEXT("BrokenHorizon", "SoloStart", "START SOLO"));
    }

    if (!Info.bAvailable)
    {
        SoloDetails->SetText(Info.bExists
            ? NSLOCTEXT("BrokenHorizon", "SoloUnreadable", "Unable to open this campaign. Your save files are unchanged.")
            : NSLOCTEXT("BrokenHorizon", "SoloMissingMap", "The First Light map is unavailable."));
    }
    else if (Info.bExists)
    {
        const FText Status = Info.bFromBackup
            ? NSLOCTEXT("BrokenHorizon", "SoloRecovered", "Your last valid backup will be restored.")
            : Info.bVictory ? NSLOCTEXT("BrokenHorizon", "SoloVictory", "All six sectors secured.")
            : NSLOCTEXT("BrokenHorizon", "SoloCheckpoint", "Resume at your last checkpoint.");
        SoloDetails->SetText(FText::Format(
            NSLOCTEXT("BrokenHorizon", "SoloStats", "Turn {0}     /     {1} {1}|plural(one=operation,other=operations)     /     {2} merit\n{3}"),
            Info.Turn, Info.Operations, Info.Merit, Status));
    }
    else
    {
        const auto* Settings = Instance ? Instance->GetSubsystem<UBHUserSettingsSubsystem>() : nullptr;
        FString Key = IsValid(Settings) ? Settings->GetInputBindingPrompt(TEXT("WarMap")) : FString();
        SoloDetails->SetText(FText::Format(
            NSLOCTEXT("BrokenHorizon", "SoloBrief", "Press {0} in the field to open Strategic Command\nand choose your first operation."),
            FText::FromString(Key.IsEmpty() ? TEXT("M") : Key)));
    }
}
