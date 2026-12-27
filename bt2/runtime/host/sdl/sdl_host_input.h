// Host input through SDL3 (Android, Linux): the first connected gamepad and the keyboard, in the same
// neutral form as the Win32 reader (host/host_input.h). Keys are asked by Win32 virtual-key code, as the
// settings file stores them (host/input_mapping.h), and looked up as SDL scancodes. SDL's events are
// pumped by the window (host/sdl/sdl_viewer_window.h), which keeps the states read here current.
#pragma once
#include "host/gamepad.h"
#include <SDL3/SDL.h>
#include <cstdint>
#include <cstring>

class HostInput {
public:
    HostInput() {
#ifdef __ANDROID__
        SDL_SetHint(SDL_HINT_JOYSTICK_HIDAPI, "0");
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
#endif
        SDL_InitSubSystem(SDL_INIT_GAMEPAD);
    }
    HostInput(const HostInput&)=delete;
    HostInput& operator=(const HostInput&)=delete;
    ~HostInput() {for(auto*& pad:pads_)if(pad)SDL_CloseGamepad(pad);SDL_QuitSubSystem(SDL_INIT_GAMEPAD);}

    // The first connected gamepad (index 0) or the second (index 1, "Second controller"), pinned by SDL_JoystickID so
    // disconnect/reconnect never causes P1 and P2 to open the same controller.
    GamepadState gamepad(unsigned index=0) {
        const unsigned slot=index&1;
        auto*& pad_=pads_[slot];
        if(pad_ && !SDL_GamepadConnected(pad_)) {
            SDL_CloseGamepad(pad_);
            pad_=nullptr;
            pad_ids_[slot]=0;
            dig_l2_[slot]=dig_r2_[slot]=false;
        }
        if(!pad_) {
            autoMapGenericJoysticks();
            int count=0;
            if(SDL_JoystickID* ids=SDL_GetGamepads(&count)) {
                const SDL_JoystickID other=pad_ids_[slot^1];
                SDL_JoystickID pick=0;
                for(int i=0;i<count;i++) {
                    if(SDL_IsJoystickVirtual(ids[i]))continue;
                    if(ids[i]==other)continue;
                    pick=ids[i];
                    break;
                }
                if(pick!=0) {
                    pad_=SDL_OpenGamepad(pick);
                    if(pad_) {
                        pad_ids_[slot]=pick;
                        setupDigitalTriggers(slot,pick);
                    }
                }
                SDL_free(ids);
            }
        }
        SDL_Gamepad* g=pad_;
        if(!g)return {};
        GamepadState s;s.connected=true;
        const auto set=[&](GamepadState::Button b,bool on){if(on)s.buttons|=1u<<b;};
        const auto button=[&](SDL_GamepadButton b){return SDL_GetGamepadButton(g,b);};
        set(GamepadState::South,button(SDL_GAMEPAD_BUTTON_SOUTH));set(GamepadState::East,button(SDL_GAMEPAD_BUTTON_EAST));
        set(GamepadState::West,button(SDL_GAMEPAD_BUTTON_WEST));set(GamepadState::North,button(SDL_GAMEPAD_BUTTON_NORTH));
        set(GamepadState::LeftShoulder,button(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER));set(GamepadState::RightShoulder,button(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER));
        // Triggers: analog axis past XInput's threshold (30 of 255), OR Android digital KEYCODE_BUTTON_L2/R2 (b15/b16) fallback.
        SDL_Joystick* js=SDL_GetGamepadJoystick(g);
        const bool lt=SDL_GetGamepadAxis(g,SDL_GAMEPAD_AXIS_LEFT_TRIGGER)>trigger_threshold ||
            (dig_l2_[slot] && js && SDL_GetJoystickButton(js,15));
        const bool rt=SDL_GetGamepadAxis(g,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)>trigger_threshold ||
            (dig_r2_[slot] && js && SDL_GetJoystickButton(js,16));
        set(GamepadState::LeftTrigger,lt);
        set(GamepadState::RightTrigger,rt);
        set(GamepadState::Back,button(SDL_GAMEPAD_BUTTON_BACK));set(GamepadState::Start,button(SDL_GAMEPAD_BUTTON_START));
        set(GamepadState::LeftStick,button(SDL_GAMEPAD_BUTTON_LEFT_STICK));set(GamepadState::RightStick,button(SDL_GAMEPAD_BUTTON_RIGHT_STICK));
        set(GamepadState::Up,button(SDL_GAMEPAD_BUTTON_DPAD_UP));set(GamepadState::Down,button(SDL_GAMEPAD_BUTTON_DPAD_DOWN));
        set(GamepadState::Left,button(SDL_GAMEPAD_BUTTON_DPAD_LEFT));set(GamepadState::Right,button(SDL_GAMEPAD_BUTTON_DPAD_RIGHT));
        set(GamepadState::Guide,button(SDL_GAMEPAD_BUTTON_GUIDE));
        // SDL's axes are signed with down positive; the neutral form is 0..255 with up at 0.
        const auto axis=[&](SDL_GamepadAxis a){return std::uint8_t((int(SDL_GetGamepadAxis(g,a))+32768)>>8);};
        s.lx=axis(SDL_GAMEPAD_AXIS_LEFTX);s.ly=axis(SDL_GAMEPAD_AXIS_LEFTY);
        s.rx=axis(SDL_GAMEPAD_AXIS_RIGHTX);s.ry=axis(SDL_GAMEPAD_AXIS_RIGHTY);
        return s;
    }
    // Whether a key (Win32 virtual-key code) is down right now.
    static bool keyDown(std::uint8_t key) {
        const SDL_Scancode code=scancode(key);
        if(code==SDL_SCANCODE_UNKNOWN)return false;
        int count=0;const bool* keys=SDL_GetKeyboardState(&count);
        return keys && int(code)<count && keys[code];
    }

private:
    static constexpr Sint16 trigger_threshold=30*32767/255;
    SDL_Gamepad* pads_[2]={nullptr,nullptr};
    SDL_JoystickID pad_ids_[2]={0,0};
    bool dig_l2_[2]={false,false};
    bool dig_r2_[2]={false,false};

