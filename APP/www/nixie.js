// =========================================================================
// ZENTRALE NIXIE-RÖHREN BIBLIOTHEK (IN-14 STIL) FÜR GPS, BATTERIE & KLIMA
// =========================================================================
const NIXIE_PATHS = {
    "0": "M 15 12 C 7 12 6 22 6 33 C 6 44 7 53 15 53 C 23 53 24 44 24 33 C 24 22 23 12 15 12",
    "1": "M 15 12 L 15 53",
    "2": "M 8 21 C 8 13 22 12 22 22 C 22 32 8 40 7 53 L 23 53",
    "3": "M 8 13 L 22 13 L 14 29 C 21 29 23 35 23 42 C 23 50 18 53 13 53 C 9 53 7 50 7 47",
    "4": "M 19 53 L 19 12 L 6 40 L 24 40",
    "5": "M 22 13 L 9 13 L 8 30 C 11 27 23 27 23 41 C 23 50 18 53 13 53 C 9 53 7 50 7 47",
    "6": "M 20 14 C 14 12 7 20 7 36 C 7 48 10 53 16 53 C 21 53 23 48 23 41 C 23 34 19 31 14 31 C 10 31 8 34 7 37",
    "7": "M 7 13 L 23 13 L 12 53",
    "8": "M 15 31 C 9 30 8 24 8 20 C 8 14 11 12 15 12 C 19 12 22 14 22 20 C 22 24 21 30 15 31 C 8 32 6 38 6 44 C 6 50 10 53 15 53 C 20 53 24 50 24 44 C 24 38 22 32 15 31",
    "9": "M 10 51 C 16 53 23 46 23 30 C 23 18 20 12 14 12 C 9 12 7 18 7 24 C 7 32 11 35 16 35 C 20 35 22 32 23 29",
    "-": "M 8 33 L 22 33"
};

// Fügt beim Laden einmalig das unsichtbare Sechseck-Anodengitter-Pattern ins Dokument ein
document.addEventListener("DOMContentLoaded", () => {
    if (!document.getElementById("nixieHexMesh")) {
        document.body.insertAdjacentHTML("afterbegin", `
            <svg width="0" height="0" style="position:absolute; pointer-events:none;">
                <defs>
                    <pattern id="nixieHexMesh" width="4.4" height="7.6" patternUnits="userSpaceOnUse">
                        <path d="M2.2 0 L4.4 1.27 L4.4 3.8 L2.2 5.07 L0 3.8 L0 1.27 Z M2.2 5.07 L2.2 7.6 M0 6.33 L2.2 7.6 L4.4 6.33"
                              fill="none" stroke="rgba(215, 200, 185, 0.42)" stroke-width="0.55" />
                    </pattern>
                </defs>
            </svg>
        `);
    }
});

// Baut das SVG für eine einzelne Nixie-Röhre
function createTubeSvg(ch) {
    const pathData = NIXIE_PATHS[ch] || "";
    const front1 = (ch === "1") ? "7" : "1";
    const front2 = (ch === "4") ? "2" : "4";

    const activeLayers = pathData ? `
        <path class="wire-glow-outer" d="${pathData}" />
        <path class="wire-glow-mid"   d="${pathData}" />
        <path class="wire-core"       d="${pathData}" />
        <path class="wire-front-shadow" d="${NIXIE_PATHS[front1]}" />
        <path class="wire-front-shadow" d="${NIXIE_PATHS[front2]}" />
    ` : "";

    return `<svg class="nixie-svg" viewBox="0 0 30 76">
        <line x1="15" y1="2" x2="15" y2="13" stroke="#9e9086" stroke-width="1.1" />
        <ellipse cx="15" cy="9.5" rx="2.6" ry="1.8" fill="#8f291c" />
        <g stroke="#a89888" stroke-width="0.9" opacity="0.85">
            <line x1="7"  y1="58" x2="6"  y2="76" />
            <line x1="11" y1="58" x2="10.5" y2="76" />
            <line x1="15" y1="58" x2="15" y2="76" />
            <line x1="19" y1="58" x2="19.5" y2="76" />
            <line x1="23" y1="58" x2="24" y2="76" />
        </g>
        <g fill="#d8cfc0" stroke="#7a7065" stroke-width="0.4" opacity="0.9">
            <rect x="5.2"  y="65" width="2.2" height="7" rx="0.6" />
            <rect x="9.6"  y="67" width="2.2" height="6" rx="0.6" />
            <rect x="14.0" y="64" width="2.2" height="8" rx="0.6" />
            <rect x="18.4" y="67" width="2.2" height="6" rx="0.6" />
            <rect x="22.8" y="65" width="2.2" height="7" rx="0.6" />
        </g>
        <rect class="nixie-cage-back" x="3.5" y="13" width="23" height="46" rx="3" />
        <g stroke="#383634" stroke-width="1.25" stroke-linecap="round">
            <line x1="2.2"  y1="6.5" x2="2.2"  y2="76" />
            <line x1="27.8" y1="6.5" x2="27.8" y2="76" />
        </g>
        <g fill="#d4c7b4" stroke="#665a4e" stroke-width="0.5">
            <rect x="0.8"  y="14.5" width="2.8" height="2.4" rx="0.6" />
            <rect x="26.4" y="14.5" width="2.8" height="2.4" rx="0.6" />
            <rect x="0.8"  y="55.5" width="2.8" height="2.4" rx="0.6" />
            <rect x="26.4" y="55.5" width="2.8" height="2.4" rx="0.6" />
        </g>
        <g transform="translate(0, 3.5)">
            <path class="wire-cold" d="${NIXIE_PATHS["0"]}" />
            <path class="wire-cold" d="${NIXIE_PATHS["8"]}" />
            <path class="wire-cold" d="${NIXIE_PATHS["3"]}" />
            ${activeLayers}
        </g>
        <rect x="3.5" y="13" width="23" height="46" rx="3" fill="url(#nixieHexMesh)" />
    </svg>`;
}

