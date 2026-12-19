#include "rkhud_buymenu.h"

#include "cbase.h"
#include "hud_macros.h"
#include "c_cs_player.h"
#include "weapon_csbase.h"
#include "legacy_ui.h"
#include "source_panorama.h"

#include <tier0/valve_minmax_off.h> // included to fix an error with min/max and rocketui
#include "../../../../thirdparty/RmlUi/Include/RmlUi/Core.h"

DECLARE_HUDELEMENT( RkHudBuyMenu );

static ConVar cl_buywheel_nomousecentering( "cl_buywheel_nomousecentering", "0", FCVAR_ARCHIVE | FCVAR_SS,
    "Keep the mouse at its current position when opening the native buy wheel." );
static ConVar cl_buywheel_nonumberpurchasing( "cl_buywheel_nonumberpurchasing", "0", FCVAR_ARCHIVE | FCVAR_SS,
    "Ignore number keys on the buy wheel." );
static ConVar cl_buywheel_donate_key( "cl_buywheel_donate_key", "0", FCVAR_ARCHIVE | FCVAR_SS,
    "Donation modifier: 0 left Control, 1 left Alt, 2 left Shift.", true, 0, true, 2 );

struct ItemListEntry
{
    Rml::String itemName;
    Rml::String title, icon;
    bool known, canDonate;
    int itemPrice;
};

// struct layout for data-binding model.
struct BuyMenuData
{
    int category;
    int playerCash, armor;
    bool helmet, heavyArmor, defuser, itemsDirty;
    int playerTeamNum;
    int buyTimeLeft; // seconds
    Rml::Vector<ItemListEntry> gearList;
    Rml::Vector<ItemListEntry> grenadeList;
    Rml::Vector<ItemListEntry> pistolList;
    Rml::Vector<ItemListEntry> rifleList;
    Rml::Vector<ItemListEntry> smgList;
    Rml::Vector<ItemListEntry> heavyList;
} buyMenuData;

// The displayed text and icon can be localized. Purchases always use the
// weapon database entry, never an interpolated RML string.
static Rml::Vector<ItemListEntry> *Category( int index )
{
    auto &d = buyMenuData;
    Rml::Vector<ItemListEntry> *groups[] = {
        &d.pistolList, &d.heavyList, &d.smgList, &d.rifleList, &d.gearList, &d.grenadeList
    };
    return index >= 0 && index < 6 ? groups[index] : nullptr;
}

static void SelectCategory( RkHudBuyMenu *menu, int index )
{
    buyMenuData.category = index;
    menu->m_dataModel.DirtyVariable( "category" );
    menu->m_dataModel.Update();
}

static void Purchase( RkHudBuyMenu *menu, const ItemListEntry &item )
{
    const char *name = strchr( item.itemName.c_str(), '_' );
    if( !name || !name[1] )
        return;
    // Equipment has no weapon loadout slot. Use the same command aliases as cs_autobuy.
    const char *alias = name + 1;
    if( StringHasPrefix( item.itemName.c_str(), "item_" ) )
        alias = GetWeaponAliasFromTranslated( alias );
    auto command = Rml::String( "buy " ) + alias;
#ifdef __APPLE__
    if( item.canDonate && SourcePanorama::DonationHeld( cl_buywheel_donate_key.GetInt() ) )
        command += " donate";
#endif
    engine->ExecuteClientCmd( command.c_str() );
    SelectCategory( menu, -1 );
    menu->UpdateBuyMenu();
}

#ifdef __APPLE__
bool SourcePanorama::BuyItemsDirty()
{
    return buyMenuData.itemsDirty;
}

void SourcePanorama::BuyState( State &state )
{
    const char *keys[] = { "CTRL", "ALT", "SHIFT" };
    V_strncpy( state.donate, keys[cl_buywheel_donate_key.GetInt()], sizeof( state.donate ) );
    state.centerBuyWheel = !cl_buywheel_nomousecentering.GetBool();
    state.noNumberBuy = cl_buywheel_nonumberpurchasing.GetBool();
    state.cash = buyMenuData.playerCash;
    state.seconds = buyMenuData.buyTimeLeft;
    for( int i = 0; i < 6; ++i )
    {
        auto &items = *Category( i );
        for( int j = 0; j < (int)items.size() && j < 10; ++j )
        {
            auto &out = state.items[state.itemCount++];
            out.category = i;
            out.price = items[j].itemPrice;
            V_strncpy( out.gun, strchr( items[j].itemName.c_str(), '_' ) + 1, sizeof( out.gun ) );
            V_strncpy( out.title, items[j].title.c_str(), sizeof( out.title ) );
        }
    }
    ReadWeaponStats( state );
    buyMenuData.itemsDirty = false;
}

