#include "../../TowerBase.h"
#include "UI/T10UIFont.h"

#include "Application/SlateApplicationBase.h"
#include "Components/WidgetComponent.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "T10TowerNameplate"

namespace
{
    const FLinearColor NormalColor = FLinearColor::White;
    const FLinearColor RareColor(FColor::FromHex(TEXT("66B8FF")));
    const FLinearColor EpicColor(FColor::FromHex(TEXT("CE99FF")));
    const FLinearColor LegendaryColor(FColor::FromHex(TEXT("FFD66B")));

    struct FTowerNameplateStyle
    {
        FText Name;
        FLinearColor Color;
    };

    const FTowerNameplateStyle* FindNameplateStyle(const UClass* TowerClass)
    {
        static const TMap<FName, FTowerNameplateStyle> Styles = {
            {TEXT("NormalMagicianTower_C"), {LOCTEXT("NormalMage", "견습 마도탑"), NormalColor}},
            {TEXT("RareMagicianTower_C"), {LOCTEXT("RareMage", "비전술사의 탑"), RareColor}},
            {TEXT("EpicMagicianTower_C"), {LOCTEXT("EpicMage", "대마도사의 탑"), EpicColor}},
            {TEXT("NormalCastle_C"), {LOCTEXT("NormalCastle", "꼬마 모래성"), NormalColor}},
            {TEXT("RareCastle_C"), {LOCTEXT("RareCastle", "산호 요새"), RareColor}},
            {TEXT("EpicCastle_C"), {LOCTEXT("EpicCastle", "황금 사막성"), EpicColor}},
            {TEXT("NormalAcherTower_C"), {LOCTEXT("NormalCrossbow", "목재 석궁대"), NormalColor}},
            {TEXT("RareArcherTower_C"), {LOCTEXT("RareCrossbow", "강철 쇠뇌대"), RareColor}},
            {TEXT("EpicArcherTower_C"), {LOCTEXT("EpicCrossbow", "천공의 발리스타"), EpicColor}},
            {TEXT("FireTower_C"), {LOCTEXT("LegendaryFire", "이그니스의 화염탑"), LegendaryColor}},
            {TEXT("IceTower_C"), {LOCTEXT("LegendaryIce", "글라시아의 빙결탑"), LegendaryColor}},
            {TEXT("ElecTower_C"), {LOCTEXT("LegendaryLightning", "볼테르의 뇌전탑"), LegendaryColor}},
            {TEXT("WindTower_C"), {LOCTEXT("LegendaryWind", "제피로스의 질풍탑"), LegendaryColor}},
        };

        for (const UClass* Class = TowerClass; Class; Class = Class->GetSuperClass())
        {
            if (const FTowerNameplateStyle* Style = Styles.Find(Class->GetFName()))
            {
                return Style;
            }
        }
        return nullptr;
    }
}

FText ATowerBase::GetTowerDisplayName() const
{
    const FTowerNameplateStyle* Style = FindNameplateStyle(GetClass());
    return Style ? Style->Name : LOCTEXT("DefaultTower", "타워");
}

int32 ATowerBase::GetTowerStar() const
{
    if (SummonStar >= 1 && SummonStar <= 4)
    {
        return SummonStar;
    }

    const FTowerNameplateStyle* Style = FindNameplateStyle(GetClass());
    if (!Style)
    {
        return 1;
    }
    if (Style->Color == LegendaryColor) { return 4; }
    if (Style->Color == EpicColor) { return 3; }
    if (Style->Color == RareColor) { return 2; }
    return 1;
}

FLinearColor ATowerBase::GetTowerGradeColor() const
{
    static const FLinearColor Colors[] = {NormalColor, RareColor, EpicColor, LegendaryColor};
    return Colors[GetTowerStar() - 1];
}

void ATowerBase::ShowNameplate()
{
    const FTowerNameplateStyle* Style = FindNameplateStyle(GetClass());
    const UPrimitiveComponent* Visual = GetTowerVisual();
    if (!Style || !Visual || !FSlateApplicationBase::IsInitialized())
    {
        return;
    }

    const FBox Bounds = Visual->Bounds.GetBox();
    FVector Location = GetActorLocation();
    Location.Z = FMath::Max(Bounds.Max.Z, GetLaunchLocation().Z) + 28.0;
    TowerNameplate->SetWorldLocation(Location);
    TowerNameplate->SetSlateWidget(
        SNew(STextBlock)
        .Text(Style->Name)
        .Font(T10UIFont::Make(14))
        .ColorAndOpacity(FSlateColor(Style->Color))
        .ShadowOffset(FVector2D(1.0, 1.0))
        .ShadowColorAndOpacity(FLinearColor::Black)
        .Visibility(EVisibility::HitTestInvisible));
    TowerNameplate->SetVisibility(true);
}

#undef LOCTEXT_NAMESPACE
