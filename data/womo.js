// =========================================================================
// ZENTRALE FUNKTIONEN & GLOBALE THEME-VERWALTUNG FÜR ALLE SEITEN
// =========================================================================

(function ladeSystemFarben() {
    if (!document.getElementById("womo-vars-css")) {
        const link = document.createElement("link");
        link.id = "womo-vars-css";
        link.rel = "stylesheet";
        link.href = "/vars.css?t=" + Date.now();
        document.head.appendChild(link);
    }
})();

// 0 = Digital (16-Segment), 1 = Analog (3 Farben), 2 = Nixie, 3 = Steampunk
window.getGlobalTheme = function () {
    const val = localStorage.getItem("womo_global_theme");
    return val !== null ? Number(val) : 3;
};
// Zentraler Anzeige-Modus für alle Unterseiten:
// "seg16" (Themes 0 & 4), "analog" (Theme 1), "nixie" (Theme 2), "drum" (Theme 3)
window.getDisplayMode = function () {
    const t = Number(window.getGlobalTheme());
    if (t === 0 || t === 4) return "seg16";
    if (t === 1) return "analog";
    if (t === 2) return "nixie";
    return "drum";
};
function setGlobalTheme(themeId) {
    applyGlobalTheme(themeId);
    fetch("/api/setTheme", {
        method: "POST",
        headers: { "Content-Type": "application/x-www-form-urlencoded" },
        body: "theme=" + encodeURIComponent(themeId)
    }).catch(() => {});
}

// Sofort beim Laden des Scripts ausführen (verhindert Aufblitzen)
(function initGlobalTheme() {
    applyGlobalTheme(window.getGlobalTheme());

    fetch("/api/getTheme?t=" + Date.now())
        .then((res) => res.json())
        .then((data) => {
            if (data && data.theme !== undefined && Number(data.theme) !== window.getGlobalTheme()) {
                applyGlobalTheme(data.theme);
            }
        })
        .catch(() => {});
})();

// 1. Live-Uhrzeit, Datum & Version im Footer aktualisieren
function updateFooterData() {
    fetch("/getDateTime?t=" + Date.now())
        .then((response) => {
            if (!response.ok) throw new Error("Netzwerk-Fehler");
            return response.json();
        })
        .then((data) => {
            const elVer = document.getElementById("footer_version");
            const elDat = document.getElementById("footer_date");
            const elTim = document.getElementById("footer_time");

            if (data && elVer && elDat && elTim) {
                if (data.version) elVer.innerText = data.version;
                if (data.date) elDat.innerText = data.date;
                if (data.time) elTim.innerText = data.time;
            }
        })
        .catch(() => {});
}

// 2. Zufällige Holzmaserung & Messing-Position setzen
function randomizeBrassTextures() {
    const plates = document.querySelectorAll('.compass-wrapper h2, .wood-panel h2, .button, .cal-btn');
    plates.forEach(el => {
        const randX = Math.floor(Math.random() * 101);
        const randY = Math.floor(Math.random() * 101);
        el.style.setProperty('--random-x', `${randX}%`);
        el.style.setProperty('--random-y', `${randY}%`);
    });
}

// 3. Zentrale 16-Segment-Darstellung
function renderSegCells(str) {
    const FULL_SEG = "\u0080";
    const isSeg16 = window.getDisplayMode() === "seg16";
    const cells = [];
    const chars = Array.from(String(str));

    for (let i = 0; i < chars.length; i++) {
        let ch = chars[i];
        if (i + 1 < chars.length && chars[i + 1] === ".") {
            ch += ".";
            i++;
        }

        let extraClass = "";
        let cleanChar = ch;

        // Nur im 16-Segment-Display (Theme 0 & 4) die 5 und 2 durch S ersetzen
        if (isSeg16) {
            if (ch === "5") {
                cleanChar = "S";
            } else if (ch === "5.") {
                cleanChar = "S.";
            } else if (ch === "2") {
                cleanChar = "S";
                extraClass = " flip2";
            } else if (ch === "2.") {
                cleanChar = "S.";
                extraClass = " flip2";
            }
        }

        const displayChar = (cleanChar === " ") ? "&nbsp;" : cleanChar;

        cells.push(`<span class="seg16-cell">
            <span class="seg16-cell-back">${FULL_SEG}</span>
            <span class="seg16-cell-front${extraClass}">${displayChar}</span>
        </span>`);
    }
    return cells.join("");
}

