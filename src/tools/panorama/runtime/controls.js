function countdown(p,seconds) {
    if(!p)return;
    p.visible=seconds>=0;
    if(seconds>=0)p.SetDialogVariable('duration',Math.floor(seconds/60)+':'+String(seconds%60).padStart(2,'0'));
}

const Controls = {
    revision:0,
    requestSettings() {
        // The home document may be created before config.cfg has run.
        Host.send('refresh',String(++this.revision));
    },
    readSettings(snapshot,revision) {
        if(revision!==this.revision)return;
        const {settings,settingDefaults,background,display,video}=snapshot;
        Object.assign(Host.state,{settings,settingDefaults,background,display,video});
        for(const [key,value] of Object.entries(settings))GameInterfaceAPI.SetSettingString(key,value);
        const scene=Game.resolveBackground(background);
        if(scene!==GameInterfaceAPI.GetSettingString('ui_mainmenu_bkgnd_movie')){
            GameInterfaceAPI.SetSettingString('ui_mainmenu_bkgnd_movie',scene);
            $.DispatchEvent('CSGOMainInitBackgroundMovie');
        }
        for(const row of document.querySelectorAll('p-csgosettingsenumdropdown,p-csgosettingsslider'))
            row.readSetting?.();
        document.getElementById('GameSettings')?.styleChanged?.();
        document.getElementById('CrosshairEditorPreview')?.drawCrosshair();
    },
    search(panel,showRecent) {
        const input=document.createElement('input');
        input.type='search';
        input.placeholder=$.Localize(panel.getAttribute('placeholder'));
        input.setAttribute('aria-label',input.placeholder);
        panel.editor=input;
        panel.append(input);
        const results=panel.scope.FindChildTraverse('SearchResultsContainer');
        // The packaged matcher discards non-ASCII words. Match literal terms
        // against localized row titles, never hidden dropdown options.
        const update=()=>{
            const query=input.value.trim().toLowerCase();
            if(!query)return showRecent();
            const terms=query.split(/\s+/);
            results.RemoveAndDeleteChildren();
            results.scrollTop=0;
            const tabs=panel.scope.GetParent().Children();
            for(const tab of tabs){
                if(tab===panel.scope)continue;
                for(const row of tab.querySelectorAll('.SettingsMenuDropdownContainer,.BindingRow,p-csgosettingsslider')){
                    if(row.closest('[hidden],[data-unavailable]'))continue;
                    const title=row.querySelector('p-label')?.text;
                    if(!title || !terms.every(term=>title.toLowerCase().includes(term)))continue;
                    const result=$.CreatePanel('Panel',results,'');
                    result.BLoadLayoutSnippet('SearchResult');
                    result.FindChild('ResultString').text=title;
                    result.SetPanelEvent('onactivate',()=>{
                        input.blur();
                        $.DispatchEvent('SettingsMenu_NavigateToSettingPanel',tab.id,row);
                    });
                }
            }
            if(!results.GetChildCount())$.CreatePanel('Label',results,'',{text:'#SFUI_LB_NoResults'});
        };
        input.addEventListener('input',event=>{if(!event.isComposing)update();});
        input.addEventListener('keydown',event=>{
            if(event.key==='Escape' && !input.value)return;
            event.stopPropagation();
            if(event.key==='Enter' && !event.isComposing)results.querySelector('.setting-search-result')?.click();
        });
    },
    updateBindings(keys) {
        Host.state.keyBindings=keys;
        for(const row of document.querySelectorAll('p-csgosettingskeybinder'))row.OnShow();
        const rows=document.querySelectorAll('#KeybdMouseSettings p-csgosettingskeybinder');
        Host.log('keyboard',Array.from(rows).filter(p=>p.FindChildTraverse('value').text!=='—').length,'of',rows.length);
    },
    keyBinder(p,attrs) {
        const action=(p.scope.id==='ControllerSettings'?'pad:':'')+attrs.bind;
        p.BLoadLayout('layout/settings/settings_keybinder.xml');
        p.FindChildTraverse('title').text=attrs.text||'';
        p.FindChildTraverse('clearkeybinding').visible=false;
        p.AddClass('CannotEdit');
        p.OnShow=()=>{
            const key=Host.state.keyBindings?.[action];
            p.FindChildTraverse('value').text=key && key!=='-'?key.toUpperCase():'—';
        };
        p.OnShow();
    },
    background(p,key) {
        // The video names in the XML refer to WebM assets. This installation
        // has local map stills, so offer only those plus the random option.
        const select=document.createElement('select');
        select.setAttribute('aria-label',key);
        p.RemoveAllOptions();
        for(const map of [...Game.scenes,'random']){
            const option=$.CreatePanel('Label',p,'ui_mainmenu_bkgnd_movie_'+map,
                {value:map,text:'#SFUI_Map_'+map});
            select.add(new Option(option.text,map));
        }
        p.append(select);
        const display=value=>{
            p.SetSelected('ui_mainmenu_bkgnd_movie_'+value);
            select.value=value;
        };
        select.onchange=()=>{
            const value=select.value;
            display(value);
            ++this.revision;
            GameInterfaceAPI.SetSettingString(key,value);
            $.DispatchEvent('CSGOMainInitBackgroundMovie');
            Host.send('background',value);
        };
        p.readSetting=()=>display(GameInterfaceAPI.GetSettingString(key));
        p.readSetting();
    },
    availability(p,available) {
        // Preserve IDs for the packaged settings scripts. Hide the whole
        // row only when the installed client has no value to show.
        const row=p.closest('.SettingsMenuDropdownContainer')||p;
        row.toggleAttribute('data-unavailable',!available);
    },
    displaySetting(p) {
        // Video controls without a convar are populated by the native client.
        // Use its render dimensions, independent of the WebKit viewport.
        const {width,height,samples,...values}=Host.state.display||{};
        const options=p.Children().filter(o=>o!==p.placeholder);
        let text, value=values[p.id];
        // The Mac renderer defaults both detail cvars to 3 (High), but
        // the two PC dropdowns stop at 2. Shader detail has a distinct 3.
        if((p.id==='ModelTextureDetail'||p.id==='EffectDetail') && value===3)value=2;
        if(p.id==='ResolutionEnum' && width && height)text=width+' × '+height;
        if(p.id==='AspectRatioEnum' && width && height){
            const ratios=[[4,3],[16,9],[16,10]];
            value=ratios.findIndex(([w,h])=>Math.abs(width/height-w/h)<.002);
            if(value<0){
                const gcd=(a,b)=>b?gcd(b,a%b):a;
                const factor=gcd(width,height);
                text=width/factor+':'+height/factor;
            }
        }
        if(p.id==='AAMode' && samples!=null)
            text=samples>1?samples+'× MSAA':$.Localize('#SFUI_Settings_Disabled');
        p.selection=options.find(o=>o.getAttribute('value')===String(value));
        for(const child of options)child.visible=child===p.selection;
        this.availability(p,!!p.selection || !!text);
        if(!p.selection){
            p.placeholder??=$.CreatePanel('Label',p,'');
            p.placeholder.text=text||'—';
            p.selection=p.placeholder;
        }
        if(p.placeholder)p.placeholder.visible=p.placeholder===p.selection;
        p.enabled=false;
        p.readSetting=()=>this.displaySetting(p);
    },
    setting(p,attrs) {
        const key=p.id==='VoiceEnable'?'voice_enable':attrs.convar;
        const value=Host.state.settings?.[key];
        // The settings script visits every row, including unsupported cvars.
        p.RestoreCVarDefault=()=>{};
        const videoKey=VideoOptions.names[p.id];
        if(videoKey && Host.state.video?.[videoKey]!=null)return VideoOptions.install(p,attrs,videoKey);
        const commit=(number,setting=key)=>{
            if(Host.state.settings?.[setting]==null || !Number.isFinite(number))return;
            ++this.revision;
            Host.state.settings[setting]=String(number);
            GameInterfaceAPI.SetSettingString(setting,String(number));
            Host.send('setting',setting,{number});
            if(setting==='cl_crosshairstyle')p.scope.styleChanged?.();
            if(setting.startsWith('cl_crosshair'))document.getElementById('CrosshairEditorPreview')?.drawCrosshair();
        };
        if(p.paneltype==='CSGOSettingsEnumDropDown'){
            if(key==='ui_mainmenu_bkgnd_movie' && Game.scenes.length)return this.background(p,key);
            if(!key)return this.displaySetting(p);
            const entries=p.Children();
            this.availability(p,value!=null && entries.length>0);
            if(!entries.length)return;
            const empty=document.createElement('span');
            empty.textContent='—';
            p.append(empty);
            const select=document.createElement('select');
            select.setAttribute('aria-label',key);
            for(const entry of entries)select.add(new Option(entry.text,entry.getAttribute('value')));
            const display=index=>{
                entries.forEach((o,i)=>o.visible=i===index);
                p.selection=entries[index];
                empty.hidden=index>=0;
                select.selectedIndex=index;
            };
            // Duck and walk appear on both the controller and keyboard tabs.
            // Mirror the selection without emitting a second native update.
            p.syncSelection=number=>display(entries.findIndex(o=>o.getAttribute('value')===number));
            select.addEventListener('change',()=>{
                for(const control of document.querySelectorAll('p-csgosettingsenumdropdown')){
                    if(control.getAttribute('convar')===key)control.syncSelection?.(select.value);
                }
                display(select.selectedIndex);
                commit(Number(select.value));
            });
            p.readSetting=()=>p.syncSelection(Host.state.settings?.[key]);
            p.readSetting();
            if(value==null){
                p.enabled=false;
                return;
            }
            p.append(select);
            p.RestoreCVarDefault=()=>{
                const reset=Host.state.settingDefaults?.[key];
                if(reset==null || !entries.some(o=>o.getAttribute('value')===reset))return;
                select.value=reset;
                select.dispatchEvent(new Event('change'));
            };
            return;
        }
        p.BLoadLayout('layout/settings/settings_slider.xml');
        const title=p.FindChildTraverse('Title'), slider=p.FindChildTraverse('Slider');
        const field=p.FindChildTraverse('Value');
        const toggle=p.FindChildTraverse('Toggle');
        toggle.visible=false;
        title.text=attrs.text||'';
        // The split ratio's actual default is 0.35. A tenths-only range
        // rounds it on load and silently changes the value on reset.
        const precision=key==='cl_crosshair_dynamic_maxdist_splitratio'?2:Number(attrs.displayprecision||0);
        const percent=attrs.percentage==='true';
        const format=v=>percent?Math.round(v*100)+'%':Number(v).toFixed(precision);
        const input=document.createElement('input');
        // The installed XML caps music at 0.6, but this audio engine
        // registers a full 0..1 range and defaults to 1.0.
        const fullMusicRange=percent && attrs.constrainrange==='true' &&
            attrs.max==='0.6' && key?.startsWith('snd_') && Number(Host.state.settingDefaults?.[key])===1;
        Object.assign(input,{type:'range',min:key==='cl_crosshair_outlinethickness'?'0.1':attrs.min,
            max:fullMusicRange?'1':attrs.max,
            step:percent?'0.01':String(Math.pow(10,-precision)),value:value??attrs.min,disabled:value==null});
        input.setAttribute('aria-label',title.text);
        slider.append(input);
        if(value==null){
            p.enabled=false;
            this.availability(p,false);
            return;
        }
        const edit=document.createElement('input');
        edit.type='text';
        edit.inputMode='decimal';
        edit.setAttribute('aria-label',key);
        field.append(edit);
        const refresh=()=>edit.value=format(input.value);
        p.readSetting=()=>{
            if(edit!==document.activeElement){
                input.value=Host.state.settings[key];
                refresh();
            }
            if(box){
                box.checked=Number(Host.state.settings[flag])!==0;
                input.disabled=edit.disabled=!box.checked;
            }
        };
        if(key==='safezonex'||key==='safezoney'){
            p.OnShow=p.readSetting;
            p.ActualValue=()=>input.valueAsNumber;
            input.setAttribute('aria-label',$.Localize('#settings_video_hud_edge_'+key.slice(-1)));
        }
        const color=/^cl_crosshaircolor_[rgb]$/.test(key);
        const apply=(reset=false)=>{
            refresh();
            commit(input.valueAsNumber);
            if(color){
                // The XML switches to custom RGB on user edits. Keep the
                // native color mode and its component values in sync.
                const mode=reset?Number(Host.state.settingDefaults?.cl_crosshaircolor):5;
                if(mode!==Number(Host.state.settings.cl_crosshaircolor))commit(mode,'cl_crosshaircolor');
            }
        };
        input.addEventListener('input',()=>{
            refresh();
            if(key.startsWith('cl_crosshair')){
                const pending={[key]:input.valueAsNumber};
                if(color)pending.cl_crosshaircolor=5;
                document.getElementById('CrosshairEditorPreview')?.drawCrosshair(pending);
            }
        });
        input.addEventListener('change',()=>apply());
        edit.addEventListener('focus',()=>edit.select());
        edit.addEventListener('keydown',event=>{
            event.stopPropagation();
            if(event.key==='Escape')refresh();
            if(event.key==='Enter'||event.key==='Escape')edit.blur();
        });
        edit.addEventListener('blur',()=>{
            const raw=edit.value.trim().replace(/[%％]$/,'');
            const n=Number(raw)/(percent?100:1);
            if(!raw||!Number.isFinite(n)||edit.value===format(input.value))return refresh();
            // The range input applies the same min, max and step to typed values.
            input.value=String(n);
            apply();
        });
        refresh();
        const flag=attrs.toggleconvar;
        let box;
        p.RestoreCVarDefault=()=>{
            const defaults=Host.state.settingDefaults;
            if(defaults?.[key]!=null){
                input.value=defaults[key];
                apply(true);
            }
            if(box && defaults?.[flag]!=null){
                box.checked=Number(defaults[flag])!==0;
                box.dispatchEvent(new Event('change'));
            }
        };
        if(flag && Host.state.settings[flag]!=null){
            box=document.createElement('input');
            box.type='checkbox';
            box.checked=Number(Host.state.settings[flag])!==0;
            box.setAttribute('aria-label',flag);
            const sync=()=>input.disabled=edit.disabled=!box.checked;
            box.addEventListener('change',()=>{sync();commit(Number(box.checked),flag);});
            slider.before(box);
            sync();
        }
    },
    progress(percent,ready){
        $('#ProgressBar').value=percent/100;
        $('#ProgressStatusText').text=ready?'#SFUI_Continue':'#SFUI_LOADING';
        this.canJoin=ready;
    },
    loading(){
        const {map,cvars={}}=Host.state;
        const type=Object.keys(GameModes.gameTypes).find(t=>GameModes.gameTypes[t].value===cvars.game_type)||'classic';
        const modes=GameModes.gameTypes[type].gameModes;
        const mode=Object.keys(modes).find(m=>modes[m].value===cvars.game_mode)||Object.keys(modes)[0];
        const info=modes[mode];
        $.DispatchEvent('QueueConnectToServer');
        $.DispatchEvent('PopulateLoadingScreen',map,'',$.Localize(info.nameID),type,mode,$.Localize(info.descID));
        $.DispatchEvent('OnMapConfigLoaded',PanoramaAssets.overviews?.[map]||{});
        $('#LoadingSecondaryProgressContainer').visible=false;
        this.progress(0,false);
        addEventListener('click',()=>this.key('key_enter'));
    },
    updateRoster({players,local,team}){
        if(Host.state.page!=='teamselectmenu')return;
        Object.assign(Host.state,{players,local,team});
        // The layout sets names and avatars only on creation. Slots can
        // change owners even when the player count stays the same.
        for(const list of document.querySelectorAll('.team-select-list__teammates'))
            list.RemoveAndDeleteChildren();
        $.DispatchEvent('PlayerTeamChanged');
        $.DispatchEvent('ServerForcingTeamJoin');
    },
    update(seconds,cash,items){
        if(Host.state.page==='buymenu'){
            countdown($('#Countdown'),seconds);
            $('#BuyMenuMoney').SetDialogVariableInt('hud-money-amount',cash);
            BuyWheel.updateCash(cash,items);
        }
        if(Host.state.page==='teamselectmenu')countdown($('#AutojoinTimer'),seconds);
    },
    attach(p) {
        if(p.paneltype==='CSGOMainMenu') {
            if(Host.state.page==='pausemenu'){
                Object.assign(p,{IsMultiplayer:()=>true,IsTraining:()=>false,IsGotvSpectating:()=>false});
                const frame=p.querySelector('p-csgobackbufferimagepanel');
                if(Host.state.frame)frame.style.setProperty('background-image','url("'+Host.state.frame+'")');
                return;
            }
            p.FindChildTraverse('MainMenuMovieParent').BLoadLayoutSnippet('MainMenuMovieSnippet');
            p.FindChildTraverse('MainMenuVanityParent').BLoadLayoutSnippet('MainMenuVanitySnippet');
            const movie=p.FindChildTraverse('MainMenuMovie');
            // When video textures are absent, use the corresponding installed
            // map still or the local default. There is no ambient audio track.
            movie.SetMovie=path=>{
                const scene=path.split('/').pop().replace(/\.webm$/,'');
                const image=key=>Styles.image('map_icons/screenshots/1080p/'+key+'.png');
                const name=scene==='random'?Game.scenes[Math.floor(Math.random()*Game.scenes.length)]:scene;
                const source=image(name)||image('de_dust2')||image('default');
                if(source)movie.style.background='center / cover url("'+source+'")';
            };
            movie.SetSound=()=>{};
            movie.Play=()=>{};
        }
        if(p.paneltype==='CSGOTeamSelectMenu')Object.assign(p,{
            GetTeamNumber:()=>Host.state.team||0,GetPlayerItemCT:()=>Game.model('ct'),
            GetPlayerItemTerrorist:()=>Game.model('t')
        });
    },
    open(p) {
        if(Host.state.page==='loadingscreen')this.loading();
        if(p.paneltype==='CSGOMainMenu') {
            VideoOptions.open();
            $('#MainMenuFullScreenBlackCoverPlaque').visible=false;
            if(Host.state.page==='pausemenu'){
                const leave=action=>{Host.send('save','');Host.send('pause',action);};
                $.RegisterForUnhandledEvent('CSGOMainMenuResumeGame',()=>leave('resume'));
                $.RegisterForUnhandledEvent('CSGOMainMenuSwitchTeams',()=>leave('teams'));
                $.RegisterForUnhandledEvent('CSGOMainMenuDisconnect',()=>UiToolkitAPI.ShowGenericPopupTwoOptionsBgStyle(
                    '#GameUI_GameMenu_Disconnect','#tooltip_navbar_exit_game','',
                    '#GameUI_Disconnect',()=>leave('disconnect'),'#UI_Return',null,'dim'));
                MainMenu.OnInitFadeUp();
                $.DispatchEvent('CSGOShowPauseMenu');
            }else $.DispatchEvent('CSGOShowMainMenu');
            this.requestSettings();
            p.FindChildTraverse('MainMenuNavBarSettings').addEventListener('click',()=>{
                this.requestSettings();
                // The layout requests keys once when built. A cached tab also
                // needs to reflect binds changed while settings were closed.
                if(document.getElementById('KeybdMouseSettings'))Host.send('bindings','');
            },{capture:true});
        }
        if(p.paneltype==='CSGOBuyMenu')BuyWheel.open();
        if(p.paneltype==='CSGOTeamSelectMenu')$.DispatchEvent('CSGOShowTeamSelectMenu',true);
        this.update(Host.state.seconds??-1,Host.state.cash||0);
    },
    key(name) {
        if(Host.state.page==='loadingscreen'){
            if(this.canJoin && (name==='key_enter'||name==='key_space'))Host.send('close','loadingscreen');
            return;
        }
        if(['mainmenu','pausemenu'].includes(Host.state.page) && name==='key_settings'){
            const settings=document.getElementById('MainMenuNavBarSettings');
            if(settings.checked)MainMenu.OnHomeButtonPressed();
            else settings.click();
            return;
        }
        if(['mainmenu','pausemenu'].includes(Host.state.page) && name==='key_escape'){
            return MainMenu.OnEscapeKeyPressed();
        }
        if(Host.state.page==='buymenu'){
            if(/^key_[1-6]$/.test(name)){
                if(!Host.state.noNumberBuy)BuyWheel.activate(Number(name.slice(-1))-1);
                return;
            }
            if(name==='key_escape'||name==='key_b')return BuyWheel.back();
            if(name==='key_up'||name==='key_down'||name==='key_enter')return BuyWheel.navigate(name);
            for(const action of ['autobuy','rebuy']){
                const key=Host.state.bindings?.['bind_'+action];
                if(key && key!=='-' && name==='key_'+key.toLowerCase())GameInterfaceAPI.ConsoleCommand(action);
            }
        }
        if(name==='key_escape')Host.send('close',Host.state.page);
    }
};
const BuyWheel = (() => {
    const categories=['Pistols','HeavyWeapons','SMGs','Rifles','Equipment','Grenades'];
    const t=Host.state.team===2?'t':'ct';
    let category=-1, cash=Host.state.cash, wedges=[], focused=-1;
    const icon=item=>'file://{images}/icons/equipment/'+item.gun+'.svg';
    function hint(item) {
        const missing=item?item.price-cash:0;
        $('#PurchaseFailureLabel').text=missing>0?$.Localize('#SFUI_BuyMenu_Cannot_Afford').replace('%s1',missing):'';
    }
    function updateCash(value,items) {
        cash=value;
        if(items){
            Host.state.items=items;
            populate(category>=0 && items[category].length ? category : -1);
            return;
        }
        if(category>=0 && focused>=0)hint(Host.state.items[category][focused]);
        for(const {button,item} of wedges){
            button.SetHasClass('buywheel-cant-afford',item.price>cash);
        }
    }
    // The artwork has a circular outer rim. Use an angular clip outside
    // that rim and leave the team insignia out of the click target.
    function sector(i,inner) {
        const point=(a,r)=>(50+r*Math.sin(a*Math.PI/3))+'% '+(50-r*Math.cos(a*Math.PI/3))+'%';
        const points=[point(i-1,60),point(i,60)];
        for(let j=0;j<=8;++j)points.push(point(i-j/8,inner));
        return 'polygon('+points.join(',')+')';
    }
    function character(gun) {
        const id=gun?t+':'+gun:LoadoutAPI.GetItemID(t,'secondary0');
        $.DispatchEvent('BuyMenu_UpdateCharacter',t==='ct'?'CT':'TERRORIST',id,0,true,true);
    }
    function details(item) {
        const panel=$('#PreviewPanelContainer');
        panel.SwitchClass('mode','preview-container--details');
        panel.SetDialogVariable('item_name',item.title);
        const gun=item.clip>0;
        $('#WeaponStats').visible=gun;
        const desc=['#buymenu_infodescription_','#csgo_item_desc_'].map(prefix=>prefix+item.gun)
            .find(token=>$.Localize(token)!==token);
        $('#ItemDesc').visible=!gun && !!desc;
        if(!gun){
            panel.SetDialogVariable('desc',desc?$.Localize(desc):'');
            return;
        }
        panel.SetDialogVariableInt('ammo_per_mag',item.clip);
        panel.SetDialogVariableInt('ammo_total',item.reserve);
        panel.SetDialogVariableInt('kill_reward',item.reward);
        panel.SetDialogVariableInt('kill_reward_pct',item.rewardPercent);
        // Use primary-fire values. Omit derived ratings that are unavailable
        // in the local weapon database instead of filling in zeros.
        const rate=item.cycleTime>0?1/item.cycleTime:0;
        for(const [id,name,value,display] of [
            ['DmgProgress','damage',item.damage,item.damage],
            ['FireRateProgress','fire_rate',rate,Number(rate.toFixed(1))],
            ['ArmorPenProgress','armor_pen',item.armorRatio*100,Math.round(item.armorRatio*50)+'%']
        ]){
            const bar=$('#'+id);
            const min=Number(bar.getAttribute('min')), max=Number(bar.getAttribute('max'));
            bar.GetParent().visible=value>0;
            if(value>0){
                panel.SetDialogVariable(name,display);
                bar.value=(value-min)/(max-min);
            }
        }
    }
    function focus(i) {
        const buttons=$('#BuyWheelContainer').GetChild(0).Children();
        if(focused>=0)buttons[focused].RemoveClass('radial-select-hover');
        focused=i;
        const panel=$('#PreviewPanelContainer');
        panel.visible=i>=0;
        const item=Host.state.items?.[category]?.[i];
        hint(item);
        if(i<0)return;
        buttons[i].AddClass('radial-select-hover');
        if(item){
            details(item);
            if(PanoramaAssets.models.tracks[t+'-buy-'+item.gun])character(item.gun);
        } else {
            panel.SwitchClass('mode','preview-container--preview');
            panel.SetDialogVariable('category',$.Localize('#BuyMenu_'+categories[i]));
            const row=$('#CategoryPreview');
            row.RemoveAndDeleteChildren();
            for(const gun of Host.state.items?.[i]||[])
                $.CreatePanel('Image',row,'',{src:icon(gun)});
        }
    }
    function navigate(key) {
        if(key==='key_enter'){
            if(focused>=0)activate(focused);
            return;
        }
        const count=category<0?6:Math.min(Host.state.items[category].length,6);
        if(!count)return;
        const next=key==='key_down'?focused+1:(focused<0?count:focused)-1;
        focus((next+count)%count);
    }
    function activate(i) {
        if(i<0 || i>=6)return;
        if(category<0){
            if(Host.state.items?.[i]?.length)populate(i);
        }
        else if(Host.state.items?.[category]?.[i]){
            const item=Host.state.items[category][i];
            if(item.price>cash)return focus(i);
            Host.send('buy',item.gun);
            populate(-1);
        }
    }
    function populate(index) {
        focused=-1;
        $('#PreviewPanelContainer').visible=false;
        hint(null);
        category=index;
        const list=Host.state.items?.[category]||[];
        const holder=$('#BuyWheelContainer');
        wedges=[];
        holder.RemoveAndDeleteChildren();
        holder.BLoadLayoutSnippet('Radial_SixSlot');
        // Source centers the square radial hit target on TeamLogo, independently
        // of the intrinsic width of whatever text or weapon icons it contains.
        holder.style.width=holder.offsetHeight+'px';
        const inner=50*$('#TeamLogo').offsetWidth/holder.offsetHeight;
        holder.GetChild(0).style.clipPath='circle(50%)';
        holder.GetChild(0).Children().forEach((w,i)=>{
            const slot=w.FindChild('Contents');
            const item=list[i];
            w.style.clipPath=sector(i,inner);
            if(index>=0 && !item){
                w.enabled=false;
                return;
            }
            slot.BLoadLayoutSnippet(index<0?'CategoryWedge':'ItemWedge');
            slot.GetChild(0).SetParent(w);
            if(index<0)w.FindChildTraverse('CategoryName').text='#BuyMenu_'+categories[i];
            else {
                wedges.push({button:w,item});
                w.FindChildTraverse('ItemName').text=item.title;
                w.FindChildTraverse('ItemPrice').text='$'+item.price;
                w.FindChildTraverse('ItemIcon').SetImage(icon(item));
            }
            w.FindChildTraverse('WedgeKeybinding').text=i+1;
            w.RemoveClass('no-hover');
            w.SetPanelEvent('onactivate',()=>activate(i));
            w.SetPanelEvent('onmouseover',()=>focus(i));
            w.SetPanelEvent('onmouseout',()=>{if(focused===i)focus(-1);});
        });
        updateCash(cash);
    }
    function open() {
        $('#TeamLogo').SetImage('file://{images}/icons/'+t+'_logo.svg');
        $('#BuyMenuMoney').BLoadLayout('layout/hud/hudmoney.xml');
        const map=Styles.image('map_icons/screenshots/1080p/'+Host.state.map+'.png');
        if(map)document.body.style.setProperty('--buy-map','url("'+map+'")');
        $('#RangeProgress').GetParent().visible=false;
        $('#AccuracyProgress').GetParent().visible=false;
        $.RegisterForUnhandledEvent('BuyMenu_Back',back);
        populate(-1);
        const wheel=$('#BuyWheelContainer');
        const logo=$('#TeamLogo');
        const body=wheel.GetParent();
        body.style.height='auto';
        body.style.alignSelf='stretch';
        const center=logo.offsetTop+logo.offsetHeight/2;
        for(const part of [body.GetChild(0),wheel]){
            part.style.top=center-part.offsetHeight/2-part.offsetTop+'px';
        }
        character();
    }
    function back() {
        if(category>=0)populate(-1);
        else Host.send('close','buymenu');
    }
    return {open,activate,back,updateCash,navigate};
})();