    void autoMapGenericJoysticks() {
        static SDL_JoystickID tried[16]={};
        static int triedCount=0;
        int nj=0;
        SDL_JoystickID* js=SDL_GetJoysticks(&nj);
        if(!js)return;
        for(int j=0;j<nj;j++) {
            if(SDL_IsGamepad(js[j]) || SDL_IsJoystickVirtual(js[j]))continue;
            int s=0;
            for(;s<triedCount && tried[s]!=js[j];s++) {}
            if(s<triedCount)continue;
            if(triedCount<16)tried[triedCount++]=js[j];
            if(SDL_Joystick* raw=SDL_OpenJoystick(js[j])) {
                static const char* const kButton[12]={"y","b","a","x","lefttrigger","righttrigger","leftshoulder","rightshoulder","back","start","leftstick","rightstick"};
                static const char* const kAxis[4]={"leftx","lefty","rightx","righty"};
                char guid[64],map[1024];
                const char* name=SDL_GetJoystickName(raw);
                const int buttons=SDL_GetNumJoystickButtons(raw),axes=SDL_GetNumJoystickAxes(raw);
                int first=0;
#ifdef __ANDROID__
                if(buttons>20)first=20;
#endif
                SDL_GUIDToString(SDL_GetJoystickGUID(raw),guid,int(sizeof(guid)));
                std::size_t used=std::size_t(SDL_snprintf(map,sizeof(map),"%s,%s,",guid,name&&name[0]?name:"Controller"));
                for(int b=0;b<12 && first+b<buttons && used<sizeof(map);b++)
                    used+=std::size_t(SDL_snprintf(map+used,sizeof(map)-used,"%s:b%d,",kButton[b],first+b));
                if(SDL_GetNumJoystickHats(raw)>0 && used<sizeof(map))
                    used+=std::size_t(SDL_snprintf(map+used,sizeof(map)-used,"dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8,"));
                for(int b=0;b<4 && b<axes && used<sizeof(map);b++)
                    used+=std::size_t(SDL_snprintf(map+used,sizeof(map)-used,"%s:a%d,",kAxis[b],b));
                if(buttons-first>=4 && used<sizeof(map))SDL_AddGamepadMapping(map);
                SDL_CloseJoystick(raw);
            }
        }
        SDL_free(js);
    }

