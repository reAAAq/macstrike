// The engine normally fills these unbound dropdowns. Keep a draft until
// settingsmenu_shared.js emits its apply or discard event.
const VideoOptions = {
    names:{
        CSMQualityLevel:'csm_quality_level',ModelTextureDetail:'gpu_mem_level',
        EffectDetail:'cpu_level',ShaderDetail:'gpu_level',MatQueueMode:'mat_queue_mode',
        FilteringMode:'mat_forceaniso',AAMode:'mat_antialias',brightness:'mat_monitorgamma',
        SkipMipLevels:'mat_picmip',ShowFPS:'cl_showfps',PlayerContrast:'r_player_visibility_mode',
        TextureStreaming:'mat_texturestreaming',UberShader:'mat_enable_uber_shaders'
    },
    rows:new Map(),
    draft:new Map(),
    extend(xml) {
        // Preserve the two extra local controls using the packaged row layout.
        const template=xml.querySelector('[id="MatQueueMode"]').parentElement;
        for(const [id,after,en,zh] of [
            ['SkipMipLevels','ModelTextureDetail','Skip mip levels','跳过纹理层级'],
            ['ShowFPS','MatQueueMode','Show FPS','显示帧率']
        ]){
            if(Host.state.video?.[this.names[id]]==null)continue;
            const row=template.cloneNode(true);
            row.removeAttribute('tooltip');
            row.firstElementChild.setAttribute('text',Host.state.language==='schinese'?zh:en);
            row.lastElementChild.setAttribute('id',id);
            row.lastElementChild.replaceChildren();
            xml.querySelector('[id="'+after+'"]').parentElement.after(template.nextElementSibling.cloneNode(),row);
        }
    },
    install(p,attrs,key) {
        let field,display;
        if(p.id==='brightness'){
            p.BLoadLayout('layout/settings/settings_slider.xml');
            p.FindChildTraverse('Title').text=attrs.text;
            p.FindChildTraverse('Toggle').visible=false;
            field=document.createElement('input');
            Object.assign(field,{type:'range',min:attrs.min,max:attrs.max,step:'.05'});
            // Lower monitor gamma means a brighter image.
            if(attrs.invert==='true')field.dir='rtl';
            field.setAttribute('aria-label',p.FindChildTraverse('Title').text);
            p.FindChildTraverse('Slider').append(field);
            display=value=>{
                field.value=value;
                p.FindChildTraverse('Value').text=Math.round(100*Number(attrs.value100percent)/value)+'%';
            };
        }else{
            const extra={
                AAMode:[[0,'#SFUI_Settings_Disabled'],[4,'4× MSAA'],[8,'8× MSAA']],
                SkipMipLevels:[-1,0,1,2,3,4].map(v=>[v,String(v)]),
                ShowFPS:[[0,'#GameUI_No'],[1,'#GameUI_Yes']]
            }[p.id];
            if(extra){
                p.RemoveAllOptions();
                for(const [v,text] of extra)$.CreatePanel('Label',p,p.id+'_'+v,{text,value:String(v)});
            }
            field=document.createElement('select');
            const choices=new Map();
            for(const option of p.Children()){
                let value=Number(option.getAttribute('value'));
                if(value===9999999){
                    if(p.id!=='UberShader')continue;
                    value=-1; // The Metal device determines the default.
                }
                choices.set(value,option.id);
                field.add(new Option(option.text,String(value)));
            }
            p.append(field);
            display=value=>{
                // The Mac high preset uses 3 for the two three-level dropdowns.
                if(value===3 && ['ModelTextureDetail','EffectDetail'].includes(p.id))value=2;
                if(value===1 && p.id==='AAMode')value=0;
                if(p.id==='ShowFPS' && value>0)value=1;
                p.SetSelected(choices.get(value)||'');
                field.value=String(value);
                if(!choices.has(value)){
                    for(const option of p.Children())option.visible=false;
                    p.selection=null;
                }
            };
        }
        field.dataset.video=key;
        field.setAttribute('aria-label',key);
        this.rows.set(key,p);
        p.RefreshDisplay=p.readSetting=()=>display(this.draft.get(key)??Host.state.video[key]);
        p.readSetting();
        field.addEventListener(field.tagName==='SELECT'?'change':'input',()=>{
            this.draft.set(key,Number(field.value));
            p.readSetting();
            SettingsMenuShared.VideoSettingsOnUserInputSubmit();
        });
    },
    open() {
        $.RegisterForUnhandledEvent('CSGOVideoSettingsInit',()=>{
            this.draft.clear();
            this.rows.forEach(row=>row.readSetting());
        });
        $.RegisterForUnhandledEvent('CSGOVideoSettingsResetDefault',()=>{
            for(const [key,row] of this.rows){
                const value=Number(Host.state.settingDefaults?.[key]);
                if(!Number.isFinite(value))continue;
                this.draft.set(key,value);
                row.readSetting();
            }
        });
        $.RegisterForUnhandledEvent('CSGOApplyVideoSettings',()=>{
            const values=Object.fromEntries(this.draft);
            this.draft.clear();
            if(Object.keys(values).length){
                Host.send('video','apply',{values});
                Controls.requestSettings();
            }
        });
    }
};
