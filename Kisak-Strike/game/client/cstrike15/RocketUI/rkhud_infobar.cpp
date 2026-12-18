#include "rkhud_infobar.h"

#include "cbase.h"
#include "hud_macros.h"
#include "c_cs_player.h"
#include "filesystem.h"

#include <tier0/valve_minmax_off.h> // included to fix an error with min/max and rocketui

#include "../../../../thirdparty/RmlUi/Include/RmlUi/Core.h"

DECLARE_HUDELEMENT( RkHudInfoBar );

extern ConVar cl_hud_color;
extern ConVar cl_hud_background_alpha;
extern ConVar cl_hud_healthammo_style;

static ConVar rocket_hud_panorama( "rocket_hud_panorama", "0", FCVAR_NONE,
    "Use converted Legacy HUD panels (1 = health/armor).", true, 0, true, 1 );
static ConVar rocket_hud_panorama_scale( "rocket_hud_panorama_scale", "1", FCVAR_NONE,
    "Scale the converted panels relative to the 1080p design.", true, 0.5f, true, 1.5f );

// Struct layout for data-binding model.
struct InfoBarData
{
    int hudColor;
    float bgAlpha;
    bool simpleHud;
    int hp;
    int hpPercent;
    int armorPercent;
    bool critical;
    bool damaged;
    bool heavyArmor;
    int armor;
    bool hasHelmet;
    int ammo;
    int ammoReserve;
    Rml::String fireModeString;
    Rml::String primaryString;
    Rml::String secondaryString;
    Rml::String knifeString;
    bool hasGrenade;
    bool hasFlash;
    bool hasFlashPair;
    bool hasDecoy;
    bool hasSmoke;
    bool hasFire;
    bool hasC4;

    template<typename Visitor>
    static void ForEachField( Visitor visit )
    {
        visit( "hud_color", &InfoBarData::hudColor );
        visit( "bg_alpha", &InfoBarData::bgAlpha );
        visit( "simple_hud", &InfoBarData::simpleHud );
        visit( "hp_pct", &InfoBarData::hpPercent );
        visit( "armor_pct", &InfoBarData::armorPercent );
        visit( "critical", &InfoBarData::critical );
        visit( "damaged", &InfoBarData::damaged );
        visit( "heavy_armor", &InfoBarData::heavyArmor );
        visit( "hp", &InfoBarData::hp );
        visit( "armor", &InfoBarData::armor );
        visit( "ammo", &InfoBarData::ammo );
        visit( "ammo_reserve", &InfoBarData::ammoReserve );
        visit( "fire_mode_string", &InfoBarData::fireModeString );
        visit( "has_helmet", &InfoBarData::hasHelmet );
        visit( "primary_string", &InfoBarData::primaryString );
        visit( "secondary_string", &InfoBarData::secondaryString );
        visit( "knife_string", &InfoBarData::knifeString );
        visit( "has_grenade", &InfoBarData::hasGrenade );
        visit( "has_decoy", &InfoBarData::hasDecoy );
        visit( "has_flash", &InfoBarData::hasFlash );
        visit( "has_flash_pair", &InfoBarData::hasFlashPair );
        visit( "has_smoke", &InfoBarData::hasSmoke );
        visit( "has_fire", &InfoBarData::hasFire );
        visit( "has_c4", &InfoBarData::hasC4 );
    }
};

static InfoBarData infoBarData;

