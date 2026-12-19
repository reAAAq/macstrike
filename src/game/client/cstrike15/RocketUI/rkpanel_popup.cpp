#include "rkpanel_popup.h"

#include "cbase.h"
#include "cdll_client_int.h" // extern globals to interfaces like engineclient

#include <tier0/valve_minmax_off.h> // included to fix an error with min/max and rocketui

#include "../../../../thirdparty/RmlUi/Include/RmlUi/Core.h"

#include "convar.h"

CON_COMMAND(rocket_test_popup, "Create a Test Popup in RocketUI")
{
	if ( args.ArgC() != 3 )
	{
        Msg( "Example usage: rocket_test_popup <messages> <timeout>" );
	}
	else
    {
        float timeout = Q_atof(args.ArgV()[2]);
        const char *text = args.ArgV()[1];

        if ( RocketPopupDocument::Show( text, timeout ) )
            Msg( "Created new Popup...(%f) seconds\n", timeout );
    }
}


void RocketPopupDocument::ProcessEvent(Rml::Event &event)
{
    if( event.GetId() == Rml::EventId::Animationend )
    {
        // The document owns this listener until OnDetach, even if a
        // map change unloads the document before the animation ends.
        m_pInstance->Close();
    }
}

bool RocketPopupDocument::Show( const char *text, float timeout )
{
    if( !text || !*text || !RocketUI() || !( timeout > 0.0f ) || !IsFinite( timeout ) )
        return false;
    // Rewinds may deliver HUD messages while the document is unavailable.
    auto *document = RocketUI()->LoadDocumentFile( ROCKET_CONTEXT_HUD, "panel_popup.rml" );
    if( !document )
        return false;
    auto *label = document->GetElementById( "text" );
    if( !label )
    {
        document->Close();
        return false;
    }

    auto *popup = new RocketPopupDocument( document );
    label->SetInnerRML( Rml::StringUtilities::EncodeRml( text ) );
    document->AddEventListener( Rml::EventId::Animationend, popup );
    document->Show();
    if( !document->Animate( "opacity", Rml::Property{ 0.0f, Rml::Property::NUMBER }, timeout, Rml::Tween{ Rml::Tween::Quadratic } ) )
    {
        document->Close();
        return false;
    }
    return true;
}
