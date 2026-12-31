#include "BHMissionCompleteWidget.h"

#include "BHCommandInput.h"
#include "BHUIStyle.h"
#include "Engine/GameInstance.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ScrollBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/TextBlock.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"
#include "GameFramework/PlayerController.h"

void UBHMissionCompleteWidget::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    if (!IsValid(WidgetTree)) { return; }
    if (!IsValid(MissionCompleteText))
    {
        MissionCompleteText = WidgetTree->ConstructWidget<UTextBlock>(
            UTextBlock::StaticClass(), TEXT("MissionCompleteText"));
    }
    // Preserve the actual bound text object, but discard oversized authored slot constraints.
    MissionCompleteText->RemoveFromParent();
    UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("NativeDebriefRoot"));
    DebriefBackdrop = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("NativeDebriefBackdrop"));
    UVerticalBox* Layout = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("NativeDebriefLayout"));
    DebriefScrollBox = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass(), TEXT("NativeDebriefScroll"));
    ContinuePrompt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("NativeDebriefContinue"));
    WidgetTree->RootWidget = Root;
    // Stretch before applying the HUD style so only the text grows.
    // The scroll viewport and Continue row must stay inside the safe area.
    if (UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(DebriefBackdrop))
    {
        CanvasSlot->SetAnchors(FAnchors(0.06f, 0.07f, 0.94f, 0.93f));
        CanvasSlot->SetOffsets(FMargin(0.0f));
        CanvasSlot->SetAutoSize(false);
    }
    DebriefBackdrop->SetContent(Layout);
    UVerticalBoxSlot* BodySlot = Layout->AddChildToVerticalBox(DebriefScrollBox);
    BodySlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
    BodySlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 20.0f));
    DebriefScrollBox->AddChild(MissionCompleteText);
    Layout->AddChildToVerticalBox(ContinuePrompt)->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
    RefreshContinuePrompt();
    BHUIStyle::Apply(*this, EBHUIStyleContext::Overlay);
    RefreshDebriefLayout();
}

void UBHMissionCompleteWidget::RefreshDebriefLayout()
{
    ApplyDebriefLayout(UWidgetLayoutLibrary::GetViewportSize(this) /
        FMath::Max(0.01f, UWidgetLayoutLibrary::GetViewportScale(this)));
}

void UBHMissionCompleteWidget::ApplyDebriefLayout(const FVector2D& ViewSize)
{
    if (!IsValid(MissionCompleteText) || !IsValid(DebriefBackdrop) ||
        !IsValid(DebriefScrollBox) || !IsValid(ContinuePrompt)) { return; }
    LastLayoutSize = ViewSize;
    const float HUDScale = BHUIStyle::GetHUDScale(*this);
    DebriefBackdrop->SetBrushColor(FLinearColor(0.015f, 0.02f, 0.025f, 0.97f));
    DebriefBackdrop->SetPadding(FMargin(24.0f));
    DebriefBackdrop->SetHorizontalAlignment(HAlign_Fill);
    DebriefBackdrop->SetVerticalAlignment(VAlign_Fill);
    DebriefScrollBox->SetClipping(EWidgetClipping::ClipToBounds);
    MissionCompleteText->SetMinDesiredWidth(0.0f);
    MissionCompleteText->SetAutoWrapText(true);
    MissionCompleteText->SetWrapTextAt(FMath::Max(200.0f, ViewSize.X * 0.88f - 80.0f));
    MissionCompleteText->SetJustification(ETextJustify::Left);
    MissionCompleteText->SetLineHeightPercentage(1.0f);
    FSlateFontInfo BodyFont = MissionCompleteText->GetFont();
    BodyFont.Size = FMath::RoundToInt(24.f * HUDScale);
    MissionCompleteText->SetFont(BodyFont);
    MissionCompleteText->SetColorAndOpacity(FSlateColor(FLinearColor(0.92f, 0.95f, 0.88f, 1.0f)));
    FSlateFontInfo FooterFont = ContinuePrompt->GetFont();
    FooterFont.Size = FMath::RoundToInt(20.f * HUDScale);
    ContinuePrompt->SetFont(FooterFont);
    ContinuePrompt->SetJustification(ETextJustify::Center);
    ContinuePrompt->SetAutoWrapText(true);
}

void UBHMissionCompleteWidget::NativeConstruct()
{
    Super::NativeConstruct();
    SetIsFocusable(true);
    bContinueInputArmed = false;
    bContinueRequestSent = false;
    bLastScrollSample = false;
    bShowingScrollHint = false;
    if (auto* Settings = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBHUserSettingsSubsystem>() : nullptr)
    {
        Settings->OnInputBindingsChanged.AddUniqueDynamic(this, &UBHMissionCompleteWidget::RefreshContinuePrompt);
    }
    RefreshContinuePrompt();
}

void UBHMissionCompleteWidget::NativeDestruct()
{
    if (auto* Settings = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBHUserSettingsSubsystem>() : nullptr)
    {
        Settings->OnInputBindingsChanged.RemoveDynamic(this, &UBHMissionCompleteWidget::RefreshContinuePrompt);
    }
    Super::NativeDestruct();
}