// =========================================================================
// 16-SEGMENT-COCKPIT: BUTTONS & ÜBERSCHRIFTEN ALS ECHTE 16-SEGMENT-DISPLAYS
// =========================================================================
function toSeg16Text(raw) {
    return String(raw)
        .trim()
        .toUpperCase()
        .replace(/Ä/g, "AE")
        .replace(/Ö/g, "OE")
        .replace(/Ü/g, "UE")
        .replace(/ß/g, "SS");
}

function applySeg16Chrome(isSeg16) {
    const FULL_SEG = "\u0080";
    const targets = document.querySelectorAll("h1, h2, .button, a.button, button[type='submit'], input[type='submit']");

    targets.forEach((el) => {
        if (!el.dataset.origHtml) {
            if (el.tagName === "INPUT") {
                el.dataset.origVal = el.value;
            } else {
                el.dataset.origHtml = el.innerHTML;
            }
        }

        if (!isSeg16) {
            if (el.tagName === "INPUT" && el.dataset.origVal !== undefined) {
                el.value = el.dataset.origVal;
            } else if (el.dataset.origHtml !== undefined && el.innerHTML !== el.dataset.origHtml) {
                el.innerHTML = el.dataset.origHtml;
            }
            el.classList.remove("seg16-chrome-box");
            return;
        }

        if (el.tagName === "INPUT") {
            el.value = toSeg16Text(el.dataset.origVal || el.value);
            el.classList.add("seg16-chrome-box");
            return;
        }

        if (el.querySelector(".seg16-chrome-inner")) {
            el.classList.add("seg16-chrome-box");
            return;
        }

        const plainText = el.textContent.replace(/\s+/g, " ").trim();
        if (!plainText) return;

        const cleanStr = toSeg16Text(plainText);

        // Jetzt bekommen H1, H2 UND alle Buttons das 16-Segment-Hintergrundgitter (\u0080)
            // Text an Leerzeichen oder nach Bindestrichen in untrennbare Wort-Gruppen teilen
        const tokens = cleanStr.split(/(\s+|-)/).filter(Boolean);

    const wordsHtml = tokens.map((token) => {
            if (/^\s+$/.test(token)) {
                return `<span class="seg16-chrome-cell"><span class="seg16-chrome-back">${FULL_SEG}</span><span class="seg16-chrome-front">&nbsp;</span></span>`;
            }

            const cells = Array.from(token).map((ch) => {
                let frontHtml = `<span class="seg16-chrome-front">${ch}</span>`;
                if (ch === "5") frontHtml = `<span class="seg16-chrome-front">S</span>`;
                if (ch === "2") frontHtml = `<span class="seg16-chrome-front flip2">S</span>`;
                return `<span class="seg16-chrome-cell"><span class="seg16-chrome-back">${FULL_SEG}</span>${frontHtml}</span>`;
            }).join("");

            return `<span class="seg16-word">${cells}</span>`;
        }).join("");

        el.innerHTML = `<span class="seg16-chrome-inner">${wordsHtml}</span>`;
        el.classList.add("seg16-chrome-box");
    });
}

function applyGlobalTheme(themeId) {
    const id = String(themeId);
    document.documentElement.setAttribute("data-theme", id);
    localStorage.setItem("womo_global_theme", id);

        document.querySelectorAll(".theme-btn").forEach((btn) => {
        if (btn.dataset.themeId !== undefined) {
            btn.classList.toggle("active-theme", btn.dataset.themeId === id);
        }
    });

    if (typeof window.applyNightMode === "function") {
        window.applyNightMode(localStorage.getItem("womo_night_mode") === "1");
    }

    window.dispatchEvent(new CustomEvent("womoThemeChanged", { detail: { theme: Number(id) } }));

    injectSteampunkHardware(id === "3");
    applySeg16Chrome(id === "0" || id === "4");
}

