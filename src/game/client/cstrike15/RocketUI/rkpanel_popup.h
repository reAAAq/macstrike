#ifndef KISAKSTRIKE_RKPANEL_POPUP_H
#define KISAKSTRIKE_RKPANEL_POPUP_H

#include <rocketui/rocketui.h>

#include "../../../../thirdparty/RmlUi/Include/RmlUi/Core/EventListener.h"

class RocketPopupDocument : Rml::EventListener
{
public:
    static bool Show( const char *text, float timeout = 5.0f );
    void OnDetach( Rml::Element * ) override { delete this; }
    void ProcessEvent( Rml::Event &event ) override;
private:
    explicit RocketPopupDocument( Rml::ElementDocument *document ) : m_pInstance( document ) {}
    Rml::ElementDocument *m_pInstance;
};

#endif //KISAKSTRIKE_RKPANEL_POPUP_H