void SourcePanorama::BuyAction( const char *gun )
{
    auto *menu = GET_HUDELEMENT( RkHudBuyMenu );
    if( !menu || !menu->m_bVisible )
        return;

    // Inventory changes can shift slots while a click is queued. Only buy the
    // matching item from the current native list, never a command from JS.
    for( int i = 0; i < 6; ++i )
        for( const auto &item : *Category( i ) )
            if( !V_strcmp( strchr( item.itemName.c_str(), '_' ) + 1, gun ) )
                return Purchase( menu, item );
}
#endif

static void BuySlot( RkHudBuyMenu *menu, int slot )
{
    auto *items = Category( buyMenuData.category );
    if( !items )
    {
        if( Category( slot - 1 ) )
            SelectCategory( menu, slot - 1 );
    }
    else if( slot > 0 && slot <= (int)items->size() )
        Purchase( menu, (*items)[slot-1] );
}

CON_COMMAND( rocket_buy_slot, "Select a numbered category or item in the open Legacy buy menu" )
{
    auto *menu = GET_HUDELEMENT( RkHudBuyMenu );
    if( menu && menu->m_bVisible && menu->m_pInstance && menu->m_pInstance->GetElementById( "buymenu" ) &&
        args.ArgC() == 2 )
    {
        int slot = atoi( args[1] );
        if( slot >= 1 && slot <= 9 )
            BuySlot( menu, slot );
    }
}

class RkBuyMenuListener : public Rml::EventListener
{
public:
    void ProcessEvent( Rml::Event &event ) override
    {
        auto *menu = GET_HUDELEMENT( RkHudBuyMenu );
        if( !menu || !menu->m_bVisible || !menu->m_pInstance )
            return;
        auto *wheel = menu->m_pInstance->GetElementById( "BuyWheelContainer" );
        if( event.GetId() == Rml::EventId::Keydown )
        {
            const int key = event.GetParameter<int>( "key_identifier", 0 );
            if( wheel && !cl_buywheel_nonumberpurchasing.GetBool() && key >= Rml::Input::KI_1 && key <= Rml::Input::KI_9 )
                BuySlot( menu, key - Rml::Input::KI_1 + 1 );
            else if( key == Rml::Input::KI_ESCAPE || key == Rml::Input::KI_B || key == Rml::Input::KI_0 )
                menu->ShowPanel( false, false );
            else if( wheel && key == Rml::Input::KI_BACK )
                SelectCategory( menu, -1 );
            return;
        }

        auto *target = event.GetTargetElement();
        if( !target )
            return;
        if( wheel )
        {
            if( target->GetId() == "buy_close" )
                menu->ShowPanel( false, false );
            else if( target->GetId() == "buy_back" || event.GetParameter<int>( "button", 0 ) == 1 )
                SelectCategory( menu, -1 );
            else if( target->IsClassSet( "item" ) )
                BuySlot( menu, target->GetAttribute<int>( "slot", 0 ) );
            else
            {
                const float radius = wheel->GetClientWidth() * .5f;
                const auto origin = wheel->GetAbsoluteOffset();
                const float x = event.GetParameter<int>( "mouse_x", 0 ) - origin.x - radius;
                const float y = event.GetParameter<int>( "mouse_y", 0 ) - origin.y - radius;
                if( x*x + y*y <= radius*radius )
                {
                    const float degrees = RAD2DEG( atan2f( x, -y ) );
                    SelectCategory( menu, x*x + y*y < radius*radius*.05f ? -1 :
                                    (int)floorf( (degrees + 420.f) / 60.f ) % 6 );
                }
            }
        }
        else if( target->IsClassSet( "item" ) )
        {
            Rml::ElementList names;
            target->GetElementsByClassName( names, "item_name" );
            if( names.empty() )
                return;
            auto text = names.front()->GetInnerRML();
            text = Rml::StringUtilities::StripWhitespace( text );
            for( int i = 0; i < 6; ++i )
                for( const auto &item : *Category( i ) )
                    if( text == item.itemName )
                        return Purchase( menu, item );
        }
    }
};