// Automatischer Beobachter: Wandelt auch dynamisch geladene Überschriften (z.B. systemPage) sofort um
document.addEventListener("DOMContentLoaded", () => {
    const observer = new MutationObserver(() => {
        const t = document.documentElement.getAttribute("data-theme");
        if (t === "0" || t === "4") {
            applySeg16Chrome(true);
        }
    });
    if (document.body) {
        observer.observe(document.body, { childList: true, subtree: true });
    }
});


document.addEventListener("DOMContentLoaded", () => {
    applyGlobalTheme(window.getGlobalTheme());
    randomizeBrassTextures();
    updateFooterData();
    setInterval(updateFooterData, 1000);
});

// =========================================================================
// STEAMPUNK HARDWARE-LAYER (SPEICHEN-ZAHNRÄDER, KUPFERROHRE, FITTINGS & MANOMETER)
// =========================================================================
function createSpokeGearSVG(teeth, outerR, innerR, spokes, colorClass) {
    let path = "";
    const step = (Math.PI * 2) / teeth;
    for (let i = 0; i < teeth; i++) {
        const a1 = i * step;
        const a2 = a1 + step * 0.25;
        const a3 = a1 + step * 0.55;
        const a4 = a1 + step * 0.80;
        const rBase = outerR - 5;
        const p1 = `${50 + rBase * Math.cos(a1)},${50 + rBase * Math.sin(a1)}`;
        const p2 = `${50 + outerR * Math.cos(a2)},${50 + outerR * Math.sin(a2)}`;
        const p3 = `${50 + outerR * Math.cos(a3)},${50 + outerR * Math.sin(a3)}`;
        const p4 = `${50 + rBase * Math.cos(a4)},${50 + rBase * Math.sin(a4)}`;
        path += (i === 0 ? `M${p1}` : `L${p1}`) + ` L${p2} L${p3} L${p4}`;
    }
    path += "Z";

    let spokeLines = "";
    for (let s = 0; s < spokes; s++) {
        const sa = (s * Math.PI * 2) / spokes;
        spokeLines += `<line x1="50" y1="50" x2="${50 + innerR * Math.cos(sa)}" y2="${50 + innerR * Math.sin(sa)}" stroke-width="4.5" />`;
    }

    return `
        <svg class="sp-gear ${colorClass}" viewBox="0 0 100 100">
            <path d="${path}" fill-rule="evenodd" />
            <circle cx="50" cy="50" r="${innerR}" class="sp-gear-cutout" />
            <g class="sp-gear-spokes">${spokeLines}</g>
            <circle cx="50" cy="50" r="9" class="sp-gear-hub" />
            <circle cx="50" cy="50" r="3.5" fill="#120c08" />
        </svg>
    `;
}

