// ItemPreviewPanel. Bone transforms are sampled from animset_uiplayer; each
// vertex holds up to three weights and packed bone indices as in Source VVD.
const Preview = (() => {
    const assets = PanoramaAssets.models;
    const cache = new Map();
    function register(key, data) { cache.get(key).resolve(data); }
    function load(key) {
        if (!cache.has(key)) {
            const script = document.createElement('script');
            const entry = {};
            entry.promise = new Promise((resolve, reject) => {
                entry.resolve = resolve;
                script.onerror = () => reject(Error('No model data for ' + key));
            });
            cache.set(key, entry);
            script.src = 'models/' + key + '.js';
            document.head.append(script);
        }
        return cache.get(key).promise;
    }
    const binary = s => Uint8Array.from(atob(s), c => c.charCodeAt(0));
    const vertex = '#version 300 es\n' + [
        'layout(location=0) in vec4 weights;',
        'layout(location=1) in vec3 xyz;',
        'layout(location=2) in vec3 normal;',
        'layout(location=3) in vec2 uv;',
        'uniform highp sampler2D bones;',
        'uniform vec4 camera, view;',
        'uniform float f, aspect, frame, yaw;',
        'out vec3 N; out vec2 tex;',
        'vec4 row(int b, int r) {',
        ' ivec2 p=ivec2(3*b+r,int(frame));',
        ' return mix(texelFetch(bones,p,0),texelFetch(bones,ivec2(p.x,(p.y+1)%textureSize(bones,0).y),0),fract(frame));',
        '}',
        'void main(){',
        ' vec3 p=vec3(0); N=vec3(0); tex=uv;',
        ' for(int i=0;i<3;i++){',
        '  int b=(int(weights.w)>>(8*i))&255;',
        '  mat3x4 m=mat3x4(row(b,0),row(b,1),row(b,2));',
        '  p+=(vec4(xyz,1)*m)*weights[i]; N+=(vec4(normal,0)*m)*weights[i];',
        ' }',
        ' mat2 turn=mat2(cos(yaw),sin(yaw),-sin(yaw),cos(yaw));',
        ' p.xy=turn*p.xy; N.xy=turn*N.xy; p-=camera.xyz;',
        ' vec3 forward=vec3(view.x*view.z,view.y*view.z,-view.w);',
        ' vec3 right=vec3(view.y,-view.x,0);',
        ' vec3 up=cross(right,forward); float d=dot(p,forward);',
        ' gl_Position=vec4(dot(p,right)*f,dot(p,up)*f*aspect,1.002*d-2.002,d);',
        '}'
    ].join('\n');
    const fragment = '#version 300 es\n' + [
        'precision highp float;',
        'in vec3 N; in vec2 tex; out vec4 color;',
        'uniform sampler2D albedo; uniform vec3 ambient; uniform float key;',
        'void main(){',
        ' vec3 n=normalize(N);',
        ' float sun=max(0.,dot(n,normalize(vec3(.6,-.45,.85))));',
        ' float edge=pow(max(0.,dot(n,normalize(vec3(-.5,.7,.2)))),2.);',
        ' vec3 light=ambient+vec3(1.,.95,.86)*sun*key+vec3(.48,.64,.87)*edge;',
        ' vec3 base=texture(albedo,tex).rgb;',
        ' color=vec4(base*sqrt(light)*1.26+vec3(.05,.07,.10)*edge,1);',
        '}'
    ].join('\n');

    function renderer(canvas) {
        const gl = canvas.getContext('webgl2', {alpha:true, antialias:true, preserveDrawingBuffer:true});
        if (!gl) throw Error('WebGL 2 unavailable');
        const program = gl.createProgram();
        for (const [type, source] of [[gl.VERTEX_SHADER,vertex],[gl.FRAGMENT_SHADER,fragment]]) {
            const shader = gl.createShader(type);
            gl.shaderSource(shader, source);
            gl.compileShader(shader);
            if (!gl.getShaderParameter(shader,gl.COMPILE_STATUS)) throw Error(gl.getShaderInfoLog(shader));
            gl.attachShader(program, shader);
            gl.deleteShader(shader);
        }
        gl.linkProgram(program);
        if (!gl.getProgramParameter(program,gl.LINK_STATUS)) throw Error(gl.getProgramInfoLog(program));
        gl.useProgram(program);
        gl.enable(gl.DEPTH_TEST);
        const u = Object.fromEntries(['bones','albedo','camera','view','frame','f','aspect','yaw','ambient','key']
            .map(k => [k,gl.getUniformLocation(program,k)]));
        gl.uniform1i(u.bones,0);
        gl.uniform1i(u.albedo,1);
        function buffer(target, bytes) {
            const b = gl.createBuffer();
            gl.bindBuffer(target,b);
            gl.bufferData(target,bytes,gl.STATIC_DRAW);
            return b;
        }
        function texture() {
            const t = gl.createTexture();
            gl.bindTexture(gl.TEXTURE_2D,t);
            return t;
        }
        const geometry = new Map();
        async function mesh(name) {
            const model = await load(name);
            const vertexData = buffer(gl.ARRAY_BUFFER,binary(model.vertices));
            const parts = await Promise.all(model.parts.map(async part => {
                const image = new Image();
                image.src = part.albedo;
                await image.decode();
                const material = texture();
                gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA,gl.RGBA,gl.UNSIGNED_BYTE,image);
                gl.generateMipmap(gl.TEXTURE_2D);
                const faces = binary(part.triangles);
                return {material, indices:buffer(gl.ELEMENT_ARRAY_BUFFER,faces), count:faces.length/4};
            }));
            return {vertexData,parts,numBones:model.bones};
        }
        async function scene(name) {
            const animation = await load(name);
            const actors = await Promise.all(assets.tracks[name].map(async actor => {
                if (!geometry.has(actor)) geometry.set(actor,mesh(actor));
                const body = await geometry.get(actor);
                const matrices = new Float32Array(binary(animation.frames[actor]).buffer);
                const pose = texture();
                gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MIN_FILTER,gl.NEAREST);
                gl.texParameteri(gl.TEXTURE_2D,gl.TEXTURE_MAG_FILTER,gl.NEAREST);
                gl.texImage2D(gl.TEXTURE_2D,0,gl.RGBA32F,body.numBones*3,animation.count,0,gl.RGBA,gl.FLOAT,matrices);
                return {...body,pose};
            }));
            return {actors,animation,release(){for(const actor of actors)gl.deleteTexture(actor.pose);}};
        }
        function draw(state, elapsed) {
            const {actors,animation} = state.active;
            const ratio = Math.min(devicePixelRatio,1.6);
            const w = Math.min(2560,Math.round(canvas.clientWidth*ratio));
            const h = Math.min(2048,Math.round(canvas.clientHeight*ratio));
            if (!(w && h)) return;
            if (canvas.width!==w || canvas.height!==h) {canvas.width=w;canvas.height=h;}
            gl.viewport(0,0,w,h);
            gl.clear(gl.COLOR_BUFFER_BIT|gl.DEPTH_BUFFER_BIT);
            const manifest = assets.cameras[state.manifest];
            const camera = manifest.presets[state.camera-1] || manifest.presets[0];
            const [pitch,heading] = camera.orient.map(v=>v*Math.PI/180);
            gl.uniform4f(u.camera,...camera.pos,0);
            gl.uniform4f(u.view,Math.cos(heading),Math.sin(heading),Math.cos(pitch),Math.sin(pitch));
            gl.uniform1f(u.aspect,w/h);
            gl.uniform1f(u.f,1/Math.tan((camera.fov?.[0] || manifest.fov)*Math.PI/360)/Math.max(1,w/h));
            gl.uniform1f(u.frame,(elapsed*animation.fps)%animation.count);
            gl.uniform1f(u.yaw,state.yaw*Math.PI/180);
            gl.uniform3fv(u.ambient,state.ambient || manifest.ambient);
            gl.uniform1f(u.key,state.light);
            for (const actor of actors) {
                gl.activeTexture(gl.TEXTURE0);
                gl.bindTexture(gl.TEXTURE_2D,actor.pose);
                gl.bindBuffer(gl.ARRAY_BUFFER,actor.vertexData);
                [4,3,3,2].forEach((n,i)=>{
                    gl.enableVertexAttribArray(i);
                    gl.vertexAttribPointer(i,n,gl.FLOAT,false,48,[0,16,28,40][i]);
                });
                gl.activeTexture(gl.TEXTURE1);
                for (const part of actor.parts) {
                    gl.bindTexture(gl.TEXTURE_2D,part.material);
                    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER,part.indices);
                    gl.drawElements(gl.TRIANGLES,part.count,gl.UNSIGNED_INT,0);
                }
            }
        }
        return {scene,draw};
    }
    function install(panel) {
        const canvas = document.createElement('canvas');
        canvas.style.cssText = 'width:100%;height:100%;min-width:0;min-height:0;pointer-events:none';
        panel.append(canvas);
        const state = {manifest:panel.getAttribute('manifest').toLowerCase(), modifiers:[],
            camera:1, light:1.35, yaw:0, team:'ct', gun:'', active:null};
        const output = renderer(canvas);
        let timer, started, requested;
        function animate(now) {
            if (!panel.isConnected) return;
            if(!state.paused)output.draw(state,(now-started)/1000);
            timer=requestAnimationFrame(animate);
        }
        async function play(activity) {
            const team = state.team;
            const gun = state.gun || assets.sidearms[team];
            let action = 'idle';
            if (activity?.endsWith('_CONFIRM')) action='confirm';
            else if (activity?.endsWith('_BUYMENU')) action='buy-'+gun;
            else if (['ak47','m4a1'].includes(gun)) action='rifle';
            const key = team+'-'+action;
            if (!assets.tracks[key]) {Host.log('missing pose '+key);return;}
            if (requested===key) return;
            requested=key;
            try {
                const next = await output.scene(key);
                if (!panel.isConnected || requested!==key) {next.release();return;}
                cancelAnimationFrame(timer);
                state.active?.release();
                state.active=next;
                panel.dataset.clip=next.animation.clip;
                panel.dataset.weapon=assets.tracks[key][1];
                started=performance.now();
                animate(started);
                Host.log('model '+(panel.id || panel.paneltype)+' '+key+' '+next.animation.clip);
            } catch(e) {Host.error(e);}
        }
        Object.assign(panel, {
            SetPlayerModel(model){if(model)state.team=model.includes('/tm_')?'t':'ct';},
            SetScene(manifest,model){if(assets.cameras[manifest.toLowerCase()])state.manifest=manifest.toLowerCase();this.SetPlayerModel(model);},
            SetSceneAngles(x,y){state.yaw=y;},
            SetCameraPreset(id){state.camera=id;},
            EquipPlayerWithItem(id){if(id && !String(id).includes('glove'))state.gun=Host.weapon(id);},
            SetPlayerCharacterItemID(id){if(id)state.team=Host.team(id);},
            ResetAnimation(){state.gun='';},
            ResetActivityModifiers(){state.modifiers=[];},
            ApplyActivityModifier(mod){
                state.modifiers.push(mod);
                if (mod==='ct' || mod==='terrorist' || mod==='t') state.team=mod==='ct'?'ct':'t';
            },
            PlayActivity:play,
            RestoreLightingState(){state.light=1.35;state.lights=[];},
            SetDirectionalLightModify(i){state.lamp=state.lights[i]={};},
            SetDirectionalLightColor(...rgb){state.lamp.color=rgb;},
            SetDirectionalLightDirection(...xyz){state.lamp.direction=xyz;},
            SetDirectionalLightPulseFlicker(...f){state.lamp.flicker=f;},
            Pause(b){state.paused=b;},
            SetAmbientLightColor(...rgb){state.ambient=rgb;},
            SetFlashlightAmount(v){state.light=0.75+Math.min(1.5,v);},
            SetFlashlightAngle(...angles){state.angles=angles;},
            SetFlashlightPosition(...xyz){state.lightPosition=xyz;},
            SetFlashlightColor(...rgb){state.lightColor=rgb;}
        });
        if (panel.getAttribute('mouse_rotate')==='true') {
            panel.addEventListener('pointerdown',e=>panel.setPointerCapture(e.pointerId));
            panel.addEventListener('pointermove',e=>{if(panel.hasPointerCapture(e.pointerId))state.yaw+=e.movementX*.6;});
        }
    }
    return {install,register};
})();
