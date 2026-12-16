#pragma once

// Require an up sample in the foreground before accepting a press.
struct SoldierKey {
    bool armed=false;
    bool press(bool focused,bool down){
        const bool fired=focused&&armed&&down;
        armed=focused&&!down;
        return fired;
    }
};
inline bool soldierKeyTest(){
    SoldierKey key;
    return !key.press(true,true)&&!key.press(true,false)&&key.press(true,true)&&
        !key.press(true,true)&&!key.press(false,false)&&!key.press(true,true)&&
        !key.press(true,false)&&key.press(true,true);
}