// =========================================================================
// STEAMPUNK UHRWERK (NUR SPITZE ZAHNRÄDER IN 7 GRÖSSEN & 7 METALLFARBEN)
// =========================================================================
function createPointyGearSVG(teeth, outerR, innerR, spokes, colorClass, toothDepth = 8) {
    let path = "";
    const step = (Math.PI * 2) / teeth;

    for (let i = 0; i < teeth; i++) {
        const a1 = i * step;
        const aTip = a1 + step * 0.38;
        const aValley = a1 + step * 0.76;
        const rBase = outerR - toothDepth;

        const p1 = `${(50 + rBase * Math.cos(a1)).toFixed(1)},${(50 + rBase * Math.sin(a1)).toFixed(1)}`;
        const p2 = `${(50 + outerR * Math.cos(aTip)).toFixed(1)},${(50 + outerR * Math.sin(aTip)).toFixed(1)}`;
        const p3 = `${(50 + rBase * Math.cos(aValley)).toFixed(1)},${(50 + rBase * Math.sin(aValley)).toFixed(1)}`;

        path += (i === 0 ? `M${p1}` : `L${p1}`) + ` L${p2} L${p3}`;
    }
    path += "Z";

    let spokeLines = "";
    for (let s = 0; s < spokes; s++) {
        const sa = (s * Math.PI * 2) / spokes;
        spokeLines += `<line x1="50" y1="50" x2="${(50 + innerR * Math.cos(sa)).toFixed(1)}" y2="${(50 + innerR * Math.sin(sa)).toFixed(1)}" stroke-width="${spokes > 6 ? 3.2 : 4.8}" />`;
    }

    return `
        <svg class="sp-gear ${colorClass}" viewBox="0 0 100 100">
            <path d="${path}" fill-rule="evenodd" />
            ${innerR > 0 ? `<circle cx="50" cy="50" r="${innerR}" class="sp-gear-cutout" />` : ""}
            ${spokes > 0 ? `<g class="sp-gear-spokes">${spokeLines}</g>` : ""}
            <circle cx="50" cy="50" r="${innerR > 0 ? 8.5 : 12}" class="sp-gear-hub" />
            <circle cx="50" cy="50" r="3.5" fill="#0c0a09" />
        </svg>
    `;
}
function buildPanelGears(panel) {
    let layer = panel.querySelector(".steampunk-gear-layer");
    const currentH = Math.max(panel.scrollHeight, panel.offsetHeight, 220);
    const currentW = Math.max(panel.offsetWidth, 320);

    if (
        layer &&
        Math.abs(Number(layer.dataset.builtHeight || 0) - currentH) < 40 &&
        Math.abs(Number(layer.dataset.builtWidth || 0) - currentW) < 60
    ) {
        return;
    }

    if (!layer) {
        layer = document.createElement("div");
        layer.className = "steampunk-gear-layer";
        panel.prepend(layer);
    }
    layer.dataset.builtHeight = currentH;
    layer.dataset.builtWidth = currentW;

    const isWide = currentW > 550;
    const rows = Math.max(2, Math.ceil(currentH / 165));
    let gearsHtml = "";

    // 7 Metall-Farben & 7 unterschiedliche Rad-Typen (ohne Wiederholung links/rechts)
    const colors = ["gear-steel", "gear-bronze", "gear-gold", "gear-patina", "gear-rosegold", "gear-copper", "gear-brass-light"];
    const specs = [
        { size: 235, teeth: 32, inner: 37, spokes: 8, depth: 7, speed: 52 },
        { size: 190, teeth: 26, inner: 35, spokes: 6, depth: 8, speed: 42 },
        { size: 155, teeth: 22, inner: 33, spokes: 6, depth: 8, speed: 34 },
        { size: 125, teeth: 18, inner: 31, spokes: 5, depth: 9, speed: 27 },
        { size: 96,  teeth: 16, inner: 28, spokes: 5, depth: 9, speed: 21 },
        { size: 68,  teeth: 12, inner: 24, spokes: 4, depth: 10, speed: 16 },
        { size: 44,  teeth: 9,  inner: 0,  spokes: 0, depth: 11, speed: 11 }
    ];

    // Deterministischer Pseudo-Zufallsgenerator, damit sich links & rechts nie spiegeln
    let seed = 1337;
    function nextRand() {
        seed = (seed * 16807) % 2147483647;
        return (seed - 1) / 2147483646;
    }

    // Auf breiten Screens (bis 1200px) 13 individuelle Zahnräder pro Reihe über 0%..100% verteilen
    const gearsPerRow = isWide ? 13 : 6;

    for (let r = 0; r < rows; r++) {
        const baseTop = r * 165;

        for (let g = 0; g < gearsPerRow; g++) {
            const spec = specs[Math.floor(nextRand() * specs.length)];
            const color = colors[Math.floor(nextRand() * colors.length)];
            const dirClass = (r + g) % 2 === 0 ? "sp-spin-cw" : "sp-spin-ccw";

            // Gleichmäßige Grundverteilung über 0%..96% plus organischer Versatz
            const stepPct = 98 / gearsPerRow;
            const leftPct = (g * stepPct + (nextRand() - 0.5) * (stepPct * 0.75) - 3).toFixed(1);
            const topPx = Math.round(baseTop + (nextRand() - 0.35) * 115);

            gearsHtml += `
                <div class="sp-gear-box ${dirClass}" style="top:${topPx}px; left:${leftPct}%; width:${spec.size}px; height:${spec.size}px; animation-duration:${spec.speed}s;">
                    ${createPointyGearSVG(spec.teeth, 49, spec.inner, spec.spokes, color, spec.depth)}
                </div>
            `;
        }
    }

    // Mittleres senkrechtes Kupferrohr bei breiten Panels (> 550px)
    const midPipeHtml = `
        <div class="sp-copper-v" style="top: 18px; left: calc(50% - 7px); height: calc(100% - 36px);">
            <div class="sp-flange" style="top: 26%;"></div>
            <div class="sp-gauge-mini" style="top: 44%;"><span></span></div>
            <div class="sp-flange" style="top: 72%;"></div>
        </div>
    `;

    // 8 Messing-Nieten auf dem Panel-Rahmen (4 links, 4 rechts)
    const rivetsHtml = `
        <span class="sp-rivet" style="top: 8px; left: 8px;"></span>
        <span class="sp-rivet" style="top: 8px; right: 8px;"></span>
        <span class="sp-rivet" style="top: 36%; left: 8px;"></span>
        <span class="sp-rivet" style="top: 36%; right: 8px;"></span>
        <span class="sp-rivet" style="top: 68%; left: 8px;"></span>
        <span class="sp-rivet" style="top: 68%; right: 8px;"></span>
        <span class="sp-rivet" style="bottom: 8px; left: 8px;"></span>
        <span class="sp-rivet" style="bottom: 8px; right: 8px;"></span>
    `;

    layer.innerHTML = `
        ${gearsHtml}
        ${rivetsHtml}
        ${midPipeHtml}

        <!-- Linkes & rechtes senkrechtes Kupferrohr -->
        <div class="sp-copper-v sp-v1" style="top: 18px; height: calc(100% - 36px);">
            <div class="sp-flange" style="top: 18%;"></div>
            <div class="sp-valve-wheel"></div>
            <div class="sp-gauge-mini" style="top: 58%;"><span></span></div>
        </div>
        <div class="sp-copper-v sp-v2" style="top: 18px; height: calc(100% - 36px);">
            <div class="sp-flange" style="top: 38%;"></div>
            <div class="sp-gauge-mini" style="top: 22%;"><span></span></div>
        </div>

        <!-- Oberes umlaufendes Kupferrohr mit 2 Eck-Elbows + T-Stück in der Mitte -->
        <div class="sp-copper-h" style="top: 18px;">
            <div class="sp-elbow sp-elbow-left"></div>
            <div class="sp-tee sp-tee-top"></div>
            <div class="sp-elbow sp-elbow-right"></div>
        </div>

        <!-- Unteres umlaufendes Kupferrohr mit 2 Eck-Elbows + T-Stück in der Mitte -->
        <div class="sp-copper-h" style="top: calc(100% - 32px);">
            <div class="sp-elbow sp-elbow-left"></div>
            <div class="sp-tee sp-tee-bottom"></div>
            <div class="sp-elbow sp-elbow-right"></div>
        </div>
    `;
}

