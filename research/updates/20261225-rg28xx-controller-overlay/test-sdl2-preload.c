#include <SDL.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern void fixture_set(int button,int trigger);
extern void fixture_set_left(int trigger);
static void push(Uint8 b, int up){SDL_Event e={0};e.type=up?SDL_CONTROLLERBUTTONUP:SDL_CONTROLLERBUTTONDOWN;e.cbutton.type=e.type;e.cbutton.which=77;e.cbutton.button=b;assert(SDL_PushEvent(&e)==1);}
static void axis(int value){SDL_Event e={0};e.type=SDL_CONTROLLERAXISMOTION;e.caxis.which=77;e.caxis.axis=SDL_CONTROLLER_AXIS_TRIGGERRIGHT;e.caxis.value=value;assert(SDL_PushEvent(&e)==1);}
static void drain(void){SDL_Event e;while(SDL_PollEvent(&e)){}}
static void press(Uint8 b){push(b,0);push(b,1);drain();}
static void press_trigger(void){axis(32767);axis(0);drain();}
static SDL_Event next(int type){SDL_Event e;for(int i=0;i<20;i++)while(SDL_PollEvent(&e))if(e.type==type)return e;assert(0);return e;}
int main(void){
 assert(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMECONTROLLER)==0);
 SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_ES);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,2);SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,0);
 SDL_Window *w=SDL_CreateWindow("remap-fixture",0,0,640,480,SDL_WINDOW_OPENGL|SDL_WINDOW_HIDDEN);if(!w){fprintf(stderr,"%s\n",SDL_GetError());return 2;}
 SDL_GLContext ctx=SDL_GL_CreateContext(w);if(!ctx){fprintf(stderr,"%s\n",SDL_GetError());return 3;}
 SDL_GL_SwapWindow(w);drain();
 press(SDL_CONTROLLER_BUTTON_GUIDE);
 for(int i=0;i<6;i++)press(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
 press(SDL_CONTROLLER_BUTTON_A); /* open remap */
 press(SDL_CONTROLLER_BUTTON_A); /* capture game A */
 press(SDL_CONTROLLER_BUTTON_X); /* actual physical X */
 for(int i=0;i<5;i++)press(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
 press(SDL_CONTROLLER_BUTTON_A); /* capture game R1 */
 press_trigger();                /* actual physical R2 */
 for(int i=0;i<2;i++)press(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
 press(SDL_CONTROLLER_BUTTON_DPAD_RIGHT); /* swap directional mode */
 press(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
 press(SDL_CONTROLLER_BUTTON_A); /* explicit apply */
 press(SDL_CONTROLLER_BUTTON_B); /* exit overlay */
 push(SDL_CONTROLLER_BUTTON_X,0);SDL_Event e=next(SDL_CONTROLLERBUTTONDOWN);assert(e.cbutton.button==SDL_CONTROLLER_BUTTON_A);
 push(SDL_CONTROLLER_BUTTON_X,1);drain();
 axis(32767);e=next(SDL_CONTROLLERBUTTONDOWN);assert(e.cbutton.button==SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
 axis(0);e=next(SDL_CONTROLLERBUTTONUP);assert(e.cbutton.button==SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
 push(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,0);e=next(SDL_CONTROLLERAXISMOTION);assert(e.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT && e.caxis.value==32767);
 push(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,1);drain();
 SDL_GameController *dummy=(SDL_GameController *)1;
 fixture_set_left(0); assert(SDL_GameControllerGetAxis(dummy,SDL_CONTROLLER_AXIS_TRIGGERLEFT)==32767);
 fixture_set_left(32767); assert(SDL_GameControllerGetAxis(dummy,SDL_CONTROLLER_AXIS_TRIGGERLEFT)==0);
 fixture_set_left(0);
 fixture_set(SDL_CONTROLLER_BUTTON_DPAD_UP,0);
 assert(SDL_GameControllerGetButton(dummy,SDL_CONTROLLER_BUTTON_DPAD_UP)==1);
 fixture_set(SDL_CONTROLLER_BUTTON_X,0);
 assert(SDL_GameControllerGetButton(dummy, SDL_CONTROLLER_BUTTON_A)==1);
 assert(SDL_GameControllerGetButton(dummy, SDL_CONTROLLER_BUTTON_X)==0);
 fixture_set(-1,32767);
 assert(SDL_GameControllerGetButton(dummy, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)==1);
 assert(SDL_GameControllerGetAxis(dummy,SDL_CONTROLLER_AXIS_TRIGGERRIGHT)==0);
 fixture_set(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,0);
 assert(SDL_GameControllerGetAxis(dummy,SDL_CONTROLLER_AXIS_TRIGGERRIGHT)==32767);
 assert(SDL_GameControllerGetButton(dummy,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)==0);
 /* Open Overlay tab and choose its last row Quit Game. Press A, then SDL_QUIT
      must reach the application normally (no kill signal or shortcut to _exit). */
 press(SDL_CONTROLLER_BUTTON_GUIDE);
 for(int i=0;i<7;i++)press(SDL_CONTROLLER_BUTTON_DPAD_DOWN);
 push(SDL_CONTROLLER_BUTTON_A,0);
 e=next(SDL_QUIT);assert(e.type==SDL_QUIT);
 SDL_GL_DeleteContext(ctx);SDL_DestroyWindow(w);SDL_Quit();
 puts("SDL shim: raw button capture, R2 capture, Apply, event conversions, state polling conversions, D-pad/L2 swap, and clean SDL quit passed"); return 0;
}
