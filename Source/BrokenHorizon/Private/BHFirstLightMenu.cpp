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

FText FirstLightCheckpoint(const FBHFirstLightCampaignSummary& Info)
{
    // Use the saved objective during the opening, when both slots can still
    // read turn zero. Later operations use the campaign clock.
    if (Info.OpeningObjective == TEXT("FindRedKeycard")) { return NSLOCTEXT("BrokenHorizon", "MenuAdmin", "01 Admin"); }
    if (Info.OpeningObjective == TEXT("UnlockSecurityDoor")) { return NSLOCTEXT("BrokenHorizon", "MenuSecurity", "02 Security"); }
    if (Info.OpeningObjective == TEXT("EliminateGuard")) { return NSLOCTEXT("BrokenHorizon", "MenuComms", "03 Comms"); }
    if (Info.OpeningObjective == TEXT("ReachExtraction")) { return NSLOCTEXT("BrokenHorizon", "MenuRally", "04 Rally"); }
    return FText::Format(NSLOCTEXT("BrokenHorizon", "MenuTurn", "Turn {0}"), Info.Turn);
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
    FirstLightPairButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("FirstLightPairButton"));
    FirstLightPairButton->SetContent(WidgetTree->ConstructWidget<UTextBlock>());
    FirstLightPairButton->OnClicked.AddUniqueDynamic(this, &UBHMainMenuWidget::HandleFirstLightPairClicked);
    const auto Action = [&Place](UButton* Button, double Y, bool bPrimary = false)
    {
        StyleMenuAction(*Button, bPrimary);
        Place(Button, 96, Y, 410, bPrimary ? 75 : 56);
    };
    Action(SoloCampaignButton, 270, true);
    Text(NSLOCTEXT("BrokenHorizon", "MenuPair", "TWO PLAYERS   /   LAN"), 96, 363, 320, 30, 13, Muted, 120);
    Rule(343, 375, 163, 1, Muted, 0.38f);
    Action(FirstLightPairButton, 398);
    Action(JoinCampaignButton, 462);
    Text(NSLOCTEXT("BrokenHorizon", "MenuRegion", "WORLD CAMPAIGN"), 96, 538, 320, 30, 13, Muted, 120);
    Rule(312, 550, 194, 1, Muted, 0.38f);
    Action(NewGameButton, 573);
    Action(ContinueButton, 637);
    Rule(96, 718, 410, 1, Muted, 0.38f);
    Action(SettingsButton, 744);
    Action(QuitButton, 808);

    Rule(748, 627, 4, 212, Gold);
    SoloCaption = Text(NSLOCTEXT("BrokenHorizon", "FirstLightLocation", "KORONA CROSSROADS"), 780, 620, 720, 30, 13, Gold, 170);
    SoloHeading = Text(NSLOCTEXT("BrokenHorizon", "FirstLightTitle", "FIRST LIGHT"), 778, 650, 720, 58, 30, Paper, 34);
    SoloDetails = Text(FText::GetEmpty(), 780, 710, 720, 66, 16, Paper);
    SoloDetails->SetAutoWrapText(true);
    SoloDetails->SetWrapTextAt(720);
    PairDetails = Text(FText::GetEmpty(), 780, 782, 720, 76, 16, Muted);
    PairDetails->SetAutoWrapText(true);
    PairDetails->SetWrapTextAt(720);

    if (auto* Panel = Cast<UBorder>(SessionStatusText->GetParent()))
    {
        Panel->SetVisibility(ESlateVisibility::Collapsed);
    }
    StyleMenuType(*SessionStatusText, 17, MenuInk(Paper));
    SessionStatusText->SetWrapTextAt(720);
    Place(SessionStatusText, 780, 671, 720, 175);

    auto* Layout = Root->AddChildToCanvas(Scale);
    Layout->SetAnchors(FAnchors(0, 0, 1, 1));
    Layout->SetOffsets(FMargin(0));
    Layout->SetZOrder(21);
}

