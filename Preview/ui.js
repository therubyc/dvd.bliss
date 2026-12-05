const byId = id => document.getElementById(id);
const select = byId('preset');
const graph = byId('graph');
const defaults = {
    beats: 4, tempo: 124, drive: .32, texture: .14, attack: .20, release: .62,
    cutoff: 420, end: 2600, sweep: .09, filter: 0, bass: true, stabs: false, autoRead: true,
    readLevel: .33, follow: .25, fx: 1, depth: .27, sampleMode: 'off', blend: .48,
    voicings: [[0, 3, 7, 10, 14], [0, 3, 7, 9, 14], [0, 3, 7, 10, 14], [0, 3, 7, 10, 14]],
    pattern: [0, 0, 0, 1], sweeps: [.03, .03, .03, .59], slice: 0
};
let controls = structuredClone(defaults);
let editing = 3, active = -1, root = -1, node, audio, loading, tape, held = false, drag = null;
const patches = [
    {name:'Late Rack'},
    {name:'Wide Relay', pattern:[0,0,1,0], second:[0,3,19,10,14], cutoff:670,end:3500,drive:.24,attack:.35,release:.94,depth:.44,fx:0,texture:.45},
    {name:'Basement Stab', cutoff:570,end:4200,drive:.52,attack:.022,release:.10,depth:.30,filter:1,stabs:true},
    {name:'Four Lights', pattern:[0,1,2,3], voicings:[[0,3,7,10,14],[8,3,7,12,14],[3,5,7,10,14],[10,2,5,9,12]], cutoff:310,end:1900,attack:.45,release:1.15,fx:0},
    {name:'Vocal Glass', pattern:[0,0,1,0], second:[0,3,19,10,14], cutoff:420,end:2900,drive:.41,attack:.28,release:.83,depth:.50,fx:2,filter:2,texture:.38},
    {name:'Afterimage', pattern:[0,1,0,1], cutoff:300,end:2400,drive:.36,attack:.58,release:1.35,depth:.58,fx:2,filter:1,readLevel:.55,texture:.22}
];

const steps = Array.from({length: 4}, (_, i) => {
    const row = document.createElement('label');
    row.className = 'step';
    const box = document.createElement('select');
    box.setAttribute('aria-label', 'Voicing für Schritt ' + (i + 1));
    for (let j = 0; j < 4; j++) box.add(new Option('ABCD'[j], j));
    const number = document.createElement('small');
    number.textContent = i + 1;
    row.append(box, number);
    byId('steps').append(row);
    row.onpointerdown = () => { editing = i; draw(); syncRange('stepSweep'); };
    box.onchange = () => {
        editing = i;
        controls.pattern[i] = +box.value;
        push(); draw();
    };
    return {row, box};
});

const ranges = new Map();
function slider(container, id, label, min, max, step) {
    const row = document.createElement('label');
    row.className = 'field';
    const name = document.createElement('span');
    name.textContent = label;
    const value = document.createElement('output');
    const input = document.createElement('input');
    Object.assign(input,{type:'range',min,max,step});
    input.setAttribute('aria-label', label);
    input.oninput = () => {
        if (id === 'stepSweep') controls.sweeps[editing] = +input.value;
        else controls[id] = +input.value;
        syncRange(id); push();
    };
    row.append(name,value,input);
    byId(container).append(row);
    ranges.set(id,{input,value});
}
slider('toneFields','drive','DRIVE',0,1,.01);
slider('toneFields','texture','TEXTURE',0,1,.01);
slider('toneFields','attack','ATTACK',.005,1.8,.005);
slider('toneFields','release','RELEASE',.03,3,.01);
slider('toneFields','tempo','BPM',55,180,1);
slider('sweepFields','cutoff','START Hz',90,6500,5);
slider('sweepFields','end','END Hz',250,11000,5);
slider('sweepFields','sweep','SWEEP',0,1,.01);
slider('sweepFields','stepSweep','STEP SWEEP',0,1,.01);
slider('readFields','readLevel','LEVEL',0,1,.01);
slider('readFields','follow','FOLLOW',0,1,.01);
slider('fxFields','depth','DEPTH',0,1,.01);
slider('sampleFields','blend','SAMPLE MIX',0,1,.01);

