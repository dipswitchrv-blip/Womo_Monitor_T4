(function () {
  const SERVICE_UUID = "4fafc201-1fb5-459e-8fcc-c5c9c331914b";
  const CHAR_RX_UUID = "beb5483e-36e1-4688-b7f5-ea07361b26a8";
  const CHAR_TX_UUID = "6e400003-b5a3-f393-e0a9-e50e24dcca9e";

  const originalFetch = window.fetch.bind(window);
  const isNativeAndroid = !!(
    window.Capacitor &&
    window.Capacitor.isNativePlatform &&
    window.Capacitor.isNativePlatform()
  );

  let bleDevice = null;
  let rxChar = null;
  let txChar = null;
  let nativeDeviceId = null;

  let lastNativeDeviceId = null;
  let lastNativeDeviceName = "WomoMonitor_S3";
  let manualDisconnect = false;
  let reconnectTimer = null;
  let isReconnecting = false;

  let isBleMode = false;
  let reqCounter = 1;
  const pendingRequests = new Map();
  const chunkBuffers = new Map();

  let isNavigating = false;
  let currentLoadedPage = "";

  // =========================================================================
  // INTERVALL-VERWALTUNG FÜR SEITENWECHSEL OHNE RELOAD
  // =========================================================================
  const activeIntervals = [];
  const origSetInterval = window.setInterval.bind(window);
  window.setInterval = function (fn, delay, ...args) {
    const id = origSetInterval(fn, delay, ...args);
    if (fn.toString().indexOf("getDateTime") === -1) {
      activeIntervals.push(id);
    }
    return id;
  };

  window.clearPageIntervals = function () {
    while (activeIntervals.length > 0) {
      clearInterval(activeIntervals.pop());
    }
  };

  // =========================================================================
  // UI-STATUS & LIVE-FARBEN SYNCHRONISIEREN
  // =========================================================================
  function updateBleStatusUI(connected, name = "", reconnecting = false) {
    const badge = document.getElementById("bleStatusBadge");
    const btn = document.getElementById("btnToggleBle");
    if (badge) {
      if (connected) {
        badge.textContent = `BLE: ${name}`;
        badge.style.background = "#166534";
      } else if (reconnecting) {
        badge.textContent = "BLE: Verbinde neu...";
        badge.style.background = "#92400e";
      } else {
        badge.textContent = "Modus: WLAN";
        badge.style.background = "#374151";
      }
    }
    if (btn) {
      btn.textContent = connected || reconnecting ? "BLE Trennen" : "Bluetooth verbinden";
    }
  }

  window.syncAppColorsFromEsp = async function () {
    try {
      const res = await window.fetch("/getLiveColors");
      const data = await res.json();
      if (data.bg)   document.documentElement.style.setProperty("--favcolor", data.bg);
      if (data.text) document.documentElement.style.setProperty("--favcolors", data.text);
      if (data.btn)  document.documentElement.style.setProperty("--buttoncolors", data.btn);
    } catch (e) {
      console.warn("Farben konnten nicht synchronisiert werden:", e);
    }
  };

  // =========================================================================
  // EMPFANGS-VERARBEITUNG & CHUNK-ZUSAMMENBAU
  // =========================================================================
  function handleNotification(event) {
    const raw = new TextDecoder("utf-8").decode(event.target.value);
    const firstSep = raw.indexOf("|");
    const secondSep = raw.indexOf("|", firstSep + 1);
    if (firstSep === -1 || secondSep === -1) return;

    const reqId = raw.substring(0, firstSep);
    const partInfo = raw.substring(firstSep + 1, secondSep);
    const data = raw.substring(secondSep + 1);

    const [idxStr, totalStr] = partInfo.split("/");
    const idx = parseInt(idxStr, 10);
    const total = parseInt(totalStr, 10);

    if (!chunkBuffers.has(reqId)) {
      chunkBuffers.set(reqId, new Array(total));
    }
    const buf = chunkBuffers.get(reqId);
    buf[idx - 1] = data;

    if (buf.filter((x) => x !== undefined).length === total) {
      const fullText = buf.join("");
      chunkBuffers.delete(reqId);
      const resolver = pendingRequests.get(reqId);
      if (resolver) {
        pendingRequests.delete(reqId);
        resolver.resolve(
          new Response(fullText, {
            status: 200,
            headers: { "Content-Type": "application/json" }
          })
        );
      }
    }
  }

  // =========================================================================
  // NATIVE ANDROID VERBINDUNG + AUTOMATISCHER RECONNECT
  // =========================================================================
  function stopNativeReconnect() {
    if (reconnectTimer) {
      clearInterval(reconnectTimer);
      reconnectTimer = null;
    }
    isReconnecting = false;
  }

  function scheduleNativeReconnect() {
    if (manualDisconnect || !lastNativeDeviceId || isBleMode || isReconnecting) return;
    if (document.visibilityState !== "visible") return;

    isReconnecting = true;
    updateBleStatusUI(false, "", true);

    reconnectTimer = origSetInterval(async () => {
      if (manualDisconnect || isBleMode || !lastNativeDeviceId) {
        stopNativeReconnect();
        return;
      }
      if (document.visibilityState !== "visible") return;

      try {
        await connectNativeDevice(lastNativeDeviceId, lastNativeDeviceName, true);
        stopNativeReconnect();
      } catch (e) {
        // ESP32 noch nicht erreichbar -> beim nächsten Intervall erneut versuchen
      }
    }, 3000);
  }

  async function connectNativeDevice(deviceId, deviceName, isReconnect = false) {
    const BleClient = window.Capacitor.Plugins.BluetoothLe;
    await BleClient.initialize();

    await BleClient.connect({
      deviceId: deviceId,
      timeout: 5000,
      onDisconnect: () => {
        isBleMode = false;
        nativeDeviceId = null;
        pendingRequests.clear();
        chunkBuffers.clear();

        if (!manualDisconnect) {
          scheduleNativeReconnect();
        } else {
          updateBleStatusUI(false);
        }
      }
    });

    const listenerEvent = `notification|${deviceId}|${SERVICE_UUID}|${CHAR_TX_UUID}`;
    await BleClient.removeAllListeners(listenerEvent).catch(() => {});
    await BleClient.addListener(listenerEvent, (res) => {
      if (!res || !res.value) return;
      const hex = res.value.replace(/\s+/g, "");
      const pairs = hex.match(/.{1,2}/g);
      if (!pairs) return;
      const bytes = new Uint8Array(pairs.map((b) => parseInt(b, 16)));
      handleNotification({ target: { value: bytes.buffer } });
    });

    await BleClient.startNotifications({
      deviceId: deviceId,
      service: SERVICE_UUID,
      characteristic: CHAR_TX_UUID
    });

    nativeDeviceId = deviceId;
    lastNativeDeviceId = deviceId;
    lastNativeDeviceName = deviceName || lastNativeDeviceName;

    // Dauerhaft merken für den nächsten App-Start
    localStorage.setItem("womo_ble_device_id", lastNativeDeviceId);
    localStorage.setItem("womo_ble_device_name", lastNativeDeviceName);

    isBleMode = true;
    updateBleStatusUI(true, lastNativeDeviceName);

    await window.syncAppColorsFromEsp();
    if (!isReconnect) {
      window.navigateWomoPage("home.html", true);
    }
  }

  document.addEventListener("visibilitychange", () => {
    if (
      document.visibilityState === "visible" &&
      isNativeAndroid &&
      !isBleMode &&
      !manualDisconnect &&
      lastNativeDeviceId
    ) {
      scheduleNativeReconnect();
    }
  });

  // =========================================================================
  // BLUETOOTH VERBINDEN / TRENNEN (CAPACITOR ANDROID + CHROME WEB-BLE)
  // =========================================================================
  window.toggleWomoBluetooth = async function () {
    if (isNativeAndroid) {
      const BleClient = window.Capacitor.Plugins.BluetoothLe;
      if (!BleClient) {
        alert("BluetoothLe Plugin nicht gefunden! Bitte 'npx cap sync android' ausführen.");
        return;
      }

      try {
        if ((isBleMode && nativeDeviceId) || isReconnecting) {
          manualDisconnect = true;
          stopNativeReconnect();
          const idToClose = nativeDeviceId || lastNativeDeviceId;
          isBleMode = false;
          nativeDeviceId = null;
          if (idToClose) {
            await BleClient.disconnect({ deviceId: idToClose }).catch(() => {});
          }
          updateBleStatusUI(false);
          return;
        }

        manualDisconnect = false;
        await BleClient.initialize();
        const device = await BleClient.requestDevice({
          services: [SERVICE_UUID]
        });

        await connectNativeDevice(device.deviceId, device.name || "WomoMonitor_S3", false);
      } catch (err) {
        console.error("Android BLE Fehler:", err);
      }
      return;
    }

    // PC / Browser Web Bluetooth
    if (isBleMode && bleDevice && bleDevice.gatt.connected) {
      bleDevice.gatt.disconnect();
      return;
    }

    if (!navigator.bluetooth) {
      alert("Web Bluetooth wird nicht unterstützt.");
      return;
    }

    try {
      bleDevice = await navigator.bluetooth.requestDevice({
        filters: [{ services: [SERVICE_UUID] }, { namePrefix: "Womo" }],
        optionalServices: [SERVICE_UUID]
      });

      bleDevice.addEventListener("gattserverdisconnected", () => {
        isBleMode = false;
        rxChar = null;
        txChar = null;
        updateBleStatusUI(false);
      });

      const server = await bleDevice.gatt.connect();
      const service = await server.getPrimaryService(SERVICE_UUID);
      rxChar = await service.getCharacteristic(CHAR_RX_UUID);
      txChar = await service.getCharacteristic(CHAR_TX_UUID);

      await txChar.startNotifications();
      txChar.addEventListener("characteristicvaluechanged", handleNotification);

      isBleMode = true;
      updateBleStatusUI(true, bleDevice.name || "ESP32-S3");
      await window.syncAppColorsFromEsp();
      window.navigateWomoPage("home.html", true);
    } catch (err) {
      console.error("Web-BLE Fehler:", err);
    }
  };

  // =========================================================================
  // FETCH-WRAPPER (LEITET GET-, FORM- UND JSON-POST-DATEN ÜBER BLUETOOTH)
  // =========================================================================
  window.fetch = async function (resource, init) {
    const url = typeof resource === "string" ? resource : resource.url;
    const cleanPath = url.split("?")[0];

    const isLocalFile =
      cleanPath.endsWith(".html") ||
      cleanPath.endsWith(".css") ||
      cleanPath.endsWith(".js") ||
      cleanPath.endsWith(".ttf") ||
      cleanPath.endsWith(".jpg") ||
      cleanPath.endsWith(".ico") ||
      cleanPath === "/" ||
      cleanPath === "";

    if (!isBleMode || (!rxChar && !nativeDeviceId) || isLocalFile) {
      const localUrl = url.startsWith("/")
        ? url === "/"
          ? "home.html"
          : url.substring(1)
        : url;
      return originalFetch(localUrl, init);
    }

    // Verhindert Request-Stau über BLE, falls der ESP32 auf denselben Endpunkt noch antwortet
    for (const [, pending] of pendingRequests) {
      if (pending.url === cleanPath) {
        return Promise.reject(new Error("Request läuft bereits: " + cleanPath));
      }
    }

    let fullUrl = url;
    if (init && init.body) {
      let bodyStr = "";
      if (typeof init.body === "string") {
        if (init.body.trim().startsWith("{")) {
          try {
            const obj = JSON.parse(init.body);
            bodyStr = new URLSearchParams(obj).toString();
          } catch (e) {
            bodyStr = init.body;
          }
        } else {
          bodyStr = init.body;
        }
      } else {
        bodyStr = new URLSearchParams(init.body).toString();
      }
      if (bodyStr) {
        fullUrl += (fullUrl.includes("?") ? "&" : "?") + bodyStr;
      }
    }

    const reqId = String(reqCounter++);
    const packet = `${reqId}|${fullUrl}`;

    return new Promise((resolve, reject) => {
      const timeout = setTimeout(() => {
        pendingRequests.delete(reqId);
        chunkBuffers.delete(reqId);
        reject(new Error("BLE Timeout bei: " + fullUrl));
      }, 8000);

      pendingRequests.set(reqId, {
        url: cleanPath,
        resolve: (res) => {
          clearTimeout(timeout);
          resolve(res);
        },
        reject: (err) => {
          clearTimeout(timeout);
          reject(err);
        }
      });

      if (isNativeAndroid && nativeDeviceId) {
        const bytes = new TextEncoder().encode(packet);
        const hex = Array.from(bytes)
          .map((b) => b.toString(16).padStart(2, "0"))
          .join("");

        window.Capacitor.Plugins.BluetoothLe.write({
          deviceId: nativeDeviceId,
          service: SERVICE_UUID,
          characteristic: CHAR_RX_UUID,
          value: hex
        }).catch((err) => {
          clearTimeout(timeout);
          pendingRequests.delete(reqId);
          reject(err);
        });
        return;
      }

      rxChar.writeValue(new TextEncoder().encode(packet)).catch((err) => {
        clearTimeout(timeout);
        pendingRequests.delete(reqId);
        reject(err);
      });
    });
  };

  // =========================================================================
  // SINGLE-PAGE-ROUTER (LÄDT ALLE HTML-SEITEN OHNE VERBINDUNGSABBRUCH)
  // =========================================================================
  window.navigateWomoPage = async function (targetUrl, forceReload = false) {
    if (isNavigating) return;

    const [rawPath, queryString] = targetUrl.split("?");
    let fileName = rawPath.replace(/^\//, "");
    if (!fileName || fileName === "" || fileName === "index.html") {
      fileName = "home.html";
    }
    if (fileName === "admin") fileName = "adminPage.html";
    if (fileName === "wifi") fileName = "wifiPassPage.html";

    if (!forceReload && !queryString && currentLoadedPage === fileName) {
      return;
    }

    isNavigating = true;
    window.clearPageIntervals();

    if (queryString) {
      try {
        await window.fetch(`/${fileName}?${queryString}`);
        if (fileName === "farbenPage.html") {
          await window.syncAppColorsFromEsp();
        }
      } catch (e) {
        console.warn("Parameter-Übertragung:", e);
      }
    }

    try {
      const response = await originalFetch(fileName);
      const htmlText = await response.text();
      const parser = new DOMParser();
      const doc = parser.parseFromString(htmlText, "text/html");

      const container = document.getElementById("app-content");
      container.innerHTML = "";

      Array.from(doc.body.children).forEach((node) => {
        if (node.tagName === "SCRIPT") return;
        container.appendChild(document.importNode(node, true));
      });

      const overlay = container.querySelector("#loadingOverlay");
      if (overlay) overlay.style.display = "none";

      const scripts = doc.querySelectorAll("script");
      scripts.forEach((oldScript) => {
        if (oldScript.src) return;
        const newScript = document.createElement("script");
        let code = oldScript.textContent;
        code = code.replace(/window\.location\.href\s*=\s*([^;]+);/g, "window.navigateWomoPage($1, true);");
        code = code.replace(/location\.href\s*=\s*([^;]+);/g, "window.navigateWomoPage($1, true);");
        code = code.replace(
          /document\.addEventListener\(\s*["']DOMContentLoaded["']\s*,/g,
          "(function(cb){cb();})("
        );
        code = code.replace(
          /window\.addEventListener\(\s*["']DOMContentLoaded["']\s*,/g,
          "(function(cb){cb();})("
        );
        newScript.textContent = code;
        container.appendChild(newScript);
      });

      currentLoadedPage = fileName;

      if (typeof window.applyGlobalTheme === "function") {
        window.applyGlobalTheme(window.getGlobalTheme());
      }
      window.scrollTo(0, 0);
    } catch (err) {
      console.error("Fehler beim Laden von " + fileName, err);
    } finally {
      isNavigating = false;
    }
  };

  document.addEventListener("click", (e) => {
    const link = e.target.closest("a");
    if (!link) return;
    const href = link.getAttribute("href");
    if (!href || href.startsWith("#") || href.startsWith("http")) return;

    e.preventDefault();
    e.stopPropagation();
    window.navigateWomoPage(href, true);
  });

  document.addEventListener("submit", async (e) => {
    const form = e.target;
    if (!form || form.tagName !== "FORM") return;
    if (form.getAttribute("onsubmit") === "return false;") return;

    e.preventDefault();
    const action = form.getAttribute("action") || "home.html";
    const method = (form.getAttribute("method") || "GET").toUpperCase();
    const formData = new FormData(form);
    const params = new URLSearchParams(formData).toString();

    if (method === "GET") {
      const target = params ? `${action}?${params}` : action;
      await window.navigateWomoPage(target, true);
    } else {
      await window.fetch(action, {
        method: "POST",
        headers: { "Content-Type": "application/x-www-form-urlencoded" },
        body: params
      });
      await window.navigateWomoPage("home.html", true);
    }
  });
 // =========================================================================
  // AUTOMATISCHER BLE-CONNECT BEIM APP-START
  // =========================================================================
  async function autoConnectSavedDevice() {
    if (!isNativeAndroid || isBleMode || manualDisconnect) return;

    const savedId = localStorage.getItem("womo_ble_device_id");
    const savedName = localStorage.getItem("womo_ble_device_name") || "WomoMonitor_S3";
    if (!savedId) return;

    lastNativeDeviceId = savedId;
    lastNativeDeviceName = savedName;

    try {
      await connectNativeDevice(savedId, savedName, false);
    } catch (e) {
      // ESP32 gerade aus oder ausser Reichweite -> im Hintergrund weiter versuchen
      scheduleNativeReconnect();
    }
  }

  if (document.readyState === "loading") {
    document.addEventListener("DOMContentLoaded", () => setTimeout(autoConnectSavedDevice, 400));
  } else {
    setTimeout(autoConnectSavedDevice, 400);
  }
})();
