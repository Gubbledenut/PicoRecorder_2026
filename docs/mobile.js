// Mobile-only library. No server paths, microphone access or uploads.
const MobileBanks=(()=>{
 const db=new Promise((ok,fail)=>{
  const r=indexedDB.open('picorecorder-configurator-banks',1);
  r.onupgradeneeded=()=>{r.result.createObjectStore('banks');r.result.createObjectStore('audio')};
  r.onsuccess=()=>ok(r.result);r.onerror=()=>fail(r.error);
 });
 async function read(store,id){
  const d=await db;
  return new Promise((ok,fail)=>{
   const s=d.transaction(store).objectStore(store),r=id===undefined?s.getAll():s.get(id);
   r.onerror=()=>fail(r.error);r.onsuccess=()=>ok(r.result)
  })
 }
 async function change(fn){
  const d=await db;
  return new Promise((ok,fail)=>{
   const t=d.transaction(['banks','audio'],'readwrite');
   t.oncomplete=()=>ok();t.onabort=()=>fail(t.error||Error('Storage unavailable'));
   try{fn(t.objectStore('banks'),t.objectStore('audio'))}catch(e){t.abort();fail(e)}
  })
 }
 const midi=s=>{
  s=String(s).trim();
  if(/^\d+$/.test(s))return Number(s);
  const m=s.match(/([A-Ga-g])([#b]?)(-?\d)(?!\d)/);
  if(!m)throw Error('Missing pitch in '+s);
  return 12*(Number(m[3])+1)+'C D EF G A B'.indexOf(m[1].toUpperCase())+({'#':1,b:-1}[m[2]]||0)
 };
 function parse(text,resolve){
  let global={},group={},path='',rows=[];
  if(/#(include|define)/.test(text))throw Error('SFZ includes and macros are unsupported.');
  for(const [,tag,body] of text.replaceAll('\\','/').replace(/\/\/[^\n]*/g,'').matchAll(/<(\w+)>([^<]*)/g)){
   const op=Object.fromEntries([...body.matchAll(/(\w+)\s*=\s*(.*?)(?=\s+\w+\s*=|$)/gs)].map(m=>[m[1],m[2].trim()]));
   if(tag==='control')path=op.default_path||'';
   else if(tag==='global'){global=op;group={}}
   else if(tag==='group')group=op;
   else if(tag==='region'){
    const a={...global,...group,...op},k=midi(a.key??a.pitch_keycenter??60);
    const row=[resolve(path+(a.sample||'')),k,midi(a.lokey??k),midi(a.hikey??k),+(a.offset??0),+(a.volume??0),+(a.ampeg_attack??.003),+(a.ampeg_release??.12),+(a.lorand??-1),+(a.hirand??1)];
    if(!row.slice(1).every(Number.isFinite)||row.slice(1,4).some(v=>v<0||v>127)||row[2]>row[3]||row[4]<0||row[5]>24||row[6]<0||row[7]<0)throw Error('Invalid SFZ mapping');
    rows.push(row)
   }
  }
  if(!rows.length)throw Error('No playable SFZ regions');
  return rows
 }
 const base=s=>s.split('/').pop(),stem=s=>base(s).replace(/\.[^.]+$/,'');
 const norm=s=>s.split('/').reduce((p,v)=>{if(v==='..')p.pop();else if(v&&v!=='.')p.push(v);return p},[]).join('/').toLowerCase();
 async function add(files){
  let entries=Array.from(files,f=>[f.webkitRelativePath||f.name,f]);
  let name=entries[0][0].split('/')[0].replace(/\.pbank$/i,'');
  if(entries.length===1 && /\.pbank$/i.test(files[0].name)){
   const f=files[0],n=new DataView(await f.slice(0,4).arrayBuffer()).getUint32(0);
   if(n>4000000||4+n>f.size)throw Error('Invalid mobile bank');
   let pos=4+n;
   entries=JSON.parse(await f.slice(4,pos).text()).map(([key,len])=>{
    if(typeof key!=='string'||!Number.isSafeInteger(len)||len<1||pos+len>f.size)throw Error('Incomplete bank');
    const part=f.slice(pos,pos+len);pos+=len;return [key,part]
   });
  }
  const sfz=entries.filter(([k])=>/\.sfz$/i.test(k));
  const sounds=entries.filter(([k])=>/\.(wav|flac|aiff?|mp3|m4a)$/i.test(k));
  if(!sounds.length)throw Error('Select audio files with the SFZ, or import a .pbank.');
  if(!files[0].webkitRelativePath&&!/\.pbank$/i.test(files[0].name)){
   name=prompt('Name this sample bank',stem((sfz[0]||sounds[0])[0]))?.trim();if(!name)return false;
  }
  const id=Date.now()+'-'+Math.random().toString(36).slice(2),bankList=[],used=new Map(),warnings=[];
  const paths=new Map(),names=new Map();
  sounds.forEach(([k,f])=>{k=norm(k);paths.set(k,f);names.set(base(k),names.has(base(k))?null:k)});
  function resolve(k){
   k=norm(k);const key=paths.has(k)?k:names.get(base(k));
   if(!key)throw Error('Missing or ambiguous file '+base(k));
   if(!used.has(key))used.set(key,id+':'+used.size);
   return used.get(key)
  }
  for(const [k,f] of sfz){
   try{
    const rows=parse(await f.text(),s=>resolve(k.slice(0,k.lastIndexOf('/')+1)+s));
    bankList.push({label:stem(k).replace('Recorder_','').replace('-440B_',' · ').replace(/ · Sus$/,' · Sustain'),rows})
   }catch(e){warnings.push(base(k)+' — '+e.message)}
  }
  if(!sfz.length){
   const groups=new Map();
   for(const [k] of sounds){
    let n;try{n=midi(stem(k))}catch{continue}
    if(n<0||n>127)continue;
    const g=k.includes('/')?k.slice(0,k.lastIndexOf('/')):name;
    if(!groups.has(g))groups.set(g,[]);
    groups.get(g).push([resolve(k),n,n,n,0,0,.003,.12,-1,1]);
   }
   for(const [label,rows] of groups)bankList.push({label,rows})
  }
  if(!bankList.length)throw Error(warnings[0]||'Use note names such as F4.wav or MIDI numbers such as 65.wav.');
  const selected=new Set(bankList.flatMap(b=>b.rows.map(r=>r[0])));
  const bytes=[];
  for(const [key,ref] of used)if(selected.has(ref))bytes.push([ref,await paths.get(key).arrayBuffer()]);
  const all=await read('banks');let label=name;
  for(let n=2;all.some(b=>b.label===label);n++)label=name+' ('+n+')';
  await change((banks,audio)=>{
   for(const [ref,data] of bytes)audio.put(data,ref);
   banks.put({id,label,banks:bankList,keys:[...selected],warnings},id)
  });
  return true
 }
 async function catalog(){
  const list=await read('banks');
  return {folders:list.map(b=>b.label),banks:list.flatMap((b,folder)=>b.banks.map(item=>({...item,folder}))),warnings:list.flatMap(b=>b.warnings).slice(0,3),list}
 }
 async function remove(item){
  if(!item||!confirm('Remove '+item.label+' from this browser? Your original files will stay in place.'))return false;
  await change((banks,audio)=>{banks.delete(item.id);item.keys.forEach(k=>audio.delete(k))});
  return true
 }
 return {catalog,add,remove,audio:id=>read('audio',id)}
})();
