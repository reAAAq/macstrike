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
    const scenes=PanoramaAssets.maps.filter(map=>Styles.image('map_icons/screenshots/1080p/'+map+'.png'));
    const resolveBackground=value=>scenes.includes(value)||value==='random'?value:
        (scenes.includes('de_dust2')?'de_dust2':scenes[0]);
    const settings={...state.cvars,...state.settings,player_botdifflast_s:'3', ui_playsettings_custom_preset:'mg_de_dust2',ui_playsettings_mode_listen:'casual',ui_playsettings_onboarding_poll:'1',
        // GameModeFlags in the shipped play menu: long competitive and classic deathmatch.
        ui_playsettings_flags_listen_competitive:'16',ui_playsettings_flags_listen_deathmatch:'32',
        ui_playsettings_maps_listen_casual:'mg_de_dust2',ui_playsettings_launch_warmup_map_name:'de_dust2',
        ui_playsettings_mode_official_v20:'casual',ui_playsettings_btn_play_state:'listen',ui_vanitysetting_team:'ct',ui_vanitysetting_loadoutslot_ct:'rifle1',
        ui_vanitysetting_loadoutslot_t:'rifle1',ui_mainmenu_bkgnd_movie:resolveBackground(state.background)};
    const item=(side,slot)=>{
        const t=side?.toLowerCase()==='ct'?'ct':'t';
        const slots={customplayer:'customplayer',secondary0:PanoramaAssets.models.sidearms[t],
            rifle1:t==='ct'?'m4a1':'ak47'};
        return slots[slot]?t+':'+slots[slot]:'';
    };
    window.GameStateAPI={
        GetPlayerModel:id=>model(number(id)===3?'ct':'t'),IsQueuedMatchmakingMode_Team:()=>false,GetMapDisplayNameToken:map=>'#SFUI_Map_'+map,
        GetMapBSPName:()=>state.map,GetMapName:()=>state.map,
        GetPlayerDataJSO:()=>({CT:members(3),TERRORIST:members(2)}),
        GetPlayerTeamNumber:number,GetPlayerTeamName:id=>['UNASSIGNED','SPECTATOR','TERRORIST','CT'][number(id)],
        GetPlayerName:name,GetPlayerNameWithNoHTMLEscapes:name,GetPlayerClanTag:()=>'',
        GetLocalPlayerXuid:local,IsFakePlayer:id=>!!player(id)?.bot,IsPlayerConnected:id=>!!player(id),
        GetPlayerCharacterItemID:id=>item(number(id)===3?'ct':'t','customplayer'),
        GetPlayerActiveWeaponItemId:id=>item(number(id)===3?'ct':'t','secondary0'),
        IsQueuedMatchmaking:()=>false,GetActiveQuestID:()=>0,GetTimeDataJSO:()=>null,
        IsDemoOrHltv:()=>false,IsConnectedOrConnectingToServer:()=>!!state.map
    };
    const available=PanoramaAssets.maps.map(name=>'mg_'+name);
    for(const group of Object.values(GameModes.gameTypes)) {
        for(const mode of Object.values(group.gameModes||{})) {
            for(const name of Object.keys(mode.mapgroupsSP||{}))
                if(!available.includes(name))delete mode.mapgroupsSP[name];
        }
    }
    function hasLocalMaps(id){
        return Object.values(GameModes.gameTypes).some(group=>
            Object.keys(group.gameModes?.[id]?.mapgroupsSP||{}).length>0);
    }
    const session={options:{server:'listen'},system:{access:'private'},
        game:{mode:'casual',type:'classic',mapgroupname:available.includes('mg_de_dust2')?'mg_de_dust2':available[0],
            gamemodeflags:0,prime:0}};
    window.GameTypesAPI={GetConfig:()=>GameModes,SetCustomBotDifficulty:n=>settings.bot_difficulty=n,
        GetMapGroupAttribute:(mg,k)=>GameModes.mapgroups[mg]?.[k]||''};
    window.UiToolkitAPI={RegisterJSCallback:fn=>fn,IsPanoramaInECOMode:()=>false};
    window.TeammatesAPI={GetCount:()=>0};
    window.PartyBrowserAPI={GetResultsCount:()=>0,GetInvitesCount:()=>0};
    // The installed Legacy branch has a newer client, with no local GC
    // notifications, cooldown or account state to display.
    window.NewsAPI={IsNewClientAvailable:()=>true,GetCurrentActiveAlertForUser:()=>''};
    window.CompetitiveMatchAPI={GetCooldownSecondsRemaining:()=>0};
    window.MatchListAPI={GetState:()=>'none',GetCount:()=>0,Refresh(){}};
    window.OverwatchAPI={GetAssignedCaseDescription:()=>'',GetEvidencePreparationError:()=>'',
        GetEvidencePreparationPercentage:()=>0};
    window.MatchStatsAPI={GetUiExperienceType:()=>'',IsConnectedToCommunityServer:()=>false};
    let updatePending=false;
    window.LobbyAPI={CreateSession:()=>true,GetMatchmakingStatusString:()=>'',IsSessionActive:()=>false,GetSessionSettings:()=>session,BIsHost:()=>true,
        UpdateSessionSettings(data){
            let changed=false;
            for(const [key,patch] of Object.entries(data.update||{})){
                const group=session[key.toLowerCase()];
                if(!group)continue;
                for(const [k,v] of Object.entries(patch)){
                    if(Object.is(group[k],v))continue;
                    group[k]=v;
                    changed=true;
                }
            }
            // The play script only switches its visible map grid after this
            // event. Finish its current selection handler before syncing.
            if(!changed||updatePending)return;
            updatePending=true;
            queueMicrotask(()=>{
                updatePending=false;
                $.DispatchEvent('PanoramaComponent_Lobby_MatchmakingSessionUpdate','updated');
            });
        },
        StartMatchmaking(){
            const map=session.game.mapgroupname.split(',')[0].replace(/^mg_/,'');
            const type=GameModes.gameTypes[session.game.type];
            const mode=type?.gameModes[session.game.mode];
            if(PanoramaAssets.maps.includes(map) && Object.hasOwn(mode?.mapgroupsSP||{},'mg_'+map))send('map',map,{
                gameType:Number(type.value),gameMode:Number(mode.value),
                difficulty:Number(settings.bot_difficulty??settings.player_botdifflast_s)
            });
        }};
    window.EmbeddedStreamAPI={GetStreamFeedSourceURL:()=>'',IsVideoPlaying:()=>false};
    window.DeepStatsAPI={GetLastCachedMatchJS:()=>null};
    window.TournamentsAPI={RequestFavorites(){},RequestTournaments(){},
        GetProEventDataJSO(id,count){
            const teams=PanoramaTournaments[id];
            // The supplied tiles require exactly five champions on hover.
            if(!teams?.length || Object.keys(teams[0].players).length!==5)return null;
            return {eventdata:{[id]:teams.slice(0,count)}};
        }};
    function showOfflineLink(link) {
        const item=window.PanoramaNews?.items?.find(entry=>entry.link===link);
        if(item)UiToolkitAPI.ShowGenericPopup(item.title,item.date+'\n\n'+item.description.trim(),'');
        else if(/73EF-08A3-0935-6369/i.test(link))
            UiToolkitAPI.ShowGenericPopup('#SFUI_LoginLicenseAssist_UnsupportedTitle','#SFUI_LoginLicenseAssist_UnsupportedText','');
        else if(/^https?:\/\//i.test(link))
            UiToolkitAPI.ShowGenericPopup('#SFUI_SteamConnectionErrorTitle',
                $.Localize('#SFUI_Steam_Error_LinkUnexpected')+'\n\n'+link,'');
    }
    window.SteamOverlayAPI={IsEnabled:()=>false,OpenURL:showOfflineLink,OpenExternalBrowserURL:showOfflineLink,OpenUrlInOverlayOrExternalBrowser:showOfflineLink};
    window.BlogAPI={RequestRSSFeed(){
        const feed=window.PanoramaNews;
        if(!feed?.items.length)return;
        settings.ui_news_last_read_link=feed.items[0].link;
        $.Schedule(0,()=>$.DispatchEvent('PanoramaComponent_Blog_RSSFeedReceived',feed));
    }};
    window.StoreAPI={GetBannerEntryCount:()=>0,RecordUIEvent(){}};
    window.PartyListAPI={GetCount:()=>0,IsPlayerForHireAdvertisingEnabledForGameMode:()=>false,SetLocalPlayerVanityPresence(){},GetPartyMemberSetting:()=>'',GetFriendIsTalking:()=>false};
    window.FriendsListAPI={
        GetFriendLevel:()=>0,GetFriendPrimeEligible:()=>false,GetFriendXp:()=>0,
        GetFriendName:name,GetFriendDisplayItemDefCount:()=>0,GetFriendMedalRankByType:()=>0,
        RequestFriendProfileUpdateFromScript(){},GetCount:()=>0,GetFriendRequestsCount:()=>0,GetFriendRequestsNotificationNumber:()=>0,GetFriendDisplayItemDefFeatured:()=>0};
    window.MyPersonaAPI={
        GetClientLogonFatalError:()=>'',GetTimePlayedTrackingState:()=>0,GetMyNotifications:()=>'',IsVacBanned:()=>0,
        HintLoadPipRanks(){},GetPipRankWins:()=>-1,HasPrestige:()=>false,GetCurrentLevel:()=>0,
        GetMyClanCount:()=>0,RequestAccountPrivacySettings(){},GetMyOfficialTeamName:()=>'',GetMyOfficialTournamentName:()=>'',GetMyOfficialTeamTag:()=>'',
        GetLicenseType:()=>'unsupported',GetSteamType:()=>'Steam',GetAntiAddictionTimeRemaining:()=>0,GetMyBetaEnrollmentStatus:()=>'',GetLauncherType:()=>"steam",IsInventoryValid:()=>true,GetXuid:local,GetName:()=>name(local())||state.name,IsConnectedToGC:()=>false};
    window.GameInterfaceAPI={
        GetEngineSoundSystemsRunning:()=>false,GetSettingString:key=>settings[key]||'',GetSettingStringDefault:key=>state.settingDefaults?.[key]??settings[key]??'',
        SetSettingString:(k,v)=>settings[k]=v,
        GetSettingInt:key=>Number(settings[key])||0,GetSettingFloat:key=>Number(settings[key])||0,
        ConsoleCommand(command) {
            const join=/^jointeam ([0-3]) 1$/.exec(command);
            if(command==='quit' && navigator.userActivation.isActive)send('exit','quit');
            else if(join)send('join',Number(join[1]));
            else if(command==='host_writeconfig' && ['mainmenu','pausemenu'].includes(state.page))send('save','');
            else if(state.page==='buymenu' && ['autobuy','rebuy'].includes(command))send(command,'');
            else Host.log('unsupported command',command);
        }
    };
    window.LoadoutAPI={GetItemID:item,GetDefaultItem:item,GetLoadoutSlotNames:()=>'["secondary0","rifle1"]'};
    window.InventoryAPI={
        GetUnacknowledgeItemsCount:()=>0,
        GetFlairItemId:()=>'',GetItemInventoryImage:()=>'',GetItemTeam:id=>'Team_'+team(id).toUpperCase(),IsValidItemID:id=>!!id,
        GetItemDefinitionName:id=>'weapon_'+weapon(id),
        GetWeaponTypeString:id=>['m4a1','ak47'].includes(weapon(id))?'Rifle':'Pistol',
        GetFauxItemIDFromDefAndPaintIndex:i=>item(i===42?'ct':'t','secondary0'),
        BuildItemSchemaDefJSON:id=>id?JSON.stringify({craft_class:weapon(id)==='customplayer'?'customplayer':'weapon',
            model_player:model(team(id))}):''
    };
    return {model,hasLocalMaps,scenes,resolveBackground};
})();