static void UpdateInfoFromPlayer( const C_CSPlayer &pPlayer, Rml::DataModelHandle model, bool damaged )
{
    // Rebuild the snapshot so a lost weapon or spectator target leaves no stale state.
    InfoBarData next{};
    next.hudColor = clamp( cl_hud_color.GetInt(), 0, 11 );
    next.bgAlpha = cl_hud_background_alpha.GetFloat();
    next.simpleHud = cl_hud_healthammo_style.GetBool();
    next.hp = pPlayer.GetHealth();
    next.armor = pPlayer.ArmorValue();
    next.hasHelmet = pPlayer.HasHelmet();
    next.heavyArmor = pPlayer.HasHeavyArmor();
    const int maxHp = MAX( 1, pPlayer.GetMaxHealth() );
    next.hpPercent = clamp( 100 * next.hp / maxHp, 0, 100 );
    next.armorPercent = clamp( 100 * next.armor / (next.heavyArmor ? 200 : 100), 0, 100 );
    next.critical = next.hp * 5 <= maxHp;
    next.damaged = damaged;
    next.fireModeString = next.primaryString = next.secondaryString = next.knifeString = " ";

    int flashbangAmount = 0;
    for( int i = 0; i < MAX_WEAPONS; i++ )
    {
        CWeaponCSBase *weapon = (CWeaponCSBase*)pPlayer.GetWeapon(i);
        if( !weapon )
            continue;

        int slot = weapon->GetSlot();
        const char *name;

        switch( slot )
        {
            case WEAPON_SLOT_RIFLE:
                name = V_strstr(weapon->GetName(), "_");
                if( name && name[0] )
                    next.primaryString = name+1;
                break;
            case WEAPON_SLOT_PISTOL:
                name = V_strstr(weapon->GetName(), "_");
                if( name && name[0] )
                    next.secondaryString = name+1;
                break;
            case WEAPON_SLOT_KNIFE:
                name = V_strstr(weapon->GetName(), "_");
                if( name && name[0] )
                    next.knifeString = name+1;
                break;
            case WEAPON_SLOT_GRENADES:
            {
                int weaponID = weapon->GetCSWeaponID();
                switch( weaponID )
                {
                    case WEAPON_HEGRENADE:
                        next.hasGrenade = true;
                        break;
                    case WEAPON_FLASHBANG:
                        flashbangAmount++;
                        break;
                    case WEAPON_SMOKEGRENADE:
                        next.hasSmoke = true;
                        break;
                    case WEAPON_MOLOTOV:
                        next.hasFire = true;
                        break;
                    case WEAPON_INCGRENADE:
                        next.hasFire = true;
                        break;
                    case WEAPON_DECOY:
                        next.hasDecoy = true;
                    default:
                        break;
                }
                break;
            }
            case WEAPON_SLOT_C4:
                next.hasC4 = true;
                break;
            default:
                break;
        }
    }
    next.hasFlash = ( flashbangAmount == 1 );
    next.hasFlashPair = ( flashbangAmount == 2 );

    CWeaponCSBase *activeWeapon = pPlayer.GetActiveCSWeapon();
    if( activeWeapon )
    {
        next.ammo = activeWeapon->Clip1();
        next.ammoReserve = activeWeapon->GetReserveAmmoCount( AMMO_POSITION_PRIMARY );
        if( activeWeapon->IsFullAuto() )
            next.fireModeString = "AUTO";
        else if( activeWeapon->IsInBurstMode() )
            next.fireModeString = "BURST";
        else
            next.fireModeString = "SINGLE";
    }

    InfoBarData::ForEachField( [&]( const char *name, auto field ) {
        if( infoBarData.*field != next.*field )
        {
            infoBarData.*field = next.*field;
            model.DirtyVariable( name );
        }
    } );
    // Newly attached data views need an initial update even on a quiet frame.
    model.Update();
}

static void UnloadRkInfoBar()
{
    RkHudInfoBar *pInfoBar = GET_HUDELEMENT( RkHudInfoBar );
    if( !pInfoBar )
    {
        Warning( "Couldn't grab RkHudInfoBar element to unload!\n");
        return;
    }

    // Not loaded
    if( !pInfoBar->m_pInstance )
        return;

    pInfoBar->UnloadPanels();
    Rml::Context *hudCtx = RocketUI()->AccessHudContext();
    if( hudCtx )
    {
        hudCtx->RemoveDataModel("infobar_model");
        pInfoBar->m_dataModel = nullptr;
    }
    else
    {
        Warning("Couldn't access hudCtx to unload infobar datamodel\n");
    }

    pInfoBar->m_pInstance->Close();
    pInfoBar->m_pInstance = nullptr;
}

static void LoadRkInfoBar()
{
    RkHudInfoBar *pInfoBar = GET_HUDELEMENT( RkHudInfoBar );
    if( !pInfoBar )
    {
        Warning( "Couldn't grab hud infobar to load!\n");
        return;
    }

    Rml::Context *hudCtx = RocketUI()->AccessHudContext();
    if( !hudCtx )
    {
        Error("Couldn't access hudctx!\n");
        /* Exit */
    }

    if( pInfoBar->m_pInstance || pInfoBar->m_dataModel )
    {
        Warning("RkInfoBar already loaded, call unload first!\n");
        return;
    }

    // Create the data binding, this will sync data between rocketui and the game.
    Rml::DataModelConstructor constructor = hudCtx->CreateDataModel("infobar_model");
    if( !constructor )
    {
        Error( "Couldn't create datamodel for infobar!\n");
        /* Exit */
    }

    InfoBarData::ForEachField( [&]( const char *name, auto field ) {
        constructor.Bind( name, &(infoBarData.*field) );
    } );

    pInfoBar->m_dataModel = constructor.GetModelHandle();

    pInfoBar->m_pInstance = RocketUI()->LoadDocumentFile( ROCKET_CONTEXT_HUD, "hud_infobar.rml", LoadRkInfoBar, UnloadRkInfoBar );

    if( !pInfoBar->m_pInstance )
    {
        Error("Couldn't create hud_infobar document!\n");
        /* Exit */
    }

    pInfoBar->m_bVisible = false;
    pInfoBar->ShowPanel( false, false );
}

