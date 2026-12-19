#include "rkpanel_options.h"
#include "rkhud_pausemenu.h"
#include "rkmenu_main.h"
#include "source_panorama.h"

#include "cbase.h"
#include "cdll_client_int.h" // extern globals to interfaces like engineclient

#include <tier0/valve_minmax_off.h> // included to fix an error with min/max and rocketui

#include "../../../../thirdparty/RmlUi/Include/RmlUi/Core.h"

Rml::ElementDocument *RocketOptionsDocument::m_pInstance = nullptr;
bool RocketOptionsDocument::m_bVisible = false;
static bool returnToPause = false;
bool RocketOptionsDocument::m_bGrabbingInput = false;

/* Event Listener added to each button */
class RkOptionsMenuButtons : public Rml::EventListener
{
public:
    void ProcessEvent(Rml::Event& keyevent) override
    {
        const char *id = keyevent.GetCurrentElement()->GetId().c_str();

        // Currently, only mousedown events.
        if( !strcmp( id, "close" ) )
        {
            RocketOptionsDocument::ShowPanel( false );
        }
        else if( !strcmp( id, "save" ) )
        {
            Msg("Saving Video Settings.\n");
            engine->ClientCmd_Unrestricted( "mat_savechanges" );
        }
    }
};
static RkOptionsMenuButtons optionsMenuButtonsListener;

RocketOptionsDocument::RocketOptionsDocument()
{
}

RocketOptionsDocument::~RocketOptionsDocument()
{
}

void RocketOptionsDocument::LoadDialog()
{
    if( !m_pInstance )
    {
        // This engine fallback is only used without a Panorama host.
        m_pInstance = RocketUI()->LoadDocumentFile( ROCKET_CONTEXT_CURRENT, "panel_options.rml",
            RocketOptionsDocument::LoadDialog, RocketOptionsDocument::UnloadDialog );
        if( !m_pInstance )
        {
            Error( "Couldn't create rocketui options!\n" );
            /* Exit */
        }
        m_pInstance->GetElementById("close")->AddEventListener( Rml::EventId::Click, &optionsMenuButtonsListener );
        m_pInstance->GetElementById("save")->AddEventListener( Rml::EventId::Click, &optionsMenuButtonsListener );
    }
}

void RocketOptionsDocument::UnloadDialog()
{
    if( m_pInstance )
    {
        m_pInstance->Close();
        m_pInstance = nullptr;

        if( m_bGrabbingInput )
        {
            RocketUI()->DenyInputToGame( false, "OptionsPanel" );
            m_bGrabbingInput = false;
        }
        m_bVisible = false;
        returnToPause = false;
    }
}

void RocketOptionsDocument::ShowPanel(bool bShow, bool immediate)
{
    if( bShow == m_bVisible )
        return;

    if( !bShow )
    {
        // Rebuild controls from the current cvars on the next visit.
        const bool restore = returnToPause && engine->IsInGame();
        UnloadDialog();
        if( restore )
            RocketPauseMenuDocument::ShowPanel( true );
        return;
    }

    if( !m_pInstance )
        LoadDialog();
    returnToPause = RocketPauseMenuDocument::IsVisible();
    m_pInstance->Show();
    RocketUI()->DenyInputToGame( true, "OptionsPanel" );
    m_bGrabbingInput = true;
    m_bVisible = true;
    if( returnToPause )
        RocketPauseMenuDocument::ShowPanel( false );
}

CON_COMMAND( rocket_settings, "Toggle the local RocketUI settings panel" )
{
#ifdef __APPLE__
    if( SourcePanorama::Enabled() && !RocketOptionsDocument::IsVisible() )
    {
        if( SourcePanorama::Current() == SourcePanorama::None )
        {
            if( engine->IsInGame() )
                RocketPauseMenuDocument::ShowPanel( true );
            else
                RocketMainMenuDocument::ShowPanel( true );
        }
        const auto page = SourcePanorama::Current();
        if( page == SourcePanorama::Home || page == SourcePanorama::PauseMenu )
            SourcePanorama::Key( page, "key_settings" );
        // Never put a second options document above the active source menu.
        return;
    }
#endif
    RocketOptionsDocument::ShowPanel( !RocketOptionsDocument::IsVisible() );
}
