#include "cbase.h"
#include "legacy_ui.h"
#include "filesystem.h"
#include "tier1/KeyValues.h"
#include <tier0/valve_minmax_off.h>
#include "../../../../thirdparty/RmlUi/Include/RmlUi/Core.h"

namespace LegacyUI
{
static ConVar rocket_hud_panorama( "rocket_hud_panorama", "0", FCVAR_NONE,
    "Use converted Legacy HUD panels (1 = health/armor, 2 = ammo, 3 = both, 4 = all available panels).", true, 0, true, 4 );
static ConVar rocket_hud_panorama_scale( "rocket_hud_panorama_scale", "1", FCVAR_NONE,
    "Scale the converted panels relative to the 1080p design.", true, 0.5f, true, 1.5f );

int Mode() { return rocket_hud_panorama.GetInt(); }
bool Enabled() { return Mode() == 4; }

float Size()
{
    return RocketUI()->AccessHudContext()->GetDimensions().y *
           rocket_hud_panorama_scale.GetFloat() * (100.0f / 1080);
}

// Event names can come from the server. Only select local equipment sprites.
// Call on inventory changes or events, never in the paint loop.
bool Equipment( const char *weapon, char *path, int size )
{
    V_strncpy( path, "equipment_knife.tga", size );
    if( !weapon || !*weapon )
        return false;
    if( !V_strncmp( weapon, "weapon_", 7 ) )
        weapon += 7;
    for( const char *p = weapon; *p; ++p )
        if( !(*p >= 'a' && *p <= 'z') && !(*p >= '0' && *p <= '9') && *p != '_' )
            return false;
    char file[128];
    if( V_strlen( weapon ) > 64 )
        return false;
    V_snprintf( file, sizeof(file), "rocketui/panorama/equipment_%s.tga", weapon );
    if( !g_pFullFileSystem->FileExists( file, "GAME" ) )
        return false;
    V_strncpy( path, V_UnqualifiedFileName( file ), size );
    return true;
}

// A failed RmlUi texture load is cached until shutdown. Check the generated
// files first so restoring a missing icon and toggling the panel can recover.
bool HasAssets( const char *name )
{
    const Rml::String base = "rocketui/panorama/";
    KeyValues::AutoDelete manifest( "HudAssets" );
    if( !manifest->LoadFromFile( g_pFullFileSystem, (base + name + ".vdf").c_str(), "GAME" ) ||
        !manifest->GetFirstValue() )
        return false;
    FOR_EACH_VALUE( manifest, file )
    {
        int length = file->GetInt();
        if( length <= 0 || g_pFullFileSystem->Size( (base + file->GetName()).c_str(), "GAME" ) != (unsigned)length )
            return false;
    }
    return true;
}

// Auxiliary documents use their owner's reload callback.
Rml::ElementDocument *LoadPanel( const char *name, bool requireModel )
{
    if( HasAssets( name ) )
    {
        const Rml::String path = Rml::String( "panorama/" ) + name + ".rml";
        auto *doc = RocketUI()->LoadDocumentFile( ROCKET_CONTEXT_HUD, path.c_str(), nullptr, nullptr );
        if( doc )
        {
            Rml::Element *root = doc->GetElementById( name );
            if( root && (!requireModel || root->GetDataModel()) )
                return doc;
            doc->Close();
        }
    }
    Warning( "[RocketUI] Incomplete %s cache, keeping the existing HUD.\n", name );
    return nullptr;
}

void ClosePanel( Rml::ElementDocument *&panel )
{
    if( panel )
        panel->Close();
    panel = nullptr;
}

void SetSize( Rml::ElementDocument *panel, float size )
{
    panel->SetProperty( Rml::PropertyId::FontSize, Rml::Property( size, Rml::Property::PX ) );
}

void Show( Rml::ElementDocument *panel, bool visible )
{
    if( visible )
        panel->Show( Rml::ModalFlag::None, Rml::FocusFlag::None );
    else
        panel->Hide();
}

bool Overlay::Sync( const char *name, bool visible, bool requireModel )
{
    if( enabled != Enabled() )
    {
        Close();
        enabled = Enabled();
        if( enabled )
            document = LoadPanel( name, requireModel );
    }
    if( !document )
        return false;

    const float target = Size();
    if( size != target )
    {
        size = target;
        SetSize( document, size );
    }
    if( shown != visible )
    {
        shown = visible;
        Show( document, shown );
    }
    return true;
}

void Overlay::Close()
{
    ClosePanel( document );
    enabled = shown = false;
    size = 0;
}
}
