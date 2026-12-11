(() => {
  const log = document.getElementById("serial-log");
  const status = document.getElementById("log-status");
  const copyStatus = document.getElementById("copy-status");
  const lock = document.getElementById("scroll-lock");
  let cursor = 0;
  let text = "";
  let paused = false;
  const limit = 100000;

  function append(value) {
    const top = log.scrollTop;
    const left = log.scrollLeft;
    text += value;
    if (text.length > limit) {
      const boundary = text.indexOf("\n", text.length - limit);
      text = text.slice(boundary >= 0 ? boundary + 1 : text.length - limit);
    }
    log.textContent = text;
    log.scrollTop = paused ? top : log.scrollHeight;
    log.scrollLeft = left;
  }
  lock.addEventListener("click", () => {
    paused = !paused;
    lock.setAttribute("aria-pressed", String(paused));
    lock.textContent = paused ? "Resume autoscroll" : "Pause autoscroll";
    if (!paused) log.scrollTop = log.scrollHeight;
  });
  function copyFallback(value) {
    const area = document.createElement("textarea");
    area.value = value;
    area.setAttribute("readonly", "");
    area.style.position = "fixed";
    area.style.top = "-9999px";
    document.body.append(area);
    try {
      area.select();
      if (!document.execCommand("copy")) throw new Error("Clipboard unavailable");
    } finally { area.remove(); }
  }
  document.getElementById("copy-log").addEventListener("click", async () => {
    const value = text;
    try {
      if (navigator.clipboard?.writeText) {
        try { await navigator.clipboard.writeText(value); }
        catch { copyFallback(value); }
      } else copyFallback(value);
      copyStatus.textContent = "Log copied.";
    } catch { copyStatus.textContent = "Copy failed. Select the log and copy it manually."; }
  });
  async function poll() {
    try {
      const response = await fetch("/api/log?since=" + cursor, {
        cache: "no-store", signal: AbortSignal.timeout(5000)
      });
      if (!response.ok) throw new Error("Log request failed (" + response.status + ")");
      const data = await response.json();
      if (typeof data.text !== "string" || !Number.isSafeInteger(data.next) || data.next < 0)
        throw new Error("Invalid log response");
      if (data.dropped) append("\n[Log restarted or older entries were overwritten.]\n");
      if (data.text) append(data.text);
      cursor = data.next;
      status.textContent = "Connected · Live device log";
    } catch {
      status.textContent = "Device log disconnected. Reconnecting…";
    } finally { setTimeout(poll, 1000); }
  }
  poll();
})();
