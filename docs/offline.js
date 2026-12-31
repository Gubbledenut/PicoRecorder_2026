// MIDI and audio must remain usable even if offline storage is unavailable.
(() => {
  const status = document.getElementById("offline-status");
  const install = document.getElementById("install-app");
  if (!status || !install || !("serviceWorker" in navigator) || !isSecureContext) return;
  window.addEventListener("beforeinstallprompt", event => {
    event.preventDefault();
    install.hidden = false;
    install.onclick = async () => {
      install.hidden = true;
      await event.prompt();
    };
  });
  window.addEventListener("appinstalled", () => { install.hidden = true; });
  const failed = () => { status.textContent = "Offline copy unavailable"; };
  navigator.serviceWorker.register("./offline-worker.js", {updateViaCache:"none"}).then(reg => {
    const show = () => {
      if (reg.waiting && reg.active) status.textContent = "Update ready. Close all Configurator windows and reopen.";
      else if (reg.active?.state === "activated") status.textContent = "Offline ready";
      else if (reg.installing || reg.active) status.textContent = "Saving offline…";
      else failed();
    };
    function watch() {
      const worker = reg.installing || reg.waiting || reg.active;
      worker?.addEventListener("statechange", show);
      show();
    }
    reg.addEventListener("updatefound", watch);
    navigator.serviceWorker.ready.then(show);
    watch();
  }).catch(failed);
})();
