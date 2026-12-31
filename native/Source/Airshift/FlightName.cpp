// Native text input accepts IME composition, paste and Unicode. The local
// profile stores names as UTF-8. No platform key codes are converted to text.
#include "FlightRun.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SWindow.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Text/STextBlock.h"

std::optional<std::string> FAirshiftRun::RequestPlanName(const std::string& Initial){
    // Unattended tests supply a deterministic IME result to the same
    // save/validation path. Only the disposable test profile can see it.
    if(Audit.Enabled){
        if(Audit.Scenario==TEXT("plans"))return Initial=="试飞三"?"微调三":"试飞三";
        return std::nullopt;
    }
    if(!FSlateApplication::IsInitialized())return std::nullopt;
    auto& Slate=FSlateApplication::Get();
    const auto Dialog=SNew(SWindow)
        .Title(FText::FromString(TEXT("Airshift   /   方案名称")))
        .ClientSize(FVector2D(464,168)).SizingRule(ESizingRule::FixedSize)
        .SupportsMinimize(false).SupportsMaximize(false);
    TSharedPtr<SEditableTextBox> Field;
    const auto Answer=MakeShared<std::optional<std::string>>();
    const TWeakPtr<SWindow> Weak=Dialog;
    auto Finish=[Weak,Answer](const FText& Value,bool Accept){
        if(Accept){
            const FString Name=Value.ToString();
            *Answer=std::string(TCHAR_TO_UTF8(*Name));
        }
        if(const auto Window=Weak.Pin())Window->RequestDestroyWindow();
    };
    SAssignNew(Field,SEditableTextBox)
        .Text(FText::FromString(FlightString(Initial)))
        .SelectAllTextWhenFocused(true)
        .OnTextCommitted_Lambda([Finish](const FText& Value,ETextCommit::Type Commit){
            if(Commit==ETextCommit::OnEnter||Commit==ETextCommit::OnCleared)
                Finish(Value,Commit==ETextCommit::OnEnter);
        });
    Dialog->SetContent(
        SNew(SVerticalBox)
        +SVerticalBox::Slot().AutoHeight().Padding(24,20,24,8)
        [ SNew(STextBlock).Text(FText::FromString(TEXT("请输入 1 到 12 个字符，同一类方案不能重名。"))) ]
        +SVerticalBox::Slot().AutoHeight().Padding(24,8)
        [ Field.ToSharedRef() ]
        +SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right).Padding(24,12)
        [
            SNew(SHorizontalBox)
            +SHorizontalBox::Slot().AutoWidth().Padding(5,0)
            [ SNew(SButton).Text(FText::FromString(TEXT("   取消   ")))
              .OnClicked_Lambda([Finish](){Finish(FText::GetEmpty(),false);return FReply::Handled();}) ]
            +SHorizontalBox::Slot().AutoWidth().Padding(5,0)
            [ SNew(SButton).Text(FText::FromString(TEXT("   确定   ")))
              .OnClicked_Lambda([Finish,Field](){Finish(Field->GetText(),true);return FReply::Handled();}) ]
        ]);
    Dialog->SetWidgetToFocusOnActivate(Field);
    Slate.AddModalWindow(Dialog,Slate.GetActiveTopLevelWindow());
    return *Answer;
}
