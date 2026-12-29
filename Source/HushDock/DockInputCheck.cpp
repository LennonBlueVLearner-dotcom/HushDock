#include "DockGame.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "InputCoreTypes.h"
#include "Sound/SoundBase.h"

void FHushGame::CheckInput(int Step)
{
    // Send only to this headless local controller. No OS keyboard or mouse injection.
    using namespace Dock;
    auto Key=[&](int At, const FKey& Code, int Hold=2)
    {
        if (Step==At || Step==At+Hold)
            PC->InputKey(FInputKeyEventArgs::CreateSimulated(Code,Step==At?IE_Pressed:IE_Released,Step==At?1.f:0.f));
    };
    Key(4,EKeys::W,12);
    Key(20,EKeys::C);
    Key(28,EKeys::Two);
    Key(34,EKeys::E);
    Key(42,EKeys::X);
    Key(48,EKeys::B);
    Key(54,EKeys::SpaceBar);
    Key(62,EKeys::Three);
    Key(69,EKeys::F);
    Key(75,EKeys::Q);
    Key(81,EKeys::R);
    Key(87,EKeys::One);
    Key(93,EKeys::Tab);
    Key(102,EKeys::Two);
    Key(108,EKeys::V);
    Key(116,EKeys::X);
    Key(124,EKeys::H);
    Key(130,EKeys::H);
    Simulate(Input(),1.f/60.f);
    auto Expect=[&](int At,const TCHAR* Name,bool bPass)
    {
        if(Step!=At)return;
        UE_LOG(LogTemp,Display,TEXT("HUSH_KEY %s ok=%d"),Name,bPass?1:0);
        bAutoValid&=bPass;
    };
    Expect(19,TEXT("walk"),Pos.X>Spawn.X+40 && Pos.X<Spawn.X+80);
    Expect(26,TEXT("crouch"),bCrouch);
    Expect(33,TEXT("echo"),Screen==EScreen::Echo);
    Expect(39,TEXT("shutter"),!bWantDoorOpen && DoorAlpha<1.f);
    Expect(47,TEXT("seal"),bCloseBypass);
    Expect(53,TEXT("baseline"),bBaseline);
    Expect(60,TEXT("emit"),bHasClue && Pings>0);
    Expect(68,TEXT("shade"),Screen==EScreen::Shade && Shot==EShot::Profile);
    Expect(74,TEXT("lighting"),!bLights);
    Expect(80,TEXT("camera"),Shot==EShot::Wide);
    Expect(86,TEXT("reset"),bLights && Shot==EShot::Profile);
    Expect(92,TEXT("mission"),Screen==EScreen::Play);
    Expect(99,TEXT("diagnostics"),bDebug);
    Expect(114,TEXT("leak"),bLeak && !bCloseBypass && !bWantDoorOpen && !BypassL->bIncluded);
    Expect(122,TEXT("leak_to_seal"),!bLeak && bCloseBypass && Door->bSealWhenClosed);
    Expect(128,TEXT("hide_hud"),bHideHUD);
    Expect(134,TEXT("show_hud"),!bHideHUD);
    if(Step==137) Complete(bAutoValid);
}
