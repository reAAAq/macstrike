// Offline game interfaces. Item keys describe the installed default loadout.
// Do not evaluate console strings from the web view.
const Game = (()=>{
    const {state,team,weapon,send}=Host;
    const local=()=>String(state.local||0);
    const players=()=>state.players||[];
    const player=id=>players().find(p=>String(p.id)===String(id));
    const number=id=>player(id)?.team || (local()===String(id)?state.team||0:0);
    const members=t=>players().filter(p=>p.team===t).map(p=>String(p.id));
    const name=id=>player(id)?.name||'';
    const model=t=>'models/player/custom_player/legacy/'+(t==='ct'?'ctm_sas':'tm_phoenix')+'.mdl';
    const settings={ui_vanitysetting_team:'ct',ui_vanitysetting_loadoutslot_ct:'rifle1',
        ui_vanitysetting_loadoutslot_t:'rifle1',ui_mainmenu_bkgnd_movie:'anubis'};
    const item=(side,slot)=>{
        const t=side?.toLowerCase()==='ct'?'ct':'t';
        const slots={customplayer:'customplayer',secondary0:PanoramaAssets.models.sidearms[t],
            rifle1:t==='ct'?'m4a1':'ak47'};
        return slots[slot]?t+':'+slots[slot]:'';
    };
    window.GameStateAPI={
        GetPlayerModel:id=>model(number(id)===3?'ct':'t'),GetMapBSPName:()=>state.map,GetMapName:()=>state.map,
        GetPlayerDataJSO:()=>({CT:members(3),TERRORIST:members(2)}),
        GetPlayerTeamNumber:number,GetPlayerTeamName:id=>['UNASSIGNED','SPECTATOR','TERRORIST','CT'][number(id)],
        GetPlayerName:name,GetPlayerNameWithNoHTMLEscapes:name,GetPlayerClanTag:()=>'',
        GetLocalPlayerXuid:local,IsFakePlayer:id=>!!player(id)?.bot,IsPlayerConnected:id=>!!player(id),
        GetPlayerCharacterItemID:id=>item(number(id)===3?'ct':'t','customplayer'),
        GetPlayerActiveWeaponItemId:id=>item(number(id)===3?'ct':'t','secondary0'),
        IsDemoOrHltv:()=>false,IsConnectedOrConnectingToServer:()=>!!state.map
    };
    window.LobbyAPI={IsSessionActive:()=>false,GetSessionSettings:()=>null,BIsHost:()=>false};
    window.EmbeddedStreamAPI={GetStreamFeedSourceURL:()=>'',IsVideoPlaying:()=>false};
    window.BlogAPI={RequestRSSFeed(){}};
    window.StoreAPI={GetBannerEntryCount:()=>0,RecordUIEvent(){}};
    window.PartyListAPI={GetCount:()=>0,IsPlayerForHireAdvertisingEnabledForGameMode:()=>false,SetLocalPlayerVanityPresence(){},GetPartyMemberSetting:()=>'',GetFriendIsTalking:()=>false};
    window.FriendsListAPI={GetCount:()=>0,GetFriendRequestsCount:()=>0,GetFriendRequestsNotificationNumber:()=>0,GetFriendDisplayItemDefFeatured:()=>0};
    window.MyPersonaAPI={GetLicenseType:()=>'LicenseTypeFree',GetSteamType:()=>'Steam',GetAntiAddictionTimeRemaining:()=>0,GetMyBetaEnrollmentStatus:()=>'',GetLauncherType:()=>"steam",IsInventoryValid:()=>true,GetXuid:local,GetName:()=>name(local())||state.name,IsConnectedToGC:()=>false};
    window.GameInterfaceAPI={
        GetEngineSoundSystemsRunning:()=>false,GetSettingString:key=>settings[key]||'',GetSettingStringDefault:key=>settings[key]||'',
        SetSettingString:(k,v)=>settings[k]=v,
        GetSettingInt:key=>Number(settings[key])||0,GetSettingFloat:key=>Number(settings[key])||0,
        ConsoleCommand(command) {
            const join=/^jointeam ([0-3]) 1$/.exec(command);
            if(join)send('join',Number(join[1]));
            else Host.log('unsupported command',command);
        }
    };
    window.LoadoutAPI={GetItemID:item,GetDefaultItem:item,GetLoadoutSlotNames:()=>'["secondary0","rifle1"]'};
    window.InventoryAPI={
        GetFlairItemId:()=>'',GetItemInventoryImage:()=>'',GetItemTeam:id=>'Team_'+team(id).toUpperCase(),IsValidItemID:id=>!!id,
        GetItemDefinitionName:id=>'weapon_'+weapon(id),
        GetWeaponTypeString:id=>['m4a1','ak47'].includes(weapon(id))?'Rifle':'Pistol',
        GetFauxItemIDFromDefAndPaintIndex:i=>item(i===42?'ct':'t','secondary0'),
        BuildItemSchemaDefJSON:id=>id?JSON.stringify({craft_class:weapon(id)==='customplayer'?'customplayer':'weapon',
            model_player:model(team(id))}):''
    };
    return {model};
})();