RkHudInfoBar::RkHudInfoBar(const char *value) : CHudElement( value ),
                                                m_pInstance( nullptr ),
                                                m_bVisible( false )
{
    SetHiddenBits( /* HIDEHUD_MISCSTATUS */ 0 );
}

RkHudInfoBar::~RkHudInfoBar() noexcept
{
    UnloadRkInfoBar();
}

void RkHudInfoBar::LevelInit()
{
    LoadRkInfoBar();
}

void RkHudInfoBar::LevelShutdown()
{
    UnloadRkInfoBar();
}

// These optional documents share infobar_model and the infobar's reload callback.
static Rml::ElementDocument *LoadPanel( const char *name )
{
    Rml::String path = Rml::String( "panorama/" ) + name + ".rml";
    Rml::ElementDocument *doc = RocketUI()->LoadDocumentFile( ROCKET_CONTEXT_HUD, path.c_str(), nullptr, nullptr );
    if( doc )
    {
        Rml::Element *root = doc->GetElementById( name );
        Rml::ElementList images;
        doc->GetElementsByTagName( images, "img" );
        bool valid = root && root->GetDataModel() && !images.empty();
        for( auto *image : images )
        {
            const auto src = image->GetAttribute<Rml::String>( "src", "" );
            if( src.empty() || !g_pFullFileSystem->FileExists( ("rocketui/panorama/" + src).c_str(), "GAME" ) )
            {
                valid = false;
                break;
            }
        }
        if( valid )
            return doc;
        doc->Close();
    }
    Warning( "[RocketUI] Incomplete %s cache, keeping the existing HUD.\n", name );
    return nullptr;
}

static void ClosePanel( Rml::ElementDocument *&panel )
{
    if( panel )
        panel->Close();
    panel = nullptr;
}

void RkHudInfoBar::UnloadPanels()
{
    ClosePanel( m_healthPanel );
    m_requestedPanels = 0;
    m_panelSize = 0;
    m_lastPlayer = -1;
    m_damageUntil = 0;
}

void RkHudInfoBar::SyncPanels( bool visible )
{
    const int requested = rocket_hud_panorama.GetInt();
    const int changed = requested ^ m_requestedPanels;
    if( changed & 1 )
    {
        // Keep the old columns in flow so the inventory never shifts or disappears.
        auto *hp = m_pInstance->GetElementById( "HP" );
        auto *ap = m_pInstance->GetElementById( "AP" );
        if( hp && ap )
        {
            if( requested & 1 )
                m_healthPanel = LoadPanel( "hudhealtharmor" );
            else
                ClosePanel( m_healthPanel );
            const char *state = m_healthPanel ? "hidden" : "visible";
            hp->GetParentNode()->SetProperty( "visibility", state );
            ap->GetParentNode()->SetProperty( "visibility", state );
        }
    }
    m_requestedPanels = requested;
    if( !requested )
        return;

    const float size = RocketUI()->AccessHudContext()->GetDimensions().y *
                       rocket_hud_panorama_scale.GetFloat() * (100.0f / 1080);
    if( m_healthPanel )
    {
        if( changed || size != m_panelSize )
            m_healthPanel->SetProperty( Rml::PropertyId::FontSize, Rml::Property( size, Rml::Property::PX ) );
        if( (changed & 1) || visible != m_bVisible )
        {
            if( visible )
                m_healthPanel->Show( Rml::ModalFlag::None, Rml::FocusFlag::None );
            else
                m_healthPanel->Hide();
        }
    }
    m_panelSize = size;
}
void RkHudInfoBar::ShowPanel(bool bShow, bool force)
{
    if( !m_pInstance )
        return;

    C_CSPlayer *player = bShow ? GetHudPlayer() : nullptr;
    bShow = player && player->IsAlive();
    SyncPanels( bShow );
    if( bShow )
    {
        if( !m_bVisible || player->entindex() != m_lastPlayer )
            m_damageUntil = 0;
        else if( player->GetHealth() < infoBarData.hp )
            m_damageUntil = gpGlobals->curtime + 0.3f;
        m_lastPlayer = player->entindex();
        UpdateInfoFromPlayer( *player, m_dataModel, gpGlobals->curtime < m_damageUntil );
        if( !m_bVisible )
            m_pInstance->Show( Rml::ModalFlag::None, Rml::FocusFlag::None );
    }
    else if( m_bVisible )
    {
        m_pInstance->Hide();
    }
    m_bVisible = bShow;
}

void RkHudInfoBar::SetActive(bool bActive)
{
    ShowPanel( bActive, false );
    CHudElement::SetActive( bActive );
}

bool RkHudInfoBar::ShouldDraw()
{
    C_CSPlayer *player = GetHudPlayer();
    return player && player->IsAlive() && cl_drawhud.GetBool() && CHudElement::ShouldDraw();
}