function injectSteampunkHardware(isSteampunk) {
    document.querySelectorAll(".wood-panel").forEach((panel) => {
        if (!isSteampunk) {
            const layer = panel.querySelector(".steampunk-gear-layer");
            if (layer) layer.remove();
            return;
        }

        buildPanelGears(panel);

        // Automatisch nachziehen, sobald die Seite (z.B. GPS-Walzen) ihre volle Höhe erreicht
        if (!panel.dataset.spObserved && typeof ResizeObserver !== "undefined") {
            panel.dataset.spObserved = "1";
            new ResizeObserver(() => {
                if (document.documentElement.getAttribute("data-theme") === "3") {
                    buildPanelGears(panel);
                }
            }).observe(panel);
        }
    });
}

// Nachtmodus global speichern & umschalten
window.toggleNightMode = function () {
    const isNight = !document.documentElement.classList.contains("night-mode");
    document.documentElement.classList.toggle("night-mode", isNight);
    localStorage.setItem("womo_night_mode", isNight ? "1" : "0");
};

// Beim Laden der Seite gespeicherten Nachtmodus sofort anwenden
if (localStorage.getItem("womo_night_mode") === "1") {
    document.documentElement.classList.add("night-mode");
}

// =========================================================================
// NACHTMODUS (50% HELLIGKEIT – REAGIERT SOFORT AUF FARBÄNDERUNGEN)
// =========================================================================
function darkenColorByHalf(colorStr) {
    if (!colorStr || !document.body) return null;
    const tmp = document.createElement("div");
    tmp.style.color = colorStr;
    document.body.appendChild(tmp);
    const rgb = getComputedStyle(tmp).color;
    tmp.remove();

    const m = rgb.match(/\d+/g);
    if (!m || m.length < 3) return colorStr;

    let r = m[0] / 255, g = m[1] / 255, b = m[2] / 255;
    const max = Math.max(r, g, b), min = Math.min(r, g, b);
    let h = 0, s = 0, l = (max + min) / 2;

    if (max !== min) {
        const d = max - min;
        s = l > 0.5 ? d / (2 - max - min) : d / (max + min);
        if (max === r) h = (g - b) / d + (g < b ? 6 : 0);
        else if (max === g) h = (b - r) / d + 2;
        else h = (r - g) / d + 4;
        h /= 6;
    }

    return `hsl(${Math.round(h * 360)}, ${Math.round(s * 100)}%, ${Math.round(l * 0.5 * 100)}%)`;
}

