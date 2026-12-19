// The XML owns the preview and its map carousel. Render just the reticle.
// Use the weapon renderer's 480-line units for the bars and pixel gap units.
function installCrosshair(editor){
    const canvas=document.createElement('canvas');
    canvas.width=canvas.height=128;
    editor.append(canvas);
    const ctx=canvas.getContext('2d');
    const presets=[[250,50,50],[50,250,50],[250,250,50],[50,50,250],[50,250,250]];
    let spread=false;
    editor.drawCrosshair=(pending={})=>{
        const values={...Host.state.settings,...pending};
        const get=(suffix,fallback)=>Number(values['cl_crosshair'+suffix]??fallback);
        const rgb=presets[get('color',1)]||['r','g','b'].map(channel=>get('color_'+channel,0));
        const alpha=get('usealpha',1)?get('alpha',200):200;
        const border=get('_drawoutline',1)?get('_outlinethickness',1):0;
        const width=Math.max(1,Math.round(get('thickness',.5)*1080/480));
        const size=Math.round(get('size',5)*1080/480);
        const gap=get('gap',1);
        const style=get('style',2);
        // Hover illustrates expansion only. There is no active weapon in the menu.
        const distance=spread && [0,2,3,5].includes(style)?18:4;
        const limit=Math.round(get('_dynamic_splitdist',7)*1080/480);
        const split=style===2 && distance>limit;
        const inner=split?Math.round(size*(1-get('_dynamic_maxdist_splitratio',.35))):size;
        ctx.clearRect(0,0,128,128);
        function rect(x,y,w,h,opacity){
            if(w<=0 || h<=0)return;
            ctx.globalAlpha=Math.max(0,Math.min(1,alpha*opacity/255));
            if(border){
                ctx.fillStyle='black';
                ctx.fillRect(x-border,y-border,w+2*border,h+2*border);
            }
            ctx.fillStyle='rgb('+rgb.join(',')+')';
            ctx.fillRect(x,y,w,h);
        }
        const center=64-Math.floor(width/2);
        function bars(offset,length,opacity){
            const start=Math.round(offset+gap);
            rect(center-start-length,center,length,width,opacity);
            rect(center+width+start,center,length,width,opacity);
            rect(center,center-start-length,width,length,opacity);
            rect(center,center+width+start,width,length,opacity);
        }
        if(split)bars(distance+inner,size-inner,get('_dynamic_splitalpha_outermod',.5));
        bars(split?limit:distance,inner,split?get('_dynamic_splitalpha_innermod',1):1);
        if(get('dot',0))rect(center,center,width,width,1);
        ctx.globalAlpha=1;
    };
    editor.onmouseenter=()=>{spread=true;editor.drawCrosshair();};
    editor.onmouseleave=()=>{spread=false;editor.drawCrosshair();};
    editor.drawCrosshair();
}