static RkBuyMenuListener buyMenuListener;

// Updates the buy menu options via the game's weapon database.
// Called sparingly when buymenu is opened/interacted.
void RkHudBuyMenu::UpdateBuyMenu()
{
    C_CSPlayer *localPlayer = C_CSPlayer::GetLocalCSPlayer();
    if( !localPlayer )
        return;

    buyMenuData.gearList.clear();
    buyMenuData.grenadeList.clear();
    buyMenuData.pistolList.clear();
    buyMenuData.rifleList.clear();
    buyMenuData.smgList.clear();
    buyMenuData.heavyList.clear();

    for( int i = WEAPON_FIRST ; i < WEAPON_MAX; i++ )
    {
        // LoadEquipmentData installs compatibility aliases for older maps.
        // A shop must list each modern weapon just once.
        switch( i )
        {
            case WEAPON_USP: case WEAPON_GALIL: case WEAPON_SCOUT: case WEAPON_P228:
            case WEAPON_M3: case WEAPON_TMP: case WEAPON_SG550: case WEAPON_SG552:
            case WEAPON_SCAR17:
                continue;
        }
        const CCSWeaponInfo* info = GetWeaponInfo( (CSWeaponID)i );
        if( !info )
            continue;

        ItemListEntry entry;
        entry.canDonate = CSGameRules() && CSGameRules()->IsPlayingClassic() && i != WEAPON_TASER &&
            localPlayer->IsPrimaryOrSecondaryWeapon( info->GetWeaponType() );
        if( localPlayer->CanAcquire( (CSWeaponID)i, AcquireMethod::Buy, nullptr, entry.canDonate ) != AcquireResult::Allowed )
            continue;
        entry.itemPrice = localPlayer->GetWeaponPrice( (CSWeaponID)i );
        const char *name = i == WEAPON_MP5NAVY ? "weapon_mp5sd" : WeaponIdAsString( (CSWeaponID)i );
        if( !name || !strchr( name, '_' ) )
            continue;
        entry.itemName = name;
        const char *shortName = strchr( name, '_' ) + 1;
        char path[128];
        const char *sprite = i == ITEM_HEAVYASSAULTSUIT ? "heavy_armor" : shortName;
        entry.known = LegacyUI::Equipment( sprite, path, sizeof(path) );
        entry.icon = path;
        entry.title = shortName;
        if( const wchar_t *title = g_pVGuiLocalize->Find( info->szPrintName ) )
        {
            char utf8[256];
            V_UnicodeToUTF8( title, utf8, sizeof(utf8) );
            entry.title = utf8;
        }

        int weaponType = i == WEAPON_TASER ? WEAPONTYPE_EQUIPMENT : info->GetWeaponType();

        switch( weaponType )
        {
            case WEAPONTYPE_EQUIPMENT:
                buyMenuData.gearList.push_back( entry );
                break;
            case WEAPONTYPE_GRENADE:
                buyMenuData.grenadeList.push_back( entry );
                break;
            case WEAPONTYPE_PISTOL:
                buyMenuData.pistolList.push_back( entry );
                break;
            case WEAPONTYPE_RIFLE:
            case WEAPONTYPE_SNIPER_RIFLE:
                buyMenuData.rifleList.push_back( entry );
                break;
            case WEAPONTYPE_SUBMACHINEGUN:
                buyMenuData.smgList.push_back( entry );
                break;
            case WEAPONTYPE_SHOTGUN:
            case WEAPONTYPE_MACHINEGUN:
                buyMenuData.heavyList.push_back( entry );
                break;
            default:
            {
                continue;
            }
        }
    }

    m_dataModel.DirtyVariable( "gear_list" );
    m_dataModel.DirtyVariable( "grenade_list" );
    m_dataModel.DirtyVariable( "pistol_list" );
    m_dataModel.DirtyVariable( "rifle_list" );
    m_dataModel.DirtyVariable( "smg_list" );
    m_dataModel.DirtyVariable( "heavy_list" );

    m_dataModel.Update();
}

