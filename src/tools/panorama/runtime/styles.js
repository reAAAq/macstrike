// Translate Panorama properties, preserving selector specificity and include order.
const Styles = (() => {
    const definitions = new Map();
    const loaded = new Set();
    const axes = {middle:'center',center:'center',left:'start',right:'end',top:'start',bottom:'end'};
    const flow = {right:'row',left:'row-reverse',down:'column',up:'column-reverse'};
    function image(src) {
        const key = (src||'').replace(/^file:\/\/\{images\}\//,'').toLowerCase();
        return PanoramaAssets.images[key] || '';
    }
    function gradient(v) {
        v=v.replace(/(to|from|color-stop)\s+\(/g,'$1(');
        const stops = [...v.matchAll(/(to|from|color-stop)\(\s*(?:(\d*\.?\d+)\s*,\s*)?((?:rgba?\([^)]*\)|[^()])+?)\s*\)/gi)];
        if (stops.length < 2) return 'transparent';
        const points = [...v.matchAll(/(-?[\d.]+)%\s+(-?[\d.]+)%/g)];
        const colors=(offset=0,span=100)=>stops.map(([,type,t,c])=>{
            const position=offset+span*(t!=null?Number(t):type==='from'?0:1);
            return c+' '+position+'%';
        }).join(',');
        if (v.includes('radial')) {
            const extent=points[2]?.[0]||'';
            return 'radial-gradient(ellipse '+extent+' at '+(points[0]?.[0]||'center')+','+colors()+')';
        }
        if(points.length<2)return 'linear-gradient('+colors()+')';
        const [a,b]=points;
        const dx=b[1]-a[1],dy=b[2]-a[2];
        const angle=Math.atan2(dx,-dy)*180/Math.PI;
        // A short gradient can describe just the underline of an active tab.
        // Project the explicit start and end onto the CSS gradient line.
        const span=Math.abs(dx)+Math.abs(dy);
        const project=point=>50+((point[1]-50)*dx+(point[2]-50)*dy)/(span||1);
        return 'linear-gradient('+angle+'deg,'+colors(project(a),project(b)-project(a))+')';
    }
    function resolve(v) {
        for(let pass=0;pass<5;++pass) {
            const next = v.replace(/(?<![\w.-])[a-z_][\w-]*/gi,k=>definitions.get(k) || k);
            if(next===v)break;
            v=next;
        }
        return v.replace(/url\(\s*['"]?(file:\/\/\{images\}\/[^'")]+)['"]?\s*\)/g,
                         (_,s)=>image(s)?'url("'+image(s)+'")':'none');
    }
    function rule(k,value) {
        let v=resolve(value.trim()).replace(/(fill-parent-flow|height-percentage|width-percentage)\s+\(/,'$1(');
        const vs=v.toLowerCase(), parts=v.split(/\s+/);
        if(v.startsWith('gradient(')) {
            // Panorama also uses gradients for glyphs. Painting them on the
            // label's box obscures its text, especially on the play button.
            if(k==='color'){
                const paint=gradient(v);
                return 'background-image:'+paint+';-webkit-background-clip:text;background-clip:text;color:transparent';
            }
            if(k==='background-color'||k==='background-image')return 'background-image:'+gradient(v);
        }
        if(v==='100%' && (k==='width'||k==='height'))return k+':100%;--fit-'+k+':1';
        if(v==='fit-children')v='max-content';
        if(v.startsWith('fill-parent-flow('))return k+':100%;flex-basis:0px;flex-grow:'+(parseFloat(v.slice(17))||1);
        if(v.startsWith('height-percentage(')||v.startsWith('width-percentage(')) {
            const ratio=parseFloat(v.split('(')[1])/100;
            return k+':auto;aspect-ratio:'+(k==='width'?ratio:1/ratio);
        }
        switch(k) {
        case 'horizontal-align': return 'justify-self:'+axes[vs]+';--across:'+axes[vs];
        case 'vertical-align': return 'align-self:'+axes[vs]+';--down:'+axes[vs];
        case 'flow-children':
            if(vs.endsWith('-wrap'))return rule(k,vs.slice(0,-5))+';flex-wrap:wrap;align-content:flex-start';
            return flow[vs]?'display:flex;flex-direction:'+flow[vs]+';--flow:'+vs:'display:grid;--flow:none';
        case 'align':return rule('horizontal-align',parts[0])+';'+rule('vertical-align',parts[1]);
        case 'position':return '--x:'+parts[0]+';--y:'+(parts[1]||0);
        case 'brightness':return 'filter:brightness('+v+')';
        case 'blur':return 'filter:blur('+(parseFloat(v.split('(')[1])||0)+'px)';
        case 'visibility':return vs==='collapse'?'visibility:hidden;--collapsed:1':'visibility:'+vs+';--collapsed:0';
        case 'ui-scale':return 'scale:'+v;
        case 'wash-color':return '--wash:'+v;
        case 'img-shadow':return 'filter:drop-shadow('+v+')';
        case 'font-weight':if(v==='medium')return 'font-weight:500';break;
        case 'text-overflow':if(v==='shrink')return '--shrink:1';break;
        case 'white-space':if(v==='normal')return 'white-space:normal;overflow-wrap:break-word';break;
        case 'overflow':v=v.replace(/noclip/g,'visible').replace(/\b(clip|squish)\b/g,'hidden').replace(/\bscroll\b/g,'auto');break;
        case 'transition-property':v=v.replace(/\bposition\b/g,'left, top').replace(/ui-scale/g,'scale').replace(/brightness|wash-color/g,'filter');break;
        case 'transform':v=v.replace(/rotateZ?\(\s*(-?[\d.]+)(?![a-z.\d])\s*\)/g,'rotate($1deg)');break;
        }
        return k+':'+v;
    }
    function declarations(s) {
        return s.split(';').map(pair=>{
            const i=pair.indexOf(':');return i<0?'':rule(pair.slice(0,i).trim().toLowerCase(),pair.slice(i+1));
        }).filter(Boolean).join(';');
    }
    function include(file) {
        if (loaded.has(file))return;
        loaded.add(file);
        const raw=PanoramaSource[file];
        if(!raw)throw Error('Missing style '+file);
        const local=raw.replace(/@import\s+url\(\s*['"]?file:\/\/\{resources\}\/([^'")]+)['"]?\s*\)\s*;/gi,
            (_,path)=>{include(path.toLowerCase());return '';});
        const source=local.replace(/url\(\s*['"]?file:\/\/\{(?:resources)?\}\/videos\/[^)]+\)/g,'none').replace(/url\(\s*['"]?(file:\/\/\{images\}\/[^'")]+)['"]?\s*\)/g,
            (_,s)=>image(s)?'url("'+image(s)+'")':'none').replace(/\/\*[\s\S]*?\*\//g,'').replace(/@define\s+([\w-]+)\s*:\s*([^;]+);/g,
            (_,name,value)=>{definitions.set(name,value.trim());return '';});
        const style=document.createElement('style');
        style.dataset.source=file;
        style.textContent=source.replace(/([^{}]+)\{([^{}]*)\}/g,(_,selector,body)=>{
            // A trailing comma is valid in the supplied styles, but drops the
            // entire rule in CSS. Custom elements never match native :enabled.
            selector=selector.trimEnd().replace(/,+$/,'')
                .replace(/(^|[,\s>+~])([A-Z][\w-]*)/g,(_,a,tag)=>a+'p-'+tag.toLowerCase())
                .replace(/:enabled\b/g,':not([disabled])').replace(/:disabled\b/g,'[disabled]')
                .replace(/:selected\b/g,'.Selected');
            return selector+'{'+declarations(body)+'}';
        });
        document.head.append(style);
    }
    // Multiply the colour channels in place. WebKit blocks CSS masks backed by
    // file:// images, even when the resource is allowed for the image itself.
    const filters=new Map();
    function wash(color) {
        if(!color)return '';
        if(color==='black')return 'brightness(0)';
        if(filters.has(color))return filters.get(color);
        const ctx=document.createElement('canvas').getContext('2d');
        ctx.fillStyle=color;
        ctx.fillRect(0,0,1,1);
        const [r,g,b,a]=Array.from(ctx.getImageData(0,0,1,1).data,x=>x/255);
        const node=tag=>document.createElementNS('http://www.w3.org/2000/svg',tag);
        const svg=node('svg'),filter=node('filter'),matrix=node('feColorMatrix');
        svg.style.cssText='position:absolute;width:0;height:0;pointer-events:none';
        filter.id='wash'+filters.size;
        filter.setAttribute('color-interpolation-filters','sRGB');
        matrix.setAttribute('values',[r,0,0,0,0, 0,g,0,0,0, 0,0,b,0,0, 0,0,0,a,0].join(' '));
        filter.append(matrix);svg.append(filter);document.body.append(svg);
        const url='url(#'+filter.id+')';
        filters.set(color,url);
        return url;
    }
    function layout() {
        const panels=[...document.querySelectorAll('[data-panel]')];
        const computed=panels.map(p=>getComputedStyle(p));
        const colors=computed.map(c=>c.getPropertyValue('--wash').trim());
        const hidden=computed.map(c=>c.getPropertyValue('--collapsed').trim()==='1');
        const directions=computed.map(c=>c.display==='flex'?c.getPropertyValue('--flow').trim():'');
        panels.forEach((p,i)=>{
            p.toggleAttribute('data-collapsed',hidden[i]);
            if(p.img && colors[i]!==p.dataset.wash){
                p.dataset.wash=colors[i];
                p.img.style.filter=wash(colors[i]);
            }
            const direction=directions[i];
            if(direction && p.dataset.flow!==direction)p.dataset.flow=direction;
            if(!direction && p.dataset.flow)delete p.dataset.flow;
        });
    }
    return {resolve,image,include,declarations,layout};
})();