function syncRange(id) {
    const {input,value} = ranges.get(id);
    const next = id === 'stepSweep' ? controls.sweeps[editing] : controls[id];
    input.value = next;
    value.value = Number.isInteger(next) ? next : next.toFixed(2);
}
const checks = ['bass','stabs','autoRead'];
const menus = ['filter','beats','fx','sampleMode'];
for (const id of checks) byId(id).onchange = e => { controls[id] = e.target.checked; push(); draw(); };
for (const id of menus) byId(id).onchange = e => { controls[id] = id === 'sampleMode' ? e.target.value : +e.target.value; push(); };
patches.forEach((p,i)=>select.add(new Option(p.name,i)));
select.onchange = () => {
    const p = structuredClone(patches[+select.value]);
    controls = {...structuredClone(defaults), beats: controls.beats, tempo: controls.tempo, slice: controls.slice, ...p};
    if (p.second) controls.voicings[1] = p.second;
    controls.sweeps = controls.pattern.map(letter => letter === 0 ? .03 : .59);
    sync(); push();
};

function sync() {
    for (const id of ranges.keys()) syncRange(id);
    for (const id of menus) byId(id).value = controls[id];
    for (const id of checks) byId(id).checked = controls[id];
    draw(); drawTape();
}
const pitch = n => ['C','C♯','D','E♭','E','F','F♯','G','A♭','A','B♭','B'][(n + 1200) % 12];
const point = (s,v,n) => [70 + s * 140 + (v - 2) * 18, n === -25 ? 224 : 195 - (n + 24) * 3.48];
function draw() {
    let image = '';
    for (let n = -24; n <= 28; n += 4) {
        const y = point(0,0,n)[1];
        image += `<path d="M2 ${y}H558" stroke="${n===0?'#466966':'#293a3d'}"/>`;
    }
    const voices = controls.pattern.map(letter => controls.voicings[letter]);
    for (let s = 0; s < 3; s++) for (let v = 0; v < 5; v++) {
        const a = voices[s][v], b = voices[s+1][v];
        if (a === -25 || b === -25 || (v===0 && !controls.bass)) continue;
        const [x,y] = point(s,v,a), [nx,ny] = point(s+1,v,b);
        image += `<path d="M${x} ${y}C${x+52} ${y} ${nx-52} ${ny} ${nx} ${ny}" fill="none" stroke="${a===b?'#507e75':'#fca77d'}" stroke-width="${a===b?1.1:1.7}"/>`;
    }
    for (let s = 0; s < 4; s++) {
        const {row,box} = steps[s];
        row.classList.toggle('editing',s===editing);
        row.classList.toggle('active',s===active && root>=0);
        box.value = controls.pattern[s];
        for (let v = 0; v < 5; v++) {
            const n = voices[s][v], [x,y] = point(s,v,n);
            const c = n===-25 || (v===0&&!controls.bass) ? '#687778' : s===active&&root>=0 ? '#dbff88' : '#9ae2d4';
            const name = n===-25 ? '×' : pitch((root < 0 ? 48 : root) + n);
            image += `<circle data-note="${s}:${v}" cx="${x}" cy="${y}" r="6" fill="#152125" stroke="${c}" stroke-width="1.7" style="cursor:ns-resize"><title>${name} (${n} st)</title></circle>`;
            if (s===editing) image += `<text x="${x}" y="${y-10}" text-anchor="middle" fill="${c}" font-size="9" pointer-events="none">${name}</text>`;
        }
    }
    graph.innerHTML = image;
}
graph.onpointerdown = e => {
    const target = e.target.closest('[data-note]');
    if (!target || e.button !== 0) return;
    const [s,v] = target.dataset.note.split(':').map(Number);
    editing = s;
    drag = {letter: controls.pattern[s], voice:v, y:e.clientY, pitch:Math.max(-24,controls.voicings[controls.pattern[s]][v])};
    graph.setPointerCapture(e.pointerId);
    draw(); syncRange('stepSweep');
};
graph.onpointermove = e => {
    if (!drag) return;
    const change = Math.round((drag.y-e.clientY)*240/graph.clientHeight/3.48);
    if (!change && controls.voicings[drag.letter][drag.voice] === -25) return;
    controls.voicings[drag.letter][drag.voice] = Math.max(-24,Math.min(28,drag.pitch+change));
    draw(); push();
};
graph.onpointerup = graph.onpointercancel = () => { drag=null; };
graph.oncontextmenu = e => {
    const target = e.target.closest('[data-note]');
    if (!target) return;
    e.preventDefault();
    const [s,v] = target.dataset.note.split(':').map(Number);
    const chord = controls.voicings[controls.pattern[s]];
    chord[v] = chord[v] === -25 ? defaults.voicings[0][v] : -25;
    draw(); push();
};