    static bool mappingUses(const char* m,const char* input) {
        if(!m)return false;
        const std::size_t n=std::strlen(input);
        for(const char* at=std::strstr(m,input);at;at=std::strstr(at+1,input))
            if(at>m && at[-1]==':' && (at[n]==',' || at[n]=='\0'))return true;
        return false;
    }
    void setupDigitalTriggers(unsigned slot,SDL_JoystickID id) {
        dig_l2_[slot]=dig_r2_[slot]=false;
#ifdef __ANDROID__
        SDL_Gamepad* pad=pads_[slot];
        if(!pad || SDL_IsJoystickVirtual(id))return;
        SDL_Joystick* js=SDL_GetGamepadJoystick(pad);
        const int nbtns=js?SDL_GetNumJoystickButtons(js):0;
        char* m=SDL_GetGamepadMapping(pad);
        if(!SDL_GamepadHasAxis(pad,SDL_GAMEPAD_AXIS_LEFT_TRIGGER) && !SDL_GamepadHasAxis(pad,SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)) {
            const SDL_GUID guid=SDL_GetGamepadGUIDForID(id);
            const unsigned keys=unsigned(guid.data[12])|unsigned(guid.data[13])<<8;
            if((keys&(1u<<15)) && nbtns>=16 && m && !mappingUses(m,"b15") && !mappingUses(m,"b16")) {
                char* more=nullptr;
                const bool r2=nbtns>=17;
                if(SDL_asprintf(&more,"%s%slefttrigger:b15,%s",m,m[0]!='\0' && m[std::strlen(m)-1]!=','?",":"",r2?"righttrigger:b16,":"")>0) {
                    SDL_AddGamepadMapping(more);
                    SDL_free(more);
                }
            }
        }
        if(nbtns>15 && (!m || !mappingUses(m,"b15")))dig_l2_[slot]=true;
        if(nbtns>16 && (!m || !mappingUses(m,"b16")))dig_r2_[slot]=true;
        SDL_free(m);
#else
        (void)slot;(void)id;
#endif
    }

    // The virtual-key codes a settings file can hold that a phone or PC keyboard has.
    static SDL_Scancode scancode(std::uint8_t key) {
        if(key>='A' && key<='Z')return SDL_Scancode(SDL_SCANCODE_A+(key-'A'));
        if(key>='1' && key<='9')return SDL_Scancode(SDL_SCANCODE_1+(key-'1'));
        if(key>=0x70 && key<=0x7B)return SDL_Scancode(SDL_SCANCODE_F1+(key-0x70)); // F1..F12
        switch(key) {
        case '0':return SDL_SCANCODE_0;
        case 0x08:return SDL_SCANCODE_BACKSPACE;
        case 0x09:return SDL_SCANCODE_TAB;
        case 0x0D:return SDL_SCANCODE_RETURN;
        case 0x10:case 0xA0:return SDL_SCANCODE_LSHIFT;
        case 0xA1:return SDL_SCANCODE_RSHIFT;
        case 0x11:case 0xA2:return SDL_SCANCODE_LCTRL;
        case 0xA3:return SDL_SCANCODE_RCTRL;
        case 0x12:case 0xA4:return SDL_SCANCODE_LALT;
        case 0x1B:return SDL_SCANCODE_ESCAPE;
        case 0x20:return SDL_SCANCODE_SPACE;
        case 0x25:return SDL_SCANCODE_LEFT;
        case 0x26:return SDL_SCANCODE_UP;
        case 0x27:return SDL_SCANCODE_RIGHT;
        case 0x28:return SDL_SCANCODE_DOWN;
        default:return SDL_SCANCODE_UNKNOWN;
        }
    }
};