// called 1x per frame
void RkHudBuyMenu::OnNewFrameBuyMenu()
{
    float timeIntoRound = CSGameRules()->GetRoundElapsedTime();
    float buyTime = CSGameRules()->GetBuyTimeLength();

    buyMenuData.buyTimeLeft = MAX( 0, (int)ceil( buyTime - MAX( timeIntoRound, 0.f ) ) );

    C_CSPlayer *localPlayer = C_CSPlayer::GetLocalCSPlayer();
    if( localPlayer )
    {
        // Rebuild after replicated inventory changes, including a free armor grant.
        auto &d = buyMenuData;
        const bool changed = d.playerCash != localPlayer->GetAccount() ||
            d.armor != localPlayer->ArmorValue() || d.helmet != localPlayer->HasHelmet() ||
            d.heavyArmor != localPlayer->HasHeavyArmor() || d.defuser != localPlayer->HasDefuser() ||
            d.playerTeamNum != localPlayer->GetTeamNumber();
        d.playerCash = localPlayer->GetAccount();
        d.armor = localPlayer->ArmorValue();
        d.helmet = localPlayer->HasHelmet();
        d.heavyArmor = localPlayer->HasHeavyArmor();
        d.defuser = localPlayer->HasDefuser();
        d.playerTeamNum = localPlayer->GetTeamNumber();
        if( changed )
        {
            UpdateBuyMenu();
            d.itemsDirty = true;
        }
        m_dataModel.DirtyVariable( "player_cash" );
        m_dataModel.DirtyVariable( "player_teamnum" );
    }

    m_dataModel.DirtyVariable("buy_time_left");

    m_dataModel.Update();
}

static void UnloadRkBuyMenu()
{
    SourcePanorama::Hide( SourcePanorama::Buy );
    RkHudBuyMenu *pBuyMenu = GET_HUDELEMENT( RkHudBuyMenu );
    if( !pBuyMenu )
    {
        Warning( "Couldn't grab RkBuyMenu to unload!\n" );
        return;
    }

    if( !pBuyMenu->m_pInstance )
        return;

    Rml::Context *hudCtx = RocketUI()->AccessHudContext();
    if( hudCtx )
    {
        hudCtx->RemoveDataModel( "buymenu_model" );
        pBuyMenu->m_dataModel = nullptr;
    }
    else
    {
        Warning( "Couldn't access hudctx to unload buymenu datamodel!\n" );
    }

    pBuyMenu->m_pInstance->RemoveEventListener( Rml::EventId::Mousedown, &buyMenuListener );
    pBuyMenu->m_pInstance->RemoveEventListener( Rml::EventId::Keydown, &buyMenuListener );
    pBuyMenu->m_pInstance->Close();
    pBuyMenu->m_pInstance = nullptr;
    pBuyMenu->m_bVisible = false;

    if( pBuyMenu->m_bGrabbingInput )
    {
        RocketUI()->DenyInputToGame( false, "BuyMenu" );
        pBuyMenu->m_bGrabbingInput = false;
    }
}

