#pragma once

namespace LegacyUI
{
    int RadioGroup();
    bool OpenRadio( int group );
    void CloseRadio();
    bool RadioSlot( int slot );
    int WheelTab();
    int WheelSelection();
    const char *WheelToken( int slot );
    bool MoveRadioCursor( float x, float y );
}
