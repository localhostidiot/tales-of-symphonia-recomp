#include <SDL.h>
static int held=-1,rv=0,lv=0;
void fixture_set(int button,int trigger){held=button;rv=trigger;}
void fixture_set_left(int trigger){lv=trigger;}
Uint8 SDL_GameControllerGetButton(SDL_GameController *c,SDL_GameControllerButton b){return c!=0 && b==held;}
Sint16 SDL_GameControllerGetAxis(SDL_GameController *c,SDL_GameControllerAxis a){return c!=0 ? (a==SDL_CONTROLLER_AXIS_TRIGGERRIGHT ? rv : a==SDL_CONTROLLER_AXIS_TRIGGERLEFT ? lv:0):0;}