void UBHMissionCompleteWidget::RefreshContinuePrompt()
{
    const auto* Settings = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBHUserSettingsSubsystem>() : nullptr;
    KeyboardCommand = BHCommandInput::ReportKey(
        Settings ? Settings->GetInputBinding(TEXT("WarMap"), false) : EKeys::M, bShowingScrollHint);
    GamepadCommand = BHCommandInput::ReportKey(
        Settings ? Settings->GetInputBinding(TEXT("WarMap"), true) : EKeys::Gamepad_Special_Left, bShowingScrollHint);
    if (IsValid(ContinuePrompt))
    {
        ContinuePrompt->SetText(BHCommandInput::ReportHint(
            BHCommandInput::Mode(Settings), KeyboardCommand, GamepadCommand, bShowingScrollHint));
    }
}

void UBHMissionCompleteWidget::NativeTick(
    const FGeometry& MyGeometry,
    float InDeltaTime
)
{
    Super::NativeTick(MyGeometry, InDeltaTime);
    if (!MyGeometry.GetLocalSize().Equals(LastLayoutSize, 1.0f))
    {
        ApplyDebriefLayout(MyGeometry.GetLocalSize());
    }

    const bool bCanScroll = IsValid(DebriefScrollBox) && DebriefScrollBox->GetScrollOffsetOfEnd() > 1.0f;
    const bool bShowHint = BHCommandInput::ScrollHint(bShowingScrollHint, bLastScrollSample, bCanScroll);
    bLastScrollSample = bCanScroll;
    if (bShowingScrollHint != bShowHint)
    {
        bShowingScrollHint = bShowHint;
        RefreshContinuePrompt();
    }

    if (bContinueRequestSent)
    {
        return;
    }

    APlayerController* PlayerController = GetOwningPlayer();

    if (!IsValid(PlayerController))
    {
        return;
    }

    const FKey GamepadAccept = EKeys::Virtual_Gamepad_Accept.GetVirtualKey();
    const auto Down = [PlayerController](const FKey& Key)
    {
        return Key.IsValid() && PlayerController->IsInputKeyDown(Key);
    };
    if (!Down(EKeys::Enter) && !Down(EKeys::SpaceBar) && !Down(GamepadAccept) &&
        !Down(KeyboardCommand) && !Down(GamepadCommand))
    {
        bContinueInputArmed = true;
        return;
    }
    const auto Pressed = [PlayerController, bCanScroll](const FKey& Key)
    {
        // The scroll keys belong to the body immediately, including the first measured frame.
        return Key.IsValid() && !(bCanScroll && BHCommandInput::IsScroll(Key)) &&
            PlayerController->WasInputKeyJustPressed(Key);
    };
    if (bContinueInputArmed && (Pressed(EKeys::Enter) || Pressed(EKeys::SpaceBar) ||
        Pressed(GamepadAccept) || Pressed(KeyboardCommand) || Pressed(GamepadCommand)))
    {
        RequestContinue();
    }
}

FReply UBHMissionCompleteWidget::NativeOnKeyDown(
    const FGeometry& InGeometry,
    const FKeyEvent& InKeyEvent
)
{
    const FKey Key = InKeyEvent.GetKey();
    if (auto* Settings = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBHUserSettingsSubsystem>() : nullptr)
    {
        Settings->NotifyInputDeviceUsed(Key.IsGamepadKey());
    }

    // Keep keyboard focus on the report and the Continue prompt in view.
    if (IsValid(DebriefScrollBox) && DebriefScrollBox->GetScrollOffsetOfEnd() > 1.0f)
    {
        const bool bPage = Key == EKeys::PageDown || Key == EKeys::PageUp;
        const bool bDown = Key == EKeys::Down || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::PageDown;
        const bool bUp = Key == EKeys::Up || Key == EKeys::Gamepad_DPad_Up || Key == EKeys::PageUp;
        if (bDown || bUp || Key == EKeys::Home || Key == EKeys::End)
        {
            const float MaxOffset = DebriefScrollBox->GetScrollOffsetOfEnd();
            const float PageHeight = static_cast<float>(DebriefScrollBox->GetCachedGeometry().GetLocalSize().Y);
            const float Step = bPage ? FMath::Max(48.0f, PageHeight - 48.0f) : 48.0f;
            const float Offset = DebriefScrollBox->GetScrollOffset() + (bDown ? Step : -Step);
            DebriefScrollBox->SetScrollOffset(Key == EKeys::Home ? 0.0f : Key == EKeys::End
                ? MaxOffset : FMath::Clamp(Offset, 0.0f, MaxOffset));
            return FReply::Handled();
        }
    }

    if (Key == EKeys::Enter ||
        Key == EKeys::Virtual_Gamepad_Accept.GetVirtualKey() ||
        Key == EKeys::SpaceBar ||
        (Key.IsValid() && (Key == KeyboardCommand || Key == GamepadCommand)))
    {
        if (!InKeyEvent.IsRepeat()) { RequestContinue(); }
        return FReply::Handled();
    }

    return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UBHMissionCompleteWidget::RequestContinue()
{
    if (bContinueRequestSent)
    {
        return;
    }

    bContinueInputArmed = false;
    bContinueRequestSent = true;
    OnContinueRequested.Broadcast();
}

void UBHMissionCompleteWidget::SetMissionCompleteText(const FText& NewText)
{
    BHUIStyle::Apply(*this, EBHUIStyleContext::Overlay);
    if (IsValid(MissionCompleteText)) { MissionCompleteText->SetText(NewText); }
    RefreshDebriefLayout();
    if (IsValid(DebriefScrollBox)) { DebriefScrollBox->ScrollToStart(); }
}

void UBHMissionCompleteWidget::ResetContinueRequest()
{
    bContinueRequestSent = false;
}
