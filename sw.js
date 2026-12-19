// Network-first for HTML (so Home Screen PWAs pull updates automatically when online),
// cache-first for music/fonts/icons so Stardrift works offline once installed.
// GitHub Pages shares one origin across a user's sites, so only Stardrift's own caches are ever deleted.
const CACHE = 'stardrift-v43';
const FILES = ['./', './index.html', './manifest.webmanifest', './icon-192.png', './icon-512.png', './apple-touch-icon.png', './fonts/silkscreen-latin.woff2',
  './music/flight-deck-protocol.mp3', './music/sector-seven-breach.mp3', './music/hyper-drive-engagement.mp3',
  './music/vector-escape.mp3', './music/iron-orbit-clash.mp3'];
self.addEventListener('install', e => { e.waitUntil(caches.open(CACHE).then(c => c.addAll(FILES))); self.skipWaiting(); });
self.addEventListener('activate', e => {
  e.waitUntil(caches.keys().then(ks => Promise.all(ks.filter(k => k.startsWith('stardrift-') && k !== CACHE).map(k => caches.delete(k)))));
  self.clients.claim();
});
const sameOrigin = url => new URL(url).origin === location.origin;
// Safari asks for audio in byte ranges; answer those from the cached copy so music also plays offline.
async function rangeResponse(req, range) {
  let res = await caches.match(req.url);
  if (!res) {
    res = await fetch(req.url);
    if (!res.ok) return res;
    if (res.ok && sameOrigin(req.url)) (await caches.open(CACHE)).put(req.url, res.clone());
  }
  const buf = await res.arrayBuffer(), len = buf.byteLength, m = /bytes=(\d*)-(\d*)/.exec(range) || [];
  let start = m[1] ? +m[1] : (m[2] ? Math.max(0, len - +m[2]) : 0);
  let end = m[1] && m[2] ? Math.min(+m[2], len - 1) : len - 1;
  if (!len || start >= len || start > end) {
    return new Response(null, { status: 416, headers: { 'Content-Range': `bytes */${len}` } });
  }
  return new Response(buf.slice(start, end + 1), { status: 206, headers: {
    'Content-Type': res.headers.get('Content-Type') || 'audio/mpeg', 'Accept-Ranges': 'bytes',
    'Content-Range': `bytes ${start}-${end}/${len}`, 'Content-Length': String(end - start + 1) } });
}
self.addEventListener('fetch', e => {
  if (e.request.method !== 'GET') return;
  const range = e.request.headers.get('range');
  if (range && sameOrigin(e.request.url)) { e.respondWith(rangeResponse(e.request, range)); return; }
  const u = new URL(e.request.url);
  const isDoc = e.request.mode === 'navigate' || (sameOrigin(e.request.url) && (u.pathname.endsWith('/') || u.pathname.endsWith('/index.html')));
  if (isDoc) {
    e.respondWith(fetch(e.request, { cache: 'no-cache' }).then(res => {
      if (res.ok && res.status === 200 && sameOrigin(e.request.url)) {
        const copy = res.clone(); caches.open(CACHE).then(c => c.put(e.request, copy));
      }
      return res;
    }).catch(() => caches.match(e.request).then(hit => hit || caches.match('./index.html') || caches.match('./'))));
    return;
  }
  e.respondWith(caches.match(e.request).then(hit => hit || fetch(e.request).then(res => {
    if (res.ok && res.status === 200 && sameOrigin(e.request.url)) {
      const copy = res.clone(); caches.open(CACHE).then(c => c.put(e.request, copy));
    }
    return res;
  })));
});
