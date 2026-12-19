// Loaded only by test_settings.py inside an isolated copy of the game.
(()=>{
    const controls=()=>[...document.querySelectorAll(
        '.SettingsMenuTab select[aria-label],.SettingsMenuTab input[type=text][aria-label],'+
        '.SettingsMenuTab input[type=checkbox][aria-label]')].filter(el=>!el.closest('#SettingsSearchTextEntry'));
    const key=el=>el.getAttribute('aria-label');
    function value(el){
        if(el.type==='checkbox')return String(Number(el.checked));
        if(el.value.endsWith('%'))return String(Number(el.value.slice(0,-1))/100);
        return el.value;
    }
    function read(){
        const rows={};
        for(const el of controls()){
            const k=key(el);
            if(Object.hasOwn(rows,k) && rows[k]!==value(el))throw Error('Inconsistent controls for '+k);
            rows[k]=value(el);
        }
        // The custom color mode is implicit in the three RGB controls.
        rows.cl_crosshaircolor=Host.state.settings.cl_crosshaircolor;
        return rows;
    }
    $.RegisterKeyBind(null,'key_preview',()=>{
        document.getElementById('GameRadio').click();
        document.getElementById('SettingsCrosshair').ScrollParentToMakePanelFit();
    });
    $.RegisterKeyBind(null,'key_read',()=>{
        Host.log('SETTINGS',JSON.stringify({current:Host.state.settings,defaults:Host.state.settingDefaults,rows:read()}));
    });
    $.RegisterKeyBind(null,'key_edit',()=>{
        const edited={};
        const change=(el,v)=>{
            if(el.type==='checkbox')el.click();
            else if(el.tagName==='SELECT'){
                el.value=v;
                el.dispatchEvent(new Event('change',{bubbles:true}));
            }else{
                el.focus();
                el.value=v;
                el.blur();
            }
        };
        for(const tab of ['AudioRadio','ControllerRadio','KBMouseRadio','VideoRadio','GameRadio']){
            document.getElementById(tab).click();
            for(const el of controls()){
                if(!el.closest('.SettingsMenuTab.Active'))continue;
                const k=key(el);
                if(k in edited || el.type==='checkbox')continue;
                if(k==='ui_mainmenu_bkgnd_movie'){
                    edited[k]=el.value==='de_nuke'?'de_dust2':'de_nuke';
                }else if(el.tagName==='SELECT'){
                    const next=[...el.options].find(o=>o.value!==el.value && !o.disabled);
                    edited[k]=k==='cl_crosshairstyle'?'2':next.value;
                }else {
                    const range=el.closest('p-csgosettingsslider').querySelector('input[type=range]');
                    const box=el.closest('p-csgosettingsslider').querySelector('input[type=checkbox]');
                    if(box && !box.checked)box.click();
                    if(el.disabled)throw Error('Disabled editor '+k);
                    const low=Number(range.min), high=Number(range.max), step=Number(range.step);
                    const mid=low+step*Math.floor((high-low)/step*.63);
                    const n=Math.abs(mid-Number(value(el)))<1e-5?mid-step:mid;
                    edited[k]=String(+n.toFixed(4));
                }
                const input=el.value.endsWith('%')?String(Math.round(Number(edited[k])*100))+'%':edited[k];
                change(el,input);
            }
        }
        for(const el of controls().filter(el=>el.type==='checkbox')){
            const k=key(el);
            const target=Number(Host.state.settingDefaults[k])===1?'0':'1';
            if(value(el)!==target)el.click();
            else {el.click();el.click();}
            edited[k]=target;
        }
        edited.cl_crosshaircolor='5';
        document.getElementById('AudioRadio').click();
        Host.log('EDITED',JSON.stringify({edited,rows:read()}));
    });
    $.RegisterKeyBind(null,'key_reset',()=>{
        const restored={};
        for(const tab of ['AudioRadio','GameRadio']){
            document.getElementById(tab).click();
            for(const el of controls()){
                if(el.closest('.SettingsMenuTab.Active'))restored[key(el)]=Host.state.settingDefaults[key(el)];
            }
            document.querySelector('.SettingsMenuTab.Active #SettingsRestoreKbMouse').click();
            document.querySelector('#PopupManager #Button0').click();
        }
        restored.cl_crosshaircolor=Host.state.settingDefaults.cl_crosshaircolor;
        document.getElementById('KBMouseRadio').click();
        Host.log('RESTORED',JSON.stringify({restored,rows:read()}));
    });
})();
