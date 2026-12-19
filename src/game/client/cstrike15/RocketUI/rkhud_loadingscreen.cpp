#include "rkhud_loadingscreen.h"
#include "legacy_ui.h"
#include "source_panorama.h"

#include "../../../../thirdparty/RmlUi/Include/RmlUi/Core.h"

#include "cbase.h"
#include "cdll_client_int.h" // extern globals to interfaces like engineclient
#include "rkhud_teammenu.h"
#include "c_cs_player.h"

Rml::ElementDocument *RocketLoadingScreenDocument::m_pInstance = nullptr;
bool RocketLoadingScreenDocument::m_bVisible = false;
bool RocketLoadingScreenDocument::m_bGrabbingInput = false;

/* Event Listener added to continue button */
class RkLoadingScreenClick : public Rml::EventListener
{
public:
    void ProcessEvent(Rml::Event& keyevent) override
    {
        // On any mousedown
        RocketLoadingScreenDocument::ShowPanel( false );
    }
};

static RkLoadingScreenClick loadingScreenClickListener;

// Let local benchmarks follow the same join flow as clicking Continue.
CON_COMMAND( rocket_continue, "Continue from the RocketUI loading screen" )
{
    if ( RocketLoadingScreenDocument::IsVisible() )
        RocketLoadingScreenDocument::ShowPanel( false );
}

RocketLoadingScreenDocument::RocketLoadingScreenDocument()
{
}

void RocketLoadingScreenDocument::LoadDialog()
{
    if( !m_pInstance )
    {
        m_pInstance = LegacyUI::Menu( ROCKET_CONTEXT_HUD, "loadingscreen", "hud_loadingscreen.rml", RocketLoadingScreenDocument::LoadDialog, RocketLoadingScreenDocument::UnloadDialog );

        if( !m_pInstance )
        {
            Error( "Couldn't create rocketui loadingscreen!\n");
            /* Exit */
        }
        m_pInstance->AddEventListener( Rml::EventId::Mousedown, &loadingScreenClickListener );
    }
}

void RocketLoadingScreenDocument::UnloadDialog()
{
    SourcePanorama::Hide( SourcePanorama::Loading );
    m_bVisible = false;
    if( m_pInstance )
    {
        m_pInstance->Close();
        m_pInstance = nullptr;
    }
    if( m_bGrabbingInput )
    {
        RocketUI()->DenyInputToGame( false, "LoadingScreen" );
        m_bGrabbingInput = false;
    }
}

void RocketLoadingScreenDocument::LevelReady()
{
    if( !m_bVisible || !m_pInstance )
        return;
    // The short map name is unavailable when loading begins before connecting.
    if( engine->IsPlayingDemo() )
        ShowPanel( false );
    else
    {
        LegacyUI::LevelArtwork( m_pInstance );
#ifdef __APPLE__
        if( SourcePanorama::Current() != SourcePanorama::Loading &&
            SourcePanorama::Show( SourcePanorama::Loading, engine->GetLevelNameShort() ) )
            m_pInstance->Hide();
        SourcePanorama::Progress( 1.f, true );
#endif
    }
}

void RocketLoadingScreenDocument::ShowPanel(bool bShow, bool immediate, const char *level)
{
    // oh yeah buddy this'll get called before the loading sometimes
    // so if it does, load it for the caller.
    if( bShow )
    {
        if( !m_pInstance )
            LoadDialog();

        LegacyUI::LevelArtwork( m_pInstance );
        if( SourcePanorama::Show( SourcePanorama::Loading, level ) )
            m_pInstance->Hide();
        else
            m_pInstance->Show();

        if( !m_bGrabbingInput )
        {
            RocketUI()->DenyInputToGame( true, "LoadingScreen" );
            m_bGrabbingInput = true;
        }
    }
    else
    {
        SourcePanorama::Hide( SourcePanorama::Loading );
        if( m_pInstance ){
            //UnloadDialog();
            m_pInstance->Hide();
        }

        if( m_bGrabbingInput )
        {
            RocketUI()->DenyInputToGame( false, "LoadingScreen" );
            m_bGrabbingInput = false;
        }

        // if we were visible, we need to join the game most likely and show the team select.
        if( m_bVisible && !engine->IsPlayingDemo() )
        {
            engine->ClientCmd_Unrestricted( "joingame" );
            RocketTeamMenuDocument::ShowPanel( true );
        }
    }

    m_bVisible = bShow;
}