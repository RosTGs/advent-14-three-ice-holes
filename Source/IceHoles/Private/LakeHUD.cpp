#include "LakeHUD.h"
#include "LakeActors.h"
#include "Engine/World.h"
#include "Engine/Texture2D.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

using namespace lake;
namespace
{
const TCHAR* SpotName(int id)
{
    static const TCHAR* Names[] = {TEXT("Лагерь"),TEXT("Камышовая"),TEXT("У островка"),TEXT("Дальний свал")};
    return id>=0 && id<=3 ? Names[id] : TEXT("Озеро");
}

int FalseAge(const Expedition& M)
{
    if (M.phase != Phase::Waiting) return -1;
    const int Wait = BiteDelay(M.nextSeed, M.data.spots[M.anchor-1]);
    return M.now - (M.rod.biteAt - Wait + Wait/2);
}

FString Prompt(const Expedition& M, bool Surge)
{
    switch (M.phase)
    {
    case Phase::Shore:
        return M.bag.empty() ? TEXT("1–3  Выбрать     WASD  Идти к флажку     F  Подложить полено") :
            TEXT("E  Сдать улов     F  Полено     1–3  Снова на лёд");
    case Phase::Walking: return TEXT("WASD  Ходьба     Мышь  Обзор     1–3  Лунка     0  Костёр");
    case Phase::Ice: return TEXT("E  Опустить снасть     0  Отметить костёр");
    case Phase::Waiting: return FalseAge(M)>=0 && FalseAge(M)<460 ?
        TEXT("Один кивок  ·  Жди двойного") : TEXT("Следи за кончиком удочки     ПКМ  Свернуть");
    case Phase::Bite: return M.now-M.rod.biteAt < M.data.spots[M.anchor-1].openMs ?
        TEXT("Первый изгиб  ·  Жди второго") : TEXT("Двойной кивок!     ЛКМ  Подсечь сейчас");
    case Phase::Hooked:
        return FString(Surge ? TEXT("Рывок!   ") : TEXT("")) +
            (M.rod.tension > M.data.rules.safeHigh ? TEXT("Отпусти ЛКМ  ·  Ослабь леску") :
             M.rod.tension < M.data.rules.safeLow ? TEXT("Зажми ЛКМ  ·  Подмотай леску") :
             TEXT("Удерживай ЛКМ в зелёной зоне     ПКМ  Свернуть"));
    case Phase::Landed: return FString::Printf(TEXT("+%d г в сумке     WASD  К костру     E  Ещё заброс"),M.data.spots[M.anchor-1].grams);
    case Phase::Escaped: return FString(M.cue == Cue::Snap ? TEXT("Обрыв лески") : M.cue == Cue::Slack ? TEXT("Рыба сошла") : TEXT("Промах")) + TEXT("     E  Повторить     WASD  К костру");
    case Phase::Won: return TEXT("Улов у костра!     R  Новая экспедиция");
    case Phase::Dark: return TEXT("Наступил закат. Выходи с лунки раньше.     R  Ещё раз");
    case Phase::Frozen: return TEXT("Тепло иссякло. Согрейся перед выходом.     R  Ещё раз");
    }
    return {};
}
}
void SLakeHUD::Construct(const FArguments& Args)
{
    Player = Args._Player;
    if(Player.IsValid())
        for(int32 I=0;I<Player->RodImages.Num() && I<4;++I){
            RodBrushes[I].DrawAs=ESlateBrushDrawType::Image;
            RodBrushes[I].SetResourceObject(Player->RodImages[I].Get());
        }
    if(Player.IsValid())
        for(int32 I=0;I<Player->FishImages.Num() && I<3;++I){
            FishBrushes[I].DrawAs=ESlateBrushDrawType::Image;
            FishBrushes[I].SetResourceObject(Player->FishImages[I].Get());
        }
    if(Player.IsValid())
        for(int32 I=0;I<Player->HudImages.Num() && I<4;++I){
            HudBrushes[I].DrawAs=ESlateBrushDrawType::Image;
            HudBrushes[I].SetResourceObject(Player->HudImages[I].Get());
        }
    SetVisibility(EVisibility::HitTestInvisible);
    SetCanTick(false);
    ForceVolatile(true);
}

