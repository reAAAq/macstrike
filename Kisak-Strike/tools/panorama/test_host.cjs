// Exercise the locally generated Panorama host without writing player settings.
'use strict';
const assert=require('node:assert/strict');
const path=require('node:path');
const {pathToFileURL}=require('node:url');
const {chromium}=require('playwright-core');

async function exercise(browser,site,width,language,aspect) {
    const page=await browser.newPage({viewport:{width,height:720}});
    page.setDefaultTimeout(5000);
    const errors=[];
    page.on('pageerror',e=>errors.push(e.message));
    page.on('console',m=>{if(m.text().startsWith('ERROR '))errors.push(m.text());});
    await page.route(/^https?:/,route=>route.abort());
    await page.addInitScript(()=>{
        window.messages=[];
        window.webkit={messageHandlers:{panorama:{postMessage(m){
            if(m.type!=='log')messages.push(m);
        }}}};
    });
    async function open(state){
        const url=pathToFileURL(path.join(site,'index.html'));
        url.hash=encodeURIComponent(JSON.stringify({language,...state}));
        await page.goto(url.href);
        await page.waitForFunction(()=>messages.some(m=>m.type==='ready'));
        assert(await page.evaluate(a=>document.body.classList.contains('AspectRatio'+a),aspect));
    }
    const click=id=>page.locator('#'+id).click();
    const key=name=>page.keyboard.press(name);
    const messages=type=>page.evaluate(t=>window.messages.filter(m=>m.type===t),type);
    await open({page:'mainmenu',showLegacyNotice:true,
        display:{width:1280,height:800,DisplayModeEnum:2,ColorMode:0,samples:4,FilteringMode:8,VSync:0,CSMQualityLevel:2,ModelTextureDetail:1,EffectDetail:3},
        settings:{cl_radar_square_with_scoreboard:'1',cl_crosshairstyle:'4',cl_crosshaircolor:'1',cl_crosshaircolor_g:'250',
            cl_crosshair_dynamic_maxdist_splitratio:'0.35',snd_menumusic_volume:'1',option_duck_method:'0',m_pitch:'0.022',voice_enable:'1',joy_inverty:'0',hud_scaling:'0.85',volume:'0.7',cl_hud_color:'2',
            cl_crosshair_drawoutline:'1',cl_crosshair_outlinethickness:'1'},
        settingDefaults:{cl_crosshairstyle:'2',cl_crosshaircolor:'1',cl_crosshaircolor_g:'250',
            cl_crosshair_dynamic_maxdist_splitratio:'0.35',snd_menumusic_volume:'1',hud_scaling:'0.8',volume:'0.3',cl_hud_color:'4',
            cl_crosshair_drawoutline:'0',cl_crosshair_outlinethickness:'2'}});
    const dialog=page.locator('#PopupManager #TitleLabel');
    await dialog.waitFor();
    assert(await page.locator('#MainMenuContainerPanel').evaluate(p=>p.inert));
    await key('Enter');
    await dialog.waitFor({state:'detached'});
    await click('ClickableLinkButton');
    await dialog.waitFor();
    await key('Escape');
    for(const id of ['JsPlayerCardAvatar','MainMenuNavBarInventory','MainMenuNavBarStats',
                      'VanityPanelGoToCharacterLoadout','StorePanelLicenseBannerButton']){
        await click(id);
        await dialog.waitFor();
        await key('Escape');
        assert(!await page.locator('#MainMenuContainerPanel').evaluate(p=>p.inert));
    }
    await click('MainMenuNavBarQuit');
    await key('Enter');
    assert(await dialog.isVisible());
    assert.equal((await messages('exit')).length,0);
    await click('Button1');
    await click('MainMenuNavBarSettings');
    await page.waitForSelector('#GameSettings.Active');
    const scale=page.locator('input[aria-label="hud_scaling"]');
    const revision=Number((await messages('refresh')).at(-1).value);
    await page.evaluate(r=>Controls.readSettings({...Host.state,
        settings:{...Host.state.settings,hud_scaling:'0.82',cl_hud_color:'5'}},r),revision);
    assert.equal(await scale.inputValue(),'0.82');
    assert.equal(await page.locator('select[aria-label="cl_hud_color"]').inputValue(),'5');
    await scale.fill('0.7');
    await scale.press('Escape');
    assert.equal(await scale.inputValue(),'0.82');
    assert.equal((await messages('setting')).length,0);
    await scale.fill('0.78');
    await scale.press('Enter');
    assert.equal((await messages('setting')).at(-1).number,.78);
    await page.evaluate(r=>Controls.readSettings({...Host.state,
        settings:{...Host.state.settings,hud_scaling:'0.82'}},r),revision);
    assert.equal(await scale.inputValue(),'0.78');
    const style=page.locator('select[aria-label="cl_crosshairstyle"]');
    assert(!await page.locator('#XhairSplitRatio').isVisible());
    await style.selectOption('2');
    assert(await page.locator('#XhairSplitRatio').isVisible());
    const preview=page.locator('#CrosshairEditorPreview canvas');
    await preview.scrollIntoViewIfNeeded();
    const pixels=()=>preview.evaluate(el=>el.toDataURL());
    const idle=await pixels();
    await preview.hover();
    assert.notEqual(await pixels(),idle);
    await page.locator('.crosshair-editor .Right').click();
    assert.match(await page.locator('#XhairBkg').evaluate(el=>getComputedStyle(el).backgroundImage),/de_mirage/);
    const green=page.locator('input[aria-label="cl_crosshaircolor_g"]');
    await green.fill('100');
    await green.press('Enter');
    assert.equal(await page.evaluate(()=>Host.state.settings.cl_crosshaircolor),'5');
    assert.notEqual(await pixels(),idle);
    await page.locator('#GameSettings .vscroll').evaluate(p=>p.scrollTop=0);
    const reset=page.locator('.SettingsMenuTab.Active #SettingsRestoreKbMouse');
    await reset.click();
    await click('Button1');
    assert.equal(await scale.inputValue(),'0.78');
    await reset.click();
    await click('Button0');
    assert.equal(await scale.inputValue(),'0.80');
    assert.equal(await page.evaluate(()=>Host.state.settings.cl_crosshaircolor),'1');
    assert.equal(await page.locator('#XhairSplitRatio input[type=text]').inputValue(),'0.35');
    assert.equal(await page.evaluate(()=>Host.state.settings.volume),'0.7');
    assert.equal(await page.evaluate(()=>Host.state.settings.cl_hud_color),'4');
    assert(await page.locator('input[aria-label="cl_crosshair_outlinethickness"]').isDisabled());
    await click('VideoRadio');
    const backgrounds=page.locator('#MainMenuMovieSceneSelector select');
    assert.equal(await backgrounds.inputValue(),'de_dust2');
    await backgrounds.selectOption('de_nuke');
    assert.equal((await messages('background')).at(-1).value,'de_nuke');
    assert.match(await page.locator('#MainMenuMovie').evaluate(p=>p.style.backgroundImage),/de_nuke/);
    await backgrounds.selectOption('de_dust2');
    assert.equal(await page.locator('#ResolutionEnum').innerText(),'1280 × 800');
    assert.match(await page.locator('#AspectRatioEnum').innerText(),/16:10/);
    assert(await page.locator('#displaymode2').isVisible());
    assert.equal(await page.locator('#AAMode').innerText(),'4× MSAA');
    assert(await page.locator('#csmqualitylevel2').isVisible());
    assert(await page.locator('#gpumemlevel1').isVisible());
    assert(await page.locator('#cpulevel2').isVisible());
    assert(!await page.locator('#ShaderDetail').isVisible());
    assert(!await page.locator('#TextureStreaming').isVisible());
    for(const control of await page.locator('#VideoSettings p-csgosettingsenumdropdown').all())
        assert(await control.locator(':scope > p-label:visible').count()<=1);
    await click('AudioRadio');
    const music=page.locator('input[aria-label="snd_menumusic_volume"]');
    assert.equal(await music.inputValue(),'100%');
    await music.fill('87%');
    await music.press('Enter');
    assert.equal((await messages('setting')).at(-1).number,.87);
    await reset.click();
    await click('Button0');
    assert.equal(await page.evaluate(()=>Host.state.settings.volume),'0.3');
    assert.equal(await music.inputValue(),'100%');
    assert((await messages('bindings')).length>0);
    await page.evaluate(()=>Controls.updateBindings({'+forward':'w','+attack':'MOUSE1','pad:+attack':'joy1'}));
    await page.locator('select[aria-label="voice_enable"]').selectOption('0');
    assert.equal((await messages('setting')).at(-1).value,'voice_enable');
    await click('ControllerRadio');
    assert.equal(await page.locator('#CtrlrFireBinder #value').textContent(),'JOY1');
    await page.locator('select[aria-label="joy_inverty"]').selectOption('1');
    assert.equal((await messages('setting')).at(-1).number,1);
    await page.locator('#ControllerSettings select[aria-label="option_duck_method"]').selectOption('1');
    await click('KBMouseRadio');
    assert.equal(await page.locator('#KeybdMouseSettings select[aria-label="option_duck_method"]').inputValue(),'1');
    assert((await messages('save')).length>0);
    await page.locator('select[aria-label="m_pitch"]').selectOption('-0.022');
    assert.equal((await messages('setting')).at(-1).number,-.022);
    assert.equal(await page.locator('#MovFwdBinder #value').textContent(),'W');
    assert.equal(await page.locator('#MovBkBinder #value').textContent(),'—');
    assert.equal(await page.locator('#KeybdMouseSettings .BindingRow').count(),52);
    assert(!await reset.isVisible());
    await click('SearchRadio');
    const query=page.locator('#SettingsSearchTextEntry input');
    await query.fill(language==='schinese'?'雷达':'shape with scoreboard');
    assert.equal(await page.locator('#SearchResultsContainer .setting-search-result').count(),1);
    await page.waitForSelector('#SearchResultsContainer .setting-search-result');
    await query.press('Enter');
    await page.waitForFunction(()=>document.querySelector('#GameSettings.Active .vscroll')?.scrollTop>0);
    await key('Escape');
    await click('MainMenuNavBarWatch');
    await click('WatchNavBarButtonLive');
    await page.locator('#JsLive #id-list-message-container').waitFor();
    await page.locator('p-radiobutton[group="WatchNavBar"][id=""]').first().click();
    await page.locator('#JsDownloaded #id-list-message-container').waitFor();
    await click('WatchNavBarButtonEvents');
    await page.locator('#JsEvents #id-no-live-matches-notice').waitFor();
    await page.locator('#JsEvents p-button.eventsched-controls__hltv').click();
    await dialog.waitFor();
    await key('Escape');
    await click('WatchNavBarButtonTournaments');
    assert.equal(await page.locator('#other-tournaments > [id^=Tournament_]').count(),19);
    const paris=page.locator('#Tournament_21');
    assert.match(await paris.innerText(),/Vitality/);
    await paris.locator('#JsChampionsHoverTarget').hover();
    await paris.locator('#JsPlayersContainer img').first().waitFor();
    assert.equal(await paris.locator('#JsPlayersContainer img').count(),5);
    for(const event of [21,20,21]){
        await page.locator('#Tournament_'+event+' #JsTournamentContent').click();
        const sub=page.locator('#JsMainMenuSubContent_Tournament'+event);
        await sub.locator('#JsTournamentMatches').waitFor();
        assert(!(await dialog.isVisible()));
        assert((await sub.locator('#id-tournament-title').textContent()).includes(event===21?'2023':'2022'));
        await sub.locator('p-image[src$="refresh.svg"]').first().click();
        await sub.locator('p-image[src$="back.svg"]').first().click();
    }
    await key('Escape');
    await click('MainMenuNavBarPlay');
    for(const [mode,type,id,map] of [['scrimcomp2v2',0,2,'de_inferno'],
            ['competitive',0,1,'de_mirage'],['deathmatch',1,2,'de_dust2']]){
        await click(mode);
        const grid='gameModeButtonContainer_'+mode+'_listen';
        await page.waitForSelector('#'+grid+':not(.hidden)');
        assert.equal(await page.locator('.map-selection-list--inner:not(.hidden)').count(),1);
        assert(await page.locator('#skirmish').evaluate(p=>!p.enabled));
        await click(grid+'mg_'+map);
        await click('StartMatchBtn');
        const sent=(await messages('map')).at(-1);
        assert.deepEqual([sent.gameType,sent.gameMode,sent.value],[type,id,map]);
    }
    await click('casual');
    await click('gameModeButtonContainer_casual_listenmg_de_mirage');
    await click('StartMatchBtn');
    assert.equal((await messages('map')).at(-1)?.value,'de_mirage');

    await page.goto('about:blank');
    const players=Array.from({length:10},(_,i)=>({
        id:i+2,team:i%2+2,name:'Teammate '+(i+2)+'x'.repeat(48),bot:true
    }));
    await open({page:'teamselectmenu',map:'de_mirage',team:0,seconds:15,local:1,players});
    const teamButton=side=>page.locator('#BtnSelectTeam-'+side);
    for(const side of ['CT','TERRORIST']){
        const button=teamButton(side);
        const center=async p=>{const b=await p.boundingBox();return b.x+b.width/2;};
        const crest=await center(button.locator('.team-select-icon'));
        for(const selector of ['.team-select-list__title','#PlayerBotCount'])
            assert(Math.abs(await center(button.locator(selector))-crest)<1,side+' label off center');
        const box=await button.boundingBox();
        const roster=page.locator('#List-'+side+' .team-select-teammate__name');
        assert.equal(await roster.count(),5);
        const name=await roster.first().boundingBox();
        assert(side==='CT'?name.x>=box.x+box.width:name.x+name.width<=box.x,side+' name overlaps button');
    }
    assert(!await page.locator('#TeamSelectCancel').isVisible());
    await teamButton('CT').hover();
    await page.waitForSelector('.loading-screen-model--right.highlight');
    await click('BtnSelectTeam-CT');
    await key('1');
    await key('ArrowUp');
    await key('Space');
    await click('TeamSelectSpectate');
    await click('TeamSelectAuto');
    assert.deepEqual((await messages('join')).map(m=>Number(m.value)),[3,2,3,1,0]);
    await page.evaluate(()=>Controls.updateRoster({team:3,local:1,
        players:[{team:3,id:1,name:'New name',bot:false}]}));
    assert.equal(await page.locator('#List-TERRORIST .team-select-teammate').count(),0);
    assert.equal((await page.locator('#List-CT .team-select-teammate__name').innerText()).trim(),'New name');
    assert(await page.locator('#TeamSelectCancel').isVisible());
    await key('Escape');
    assert.equal((await messages('close')).at(-1).value,'teamselectmenu');

    await page.goto('about:blank');
    const item={gun:'aug',title:'AUG',price:3300,clip:30,reserve:90,cycleTime:.1,
        armorRatio:1.8,damage:28,reward:150,rewardPercent:100};
    await open({page:'buymenu',map:'de_mirage',team:3,seconds:28,cash:800,
        bindings:{bind_rebuy:'F4'},items:[[],[],[],[item],[],[]]});
    await key('4');
    const wheel=await page.locator('#TeamLogo').boundingBox();
    await page.mouse.click(wheel.x+wheel.width/2,wheel.y+wheel.height/2);
    assert(!await page.locator('#PreviewPanelContainer').isVisible());
    await key('1');
    assert.equal((await messages('buy')).length,0);
    assert.match(await page.locator('#PurchaseFailureLabel').textContent(),/2500/);
    assert.match(await page.locator('#WeaponStats').textContent(),/30\/90/);
    const stats=await page.locator('#ItemStatsDisplay').boundingBox();
    const nav=await page.locator('#BuyMenuNavBar').boundingBox();
    assert(stats.y+stats.height<nav.y && stats.x>=0 && stats.x+stats.width<=width);
    await page.evaluate(()=>Controls.update(27,3300));
    assert.equal(await page.locator('#PurchaseFailureLabel').textContent(),'');
    await key('Enter');
    assert.deepEqual((await messages('buy')).map(m=>m.value),['aug']);
    await key('F4');
    assert.equal((await messages('rebuy')).length,1);

    // Re-enter equipment before the updated inventory arrives. The vest
    // disappears, the helmet moves to key 1 and its price falls to 350.
    const vest={gun:'kevlar',title:'Vest',price:650};
    const suit={gun:'assaultsuit',title:'Vest + Helmet',price:1000};
    const kit={gun:'defuser',title:'Kit',price:400};
    const gear=(cash,items)=>page.evaluate(({cash,items})=>{
        Controls.update(25,cash,[[],[],[],[],items,[]]);
    },{cash,items});
    await gear(1000,[vest,suit,kit]);
    await key('5');
    await key('1');
    await key('5');
    await gear(350,[{...suit,price:350},kit]);
    assert.deepEqual(await page.locator('#BuyWheelContainer [id="ItemPrice"]').allTextContents(),['$350','$400']);
    await key('1');
    assert.deepEqual((await messages('buy')).map(m=>m.value),['aug','kevlar','assaultsuit']);
    await page.goto('about:blank');
    await open({page:'pausemenu',team:3,map:'de_mirage',settings:{hud_scaling:'0.85',safezonex:'1',safezoney:'1'},
        video:{mat_monitorgamma:2.2,mat_forceaniso:4,mat_antialias:0,mat_queue_mode:-1,
            cpu_level:3,gpu_level:3,gpu_mem_level:3,csm_quality_level:1,mat_picmip:0,cl_showfps:0}});
    assert(await page.locator('#MainMenuNavBarResumeGame').isVisible());
    assert(!await page.locator('#MainMenuNavBarPlay').isVisible());
    await page.evaluate(()=>Host.key('key_settings'));
    assert.equal(await page.locator('#JsSettings').count(),1);
    await click('VideoRadio');
    assert.equal(await page.locator('#brightness input').getAttribute('dir'),'rtl');
    const arrows=await page.locator('#VideoSettings .SettingsMenuDropdownContainer > p-csgosettingsenumdropdown:visible')
        .evaluateAll(rows=>rows.map(p=>p.getBoundingClientRect().right));
    assert(arrows.length>=8 && Math.max(...arrows)-Math.min(...arrows)<1);
    await click('ShowHudEdge');
    const edge=page.locator('#HudEdge');
    await page.locator('#HudEdgeX input[type=range]').fill('0.92');
    await page.locator('#HudEdgeY input[type=range]').fill('0.88');
    assert.deepEqual(await edge.evaluate(p=>[p.style.width,p.style.height]),['92%','88%']);
    const bounds=await edge.boundingBox();
    assert(Math.abs(bounds.x-width*.04)<1 && Math.abs(bounds.y-720*.06)<1);
    assert(Math.abs(bounds.width-width*.92)<1 && Math.abs(bounds.height-720*.88)<1);
    await click('HudEdgeDone');
    await click('ShowHudEdge');
    assert.deepEqual(await edge.evaluate(p=>[p.style.width,p.style.height]),['92%','88%']);
    await key('Escape');
    assert.equal(await edge.count(),0);
    const video=name=>page.locator('[data-video="'+name+'"]');
    assert.equal(await page.locator('[data-video]').count(),10);
    assert.equal(await video('cpu_level').inputValue(),'2');
    await video('cl_showfps').selectOption('1');
    assert.equal((await messages('video')).length,0);
    await click('BtnDiscardVideoSettingChanges');
    await click('Button0');
    assert.equal(await video('cl_showfps').inputValue(),'0');
    await video('mat_forceaniso').selectOption('16');
    await click('BtnApplyVideoSettings');
    const writes=await messages('video');
    assert.equal(writes.length,1);
    assert.equal(writes[0].value,'apply');
    assert.deepEqual(writes[0].values,{mat_forceaniso:16});
    await key('Escape');
    assert.equal((await messages('pause')).at(-1).value,'resume');
    await page.close();
    assert.deepEqual(errors,[]);
    console.log('PASS',aspect,language);
}

(async()=>{
    if(!process.argv[2])throw Error('Pass the local rocketui/legacy site directory');
    const browser=await chromium.launch({channel:process.env.CHROME_CHANNEL||'chrome',
        args:['--allow-file-access-from-files','--enable-unsafe-swiftshader']});
    try{
        for(const [width,language,aspect] of [[1152,'schinese','16x10'],[960,'english','4x3'],[1280,'schinese','16x9']])
            await exercise(browser,process.argv[2],width,language,aspect);
    }finally{await browser.close();}
})().catch(error=>{console.error(error);process.exitCode=1;});