const status = text => { byId('status').textContent = text; };
function drawTrace(values) {
    byId('trace').innerHTML = values.map((value,i)=>{
        const h = Math.min(47,4+value*1550);
        return `<rect x="${22+i*45}" y="${54-h}" width="3" height="${h}" rx="1" fill="#9ae2d4"/>`;
    }).join('');
}
function drawTape() {
    const wave = byId('wave');
    if (!tape) {
        wave.innerHTML='<text x="12" y="19" fill="#a5b2ab" font-size="9">SAMPLE MEMORY</text>';
        return;
    }
    let html = `<rect x="${controls.slice*75}" width="75" height="30" fill="#47392e"/>`;
    for(let i=0;i<100;i++){
        const start=Math.floor(i*tape.left.length/100), end=Math.floor((i+1)*tape.left.length/100);
        let peak=0;
        for(let j=start;j<end;j+=Math.max(1,Math.floor((end-start)/80))) peak=Math.max(peak,Math.abs(tape.left[j]));
        const height=Math.min(14,peak*42);
        html+=`<path d="M${i*3+1.5} ${15-height}v${height*2}" stroke="${Math.floor(i/25)===controls.slice?'#ffad7b':'#9ae2d4'}"/>`;
    }
    wave.innerHTML=html;
}
function chooseSlice(value) {
    if (!tape) return;
    controls.slice = Math.max(0,Math.min(3,value));
    drawTape(); push(); status('Stab-Slice ' + (controls.slice + 1) + ' gewählt.');
}
byId('wave').onclick = e => chooseSlice(Math.floor((e.clientX-e.currentTarget.getBoundingClientRect().left)/e.currentTarget.clientWidth*4));
byId('wave').onkeydown = e => {
    if(e.key==='ArrowRight'||e.key==='ArrowLeft') {
        e.preventDefault(); chooseSlice(controls.slice + (e.key==='ArrowRight'?1:-1));
    }
};

async function activate() {
    if (!loading) loading = (async () => {
        audio = new AudioContext();
        await audio.resume();
        if (!audio.audioWorklet) throw new Error('AudioWorklet ist nicht verfügbar. Öffne die Datei in Chrome oder Edge.');
        const bytes = Uint8Array.from(atob(byId('bliss-wasm').textContent.trim()), c => c.charCodeAt(0));
        const binary = bytes.buffer;
        const worklet = byId('bliss-worklet').textContent;
        const url = 'data:text/javascript;charset=utf-8,' + encodeURIComponent(worklet);
        await audio.audioWorklet.addModule(url);
        node = new AudioWorkletNode(audio,'bliss-preview',{numberOfInputs:0,numberOfOutputs:1,outputChannelCount:[2]});
        node.onprocessorerror = () => status('Audio-Engine gestoppt. Lade die Datei erneut.');
        node.port.onmessage = ({data}) => {
            if(data.error) status(data.error);
            if(data.round) byId('round').textContent='Runde bereit';
            if(data.step!==undefined) {
                if(active!==data.step || root!==data.root) { active=data.step;root=data.root;draw(); }
                drawTrace(data.trace);
            }
            if(data.tape) setTape(data.tape,'Runde im Sample-Speicher.');
            if(data.waiting) status('Halte einen Akkord für eine vollständige Runde.');
            if(data.captured!==undefined) status(data.captured?'Resonanzen gespeichert. Follow bewegt sie mit.':'Halte einen Akkord, während du Read drückst.');
        };
        node.connect(audio.destination);
        node.port.postMessage({binary}, [binary]);
        push();
    })().catch(error => {
        loading = null;
        node = null;
        status(error.message);
        throw error;
    });
    await loading;
    if(audio.state==='suspended') await audio.resume();
}
function push() { if(node) node.port.postMessage({controls}); }
function setTape(value,text) {
    tape=value; byId('save').disabled=false;
    if(controls.sampleMode==='off') controls.sampleMode='layer';
    byId('sampleMode').value=controls.sampleMode; push(); drawTape(); status(text);
}
async function note(value) {
    try { await activate(); node.port.postMessage({play:value}); } catch {}
}
byId('play').onclick = async () => {
    held=!held;
    byId('play').textContent=held?'Release C':'Play C';
    await note(held ? 48 : -1);
};
byId('read').onclick=async()=>{try{await activate();node.port.postMessage({read:true});}catch{}};
byId('print').onclick=async()=>{try{await activate();node.port.postMessage({print:true,wet:byId('wet').checked});}catch{}};

