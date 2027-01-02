const root=self.registration.scope;
const prefix="picorecorder:"+root+":";
const version=prefix+"1.15.5-bressan";
const assets=[
  "app.webmanifest",
  "bressan-a440.json",
  "ble-offline.js",
  "configurator.js",
  "fingering-charts/Picocorder_V8_fingering.svg",
  "fingering-charts/Teensycorder_Original_fingering.svg",
  "fingering-charts/Teensycorder_optional_bell_fingering.svg",
  "fingering-charts/Teensycorder_single_fingering.svg",
  "i18n.js",
  "index.html",
  "live-audio.js",
  "local.js",
  "loop-engine.js",
  "mobile.js",
  "offline.js",
  "preview-samples.json",
  "recorder-192.png",
  "recorder-512.png",
  "styles.css",
  "traverso-1740.json"
];
self.addEventListener("install",event=>event.waitUntil(caches.open(version).then(cache=>
  cache.addAll(assets.map(file=>new Request(new URL(file,root),{cache:"reload"}))))));
self.addEventListener("activate",event=>event.waitUntil((async()=>{
  for(const key of await caches.keys())if(key.startsWith(prefix)&&key!==version)await caches.delete(key);
  await self.clients.claim();
})()));
self.addEventListener("fetch",event=>{
  const url=new URL(event.request.url);
  if(event.request.method!=="GET" || !url.href.startsWith(root))return;
  url.search="";url.hash="";
  const file=url.href.slice(root.length)||"index.html";
  if(!assets.includes(file))return;
  event.respondWith(caches.open(version).then(async cache=>
    await cache.match(new URL(file,root).href)||fetch(event.request)));
});