static void LoadRkBuyMenu()
{
    RkHudBuyMenu *pBuyMenu = GET_HUDELEMENT( RkHudBuyMenu );
    if( !pBuyMenu )
    {
        Warning( "Couldn't grab hud buymenu to load!\n" );
        return;
    }

    Rml::Context *hudCtx = RocketUI()->AccessHudContext();
    if( !hudCtx )
    {
        Error( "Couldn't access hudctx!\n" );
        /* Exit */
    }

    if( pBuyMenu->m_pInstance || pBuyMenu->m_dataModel )
    {
        Warning( "RkBuyMenu already loaded! call unload first!\n" );
        return;
    }

    // Create the data binding, this will sync data between rocketui and the game.
    Rml::DataModelConstructor constructor = hudCtx->CreateDataModel( "buymenu_model" );
    if( !constructor )
    {
        Error( "Couldn't create datamodel for buymenu!\n" );
        /* Exit */
    }

    // Register ItemListEntry struct
    if( auto itemlist_handle = constructor.RegisterStruct<ItemListEntry>() )
    {
        itemlist_handle.RegisterMember( "item_name", &ItemListEntry::itemName );
        itemlist_handle.RegisterMember( "icon", &ItemListEntry::icon );
        itemlist_handle.RegisterMember( "title", &ItemListEntry::title );
        itemlist_handle.RegisterMember( "known", &ItemListEntry::known );
        itemlist_handle.RegisterMember( "item_price", &ItemListEntry::itemPrice );
    }

    // Register the array type
    constructor.RegisterArray<Rml::Vector<ItemListEntry>>();

    // Bind the Lists of items
    constructor.Bind( "gear_list", &buyMenuData.gearList );
    constructor.Bind( "grenade_list", &buyMenuData.grenadeList );
    constructor.Bind( "pistol_list", &buyMenuData.pistolList );
    constructor.Bind( "rifle_list", &buyMenuData.rifleList );
    constructor.Bind( "smg_list", &buyMenuData.smgList );
    constructor.Bind( "heavy_list", &buyMenuData.heavyList );

    // Bind regular data
    constructor.Bind( "category", &buyMenuData.category );
    constructor.Bind( "player_cash", &buyMenuData.playerCash );
    constructor.Bind( "player_teamnum", &buyMenuData.playerTeamNum );
    constructor.Bind( "buy_time_left", &buyMenuData.buyTimeLeft );

    pBuyMenu->m_dataModel = constructor.GetModelHandle();

    // Load document from file.
    pBuyMenu->m_pInstance = LegacyUI::Menu( ROCKET_CONTEXT_HUD, "buymenu", "hud_buymenu.rml", &LoadRkBuyMenu, &UnloadRkBuyMenu );
    if( !pBuyMenu->m_pInstance )
    {
        Error( "Couldn't create hud_buymenu document!\n" );
        /* Exit */
    }

    // Add event listener for input
    pBuyMenu->m_pInstance->AddEventListener( Rml::EventId::Mousedown, &buyMenuListener );
    pBuyMenu->m_pInstance->AddEventListener( Rml::EventId::Keydown, &buyMenuListener );
}

RkHudBuyMenu::RkHudBuyMenu(const char *value) : CHudElement( value ),
                                                m_bVisible( false ),
                                                m_bGrabbingInput( false ),
                                                m_pInstance( nullptr )
{
    SetHiddenBits( /* HIDEHUD_MISCSTATUS */ 0 );
}

RkHudBuyMenu::~RkHudBuyMenu() noexcept
{
    StopListeningForAllEvents();

    UnloadRkBuyMenu();
}

void RkHudBuyMenu::LevelInit()
{
    ListenForGameEvent( "buymenu_open" );
    ListenForGameEvent( "buymenu_close" );

    LoadRkBuyMenu();
}

void RkHudBuyMenu::LevelShutdown()
{
    UnloadRkBuyMenu();
}

void RkHudBuyMenu::ShowPanel(bool bShow, bool force)
{
    if( !m_pInstance )
        return;

    if( bShow )
    {
        if( !m_bVisible )
        {
            SelectCategory( this, -1 );
            UpdateBuyMenu();
            m_bGrabbingInput = true;
            RocketUI()->DenyInputToGame( true, "BuyMenu" );
            OnNewFrameBuyMenu();
            if( SourcePanorama::Show( SourcePanorama::Buy ) )
                m_pInstance->Hide();
            else
                m_pInstance->Show();
        }
        OnNewFrameBuyMenu();
    }
    else
    {
        if( m_bVisible )
        {
            SourcePanorama::Hide( SourcePanorama::Buy );
            m_bGrabbingInput = false;
            RocketUI()->DenyInputToGame( false, "BuyMenu" );
            m_pInstance->Hide();
        }
    }

    m_bVisible = bShow;
}

void RkHudBuyMenu::SetActive(bool bActive)
{
    ShowPanel( bActive, false );
    CHudElement::SetActive( bActive );
}

bool RkHudBuyMenu::ShouldDraw()
{
    // This element is opened/closed by clientside events
    // that we listen for and set m_bVisible manually via showpanel(true)

    return cl_drawhud.GetBool() && CSGameRules() && !CSGameRules()->IsBuyTimeElapsed() && m_bVisible && CHudElement::ShouldDraw();
}

void RkHudBuyMenu::FireGameEvent(IGameEvent *event)
{
    auto *player = C_CSPlayer::GetLocalCSPlayer();
    if( !player || event->GetInt( "userid" ) != player->GetUserID() )
        return;
    const char *type = event->GetName();

    if( !V_strcmp( "buymenu_open", type ) )
    {
        ShowPanel( true, false );
    }
    else if( !V_strcmp( "buymenu_close", type ) )
    {
        ShowPanel( false, false );
    }
}