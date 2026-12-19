#include "rkmenu_main.h"
#include "legacy_ui.h"
#include "source_panorama.h"
#include "cdll_client_int.h"
#include "filesystem.h"

#include "../../../../thirdparty/RmlUi/Include/RmlUi/Core.h"

#include "rkpanel_options.h"

Rml::ElementDocument *RocketMainMenuDocument::m_pInstance = nullptr;
bool RocketMainMenuDocument::showing = false;
bool RocketMainMenuDocument::grabbingInput = false;

class MainMenuEventListener : public Rml::EventListener
{
public:
    void ProcessEvent(Rml::Event &keyevent) override
    {
        auto *button = keyevent.GetCurrentElement();
        if( !button )
            return;
        const auto &id = button->GetId();
        if( id == "options-menu-btn" )
            RocketOptionsDocument::ShowPanel( true );
        else if( id == "quit-menu-btn" )
            engine->ClientCmd_Unrestricted( "quit" );
        else if( id.compare( 0, 4, "map-" ) == 0 )
        {
            const auto level = id.substr( 4 );
            if( !level.empty() && level.size() < 64 &&
                level.find_first_not_of( "abcdefghijklmnopqrstuvwxyz0123456789_" ) == Rml::String::npos &&
                g_pFullFileSystem->FileExists( ("maps/" + level + ".bsp").c_str(), "GAME" ) )
                engine->ClientCmd_Unrestricted( ("bot_quota_mode fill;bot_quota 10;map " + level).c_str() );
        }
        keyevent.StopPropagation();
    }
};
static MainMenuEventListener mainMenuEventListener;

RocketMainMenuDocument::RocketMainMenuDocument()
{
}

void RocketMainMenuDocument::LoadDialog()
{
    if( !m_pInstance )
    {
        m_pInstance = LegacyUI::Menu( ROCKET_CONTEXT_MENU, "mainmenu", "menu.rml", RocketMainMenuDocument::LoadDialog, RocketMainMenuDocument::UnloadDialog );
        if( !m_pInstance )
        {
            Error("Couldn't create rocketui menu!\n");
            /* Exit */
        }
        Rml::ElementList buttons;
        m_pInstance->GetElementsByTagName( buttons, "button" );
        if( buttons.empty() )
            buttons.push_back( m_pInstance->GetElementById( "options-menu-btn" ) );
        for( auto *button : buttons )
            button->AddEventListener( Rml::EventId::Click, &mainMenuEventListener );
        ShowPanel( true );
    }
}

void RocketMainMenuDocument::UnloadDialog()
{
    SourcePanorama::Hide( SourcePanorama::Home );
    if( m_pInstance )
    {
        m_pInstance->Close();
        m_pInstance = nullptr;
        if( grabbingInput )
        {
            RocketUI()->DenyInputToGame( false, "MainMenu" );
            grabbingInput = false;
        }
    }
}

void RocketMainMenuDocument::UpdateDialog()
{
    // I dont think this is needed here..
    //if( m_pInstance )
    //    m_pInstance->UpdateDocument()
}

void RocketMainMenuDocument::ShowPanel(bool bShow, bool immediate)
{
    // oh yeah buddy this'll get called before the loading sometimes
    // so if it does, load it for the caller.
    if( bShow )
    {
        if( !m_pInstance )
            LoadDialog();

        if( SourcePanorama::Show( SourcePanorama::Home ) )
            m_pInstance->Hide();
        else
            m_pInstance->Show();

        if( !grabbingInput )
        {
            RocketUI()->DenyInputToGame( true, "MainMenu" );
            grabbingInput = true;
        }
    }
    else
    {
        SourcePanorama::Hide( SourcePanorama::Home );
        if( m_pInstance )
            m_pInstance->Hide();

        if( grabbingInput )
        {
            RocketUI()->DenyInputToGame( false, "MainMenu" );
            grabbingInput = false;
        }
    }

    showing = bShow;
}