let pressed = -1;
for(let n=43;n<=66;n++){
    const key=document.createElement('button');
    key.className='key'+(pitch(n).length>1?' black':'');
    key.textContent=pitch(n);
    key.setAttribute('aria-label',pitch(n)+' '+(Math.floor(n/12)-1));
    const start = () => { pressed=n; key.classList.add('on'); note(n); };
    const stop = () => {
        key.classList.remove('on');
        if(pressed===n){pressed=-1;note(held?48:-1);}
    };
    key.onpointerdown=e=>{key.setPointerCapture(e.pointerId);start();};
    key.onpointerup=key.onpointercancel=stop;
    key.onkeydown=e=>{if((e.key===' '||e.key==='Enter')&&!e.repeat){e.preventDefault();start();}};
    key.onkeyup=e=>{if(e.key===' '||e.key==='Enter'){e.preventDefault();stop();}};
    byId('keys').append(key);
}
byId('midi').onclick=async()=>{
    try {
        await activate();
        if(!navigator.requestMIDIAccess) throw new Error('Web MIDI ist in diesem Browser nicht verfügbar.');
        const midi=await navigator.requestMIDIAccess();
        const connect=()=>{
            for(const input of midi.inputs.values()) input.onmidimessage=({data})=>{
                const [statusByte,key,velocity]=data;
                if((statusByte&240)===144&&velocity){pressed=key;note(key);}
                if(((statusByte&240)===128||((statusByte&240)===144&&!velocity))&&pressed===key){pressed=-1;note(held?48:-1);}
            };
            status(midi.inputs.size?'MIDI verbunden.':'MIDI ist aktiv. Schließe einen Controller an.');
        };
        midi.onstatechange=connect;connect();
    }catch(error){status(error.message);}
};
byId('load').onclick=()=>byId('file').click();
byId('file').onchange=async e=>{
    if(!e.target.files[0])return;
    try{
        await activate();
        const clip=await audio.decodeAudioData(await e.target.files[0].arrayBuffer());
        if(clip.duration>24||clip.length<256)throw new Error('WAV-Länge muss zwischen 256 Samples und 24 Sekunden liegen.');
        const loaded={left:clip.getChannelData(0).slice(),right:clip.getChannelData(Math.min(1,clip.numberOfChannels-1)).slice(),
            root:48,rate:clip.sampleRate};
        node.port.postMessage({tape:loaded});setTape(loaded,'WAV im Sample-Speicher.');
    }catch(error){status(error.message);}
    e.target.value='';
};
byId('save').onclick=()=>{
    if(!tape)return;
    const frames=tape.left.length,val=new ArrayBuffer(44+frames*4), view=new DataView(val);
    const str=(offset,s)=>[...s].forEach((ch,i)=>view.setUint8(offset+i,ch.charCodeAt(0)));
    const u16=(offset,n)=>view.setUint16(offset,n,true);
    const u32=(offset,n)=>view.setUint32(offset,n,true);
    str(0,'RIFF');u32(4,36+frames*4);str(8,'WAVE');str(12,'fmt ');u32(16,16);u16(20,1);u16(22,2);
    u32(24,tape.rate);u32(28,tape.rate*4);u16(32,4);u16(34,16);str(36,'data');u32(40,frames*4);
    for(let i=0;i<frames;i++)for(let c=0;c<2;c++)view.setInt16(44+i*4+c*2,Math.max(-1,Math.min(1,(c?tape.right:tape.left)[i]))*32767,true);
    const link=document.createElement('a');
    link.download='dvd.bliss-print.wav';link.href=URL.createObjectURL(new Blob([val],{type:'audio/wav'}));
    link.click();setTimeout(()=>URL.revokeObjectURL(link.href),1000);
};
sync();drawTrace([0,0,0,0,0]);
