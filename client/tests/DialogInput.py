#!/usr/bin/env python3
"""El click y el Enter de un cartel no llegan al mundo ni al chat: Input_OnEvent y DialogInput reales."""
import argparse,re,tempfile
from pathlib import Path
from SceneObjectPointer import ROOT,build_and_run,dialog_messages

PRE=r'''
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#ifndef _WIN32
#define __cdecl
#endif
using DWORD=std::uint32_t;using WORD=std::uint16_t;using BYTE=unsigned char;
#define Require(ok) do{if(!(ok)){std::fprintf(stderr,"Falla en %s: %s\n",step,#ok);std::exit(1);}}while(0)
const char* step="";
DWORD ErrorMessage,MouseX,MouseY,MouseLButton,MouseLButtonPush,MouseLButtonPop,MouseRButton,MouseRButtonPush;
DWORD DAT_055ca019,DAT_055ca038,DAT_055ca03c,DAT_055ca040,DAT_07e11cec[10],InputIndex,InputNumber,InputEnable,GuildInputEnable;
int SceneFlag,InputGold;char DAT_07eaa179,DAT_083a4299,GoldInputEnable,InputTextHide[10],InputText[10][256],DAT_07db8810;int InputLength[10];
struct OBJECT{};struct CHARACTER{struct{short Type;}Helper;BYTE SafeZone;}hero;CHARACTER* Hero=&hero;
struct{int GetHeight(){return 480;}int UiXFromPixel(int x){return x;}}gWindow;
struct{void Drag(int,int){}bool Wheel(int){return false;}void BeginDrag(int,int){}void EndDrag(){}}gCamera3D;
namespace Platform{struct Input{bool enter;int KeyState(int key){return key==13&&enter?0x8000:0;}void CaptureMouse(bool){}std::string ClipboardText(){return "";}}input;Input& GetInput(){return input;}}
namespace EmoteMenu{bool Wheel(int){return false;}}namespace SkinWindow{bool OnChar(int){return false;}}namespace AccountWindow{bool OnChar(int){return false;}}
namespace TextEngine{std::size_t PreviousCluster(std::string_view,std::size_t n){return n-1;}std::size_t Decode(std::string_view,std::size_t,char32_t&){return 1;}}
namespace NetText{enum{ChatMessageSize=200,CharacterNameSize=40,CharacterNameClusters=10};}
namespace ChatRules{enum{MaxBytes=199,MaxLetters=120};}
namespace ChatHistory{void ResetBrowse(){}void Push(const char*){}}
namespace UIState{bool HasModalDialog(){return ErrorMessage!=0;}}
unsigned sent;
void ChatListBox_AddWheel(int){}void Input_SetLimit(int,int,int){}void PlayBuffer(int,int,int){}void CheckChatText(char*){}
bool Chat_TryAssignMacro(const char*){return false;}enum class ChatLine{Sent,Handled,Kept};ChatLine answer=ChatLine::Sent;ChatLine Chat_SendChatLine(const char*){++sent;return answer;}
static bool Input_AppendCharacter(DWORD,std::uint32_t){return true;}
'''
MAIN=r'''
constexpr int Ok=300,Side=100;
unsigned accepted,walks,casts;DWORD next;
// Como un aviso: el botón consume sólo MouseLButtonPush. Las opciones piden también MouseLButton.
void UI_InGameMenu(){
 if(!ErrorMessage)return;
 const bool click=MouseLButtonPush==1&&MouseX==Ok&&ErrorMessage!=MESSAGE_INPUT_GOLD&&(ErrorMessage!=MESSAGE_OPTIONS||MouseLButton);
 if(!click&&(!DAT_055ca038||ErrorMessage==MESSAGE_PARTY))return;
 if(click)MouseLButtonPush=0;
 DAT_055ca038=0;GoldInputEnable=0;ErrorMessage=next;next=0;++accepted;
}
void Step(){
 DialogInput::Tick();
 if(SceneFlag==5){
  if(!ErrorMessage&&(MouseLButton||MouseLButtonPush||MouseLButtonPop||DAT_083a4299))++walks;
  if(MouseRButton||MouseRButtonPush)++casts;
  if(!ErrorMessage)MouseLButtonPush=MouseLButtonPop=DAT_083a4299=0;
  MouseRButtonPush=0;
 }
 DAT_055ca038=0;Input_EndSimStep();
}
using Type=Platform::InputEventType;
void Send(Type type){Platform::InputEvent event{type};Input_OnEvent(event);}
void Enter(){Platform::input.enter=true;Platform::InputEvent event{Type::Text};event.character=13;Input_OnEvent(event);}
void Reset(const char* name,DWORD message){
 step=name;Platform::input.enter=false;ErrorMessage=0;Send(Type::LeftDown);Send(Type::LeftUp);Send(Type::RightUp);Step();Step();
 SceneFlag=5;MouseX=Ok;InputEnable=GoldInputEnable=0;accepted=walks=casts=sent=0;ErrorMessage=message;
}
int main(){
 Reset("click que cierra",MESSAGE_NOT_ENOUGH_GOLD);
 Send(Type::LeftDown);Require(!MouseLButton&&!MouseLButtonPush);
 Step();Require(accepted==1);Step();Send(Type::LeftUp);Step();Require(!walks);
 Send(Type::LeftDown);Step();Send(Type::LeftUp);Step();Require(walks);

 Reset("click corto",MESSAGE_NOT_ENOUGH_GOLD);
 Send(Type::LeftDown);Send(Type::LeftUp);Step();Step();Require(accepted==1&&!walks);

 Reset("Cerrar de las opciones",MESSAGE_OPTIONS);
 Send(Type::LeftDown);Step();Require(accepted==1);Step();Send(Type::LeftUp);Step();Require(!walks);

 Reset("la tecla del PIN no queda apretada",0);DAT_07eaa179=1;
 Step();Require(DAT_07eaa179);ErrorMessage=MESSAGE_NOT_ENOUGH_GOLD;Step();Require(!DAT_07eaa179);

 Reset("click al costado",MESSAGE_NOT_ENOUGH_GOLD);MouseX=Side;
 Send(Type::LeftDown);Step();Require(!accepted&&!MouseLButtonPush);ErrorMessage=0;Step();Send(Type::LeftUp);Step();Require(!walks);

 Reset("lo cierra el server antes de leer el click",MESSAGE_NOT_ENOUGH_GOLD);
 Send(Type::LeftDown);ErrorMessage=0;Step();Send(Type::LeftUp);Step();Require(!walks);
 ErrorMessage=MESSAGE_NOT_ENOUGH_GOLD;Step();Require(!accepted);

 Reset("doble click",MESSAGE_NOT_ENOUGH_GOLD);
 Send(Type::LeftDown);Step();Send(Type::LeftUp);Step();Send(Type::LeftDoubleClick);Step();Send(Type::LeftUp);Step();Require(accepted==1&&!walks);
 Send(Type::LeftDown);Step();Send(Type::LeftUp);Send(Type::LeftDoubleClick);Require(DAT_083a4299);

 Reset("se abre entre los dos clicks",0);
 Send(Type::LeftDown);Step();Send(Type::LeftUp);Step();walks=0;ErrorMessage=MESSAGE_NOT_ENOUGH_GOLD;
 Send(Type::LeftDoubleClick);Require(!DAT_083a4299);ErrorMessage=0;Step();Send(Type::LeftUp);Step();Require(!walks&&!accepted);

 Reset("se suelta justo antes de que se abra",0);
 Send(Type::LeftDown);Step();Send(Type::LeftUp);walks=0;ErrorMessage=MESSAGE_NOT_ENOUGH_GOLD;Step();Require(!MouseLButtonPop);ErrorMessage=0;Step();Require(!walks&&!accepted);

 Reset("se abre con el botón apretado",0);
 Send(Type::LeftDown);Step();Require(walks==1);ErrorMessage=MESSAGE_NOT_ENOUGH_GOLD;Step();Require(!accepted);
 ErrorMessage=0;Step();Send(Type::LeftUp);Step();Require(walks==1);
 Send(Type::LeftDown);ErrorMessage=MESSAGE_NOT_ENOUGH_GOLD;Step();Require(!accepted);

 Reset("botón derecho",MESSAGE_NOT_ENOUGH_GOLD);
 Send(Type::RightDown);Require(!MouseRButtonPush);Step();ErrorMessage=0;Step();Send(Type::RightUp);Step();Require(!casts);
 Send(Type::RightDown);Step();Require(casts==1);ErrorMessage=MESSAGE_NOT_ENOUGH_GOLD;Step();ErrorMessage=0;Step();Require(casts==1);

 Reset("Enter mantenido",MESSAGE_NOT_ENOUGH_GOLD);
 Enter();Require(!InputEnable);Step();Require(accepted==1);Enter();Step();Enter();Require(!InputEnable&&!DAT_055ca038);
 Platform::input.enter=false;Step();Enter();Require(InputEnable);

 Reset("Enter que ya estaba apretado",0);InputEnable=1;
 Enter();Require(!InputEnable);Step();ErrorMessage=MESSAGE_NOT_ENOUGH_GOLD;Enter();Step();Require(!accepted&&!InputEnable);
 Platform::input.enter=false;Step();Enter();Step();Require(accepted==1);

 Reset("lo cierra el server antes de leer el Enter",MESSAGE_NOT_ENOUGH_GOLD);
 Enter();ErrorMessage=0;Step();Require(!InputEnable);

 Reset("Enter con una invitación a party",MESSAGE_PARTY);
 Enter();Step();Require(ErrorMessage&&!accepted&&InputEnable);Enter();Step();Require(InputEnable);
 Platform::input.enter=false;Step();Enter();Step();Require(!InputEnable);

 Reset("Enter con otro cartel en espera",MESSAGE_NOT_ENOUGH_GOLD);next=MESSAGE_NOT_ENOUGH_GOLD;
 Enter();Step();Require(accepted==1&&ErrorMessage&&!InputEnable);Enter();Step();Require(accepted==1);

 Reset("Enter en el importe de zen",MESSAGE_INPUT_GOLD);GoldInputEnable=1;std::strcpy(InputText[0],"1234");
 Enter();Require(InputGold==1234);Step();Require(accepted==1);Enter();Require(!InputEnable);

 Reset("Enter con una línea a medio escribir",MESSAGE_NOT_ENOUGH_GOLD);InputEnable=1;std::strcpy(InputText[0],"hola");InputLength[0]=4;
 Enter();Require(sent==1&&!InputEnable);Step();Enter();Require(!InputEnable);

 Reset("una línea que no sale queda en el campo",0);InputEnable=1;answer=ChatLine::Kept;std::strcpy(InputText[0],"hola");InputLength[0]=4;
 Enter();Enter();Require(sent==2&&InputEnable&&InputLength[0]==4&&!std::strcmp(InputText[0],"hola"));
 answer=ChatLine::Sent;InputIndex=1;Enter();Require(sent==3&&!InputEnable&&!InputLength[0]);InputIndex=0;   // también con el cursor en el susurro

 Reset("el login no cambia",MESSAGE_LOGIN_WRONG_PASSWORD);SceneFlag=2;MouseX=Side;
 Send(Type::LeftDown);Step();Require(MouseLButton&&MouseLButtonPush);
 Enter();Require(DAT_055ca038);Step();Require(accepted==1);Enter();Require(!DAT_055ca038);
 std::puts("DialogInput: click, doble click, botón derecho y Enter de un cartel OK");
}
'''
def source(path):
    return re.sub(r'(?m)^#(?:include|pragma once).*$','',(ROOT/path).read_text(encoding='utf-8'))
def harness():
    loop=re.sub(r'//[^\n]*','',source('src/game/core/Game_MainLoop.cpp'))
    if loop.count('DialogInput::Tick();')!=1 or re.search(r'\bUI_InGameMenu\s*\(',loop):raise RuntimeError('Game_MainLoop: el cartel se atiende sólo en DialogInput::Tick')
    wndproc=source('src/platform/input/Input_WndProc.cpp')
    start=wndproc.index('static bool s_leftPushPendingRelease');end=wndproc.index('// Agrega un carácter al slot de texto activo.')
    events=source('src/platform/IInput.h');events='namespace Platform {'+events[events.index('enum class InputEventType'):events.index('struct ImeState')]+'}'
    rule=source('src/ui/DialogInput.h')+'void UI_InGameMenu();void Input_OnEvent(const Platform::InputEvent&);'+source('src/ui/DialogInput.cpp')
    return PRE+dialog_messages()+events+rule+wndproc[start:end]+MAIN
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--architecture',choices=('Win32','x64'),default='x64');p.add_argument('--generator');a=p.parse_args()
    with tempfile.TemporaryDirectory(prefix='mu-dialog-input-')as t:print(build_and_run(Path(t)/'current',harness(),a),end='')
if __name__=='__main__':main()