int32 SLakeHUD::OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&,
    FSlateWindowElementList& Draw, int32 Layer, const FWidgetStyle&, bool) const
{
    const FVector2f Size(G.GetLocalSize());
    const float S = FMath::Min(Size.X/960.f, Size.Y/540.f);
    const FVector2f Offset = (Size-FVector2f(960,540)*S)*0.5f;
    const auto Geo = [&](float X,float Y,float W,float H) {
        return G.ToPaintGeometry(FVector2f(W,H),FSlateLayoutTransform(S,Offset+FVector2f(X,Y)*S)); };
    const auto Box = [&](float X,float Y,float W,float H,FLinearColor Color) {
        FSlateDrawElement::MakeBox(Draw,Layer++,Geo(X,Y,W,H),FCoreStyle::Get().GetBrush("WhiteBrush"),ESlateDrawEffect::None,Color); };
    const auto Text = [&](float X,float Y,const FString& Value,int FontSize,FLinearColor Tint=FLinearColor::White) {
        FSlateDrawElement::MakeText(Draw,Layer++,Geo(X,Y,960,60),Value,
            FCoreStyle::GetDefaultFontStyle("Regular",FontSize),ESlateDrawEffect::None,Tint); };
    const FLinearColor Night(.022f,.05f,.093f,.96f), Ink(.009f,.023f,.047f,.92f);
    const FLinearColor Ice(.13f,.24f,.32f), Frost(.45f,.83f,1.f), Fire(1.f,.50f,.13f);
    const FLinearColor Mint(.22f,.84f,.62f), Alert(1.f,.35f,.22f);
    const auto* World=Player.IsValid() ? Player->GetWorld() : nullptr;
    const auto* D = World ? World->GetGameState<AExpeditionDirector>() : nullptr;
    if (!D || !D->View()) { Text(28,20,D ? D->LoadIssue : TEXT("Подготовка озера"),22); return Layer; }
    const Expedition& M = *D->View();
    const Rules& R = M.data.rules;
    if(D->Screen!=1){
        const bool Start=D->Screen==0;
        Box(115,72,730,396,Night); Box(115,72,6,396,Fire);
        Text(155,99,Start?TEXT("Три лунки"):TEXT("Привал"),34,Fire);
        Text(155,170,Start?TEXT("Принеси рыбу к костру до заката."):TEXT("Игровые часы остановлены."),21);
        Text(155,215,Start?TEXT("За крупной рыбой идти дальше. Оставь тепло на путь домой."):TEXT("F5   Свернуть снасть, сохранить и выйти"),15,Frost);
        Text(155,265,Start?TEXT("E   Начать     L   Загрузить     Q   Выйти"):TEXT("Esc   Продолжить      Q   Выйти"),20);
        Text(155,315,D->Message,15);
        Text(155,356,FString::Printf(TEXT("Рекорды  ·  %d г  ·  %d рыб  ·  %.1f с"),D->BestGrams,D->BestCount,D->FastMs/1000.),15);
        Text(155,417,TEXT("Замысел — Ростислав. Концепт — Лилит с ImageGen."),13,Frost);
        return Layer;
    }
    const bool Cold=M.heat<=R.warningHeat;
    const bool Shore=M.phase==Phase::Shore;
    const bool Fishing=M.phase==Phase::Waiting || M.phase==Phase::Bite || M.phase==Phase::Hooked;
    const bool HookNow=M.phase==Phase::Bite && M.now-M.rod.biteAt>=M.data.spots[M.anchor-1].openMs;
    const int Light=R.dayMs-M.now;
    const int Id=M.anchor>0 ? M.anchor : FMath::Clamp(D->Mark,1,3);
    const Spot& Focus=M.data.spots[Id-1];
    const FVector Pos=Player->GetPawn()?Player->GetPawn()->GetActorLocation():LakePosition(M.anchor);
    const int HomeMs=FMath::CeilToInt(Pos.Size2D()*2.5);
    const int Budget=StayMs(Light,M.heat,R.heatLoss,Shore?2*Focus.walkMs:HomeMs);
    const int Attempt=CastFloorMs(Focus.minMs,Focus.openMs,R.progressRate);
    const bool Urgent=Budget<1000 || ((Shore || M.anchor>0) && !Fishing && Budget<Attempt);
    const auto Bearing = [&](int At) -> const TCHAR* {
        const double A=FMath::FindDeltaAngleDegrees(Player->GetControlRotation().Yaw,(LakePosition(At)-Pos).Rotation().Yaw);
        if (FMath::Abs(A)>162.) return TEXT("назад");
        if (FMath::Abs(A)<12.) return TEXT("прямо");
        return A>0?TEXT("правее"):TEXT("левее");
    };
    if (Fishing)
    {
        const int Twitch=FalseAge(M);
        const int Frame=M.phase==Phase::Bite?NodFrame(M.now-M.rod.biteAt):
            M.phase==Phase::Hooked ? FMath::Clamp((M.rod.tension+15000)/30000,1,3) : int(Twitch>=0 && Twitch<160);
        const float Shiver=Cold?2.f*FMath::Sin(float(M.now)*.025f):0.f;
        FSlateDrawElement::MakeBox(Draw,Layer++,Geo(110+Shiver,45,830,440),&RodBrushes[Frame]);
    }
    // Figma 640 x 112 component. Exported graphics stay separate from live text and gauge.
    const int Icon=HookNow?2:Cold?3:1;
    if(HudBrushes[0].GetResourceObject())
        FSlateDrawElement::MakeBox(Draw,Layer++,Geo(18,14,448,78.4f),&HudBrushes[0]);
    else Box(18,14,448,78.4f,Ink);
    if(HudBrushes[Icon].GetResourceObject())
        FSlateDrawElement::MakeBox(Draw,Layer++,Geo(31,31,45,45),&HudBrushes[Icon]);
    const FLinearColor HeatColor=Cold ? Frost : Fire;
    Text(103,27,FString::Printf(TEXT("Тепло %d"),M.heat/10000),16);
    Box(104,65,129,8,Ice);Box(104,65,129*M.heat/1000000.f,8,HeatColor);
    const bool Reeling=M.phase==Phase::Hooked;
    const TCHAR* Headline=HookNow?TEXT("ЛКМ   Подсечь"):Cold && Shore && M.fire?TEXT("Руки согреваются"):Cold?TEXT("Руки дрожат"):
        Reeling?TEXT("Следи за леской"):Fishing?TEXT("Жди двойного кивка"):Shore?
        (M.fire?TEXT("У костра"):TEXT("Костёр погас")):TEXT("Обратный путь");
    const FString Detail=M.heat<=R.coldHeat ? FString::Printf(TEXT("Окно короче на %d мс"),R.coldPenaltyMs):
        HookNow?TEXT("Двойной кивок"):Cold && Shore?(M.fire?TEXT("Тепло растёт"):M.wood?TEXT("F   Добавить полено"):TEXT("Дрова закончились")):
        Cold?TEXT("Пора к огню"):Fishing?TEXT("ПКМ   Свернуть"):
        Shore?TEXT("1–3   Выбрать лунку"):TEXT("0   Отметить костёр");
    Text(261,29,M.Active()?Headline:TEXT("Итог экспедиции"),12,HookNow?Mint:Cold?Frost:FLinearColor::White);
    Text(261,56,M.Active()?Detail:FString(TEXT("R   Снова на лёд")),10,Frost);
    Box(688,14,254,55,Ink);
    Text(702,19,FString::Printf(TEXT("До заката  %.1f с"),Light/1000.),17);
    Box(702,53,224,6,Ice);Box(702,53,224.f*Light/R.dayMs,6,Light<=HomeMs+5000?Alert:Frost);
    if (Shore)
    {
        Box(18,99,482,37,Ink);
        const int FeedAge=M.now-D->FedAt;
        Text(30,105,FString::Printf(TEXT("Огонь  %.1f с     Поленья  %d     Тепло  %+.1f/с"),
            M.fire/1000.,M.wood,M.fire ? R.heatGain/10. : -R.heatLoss/10.),15,
            FeedAge>=0 && FeedAge<1200 ? Mint : M.fire?Fire:Frost);
        Box(18,263,924,181,Ink);
        Text(34,273,M.bag.empty()?TEXT("Выбери лунку и принеси рыбу до заката"):TEXT("Улов на берегу  ·  сдавай или иди за второй рыбой"),16,Fire);
        for (const Spot& P:M.data.spots)
        {
            const int Y=310+(P.id-1)*32;
            const bool Selected=D->Mark==P.id;
            if(Selected){Box(24,Y-3,910,31,Ice);Box(24,Y-3,5,31,Fire);}
            Text(37,Y,FString::Printf(TEXT("%d    %s"),P.id,SpotName(P.id)),15);
            Text(273,Y,FString::Printf(TEXT("путь %.1f с"),P.walkMs/1000.),15);
            Text(458,Y,FString::Printf(TEXT("клёв %.1f–%.1f с"),P.minMs/1000.,P.maxMs/1000.),15);
            Text(701,Y,FString::Printf(TEXT("%d г"),P.grams),15,Selected?Fire:Frost);
            if(Selected)Text(823,Y,Bearing(P.id),15,Fire);
        }
        if(D->Mark>0)
            Text(36,411,FString::Printf(TEXT("На ловлю до %d с с учётом пути туда и обратно   ·   %s"),
                Budget/1000,Urgent?TEXT("Времени в обрез"):M.fire<=2*Focus.walkMs+Attempt?TEXT("Огонь успеет погаснуть"):TEXT("Следи за огнём")),14,Urgent?Alert:Frost);
        else Text(36,411,TEXT("F  Полено для огня     1–3  Выбрать лунку"),14,Frost);
    }
    else if(M.Active()){
        const float Top=99.f;
        Box(18,Top,356,63,Ink);Box(18,Top,4,63,Urgent?Alert:Fire);
        Text(32,Top+4,FString::Printf(TEXT("Костёр %s   ·   путь ~%d с"),Bearing(0),(HomeMs+999)/1000),14,Fire);
        const TCHAR* Hint=Budget<1000?TEXT("Сразу к берегу"):Urgent?TEXT("Пора к берегу"):
            M.fire<=HomeMs?(M.wood?TEXT("У берега F"):TEXT("Угли остынут")):TEXT("Огонь горит");
        Text(32,Top+33,FString::Printf(TEXT("Запас %d с   ·   %s"),Budget/1000,Hint),13,Urgent?Alert:Frost);
        if(D->Mark>0 && D->Mark!=M.anchor){
            Box(610,75,332,38,Ink);
            Text(622,81,FString::Printf(TEXT("%s %s  ·  %.0f м"),SpotName(D->Mark),Bearing(D->Mark),(LakePosition(D->Mark)-Pos).Size2D()/100.),14);
        }
    }
    if(M.phase==Phase::Hooked){
        Box(217,375,526,75,Ink);
        Text(232,380,FString::Printf(TEXT("Натяжение %.0f     Вываживание %.0f%%"),M.rod.tension/1000.,M.rod.progress/1000.),16);
        Box(232,414,490,9,Ice);Box(232+490*R.safeLow/100000.f,414,490*(R.safeHigh-R.safeLow)/100000.f,9,Mint);
        Box(232+485*M.rod.tension/100000.f,409,5,19,Fire);
        Box(232,435,490,5,Ice);Box(232,435,490*M.rod.progress/100000.f,5,Frost);
    }
    if(M.phase==Phase::Landed && M.anchor>=1 && M.anchor<=3){
        const float Rise=.025f*FMath::Clamp(M.now-D->CatchAt,0,900);
        FSlateDrawElement::MakeBox(Draw,Layer++,Geo(340,315-Rise,280,108),&FishBrushes[M.anchor-1]);
    }
    int Grams=0;
    for(const auto& Fish:M.bag) Grams+=Fish.grams;
    for(const auto& Fish:M.delivered) Grams+=Fish.grams;
    const bool Surge=M.phase==Phase::Hooked && M.now>=D->SurgeAtMs && M.now-D->SurgeAtMs<500;
    Box(18,458,924,72,Night); Box(18,458,5,72,HookNow?Mint:Surge?Alert:Fire);
    Text(36,463,Prompt(M,Surge),17,HookNow||M.phase==Phase::Won?Mint:FLinearColor::White);
    Text(36,500,FString::Printf(TEXT("%s   ·   В сумке %d   ·   Сдано %d   ·   %d г%s"),SpotName(M.anchor),
         int(M.bag.size()),int(M.delivered.size()),Grams,M.cue==Cue::EmptyWood ? TEXT("   ·   Дрова закончились") : TEXT("")),13,Frost);
    return Layer;
}
