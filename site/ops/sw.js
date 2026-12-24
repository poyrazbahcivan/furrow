// Offline cache for the ops console: in the yard there is usually no internet, only the mower's Wi-Fi.
const CACHE = "furrow-ops-v3";
const ASSETS = ["./", "index.html", "ops.css", "ops.mjs", "manifest.webmanifest", "icons/icon-192.png", "icons/icon-512.png",
  "../favicon.svg", "../app/lawn.mjs", "../sim/furrow.mjs", "../sim/furrow.wasm", "../sim/backyard.json",
  "../tokens.css", "../assets/fonts/ibm-plex-sans-latin.woff2", "../assets/fonts/ibm-plex-mono-400-latin.woff2",
  "../assets/fonts/ibm-plex-mono-500-latin.woff2"];
self.addEventListener("install", (e) => e.waitUntil(caches.open(CACHE).then((c) => c.addAll(ASSETS)).then(() => self.skipWaiting())));
self.addEventListener("activate", (e) => e.waitUntil(caches.keys().then((ks) => Promise.all(ks.filter((k) => k !== CACHE).map((k) => caches.delete(k)))).then(() => self.clients.claim())));
self.addEventListener("fetch", (e) => {
  const url = new URL(e.request.url);
  if (e.request.method !== "GET" || url.origin !== location.origin) return;   // never cache the mower's API
  // Network first so updates land; cache when offline.
  e.respondWith(fetch(e.request).then((r) => { const copy = r.clone(); caches.open(CACHE).then((c) => c.put(e.request, copy)); return r; })
    .catch(() => caches.match(e.request)));
});
