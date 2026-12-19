#include "cbase.h"
#include "legacy_ui.h"
#include "filesystem.h"
#include "materialsystem/imaterialsystem.h"
#include "tier1/keyvalues.h"
#include <tier0/valve_minmax_off.h>
#include "../../../../thirdparty/RmlUi/Include/RmlUi/Core.h"

namespace LegacyUI
{
static ConVar rocket_hud_panorama( "rocket_hud_panorama", "4", FCVAR_NONE,
    "Use converted Legacy HUD panels (1 = health/armor, 2 = ammo, 3 = both, 4 = all available panels).", true, 0, true, 4 );
static ConVar rocket_hud_panorama_scale( "rocket_hud_panorama_scale", "1", FCVAR_NONE,
    "Scale the converted panels relative to the 1080p design.", true, 0.5f, true, 1.5f );
#ifndef INCLUDE_SCALEFORM
static ConVar safezonex( "safezonex", "1", FCVAR_ARCHIVE, "Fraction of screen width available to the HUD",
    true, .85f, true, 1.f );
static ConVar safezoney( "safezoney", "1", FCVAR_ARCHIVE, "Fraction of screen height available to the HUD",
    true, .85f, true, 1.f );
static ConVar hud_scaling( "hud_scaling", "0.85", FCVAR_ARCHIVE, "Scales HUD elements",
    true, 0.5f, true, 0.95f );
#endif

int Mode() { return rocket_hud_panorama.GetInt(); }
bool Enabled() { return Mode() == 4; }

float Size()
{
    float scale = rocket_hud_panorama_scale.GetFloat();
#ifndef INCLUDE_SCALEFORM
    // The package specifies unscaled design pixels, including its 300px radar.
    scale *= hud_scaling.GetFloat();
#endif
    return RocketUI()->AccessHudContext()->GetDimensions().y * scale * (100.0f / 1080);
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

std::string Localized( const char *token, const char *fallback )
{
    const wchar_t *value = g_pVGuiLocalize->Find( token );
    if( !value || !*value )
        return fallback;
    char text[256];
    V_UnicodeToUTF8( value, text, sizeof(text) );
    return text;
}

static void Localize( Rml::ElementDocument *doc )
{
    Rml::ElementList labels;
    doc->GetElementsByClassName( labels, "localized" );
    for( auto *node : labels )
    {
        auto *label = dynamic_cast<Rml::ElementText*>( node->GetFirstChild() );
        const auto token = node->GetAttribute<Rml::String>( "token", "" );
        if( !label )
            continue;
        const auto text = Localized( token.c_str(), label->GetText().c_str() );
        if( label->GetText() != text )
            label->SetText( text );
    }
}

Rml::ElementDocument *Menu( RocketDesinationContext_t context, const char *name, const char *fallback,
                            LoadDocumentFn load, UnloadDocumentFn unload )
{
    if( Enabled() && HasAssets( name ) )
    {
        const Rml::String path = Rml::String( "panorama/" ) + name + ".rml";
        auto *doc = RocketUI()->LoadDocumentFile( context, path.c_str(), load, unload );
        if( doc && doc->GetElementById( name ) )
        {
            Localize( doc );
            const auto size = doc->GetContext()->GetDimensions();
            SetSize( doc, MIN( size.y / 10.8f, size.x / 13.f ) );
            return doc;
        }
        if( doc )
            doc->Close();
    }
    return RocketUI()->LoadDocumentFile( context, fallback, load, unload );
}

void LevelArtwork( Rml::ElementDocument *doc )
{
    auto *image = doc->GetElementById( "BackgroundMapImage" );
    const char *level = engine->GetLevelNameShort();
    if( !image || !level )
        return;
    const Rml::String map( level );
    auto *title = doc->GetElementById( "LoadingScreenMapName" );
    if( title )
    {
        title->SetInnerRML( "" );
        auto text = doc->CreateElement( "#text" );
        char token[128];
        V_snprintf( token, sizeof(token), "#SFUI_Map_%s", map.c_str() );
        const wchar_t *friendly = g_pVGuiLocalize->Find( token );
        char display[256];
        if( friendly )
            V_UnicodeToUTF8( friendly, display, sizeof(display) );
        static_cast<Rml::ElementText*>( text.get() )->SetText(
            map.empty() ? "Counter-Strike" : (friendly ? Rml::String( display ) : map) );
        title->AppendChild( std::move( text ) );
    }
    if( map.empty() || map.find_first_not_of( "abcdefghijklmnopqrstuvwxyz0123456789_" ) != Rml::String::npos )
        return;
    const Rml::String name = "1080p_" + map + ".tga";
    if( g_pFullFileSystem->FileExists( ("rocketui/panorama/" + name).c_str(), "GAME" ) )
        image->SetAttribute( "src", name );
}

// Match the centered rectangle in popup_hud_edge_positions.xml. Only
// edge-anchored panels opt in, leaving the crosshair and damage origin fixed.
static void ApplySafeZone( Rml::ElementDocument *doc )
{
#ifndef INCLUDE_SCALEFORM
    if( auto *area = doc->GetElementById( "hud-safe-zone" ) )
    {
        float width = 100 * safezonex.GetFloat(), height = 100 * safezoney.GetFloat();
        auto percent = []( float n ) { return Rml::Property( n, Rml::Property::PERCENT ); };
        area->SetProperty( Rml::PropertyId::Left, percent( (100 - width) * .5f ) );
        area->SetProperty( Rml::PropertyId::Top, percent( (100 - height) * .5f ) );
        area->SetProperty( Rml::PropertyId::Width, percent( width ) );
        area->SetProperty( Rml::PropertyId::Height, percent( height ) );
    }
#endif
}

bool SyncSafeZone()
{
#ifndef INCLUDE_SCALEFORM
    static float x, y;
    if( x == safezonex.GetFloat() && y == safezoney.GetFloat() ) return false;
    x = safezonex.GetFloat();
    y = safezoney.GetFloat();
    auto *ctx = RocketUI()->AccessHudContext();
    for( int i = 0; i < ctx->GetNumDocuments(); ++i )
        ApplySafeZone( ctx->GetDocument( i ) );
    return true;
#else
    return false;
#endif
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
            {
                Localize( doc );
                ApplySafeZone( doc );
                return doc;
            }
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
    {
        // Opening a document can force immediate layout and lazy texture
        // loads. RmlUi shares those caches with the last queued HUD draw.
        // Drain that draw on the transition, before mutating the document.
        if( materials && materials->GetThreadMode() == MATERIAL_QUEUED_THREADED )
        {
            MaterialLock_t lock = materials->Lock();
            materials->Unlock( lock );
        }
        panel->Show( Rml::ModalFlag::None, Rml::FocusFlag::None );
    }
    else
        panel->Hide();
}

bool Overlay::Sync( const char *name, bool visible, bool requireModel, float panelSize )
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

    const float target = panelSize > 0 ? panelSize : Size();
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
