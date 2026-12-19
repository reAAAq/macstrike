// Execute the supplied layout and its classic scripts in one context per page.
const Host = (() => {
    const state=window.NativeState || JSON.parse(decodeURIComponent(location.hash.slice(1)) || '{}');
    const events=new Map(), keys=new Map(), included=new Set(), snippets=new Map();
    const bindings={onactivate:'click',onmouseover:'mouseenter',onmouseout:'mouseleave',
        onmousedown:'mousedown',onmouseup:'mouseup',ondblclick:'dblclick',oncontextmenu:'contextmenu'};
    let root, context;
    function send(type,value,options={}) {
        window.webkit?.messageHandlers?.panorama.postMessage({...options,type,value});
        if(type!=='log')console.log(type,value);
    }
    function log(...args) {
        const s=args.join(' ');
        console.log(s);
        send('log',s);
    }
    const error=e=>log('ERROR',String(e),e?.stack||'');
    window.addEventListener('error',e=>error(e.error || e.message));
    window.addEventListener('unhandledrejection',e=>error(e.reason));
    const team=id=>String(id).startsWith('t:')?'t':'ct';
    const weapon=id=>String(id).split(':').pop();
    function inContext(panel,fn,...args) {
        const previous=context;
        context=panel;
        try {return fn(...args);}
        finally {context=previous;}
    }
    function listen(name,fn,panel) {
        if(!events.has(name))events.set(name,new Set());
        const entry={fn,panel,context};
        events.get(name).add(entry);
        return entry;
    }
    function dispatch(name,...args) {
        for(const e of [...(events.get(name)||[])]) {
            if(e.panel && e.panel!==args[0])continue;
            if(e.context?.isConnected===false)continue;
            inContext(e.context,e.fn,...(e.panel?args.slice(1):args));
        }
        if(name==='CSGOShowTeamSelectMenu' && args[0]===false)send('close',state.page);
        if(name==='Activated'){
            // The last Major is marked current in the frozen package. Start
            // on the selected Matches tab offline. Direct clicks on Pick'Em
            // still go through the layout's own license checks.
            const button=args[0];
            const matches=button?.id==='id-nav-pick-playoffs' &&
                button.parentElement.querySelector('#id-nav-matches[selected="true"]');
            (matches||button)?.click();
        }
    }
    function activate(id) {
        const p=document.getElementById(id);
        if(!p || !p.enabled)throw Error('Inactive panel '+id);
        const r=p.getBoundingClientRect();
        const target=document.elementFromPoint(r.x+r.width/2,r.y+r.height/2);
        if(!target || !p.contains(target))throw Error('Panel not reachable '+id+' at '+r.x+','+r.y);
        target.click();
    }
    function key(name) {
        if(Toolkit.key(name))return;
        if(keys.has(name))keys.get(name)();
        else Controls.key(name);
    }
    addEventListener('keydown',e=>{
        if(!e.repeat)key('key_'+({' ':'space',ArrowDown:'down',ArrowUp:'up'}[e.key]||e.key.toLowerCase()));
    });
    // Only fill gaps in the installed Chinese strings. Package translations
    // always take precedence, including on future local asset updates.
    const fallbackChinese={
        sfui_loginlicenseassist_unsupportedtitle:'CS:GO 旧版客户端',
        sfui_loginlicenseassist_unsupportedtext:'旧版客户端已停止支持。库存、装备配置和官方匹配等在线功能需要使用新版《反恐精英》。',
        sfui_mainmenu_outofdate_title_legacy:'你正在运行 CS:GO 旧版客户端',
        legacy_support_text_desc:'这是 CS:GO 的旧版本。\n\n旧版支持已于 2024 年 1 月 1 日结束。\n\n如果你启动《反恐精英 2》后进入了这个版本，你的硬件可能不兼容《反恐精英 2》。详情请参阅 Steam 客服。',
        legacy_support_text_title:'CS:GO 旧版客户端',
        link_to_steam_support:'Steam 客服'
    };
    const localize=(s,p)=>{
        if(!s)return '';
        // The tournament layout passes team tokens without a leading #.
        if(/^CSGO_TeamID_\d+$/i.test(s))s='#'+s;
        const k=s.slice(1).toLowerCase();
        const txt=s[0]==='#'?((state.language==='schinese' && (schinese[k]||fallbackChinese[k]))||english[k]||s):s;
        return txt.replace(/\{(?:\w+:)*([\w-]+)\}/g,(_,name)=>{
            for(let cur=p;cur;cur=cur.GetParent())if(cur.vars[name]!=null)return cur.vars[name];
            return state.bindings?.[name]?.toUpperCase()||'';
        });
    };
    function label(p) {
        const text=localize(p.token,p);
        p.textContent=text.replace(/<br\s*\/?>/gi,'\n').replace(/<\/?(?:font|b|i|u|span|a)\b[^>]*>/gi,'');
    }
    function variable(name,value) {
        this.vars[name]=value;
        if(this.token)label(this);
        for(const p of this.querySelectorAll('p-label'))if(p.token)label(p);
    }
    function setImage(src) {
        const url=Styles.image(src)||Styles.image(this.getAttribute('defaultsrc'));
        if(!url)return;
        if(!this.img) {
            this.img=document.createElement('img');
            this.img.draggable=false;
            this.img.onload=()=>dispatch('ImageLoaded',this);
            this.img.onerror=()=>dispatch('ImageFailedLoad',this);
            this.img.alt='';
            if(this.getAttribute('scaling')?.includes('cover'))this.img.style.objectFit='cover';
            this.append(this.img);
        }
        this.img.src=url;
    }
    function bind(name,fn) {
        if(name==='ontextentrychange' && this.id==='SettingsSearchTextEntry'){
            Controls.search(this,()=>inContext(this.scope,fn));
            return;
        }
        if(name==='onvaluechanged' && this.closest('.hud_edge')){
            const owner=this.scope;
            this.addEventListener('input',()=>inContext(owner,fn));
            return;
        }
        if(!bindings[name])return;
        this.dataset.interactive='';
        const panel=this.scope||root;
        this['on'+bindings[name]]=e=>{
            if(!this.enabled)return;
            e.stopPropagation();
            if(name==='onactivate' && this.paneltype==='RadioButton')this.checked=true;
            if(name==='onactivate' && this.paneltype==='ToggleButton')this.checked=!this.checked;
            return inContext(panel,fn);
        };
    }
    function create(type,parent,id,attrs={},scope=null) {
        const p=document.createElement('p-'+type.toLowerCase());
        p.dataset.panel=type;
        p.paneltype=type;
        // Panorama exposes position as three space-separated offsets.
        Object.defineProperty(p.style,'position',{
            get:()=>p.style.getPropertyValue('position'),
            set:value=>{
                const [x,y]=value.split(/\s+/);
                p.style.setProperty('--x',x);p.style.setProperty('--y',y||'0px');
            }
        });
        p.id=id||'';
        p.scope=scope || p;
        p.vars={};
        Object.defineProperty(p.style,'backgroundImage',{
            get:()=>p.style.getPropertyValue('background-image'),
            set:value=>p.style.setProperty('background-image', Styles.resolve(value))
        });
        const data={};
        const find=id=>id===''?null:p.querySelector('#'+CSS.escape(id));
        Object.assign(p,{
            toJSON:()=>({}), Data:()=>data, IsValid:()=>p.isConnected,
            GetParent:()=>p.parentNode?.dataset?.panel?p.parentNode:null,
            Children:()=>Array.from(p.children).filter(el=>el.dataset.panel),
            GetChildCount:()=>p.Children().length, GetChild:i=>p.Children()[i],
            FindChildTraverse:find, FindChildInLayoutFile:find,
            FindChild:id=>p.Children().find(el=>el.id===id)||null,
            FindChildrenWithClassTraverse:c=>Array.from(p.getElementsByClassName(c)),
            MoveChildBefore:(p1,p2)=>p.insertBefore(p1,p2),
            MoveChildAfter:(p1,p2)=>p.insertBefore(p1,p2?.nextSibling),
            SetReadyForDisplay:v=>p.hidden=!v,
            RemoveAndDeleteChildren:()=>p.Children().forEach(child=>child.remove()),
            DeleteAsync:delay=>setTimeout(()=>p.remove(),1000*delay),
            SetParent:el=>el.append(p),
            AddClass:c=>p.classList.add(c), RemoveClass:c=>p.classList.remove(c),
            BHasHoverStyle:()=>p.matches(':hover'), BHasClass:c=>p.classList.contains(c), ToggleClass:c=>p.classList.toggle(c),
            SetHasClass:(c,on)=>p.classList.toggle(c,!!on),
            TriggerClass(c){p.RemoveClass(c);void p.offsetHeight;p.AddClass(c);},
            SwitchClass(group,c){if(data[group])p.RemoveClass(data[group]);data[group]=c;if(c)p.AddClass(c);},
            SetFocus(){p.tabIndex=-1;(p.editor||p).focus({preventScroll:true});},
            ScrollParentToMakePanelFit(){
                // Offscreen tabs finish layout after their Active class changes.
                requestAnimationFrame(()=>{
                    const list=p.closest('.vscroll');
                    if(!list||!list.clientHeight)return;
                    const delta=p.getBoundingClientRect().top-list.getBoundingClientRect().top;
                    list.scrollTop+=delta/p.actualuiscale_y;
                });
            },
            SetSelected(v){p.checked=!!v;p.SetHasClass('Selected',v);},
            SetLocalizationString:s=>p.text=s,SetProceduralTextThatIPromiseIsLocalizedAndEscaped:s=>p.text=s,
            SetPanelEvent:bind,SetImage:setImage,SetDefaultImage(src){p.setAttribute('defaultsrc',src);p.SetImage(src);},
            SetDialogVariable:variable,SetDialogVariableInt:variable,SetDialogVariableFloat:variable,
            SetDialogVariableLocString(name,v){variable.call(p,name,localize(v,p));},
            SetAttributeString:(k,v)=>p.setAttribute(k,v),SetAttributeInt:(k,v)=>p.setAttribute(k,v),
            GetAttributeString:(k,d)=>p.getAttribute(k)??d,GetAttributeInt:(k,d)=>Number(p.getAttribute(k)??d),
            RegisterForReadyEvents(){},BReadyForDisplay:()=>p.isConnected,
            BHasLayoutSnippet:name=>snippets.has(name), BIsTransparent:()=>getComputedStyle(p).opacity==='0',
            SetActive(v){p.SetHasClass('Active',v);},
            IsSelected:()=>p.BHasClass('Selected'),
            BLoadLayoutSnippet(name) {
                const snippet=snippets.get(name);
                if(!snippet) {log('missing snippet',name);return false;}
                for(const el of snippet.children) {
                    if((el.tagName==='Panel'&&!el.attributes.length)||p.dynamic) {
                        if(el.hasAttribute('class'))p.classList.add(...el.getAttribute('class').split(/\s+/).filter(Boolean));
                        for(const child of el.children)inflate(child,p,p.scope);
                    } else inflate(el,p,p.scope);
                }
                return true;
            },
            AddBlurPanel(el){el.style.backdropFilter='blur(6px)';},
            BLoadLayout(file){load(file,p,true);return true;}
        });
        const available=attrs.group!=='gamemodes' || Game.hasLocalMaps(id);
        if(!available)p.toggleAttribute('disabled',true);
        Object.defineProperties(p,{
            checked:{get:()=>p.BHasClass('Selected'),set:value=>{
                if(value && type==='RadioButton' && p.group){
                    for(const el of p.parentElement.children)
                        if(el!==p && el.group===p.group && el.checked)el.checked=false;
                }
                p.SetHasClass('Selected',value);
            }},
            visible:{get:()=>!p.hidden && getComputedStyle(p).display!=='none',set:v=>{p.hidden=!v;}},
            enabled:{get:()=>!p.hasAttribute('disabled'),set:v=>p.toggleAttribute('disabled',!v || !available)},
            text:{get:()=>p.editor?.value??p.textContent,set:v=>{
                if(p.editor)p.editor.value=v;
                else {p.token=String(v);label(p);}
            }},
            actualuiscale_x:{get:()=>innerHeight/1080},actualuiscale_y:{get:()=>innerHeight/1080},
            actuallayoutwidth:{get:()=>p.offsetWidth},actuallayoutheight:{get:()=>p.offsetHeight}
        });
        parent.append(p);
        for(const [name,value] of Object.entries(attrs)) {
            if(name==='style')p.style.cssText=Styles.declarations(value);
            else if(name==='visible'||name==='enabled')p[name]=value!=='false'&&value!=='0';
            else if(name.startsWith('on')){
                const handler=new Function('mainmenu_watch_tournament',value);
                bind.call(p,name,()=>{
                    handler(p.scope.tournament);
                    // An installed map may be absent from the image cache.
                    if(name==='onactivate' && p.closest('.crosshair-editor')){
                        const bg=p.scope.FindChildTraverse('XhairBkg');
                        for(let i=0;i<3 && getComputedStyle(bg).backgroundImage==='none';++i)
                            handler(p.scope.tournament);
                    }
                });
            }
            else p.setAttribute(name,value);
        }
        if(type==='RadioButton' && attrs.group)p.group=attrs.group;
        if(type==='Label')p.text=attrs.text||'';
        if(type==='ProgressBar'){
            const bar=create('Panel',p,'',{class:'ProgressBarLeft'},p.scope);
            bar.style.height='100%';
            Object.defineProperty(p,'value',{set:v=>bar.style.width=(100*Math.max(0,Math.min(1,v)))+'%'});
            p.value=0;
        }
        if(type==='TextButton')create('Label',p,'',{text:attrs.text||''},p.scope);
        if(type==='DropDown'||type==='CSGOSettingsEnumDropDown'){
            p.RemoveAllOptions=p.RemoveAndDeleteChildren;
            p.AddOption=option=>option.SetParent(p);
            p.RefreshDisplay=()=>{
                const value=GameInterfaceAPI.GetSettingString(p.getAttribute('convar'));
                p.SetSelected(p.Children().find(child=>child.getAttribute('value')===value)?.id||'');
            };
            p.GetSelected=()=>p.selection||p.GetChild(0)||null;
            if(attrs.oninputsubmit)p.submit=new Function(attrs.oninputsubmit);
            p.SetSelected=id=>{
                p.selection=find(id)||p.GetChild(0);
                if(p.select&&p.selection)p.select.value=p.selection.id;
                for(const child of p.Children())child.visible=child===p.selection;
            };
            p.FindDropDownMenuChild=find;
        }
        if(type==='Image') {
            for(const dim of ['width','height'])if(+attrs['texture'+dim]>0)p.style.setProperty('--texture-'+dim,attrs['texture'+dim]+'px');
            p.SetImage(attrs.src);
        }
        if(type==='ItemPreviewPanel')Preview.install(p);
        if(type==='CSGOCrosshair' && p.id==='CrosshairEditorPreview')installCrosshair(p);
        return p;
    }
    function inflate(node,parent,scope) {
        const attrs=Object.fromEntries([...node.attributes].map(a=>[a.name,a.value]));
        // Tournament tiles already have a local image. Skip their optional
        // particle layer instead of allocating a WebGL context per event.
        if(node.tagName==='ItemPreviewPanel' && attrs.id==='ParticleModel')return;
        const p=create(node.tagName,parent,attrs.id,attrs,scope);
        for(const child of node.children)inflate(child,p,p.scope);
        if(p.paneltype==='DropDown')p.SetSelected('');
        if(p.paneltype==='Frame' && p.id==='JsEvents'){
            p.BLoadLayout(attrs.src);
            // The offline coordinator never pushes a schedule. Use the
            // package's own empty message in the event list.
            $.CreatePanel('Label',p.querySelector('.eventsched-master'),'id-no-live-matches-notice',
                {text:'#eventsched_no_live_matches',class:'stratum-font horizontal-center vertical-center'});
        }
        if(p.id==='other-tournaments'){
            p.addEventListener('wheel',e=>{
                if(Math.abs(e.deltaX)>=Math.abs(e.deltaY))return;
                p.scrollLeft+=e.deltaY*(e.deltaMode===1?24:1);
                e.preventDefault();
            },{passive:false});
        }
        if(p.id==='BotDifficultyDropdown'){
            const options=p.Children();
            const select=document.createElement('select');
            select.setAttribute('aria-label',p.id);
            for(const o of options)select.add(new Option(o.text,o.id));
            select.addEventListener('change',()=>{
                p.SetSelected(select.value);
                if(p.submit)inContext(p.scope,p.submit);
            });
            p.select=select;p.append(select);
        }
        // The packaged layouts reuse this ID across tabs. Only game and
        // audio have numeric resets. Device bindings and video are read-only.
        if(p.id==='SettingsRestoreKbMouse'||p.id==='SettingsRestoreSteamInputControls'){
            p.enabled=['GameSettings','AudioSettings'].includes(p.scope.id);
            p.visible=p.enabled;
        }
        if(p.paneltype==='CSGOSettingsKeyBinder')Controls.keyBinder(p,attrs);
        if(p.paneltype==='CSGOSettingsEnumDropDown'||p.paneltype==='CSGOSettingsSlider')
            Controls.setting(p,attrs);
        return p;
    }
    const relative=file=>file.replace(/^file:\/\/\{resources\}\//,'').toLowerCase();
    function script(file) {
        // Each tournament subpage owns a separate controller, including
        // its initialized flag, active tab and refresh/back callbacks.
        if(file==='scripts/mainmenu_watch_tournament.js'){
            context.tournament=new Function(PanoramaSource[file]+'\nreturn mainmenu_watch_tournament;\n//# sourceURL='+file)();
            return;
        }
        if(included.has(file))return;
        const source=PanoramaSource[file];
        if(!source)throw Error('Missing script '+file);
        included.add(file);
        const tag=document.createElement('script');
        tag.textContent=source+'\n//# sourceURL='+file;
        document.head.append(tag);
    }
    function load(file,parent,merge=false) {
        file=relative(file);
        // This client exposes Source joystick cvars and bindings. The package
        // includes a separate controller page for builds without Steam Input.
        if(file==='layout/settings/settings_steaminput.xml')file='layout/settings/settings_controller.xml';
        const xml=new DOMParser().parseFromString(PanoramaSource[file],'application/xml');
        if(xml.querySelector('parsererror'))throw Error(file+' '+xml.querySelector('parsererror').textContent);
        if(file==='layout/settings/settings_game.xml' && state.language==='schinese'){
            // This controls the radar shape, not the table's appearance.
            xml.querySelector('[convar="cl_radar_square_with_scoreboard"]').previousElementSibling
                .setAttribute('text','打开计分板时显示方形雷达');
        }
        if(file==='layout/settings/settings_video.xml'){
            if(state.video)VideoOptions.extend(xml);
            // The package calls both the monitor/TV selector and the
            // window/fullscreen selector Display Mode in Chinese.
            if(state.language==='schinese')
                xml.querySelector('[id="ColorMode"]').previousElementSibling.setAttribute('text','显示设备');
            const edge=xml.querySelector('[onactivate*="ShowHudEdgePositions"]');
            edge.setAttribute('id','ShowHudEdge');
            if(state.settings?.safezonex==null)edge.setAttribute('enabled','false');
        }
        for(const style of xml.querySelectorAll('styles > include'))Styles.include(relative(style.getAttribute('src')));
        for(const s of xml.querySelectorAll('snippets > snippet'))snippets.set(s.getAttribute('name'),s);
        const node=xml.documentElement.lastElementChild;
        const p=merge?parent:inflate(node,parent,null);
        p.scope=p;
        if(merge){
            if(node.hasAttribute('class'))p.classList.add(...node.getAttribute('class').trim().split(/\s+/).filter(Boolean));
            for(const child of node.children)inflate(child,p,p);
        }
        if(!root)root=p;
        Controls.attach(p);
        inContext(p,()=>{
            // Shared libraries are global in the client before a layout's init IIFE runs.
            const files=[...xml.querySelectorAll('scripts > include')].map(js=>relative(js.getAttribute('src')));
            files.filter(path=>path.startsWith('scripts/common/')).forEach(script);
            files.forEach(script);
            // The popup script is shared across visits. Repeat its size
            // calculation in the new popup's scope after recreating the sliders.
            if(p.BHasClass('hud_edge'))HudEdgePositions.OnSliderValueChanged();
            if(node.hasAttribute('onload'))new Function(node.getAttribute('onload'))();
            if(p.id==='GameSettings')
                p.styleChanged=()=>inContext(p,SettingsMenuGameSettings.OnCrosshairStyleChange);
        });
        // The home view can be created before engine key bindings are loaded.
        if(p.id==='KeybdMouseSettings')send('bindings','');
        if(p.id==='JsSettings'){
            const current=p.querySelector('.SettingsMenuTab.Active');
            if(current?.id==='GameSettings')p.FindChildTraverse('GameRadio').checked=true;
        }
        log('layout',file,'scripts',included.size);
        return p;
    }
    const aspects=[[5,4],[4,3],[16,10],[16,9],[21,9]];
    function resize(){
        if(!innerHeight || !innerWidth)return;
        const ratio=innerWidth/innerHeight;
        const distance=([w,h])=>Math.abs(w/h-ratio);
        const active=aspects.reduce((a,b)=>distance(a)<distance(b)?a:b);
        for(const aspect of aspects)
            document.body.classList.toggle('AspectRatio'+aspect.join('x'),aspect===active);
        document.body.style.width=ratio*1080+'px';
        document.body.style.height='1080px';
        document.body.style.transform='scale('+innerHeight/1080+')';
        if(root)Styles.layout();
    }
    function open() {
        resize();addEventListener('resize',resize);
        // Both events target the same packaged CSGOMainMenu document.
        const layout=state.page==='pausemenu'?'mainmenu':state.page;
        const p=load('layout/'+layout+'.xml',document.body);
        context=p;
        Controls.open(p);
        let pending=false;
        new MutationObserver(()=>{
            if(!pending)requestAnimationFrame(()=>{pending=false;Styles.layout();});
            pending=true;
        }).observe(p,{childList:true,subtree:true,attributes:true,attributeFilter:['class','hidden']});
        Styles.layout();
        send('ready',state.page);
    }
    // Layout IDs can include punctuation, e.g. tournament:21.
    const $=selector=>{
        const panel=context||root;
        if(!selector.startsWith('#'))return panel.querySelector(selector);
        const id=selector.slice(1);
        return id && panel.id===id?panel:panel.FindChildTraverse(id);
    };
    window.$=Object.assign($,{
        FindChildInContext:$,GetContextPanel:()=>context||root,CreatePanel(...args){
            const panel=create(...args);
            panel.scope=context;
            panel.dynamic=true;
            return panel;
        },Localize:localize,
        DbgIsReloadingScript:()=>false, Msg:log,Warning:log,DispatchEvent:dispatch,
        RegisterForUnhandledEvent:listen,RegisterEventHandler:(n,p,fn)=>listen(n,fn,p),
        UnregisterForUnhandledEvent:(n,h)=>events.get(n)?.delete(h),
        UnregisterEventHandler:(n,p,h)=>events.get(n)?.delete(h),
        RegisterKeyBind:(p,name,fn)=>keys.set(name,fn),
        Schedule:(s,fn)=>setTimeout(inContext.bind(null,context,fn),s*1000),
        CancelScheduled:clearTimeout.bind(window),Language:()=>state.language||'english'
    });
    return {state,team,weapon,log,error,send,open,key,activate,load};
})();