// Liest die Originalfarbe direkt aus der geladenen vars.css (ohne Inline-Style zu löschen!)
function getOriginalVarFromStylesheet(varName) {
    for (const sheet of document.styleSheets) {
        try {
            if (sheet.href && sheet.href.includes("vars.css")) {
                for (const rule of sheet.cssRules) {
                    if (rule.style && rule.style.getPropertyValue(varName)) {
                        return rule.style.getPropertyValue(varName).trim();
                    }
                }
            }
        } catch (e) {}
    }
    return null;
}

window.applyNightMode = function (isNight) {
    const root = document.documentElement;
    root.classList.toggle("night-mode", isNight);
    localStorage.setItem("womo_night_mode", isNight ? "1" : "0");

    const nightBtn = document.querySelector('button[onclick="toggleNightMode()"]');
    if (nightBtn) nightBtn.classList.toggle("active-theme", isNight);

    if (!isNight) {
        ["--favcolor", "--favcolors", "--buttoncolors"].forEach(v => root.style.removeProperty(v));
        return;
    }

    if (document.body) {
        ["--favcolor", "--favcolors", "--buttoncolors"].forEach(v => {
            const orig = getOriginalVarFromStylesheet(v);
            if (orig) {
                const dark = darkenColorByHalf(orig);
                if (dark) root.style.setProperty(v, dark);
            }
        });
    }
};

window.toggleNightMode = function () {
    const nextState = !document.documentElement.classList.contains("night-mode");
    window.applyNightMode(nextState);
};

// Sobald vars.css geladen ist, Nachtmodus sofort anwenden
(function initNightMode() {
    const isNight = localStorage.getItem("womo_night_mode") === "1";
    if (isNight) document.documentElement.classList.add("night-mode");

    const varsLink = document.getElementById("womo-vars-css");
    if (varsLink) {
        varsLink.addEventListener("load", () => {
            if (localStorage.getItem("womo_night_mode") === "1") {
                window.applyNightMode(true);
            }
        });
    }

    document.addEventListener("DOMContentLoaded", () => {
        window.applyNightMode(localStorage.getItem("womo_night_mode") === "1");
    });
    // Beim Drücken/Antippen eines Buttons das VFD-Lämpchen kurz auf Grün schalten
document.addEventListener("pointerdown", (e) => {
    const btn = e.target.closest(".button, a.button, .cal-btn, button[type='submit'], input[type='submit']");
    if (!btn) return;
    btn.classList.add("btn-pressed");
    setTimeout(() => btn.classList.remove("btn-pressed"), 350);
}, true);
})();
