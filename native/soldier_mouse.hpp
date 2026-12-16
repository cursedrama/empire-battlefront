#pragma once
// The observer has no visible window. Register only while FoC has focus.
// Relative packets work at desktop edges without clipping or warping the cursor.
class SoldierMouse {
    HWND window_{};
    bool active_=false;
    bool listen(bool enabled){
        RAWINPUTDEVICE device{1,2,enabled?DWORD(RIDEV_INPUTSINK):DWORD(RIDEV_REMOVE),
                              enabled?window_:nullptr};
        if(!RegisterRawInputDevices(&device,1,sizeof(device)))return false;
        active_=enabled;
        return true;
    }
public:
    bool open(){
        window_=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,
                                nullptr,GetModuleHandleW(nullptr),nullptr);
        return window_!=nullptr;
    }
    ~SoldierMouse(){
        if(active_)listen(false);
        if(window_)DestroyWindow(window_);
    }
    bool poll(bool focused,SoldierCamera& camera){
        const bool accept=active_&&focused;
        if(active_!=focused&&!listen(focused))return false;
        MSG msg{};
        // Bound the work so that mouse traffic cannot delay STOP or F8.
        for(int i=0;i<256&&PeekMessageW(&msg,window_,WM_INPUT,WM_INPUT,PM_REMOVE);++i){
            RAWINPUT packet{};
            UINT size=sizeof(packet);
            if(accept&&GetRawInputData(reinterpret_cast<HRAWINPUT>(msg.lParam),RID_INPUT,
                &packet,&size,sizeof(RAWINPUTHEADER))==sizeof(packet)&&
                packet.header.dwType==RIM_TYPEMOUSE&&!(packet.data.mouse.usFlags&MOUSE_MOVE_ABSOLUTE)){
                camera.look(float(packet.data.mouse.lLastX),float(packet.data.mouse.lLastY));
            }
            DefWindowProcW(msg.hwnd,msg.message,msg.wParam,msg.lParam);
        }
        return true;
    }
};
