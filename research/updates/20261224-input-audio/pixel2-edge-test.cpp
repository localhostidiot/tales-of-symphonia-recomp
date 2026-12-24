#include <SDL.h>
#include <cassert>
#include <cstdio>
#include <cstring>
int main(){
 SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI,"0");
 assert(SDL_Init(SDL_INIT_EVENTS|SDL_INIT_GAMECONTROLLER)==0);
 SDL_VirtualJoystickDesc desc{};desc.version=SDL_VIRTUAL_JOYSTICK_DESC_VERSION;desc.type=SDL_JOYSTICK_TYPE_GAMECONTROLLER;
 desc.naxes=SDL_CONTROLLER_AXIS_MAX;desc.nbuttons=SDL_CONTROLLER_BUTTON_MAX;desc.name="gkd_pixel2_joypad";
 desc.button_mask=(1u<<SDL_CONTROLLER_BUTTON_MAX)-1; desc.axis_mask=(1u<<SDL_CONTROLLER_AXIS_MAX)-1;
 int index=SDL_JoystickAttachVirtualEx(&desc);assert(index>=0);
 SDL_GameController* gc=SDL_GameControllerOpen(index);assert(gc);
 SDL_Joystick* js=SDL_GameControllerGetJoystick(gc);assert(js);
 SDL_Event e;while(SDL_PollEvent(&e)){}
 assert(SDL_JoystickSetVirtualButton(js,SDL_CONTROLLER_BUTTON_A,1)==0);SDL_JoystickUpdate();
 assert(SDL_JoystickSetVirtualButton(js,SDL_CONTROLLER_BUTTON_A,0)==0);SDL_JoystickUpdate();
 bool edge=false,up=false;while(SDL_PollEvent(&e)){
  if(e.type==SDL_CONTROLLERBUTTONDOWN && e.cbutton.button==SDL_CONTROLLER_BUTTON_A){
   auto* c=SDL_GameControllerFromInstanceID(e.cbutton.which);
   if(c&&!std::strcmp(SDL_GameControllerName(c),"gkd_pixel2_joypad"))edge=true;
  }
  if(e.type==SDL_CONTROLLERBUTTONUP && e.cbutton.button==SDL_CONTROLLER_BUTTON_A)up=true;
 }
 bool sampled=SDL_GameControllerGetButton(gc,SDL_CONTROLLER_BUTTON_A);
 assert(edge&&up&&!sampled);
 bool guarded=sampled||edge;assert(guarded);edge=false;assert(!(sampled||edge));
 std::puts("Fast physical-style A tap: latest SDL state loses the edge, guarded sample retains exactly one field.");
 SDL_GameControllerClose(gc);SDL_JoystickDetachVirtual(index);SDL_Quit();
}