// Wandelt einen Textstring in Röhren + Dezimalpunkte um
function buildNixieHtml(str) {
    let html = "";
    for (const ch of String(str)) {
        if (ch === ".") {
            html += `<div class="nixie-dot-wrap"><div class="nixie-dot"></div><div class="nixie-dot-stem"></div></div>`;
        } else {
            const isActive = (ch !== " ");
            html += `<div class="nixie-unit-wrap">
                <div class="nixie-tip"></div>
                <div class="nixie-tube${isActive ? " active" : ""}">${createTubeSvg(ch)}</div>
                <div class="nixie-base"></div>
                <div class="nixie-pins"></div>
            </div>`;
        }
    }
    return html;
}

// 1. Rendert eine Ganzzahl + optionales Messingschild rechts neben dem Sockel
function renderNixieInt(wrapId, value, digits, unit = "") {
    const container = document.getElementById(wrapId);
    if (!container) return;
    const num = Math.max(0, Math.round(parseFloat(value) || 0));
    const frontText = num.toString().padStart(digits, " ");
    const badgeHtml = unit ? `<span class="nixie-brass-unit">${unit}</span>` : "";

    container.innerHTML = `
        <div class="nixie-unit-group">
            <div class="nixie-board">
                <div class="nixie-row">${buildNixieHtml(frontText)}</div>
                <div class="nixie-chassis"></div>
            </div>
            ${badgeHtml}
        </div>`;
}

// 2. Rendert eine Dezimalzahl + optionales Messingschild rechts neben dem Sockel
function renderNixieFloat(wrapId, value, intDigits, decDigits, showMinus = true, unit = "") {
    const container = document.getElementById(wrapId);
    if (!container) return;
    const badgeHtml = unit ? `<span class="nixie-brass-unit">${unit}</span>` : "";
    const numVal = parseFloat(value);

    if (isNaN(numVal)) {
        const blank = " ".repeat(intDigits) + (decDigits > 0 ? "." + " ".repeat(decDigits) : "");
        container.innerHTML = `
            <div class="nixie-unit-group">
                <div class="nixie-board">
                    <div class="nixie-row">${buildNixieHtml(blank)}</div>
                    <div class="nixie-chassis"></div>
                </div>
                ${badgeHtml}
            </div>`;
        return;
    }

    const isNeg = showMinus && (numVal < -0.05);
    const absStr = Math.abs(numVal).toFixed(decDigits);
    const dotPos = absStr.indexOf(".");
    const vorRaw = (dotPos >= 0) ? absStr.substring(0, dotPos) : absStr;
    const nachRaw = (dotPos >= 0) ? absStr.substring(dotPos + 1) : "";

    // Minuszeichen direkt vor die Ziffern setzen und erst DANACH auf intDigits auffüllen:
    const vorMitMinus = (isNeg ? "-" : "") + vorRaw;
    const vor = vorMitMinus.padStart(intDigits, " ");
    const frontText = decDigits > 0 ? (vor + "." + nachRaw) : vor;

    container.innerHTML = `
        <div class="nixie-unit-group">
            <div class="nixie-board">
                <div class="nixie-row">${buildNixieHtml(frontText)}</div>
                <div class="nixie-chassis"></div>
            </div>
            ${badgeHtml}
        </div>`;
}


// 3. Rendert GPS-Koordinaten (2 Stellen vor dem Komma, 5 dahinter)
function renderNixieCoord(wrapId, value) {
    const container = document.getElementById(wrapId);
    if (!container) return;
    const numVal = parseFloat(value) || 0;
    const signChar = (numVal < 0) ? "-" : " ";
    const absStr = Math.abs(numVal).toFixed(5);
    const dotPos = absStr.indexOf(".");
    const vor = absStr.substring(0, dotPos).padStart(2, "0");
    const nach = absStr.substring(dotPos + 1).padEnd(5, "0");
    const frontText = signChar + vor + "." + nach;

    container.innerHTML = `<div class="nixie-board coord"><div class="nixie-row">${buildNixieHtml(frontText)}</div><div class="nixie-chassis"></div></div>`;
}