void UBHMainMenuWidget::RefreshFirstLightEntries()
{
    if (!IsValid(SoloCampaignButton) || !IsValid(SoloDetails) ||
        !IsValid(FirstLightPairButton) || !IsValid(PairDetails)) { return; }
    auto* Instance = GetGameInstance();
    const auto* Save = Instance ? Instance->GetSubsystem<UBHSaveSubsystem>() : nullptr;
    const auto* Session = GetSessionSubsystem();
    const bool bRejoin = IsValid(Session) && Session->LostHostConnection();
    StyleMenuAction(*SoloCampaignButton, !bRejoin);
    if (IsValid(JoinCampaignButton)) { StyleMenuAction(*JoinCampaignButton, bRejoin); }

    const bool bReady = !bMenuBusy && IsValid(Save) && Save->IsSharedCampaign();
    const auto Pair = IsValid(Save) ? Save->GetFirstLightPairSummary() : FBHFirstLightCampaignSummary();
    bPairContinue = Pair.bExists;
    FirstLightPairButton->SetIsEnabled(bReady && Pair.bAvailable);
    if (auto* Label = Cast<UTextBlock>(FirstLightPairButton->GetContent()))
    {
        Label->SetText(!Pair.bAvailable ? NSLOCTEXT("BrokenHorizon", "PairUnavailable", "HOST UNAVAILABLE") :
            bPairContinue ? NSLOCTEXT("BrokenHorizon", "PairContinue", "RESUME FIRST LIGHT") :
            NSLOCTEXT("BrokenHorizon", "PairStart", "HOST FIRST LIGHT"));
    }
    if (!Pair.bAvailable)
    {
        PairDetails->SetText(Pair.bExists
            ? NSLOCTEXT("BrokenHorizon", "PairUnreadable", "Two-player save unavailable. Both files are unchanged.")
            : NSLOCTEXT("BrokenHorizon", "PairMapMissing", "The two-player map is unavailable."));
    }
    else if (Pair.bExists)
    {
        PairDetails->SetText(FText::Format(Pair.bFromBackup
            ? NSLOCTEXT("BrokenHorizon", "PairBackup", "Two players   /   {0}   /   {1} merit\nResume will restore the last valid backup.")
            : NSLOCTEXT("BrokenHorizon", "PairStats", "Two players   /   {0}   /   {1} merit\nResume, then have your partner choose Join Campaign."),
            FirstLightCheckpoint(Pair), Pair.Merit));
    }
    else
    {
        PairDetails->SetText(NSLOCTEXT("BrokenHorizon", "PairStartGuide",
            "For two players, choose Host First Light.\nOnce in the field, have your partner choose Join Campaign."));
    }

    const auto Info = IsValid(Save) ? Save->GetSoloCampaignSummary() : FBHSoloCampaignSummary();
    bSoloContinue = Info.bExists;
    SoloCampaignButton->SetIsEnabled(bReady && Info.bAvailable);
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
            NSLOCTEXT("BrokenHorizon", "SoloStats", "Solo   /   {0}   /   {1} {1}|plural(one=operation,other=operations)   /   {2} merit\n{3}"),
            FirstLightCheckpoint(Info), Info.Operations, Info.Merit, Status));
    }
    else
    {
        const auto* Settings = Instance ? Instance->GetSubsystem<UBHUserSettingsSubsystem>() : nullptr;
        const FString Key = IsValid(Settings) ? Settings->GetInputBindingPrompt(TEXT("Interact")) : FString();
        SoloDetails->SetText(FText::Format(IsValid(Settings) && Settings->IsHoldInteractionEnabled()
            ? NSLOCTEXT("BrokenHorizon", "FirstLightHold", "Hold {0} to take the red card in 01 Admin.\nOpen 02 Security and clear the route to Comms.")
            : NSLOCTEXT("BrokenHorizon", "FirstLightPress", "Press {0} to take the red card in 01 Admin.\nOpen 02 Security and clear the route to Comms."),
            FText::FromString(Key.IsEmpty() ? TEXT("F") : Key)));
    }
}
