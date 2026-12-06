// DEAD TIDE: input (part of the unity build, included by src/main.c)
// ------------------------------------------------------------------ input
typedef struct { SDL_GameController *gc; SDL_Joystick *js; SDL_JoystickID id; } Pad;
static Pad pads[4]; static int npads;
typedef struct { float lx,ly,rx,ry,rt; bool a,b,x,y,start,back,up,down,left,right,lb,rb; } PadState;
static PadState padNow[4], padPrev[4];
static void scanPads(void){
    for(int i=0;i<npads;i++){ bool att = pads[i].gc? SDL_GameControllerGetAttached(pads[i].gc) : SDL_JoystickGetAttached(pads[i].js);
        if(!att){ if(pads[i].gc) SDL_GameControllerClose(pads[i].gc); else SDL_JoystickClose(pads[i].js); pads[i]=pads[--npads]; i--; } }
    for(int j=0;j<SDL_NumJoysticks()&&npads<4;j++){
        SDL_JoystickID id=SDL_JoystickGetDeviceInstanceID(j); bool have=false;
        for(int i=0;i<npads;i++) if(pads[i].id==id) have=true; if(have) continue;
        Pad p={0}; p.id=id;
        if(SDL_IsGameController(j)){ p.gc=SDL_GameControllerOpen(j); if(!p.gc) continue; p.js=SDL_GameControllerGetJoystick(p.gc);
            printf("Pad %d: %s\n",npads,SDL_GameControllerName(p.gc)); }
        else { p.js=SDL_JoystickOpen(j); if(!p.js) continue; printf("Pad %d (raw joystick): %s\n",npads,SDL_JoystickName(p.js)); }
        pads[npads++]=p;
    }
}
static float ax(SDL_GameController *g,SDL_GameControllerAxis a){ return SDL_GameControllerGetAxis(g,a)/32767.0f; }
static void readPads(void){
    for(int i=0;i<4;i++){ padPrev[i]=padNow[i]; memset(&padNow[i],0,sizeof(PadState)); }
    for(int i=0;i<npads;i++){ PadState *s=&padNow[i]; SDL_GameController *g=pads[i].gc;
        if(g){
            s->lx=ax(g,SDL_CONTROLLER_AXIS_LEFTX); s->ly=ax(g,SDL_CONTROLLER_AXIS_LEFTY);
            s->rx=ax(g,SDL_CONTROLLER_AXIS_RIGHTX); s->ry=ax(g,SDL_CONTROLLER_AXIS_RIGHTY); s->rt=ax(g,SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
            s->a=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_A); s->b=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_B);
            s->y=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_Y); s->rb=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
            s->x=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_X); s->lb=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
            s->start=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_START); s->back=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_BACK);
            s->up=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_DPAD_UP); s->down=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_DPAD_DOWN);
            s->left=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_DPAD_LEFT); s->right=SDL_GameControllerGetButton(g,SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
        } else { SDL_Joystick *j=pads[i].js; int na=SDL_JoystickNumAxes(j), nb=SDL_JoystickNumButtons(j);
            if(na>1){ s->lx=SDL_JoystickGetAxis(j,0)/32767.0f; s->ly=SDL_JoystickGetAxis(j,1)/32767.0f; }
            if(na>4){ s->rx=SDL_JoystickGetAxis(j,3)/32767.0f; s->ry=SDL_JoystickGetAxis(j,4)/32767.0f; } else if(na>3){ s->rx=SDL_JoystickGetAxis(j,2)/32767.0f; s->ry=SDL_JoystickGetAxis(j,3)/32767.0f; }
            if(nb>0) s->a=SDL_JoystickGetButton(j,0); if(nb>1) s->b=SDL_JoystickGetButton(j,1); if(nb>2) s->x=SDL_JoystickGetButton(j,2); if(nb>3) s->y=SDL_JoystickGetButton(j,3);
            if(nb>4) s->lb=SDL_JoystickGetButton(j,4); if(nb>5) s->rb=SDL_JoystickGetButton(j,5); if(nb>7&&SDL_JoystickGetButton(j,7)) s->rt=1;   // raw pads: button 7 is usually the right trigger
            if(nb>7) s->start=SDL_JoystickGetButton(j,7)||(nb>9&&SDL_JoystickGetButton(j,9)); if(nb>6) s->back=SDL_JoystickGetButton(j,6)||(nb>8&&SDL_JoystickGetButton(j,8));
            if(SDL_JoystickNumHats(j)>0){ Uint8 h=SDL_JoystickGetHat(j,0); s->up=h&SDL_HAT_UP; s->down=h&SDL_HAT_DOWN; s->left=h&SDL_HAT_LEFT; s->right=h&SDL_HAT_RIGHT; }
        }
    }
}
#define PRESSED(i,f) (padNow[i].f && !padPrev[i].f)
