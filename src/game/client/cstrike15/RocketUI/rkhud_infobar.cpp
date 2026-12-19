#include "rkhud_infobar.h"

#include "cbase.h"
#include "hud_macros.h"
#include "rkhud_chat.h"
#include "c_cs_player.h"
#include "c_cs_playerresource.h"
#include "legacy_ui.h"

#include <tier0/valve_minmax_off.h> // included to fix an error with min/max and rocketui

#include "../../../../thirdparty/RmlUi/Include/RmlUi/Core.h"

DECLARE_HUDELEMENT( RkHudInfoBar );
DECLARE_HUD_MESSAGE( RkHudInfoBar, AdjustMoney );

bool RkHudInfoBar::MsgFunc_AdjustMoney( const CCSUsrMsg_AdjustMoney & )
{
    // As in SFHudMoney, changes are animated from the replicated balance.
    // The unbounded message amount can differ from the actual (capped) delta.
    return true;
}

extern ConVar cl_hud_color;
extern ConVar cl_hud_radar_scale;
extern ConVar cl_hud_bomb_under_radar;
extern ConVar cl_hud_background_alpha;
extern ConVar cl_hud_healthammo_style;

// Struct layout for data-binding model.
struct InfoBarData
{
    int roundKills, headshots;
    bool carryBomb;
    int hostage0, hostage1, hostage2, hostage3;
    int cash;
    int activeSlot;
    bool inBuyZone, gain, loss;
    Rml::String cashChange;
    bool primary, secondary, knife, utility, flashAny;
    Rml::String primaryIcon, secondaryIcon, knifeIcon, activeTitle;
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
    bool defuser;
    bool showAmmo;
    bool hasClip;
    bool lowAmmo;
    int burstMode;
    Rml::String grenadeType;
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
        visit( "round_kills", &InfoBarData::roundKills );
        visit( "headshots", &InfoBarData::headshots );
        visit( "carry_bomb", &InfoBarData::carryBomb );
        visit( "hostage0", &InfoBarData::hostage0 );
        visit( "hostage1", &InfoBarData::hostage1 );
        visit( "hostage2", &InfoBarData::hostage2 );
        visit( "hostage3", &InfoBarData::hostage3 );
        visit( "cash", &InfoBarData::cash );
        visit( "active_slot", &InfoBarData::activeSlot );
        visit( "active_title", &InfoBarData::activeTitle );
        visit( "in_buy_zone", &InfoBarData::inBuyZone );
        visit( "gain", &InfoBarData::gain );
        visit( "loss", &InfoBarData::loss );
        visit( "cash_change", &InfoBarData::cashChange );
        visit( "has_primary", &InfoBarData::primary );
        visit( "has_secondary", &InfoBarData::secondary );
        visit( "has_knife", &InfoBarData::knife );
        visit( "has_utility", &InfoBarData::utility );
        visit( "flash_any", &InfoBarData::flashAny );
        visit( "primary_icon", &InfoBarData::primaryIcon );
        visit( "secondary_icon", &InfoBarData::secondaryIcon );
        visit( "knife_icon", &InfoBarData::knifeIcon );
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
        visit( "defuser", &InfoBarData::defuser );
        visit( "show_ammo", &InfoBarData::showAmmo );
        visit( "has_clip", &InfoBarData::hasClip );
        visit( "low_ammo", &InfoBarData::lowAmmo );
        visit( "burst_mode", &InfoBarData::burstMode );
        visit( "grenade_type", &InfoBarData::grenadeType );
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
static LegacyUI::Overlay money, selection, objectives;
static float cashUntil;

static Rml::String InventoryIcon( const Rml::String &name, const Rml::String &previous,
                                  const Rml::String &icon )
{
    if( name == previous && !icon.empty() )
        return icon;
    char path[128];
    LegacyUI::Equipment( name.c_str(), path, sizeof(path) );
    // Both successful lookup and fallback return an equipment_*.tga.
    return Rml::String( "selection_" ) + (path + sizeof("equipment_") - 1);
}

static int UpdateInfoFromPlayer( C_CSPlayer &pPlayer, Rml::DataModelHandle model, bool damaged, bool samePlayer, int lastWeapon )
{
    // Rebuild the snapshot so a lost weapon or spectator target leaves no stale state.
    InfoBarData next{};
    next.hudColor = clamp( cl_hud_color.GetInt(), 0, 11 );
    next.bgAlpha = cl_hud_background_alpha.GetFloat();
    next.simpleHud = cl_hud_healthammo_style.GetBool();
    next.roundKills = pPlayer.GetNumRoundKills();
    next.headshots = pPlayer.GetNumRoundKillsHeadshots();
    if( objectives.document && CSGameRules()->IsHostageRescueMap() )
    {
        if( auto *resources = GetCSResources() )
        {
            int *slots[] = { &next.hostage0, &next.hostage1, &next.hostage2, &next.hostage3 };
            for( int i = 0; i < ARRAYSIZE(slots); ++i )
                if( resources->IsHostageAlive( i ) )
                    *slots[i] = resources->IsHostageFollowingSomeone( i ) ? 2 : 1;
        }
    }
    next.cash = pPlayer.GetAccount();
    next.inBuyZone = pPlayer.IsInBuyZone() && !CSGameRules()->IsBuyTimeElapsed();
    if( !samePlayer )
        cashUntil = 0;
    else if( next.cash != infoBarData.cash )
    {
        int delta = next.cash - infoBarData.cash;
        cashUntil = gpGlobals->curtime + 2.9f;
        next.cashChange = (delta > 0 ? "+$" : "-$") + std::to_string( abs( delta ) );
    }
    else
        next.cashChange = infoBarData.cashChange;
    if( gpGlobals->curtime < cashUntil && !next.cashChange.empty() )
    {
        next.gain = next.cashChange[0] == '+';
        next.loss = !next.gain;
    }
    next.hp = pPlayer.GetHealth();
    next.armor = pPlayer.ArmorValue();
    next.defuser = pPlayer.HasDefuser();
    next.hasHelmet = next.armor > 0 && pPlayer.HasHelmet();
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
                        flashbangAmount += MAX( 1, weapon->GetReserveAmmoCount( AMMO_POSITION_PRIMARY ) );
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
    next.hasFlashPair = ( flashbangAmount >= 2 );

    next.carryBomb = next.hasC4 && cl_hud_bomb_under_radar.GetBool();
    next.primary = next.primaryString != " ";
    next.secondary = next.secondaryString != " ";
    next.knife = next.knifeString != " ";
    next.flashAny = flashbangAmount > 0;
    next.utility = next.flashAny || next.hasSmoke || next.hasFire || next.hasDecoy || next.hasGrenade;
    if( selection.document )
    {
        next.primaryIcon = InventoryIcon( next.primaryString, infoBarData.primaryString, infoBarData.primaryIcon );
        next.secondaryIcon = InventoryIcon( next.secondaryString, infoBarData.secondaryString, infoBarData.secondaryIcon );
        next.knifeIcon = InventoryIcon( next.knifeString, infoBarData.knifeString, infoBarData.knifeIcon );
    }
    next.activeSlot = -1;
    CWeaponCSBase *activeWeapon = pPlayer.GetActiveCSWeapon();
    if( activeWeapon )
    {
        next.activeSlot = activeWeapon->GetSlot();
        if( selection.document && samePlayer && activeWeapon->entindex() == lastWeapon && !infoBarData.activeTitle.empty() )
            next.activeTitle = infoBarData.activeTitle;
        else if( selection.document )
        {
            const char *name = activeWeapon->GetName();
            const char *shortName = !V_strncmp( name, "weapon_", 7 ) ? name + 7 : name;
            const char *token = activeWeapon->GetWpnData().szPrintName;
            next.activeTitle = token && *token ? LegacyUI::Localized( token, shortName ) : shortName;
        }
        next.ammo = activeWeapon->Clip1();
        next.ammoReserve = activeWeapon->GetReserveAmmoCount( AMMO_POSITION_PRIMARY );
        next.hasClip = next.ammo >= 0 && activeWeapon->GetMaxClip1() > 0;
        next.showAmmo = next.hasClip || activeWeapon->UsesPrimaryAmmo();
        if( activeWeapon->GetSlot() == WEAPON_SLOT_GRENADES )
        {
            next.showAmmo = true;
            next.hasClip = false;
            const char *name = activeWeapon->GetName();
            if( !V_strncmp( name, "weapon_", 7 ) )
                next.grenadeType = name + 7;
        }
        if( next.showAmmo && !next.hasClip )
            next.ammo = next.ammoReserve;
        next.lowAmmo = next.hasClip && next.ammo * 5 <= activeWeapon->GetMaxClip1();
        if( activeWeapon->WeaponHasBurst() )
            next.burstMode = activeWeapon->IsInBurstMode() ? 2 : 1;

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
    return activeWeapon ? activeWeapon->entindex() : -1;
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
    HOOK_HUD_MESSAGE( RkHudInfoBar, AdjustMoney );
    LoadRkInfoBar();
}

void RkHudInfoBar::LevelShutdown()
{
    UnloadRkInfoBar();
}

static void ReserveChatSpace( float size )
{
    auto *chat = GET_HUDELEMENT( RkHudChat );
    if( chat && chat->m_pInstance )
    {
        if( size > 0 )
        {
            // The stock chat document uses top: 79% and auto margins. A bottom
            // anchor includes those margins and can push the chat over the radar.
            float top = .79f;
            if( chat->m_pInstance->GetElementById( "hudchat" ) )
            {
                static ConVarRef safeX( "safezonex" ), safeY( "safezoney" );
                const float left = 1.f + 50.f * ( 1.f - safeX.GetFloat() );
                top -= .5f * ( 1.f - safeY.GetFloat() );
                chat->m_pInstance->SetProperty( Rml::PropertyId::Left, Rml::Property( left, Rml::Property::PERCENT ) );
            }
            const float y = top * RocketUI()->AccessHudContext()->GetDimensions().y - 0.66f * size;
            chat->m_pInstance->SetProperty( Rml::PropertyId::Top, Rml::Property( y, Rml::Property::PX ) );
        }
        else
        {
            chat->m_pInstance->RemoveProperty( Rml::PropertyId::Top );
            if( chat->m_pInstance->GetElementById( "hudchat" ) )
                chat->m_pInstance->RemoveProperty( Rml::PropertyId::Left );
        }
    }
}

void RkHudInfoBar::UnloadPanels()
{
    if( m_healthPanel )
        ReserveChatSpace( 0 );
    money.Close();
    objectives.Close();
    selection.Close();
    LegacyUI::ClosePanel( m_healthPanel );
    LegacyUI::ClosePanel( m_weaponPanel );
    m_requestedPanels = 0;
    m_panelSize = 0;
    m_lastPlayer = -1;
    m_damageUntil = 0;
}

void RkHudInfoBar::SyncPanels( bool visible )
{
    const bool safeZoneChanged = LegacyUI::SyncSafeZone();
    auto alignUnderRadar = [&]( LegacyUI::Overlay &panel, const char *name, float &top ) {
        const bool opening = !panel.document;
        if( !panel.Sync( name, visible ) )
            return;
        // The 300px map, 40px location row and 20px top margin scale
        // together. Only the money panel's own -6px inset is independent.
        const float target = (3.60f * cl_hud_radar_scale.GetFloat() - .06f) * LegacyUI::Size();
        if( target != top || opening )
        {
            top = target;
            panel.document->GetElementById( name )->SetProperty( Rml::PropertyId::Top, Rml::Property( top, Rml::Property::PX ) );
        }
    };
    static float moneyTop, iconsTop;
    alignUnderRadar( money, "hudmoney", moneyTop );
    alignUnderRadar( objectives, "hudgameicons", iconsTop );
    const bool hadSelection = selection.document != nullptr;
    const bool showSelection = selection.Sync( "hudweaponselection", visible );
    const int requested = LegacyUI::Enabled() ? 3 : LegacyUI::Mode();
    const int changed = requested ^ m_requestedPanels;
    if( changed & 1 )
    {
        // Keep the old columns in flow so the inventory never shifts or disappears.
        auto *hp = m_pInstance->GetElementById( "HP" );
        auto *ap = m_pInstance->GetElementById( "AP" );
        if( hp && ap )
        {
            if( requested & 1 )
                m_healthPanel = LegacyUI::LoadPanel( "hudhealtharmor" );
            else
                LegacyUI::ClosePanel( m_healthPanel );
            const char *state = m_healthPanel ? "hidden" : "visible";
            hp->GetParentNode()->SetProperty( "visibility", state );
            ap->GetParentNode()->SetProperty( "visibility", state );
        }
    }
    if( changed & 2 )
    {
        auto *ammo = m_pInstance->GetElementById( "current_ammo" );
        if( ammo )
        {
            if( requested & 2 )
                m_weaponPanel = LegacyUI::LoadPanel( "hudweaponpanel" );
            else
                LegacyUI::ClosePanel( m_weaponPanel );
            ammo->GetParentNode()->SetProperty( "visibility", m_weaponPanel ? "hidden" : "visible" );
        }
    }
    m_requestedPanels = requested;
    if( !requested && !changed )
        return;

    const float size = LegacyUI::Size();
    auto sync = [&]( Rml::ElementDocument *panel, int bit ) {
        if( !panel )
            return;
        if( (changed & bit) || size != m_panelSize )
            LegacyUI::SetSize( panel, size );
        if( (changed & bit) || visible != m_bVisible )
        {
            if( visible )
                panel->Show( Rml::ModalFlag::None, Rml::FocusFlag::None );
            else
                panel->Hide();
        }
    };
    sync( m_healthPanel, 1 );
    sync( m_weaponPanel, 2 );
    if( (changed & 1) || (m_healthPanel && (safeZoneChanged || size != m_panelSize || visible != m_bVisible)) )
        ReserveChatSpace( m_healthPanel ? size : 0 );

    // The original rightmost column lists equipment. Leave room for both
    // the bottom ammo strip and the defuser above it.
    if( hadSelection != showSelection || (changed & 2) || (m_weaponPanel && size != m_panelSize) )
    {
        auto *ammo = m_pInstance->GetElementById( "current_ammo" );
        auto *row = ammo ? ammo->GetParentNode()->GetParentNode() : nullptr;
        auto *gear = row ? row->GetLastChild() : nullptr;
        if( gear && gear != ammo->GetParentNode() && gear->IsClassSet( "col" ) )
        {
            gear->SetProperty( "visibility", showSelection ? "hidden" : "visible" );
            if( m_weaponPanel )
            {
                gear->SetProperty( "position", "relative" );
                gear->SetProperty( Rml::PropertyId::Top, Rml::Property( -1.05f * size, Rml::Property::PX ) );
            }
            else
            {
                gear->RemoveProperty( Rml::PropertyId::Position );
                gear->RemoveProperty( Rml::PropertyId::Top );
            }
        }
    }
    m_panelSize = size;
}

// Reuse a short ring of shell images so rapid fire can overlap animations.
// Trajectories are in the same design units as the generated weapon document.
static void EjectShell( Rml::ElementDocument *doc, int index )
{
    auto *shell = doc->GetElementById( "shell" + std::to_string( index ) );
    if( !shell )
        return;
    using Rml::Property;
    using Rml::Tween;
    const Property startX( 0.45f, Property::REM ), startY( 0.20f, Property::REM );
    const Property opaque( 1.f, Property::NUMBER );
    shell->Animate( "left", Property( 0.92f, Property::REM ), 0.5f, Tween{}, 1, false, 0, &startX );
    shell->Animate( "top", Property( -0.12f, Property::REM ), 0.15f, Tween::Quadratic, 1, false, 0, &startY );
    shell->AddAnimationKey( "top", Property( 0.5f, Property::REM ), 0.35f, Tween( Tween::Quadratic, Tween::In ) );
    shell->Animate( "opacity", Property( 0.f, Property::NUMBER ), 0.5f,
                    Tween( Tween::Quadratic, Tween::In ), 1, false, 0, &opaque );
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
        const bool samePlayer = m_bVisible && player->entindex() == m_lastPlayer;
        if( !samePlayer )
            m_damageUntil = 0;
        else if( player->GetHealth() < infoBarData.hp )
            m_damageUntil = gpGlobals->curtime + 0.3f;
        m_lastPlayer = player->entindex();
        const int lastAmmo = infoBarData.ammo;
        const int weapon = UpdateInfoFromPlayer( *player, m_dataModel, gpGlobals->curtime < m_damageUntil, samePlayer, m_lastWeapon );
        if( m_weaponPanel && samePlayer && weapon == m_lastWeapon && infoBarData.hasClip &&
            !infoBarData.simpleHud && infoBarData.ammo < lastAmmo )
        {
            EjectShell( m_weaponPanel, m_nextShell );
            m_nextShell = (m_nextShell + 1) % 6;
        }
        m_lastWeapon = weapon;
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
