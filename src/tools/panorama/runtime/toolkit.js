// Toolkit panels are supplied in the client package. Their owner controls
// placement, lifetime and callback ordering.
const Toolkit=(()=>{
    let tooltip,popup,accept,onDismiss;
    function hideText() {
        tooltip?.remove();
        tooltip=null;
    }
    function showText(id,text) {
        hideText();
        const source=typeof id==='string'?document.getElementById(id):id;
        const layer=document.getElementById('TooltipManager');
        if(!source||!layer||popup)return;
        tooltip=Host.load('layout/tooltips/tooltip_base.xml',layer);
        const contents=tooltip.FindChildTraverse('Contents');
        Host.load('layout/tooltips/tooltip_text.xml',contents);
        tooltip.FindChildTraverse('TextLabel').text=text;
        const rect=source.getBoundingClientRect();
        const scale=innerHeight/1080;
        const x=rect.right/scale+8;
        tooltip.style.left=(x+tooltip.offsetWidth>innerWidth/scale?
            Math.max(0,rect.left/scale-tooltip.offsetWidth-8):x)+'px';
        tooltip.style.top=Math.max(0,Math.min(1080-tooltip.offsetHeight,
            (rect.top+rect.height/2)/scale-tooltip.offsetHeight/2))+'px';
    }
    function dismiss() {
        if(!popup)return false;
        const parent=popup.parentElement;
        parent.style.pointerEvents='';
        popup.remove();
        popup=null;
        accept=null;
        const menu=document.getElementById('MainMenuContainerPanel');
        if(menu)menu.inert=false;
        parent.closest('p-csgomainmenu')?.RemoveClass('PopupBackgroundBlur');
        const callback=onDismiss;
        onDismiss=null;
        callback?.();
        return true;
    }
    function openLayout(file) {
        hideText();
        dismiss();
        const layer=document.getElementById('PopupManager');
        if(!layer)return;
        const menu=document.getElementById('MainMenuContainerPanel');
        if(menu)menu.inert=true;
        layer.style.pointerEvents='auto';
        popup=Host.load(file,layer);
        return layer;
    }
    function show(title,message,style,...args) {
        const welcome=title==='#legacy_support_text_title';
        if(welcome && !Host.state.showLegacyNotice)return;
        const layer=openLayout('layout/popups/popup_generic.xml');
        if(!layer)return;
        popup.FindChildTraverse('TitleLabel').text=title;
        popup.FindChildTraverse('MessageLabel').text=message;
        const row=popup.FindChildTraverse('ButtonContainer');
        for(let i=0;i+1<args.length;i+=2) {
            const cb=args[i+1];
            const button=$.CreatePanel('TextButton',row,'Button'+(i/2),{class:'PopupButton',text:args[i]});
            button.SetPanelEvent('onactivate',()=>{
                dismiss();
                if(typeof cb==='function')cb();
            });
        }
        // Return can acknowledge a message but must never confirm quit/reset.
        if(welcome || row.GetChildCount()===1)accept=row.Children().at(-1);
        popup.RemoveClass('Hidden');
        if(args.at(-1)==='dim')layer.closest('p-csgomainmenu')?.AddClass('PopupBackgroundBlur');
    }
    window.UIPopupButtonClicked=dismiss;
    Object.assign(UiToolkitAPI,{
        ShowCustomLayoutPopup(title,file){
            if(file!=='file://{resources}/layout/popups/popup_hud_edge_positions.xml')return;
            if(!openLayout(file))return;
            popup.querySelector('.hud_edge_button_title').text='#settings_video_hud_edge_positions';
            accept=popup.querySelector('p-button');
            accept.id='HudEdgeDone';
            popup.RemoveClass('Hidden');
            onDismiss=()=>Host.send('save','');
            return popup;
        },
        ShowCustomLayoutContextMenuParametersDismissEvent(anchor,title,layout,params,done){
            // No Steam persona or actions are available for the offline
            // avatar. Release the sidebar on both click and Escape.
            show('#SFUI_SteamConnectionErrorTitle','#SFUI_Steam_Error_LinkUnexpected','','#UI_OK',null,'dim');
            onDismiss=done;
            return popup;
        },
        ShowGenericPopupThreeOptionsBgStyle:show,ShowGenericPopupTwoOptionsBgStyle:show,ShowGenericPopupOneOptionBgStyle:show,
        ShowGenericPopupYesNo:(title,body,style,yes,no)=>show(title,body,style,'#UI_Yes',yes,'#UI_No',no),
        ShowGenericPopupOneOption:show,ShowGenericPopupTwoOptions:show,CloseAllVisiblePopups:dismiss,
        ShowGenericPopup:(title,body,style)=>show(title,body,style,'#UI_OK',null,'dim'),
        ShowGenericPopupOk:(title,body,style,fn)=>show(title,body,style,'#UI_OK',fn),
        ShowTextTooltip:showText,HideTextTooltip:hideText
    });
    function key(name) {
        if(!popup)return false;
        if(name==='key_escape')dismiss();
        else if(name==='key_enter')accept?.click();
        return true;
    }
    return {dismiss,key};
})();
