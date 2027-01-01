// =========================================================================
// MECHANISCHES ZÄHLWERK MIT ECHTER VORWÄRTS-ROTATION (AUCH ÜBER DIE 0)
// =========================================================================

// 1. Walzenstreifen erweitern: 0-9, dann "-" (Index 10), dann " " (Index 11) + Wiederholung
function buildDrumStripHTML() {
    const items = ["0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "-", "&nbsp;"];
    const fullStrip = [...items, ...items];
    return fullStrip.map(val => `<div class="drum-digit">${val}</div>`).join("");
}

// 2. Jedes Zeichen außer "." wird als weiße Walze ("drum-wheel") gebaut
function updateDrumStructure(container, chars, unit) {
    const sig = chars.map(c => (c === "." ? "." : "W")).join("") + "|" + unit;
    if (container.dataset.drumSig === sig) return;

    container.dataset.drumSig = sig;
    let wheelsHtml = "";

    chars.forEach((ch) => {
        if (ch !== ".") {
            wheelsHtml += `
                <div class="drum-wheel" data-val="-1">
                    <div class="drum-strip" style="transform: translateY(0px);">
                        ${buildDrumStripHTML()}
                    </div>
                </div>
            `;
        } else {
            wheelsHtml += `<div class="drum-static drum-dot">.</div>`;
        }
    });

    container.innerHTML = `
        <div class="drum-housing">
            <div class="drum-window">${wheelsHtml}</div>
            ${unit ? `<div class="drum-unit-plate">${unit}</div>` : ""}
        </div>
    `;
}

// 3. Walzen exakt anhand der echten CSS-Zellenhöhe drehen
function animateDrumWheels(container, chars) {
    const wheelChars = chars.filter(ch => ch !== ".");
    const wheels = container.querySelectorAll(".drum-wheel");
    const totalPositions = 12; // 0..9 (10 Stück) + "-" (10) + " " (11)

    wheels.forEach((wheel, idx) => {
        const ch = wheelChars[idx];
        let target;
        if (ch === "-") {
            target = 10;
        } else if (ch === " ") {
            target = 11;
        } else {
            target = parseInt(ch, 10);
        }
        if (isNaN(target)) return;

        const strip = wheel.querySelector(".drum-strip");
        const firstDigit = strip.querySelector(".drum-digit");
        // Exakte Höhe einer Zelle aus dem CSS ermitteln (Fallback auf wheel.clientHeight)
        const stepPx = (firstDigit && firstDigit.offsetHeight > 0) 
            ? firstDigit.offsetHeight 
            : (wheel.clientHeight || 40);

        const prev = parseInt(wheel.dataset.val, 10);

        // Erster Aufbau: Direkt ohne Dreh-Animation auf den Startwert setzen
        if (isNaN(prev) || prev === -1) {
            strip.style.transition = "none";
            strip.style.transform = `translateY(-${target * stepPx}px)`;
            wheel.dataset.val = target;
            return;
        }

        if (prev === target) return;

        const steps = target >= prev ? (target - prev) : (totalPositions - prev + target);
        const destIndex = prev + steps;
        const duration = Math.min(0.85, Math.max(0.32, steps * 0.085));

        wheel.dataset.val = target;
        strip.style.transition = `transform ${duration.toFixed(2)}s cubic-bezier(0.22, 1, 0.36, 1)`;
        strip.style.transform = `translateY(-${destIndex * stepPx}px)`;

        if (destIndex >= totalPositions) {
            setTimeout(() => {
                if (Number(wheel.dataset.val) === target) {
                    strip.style.transition = "none";
                    strip.style.transform = `translateY(-${target * stepPx}px)`;
                }
            }, duration * 1000 + 30);
        }
    });
}

// 4. Ganzzahlen (z. B. Luftfeuchtigkeit) ebenfalls mit Leerzeichen statt führender Null
window.renderDrumInt = function (containerId, value, digits, unit = "") {
    const container = document.getElementById(containerId);
    if (!container) return;

    const num = Math.max(0, Math.round(parseFloat(value) || 0));
    const chars = Array.from(num.toString().padStart(digits, " "));

    updateDrumStructure(container, chars, unit);
    requestAnimationFrame(() => animateDrumWheels(container, chars));
};

// 5. Dezimalzahlen: Minus direkt vor die erste Ziffer, Rest mit Leerzeichen (" ") auf intDigits auffüllen
window.renderDrumFloat = function (containerId, value, intDigits, decDigits, unit = "") {
    const container = document.getElementById(containerId);
    if (!container) return;

    const numVal = parseFloat(value) || 0;
    const isNeg = numVal < -0.05;
    const parts = Math.abs(numVal).toFixed(decDigits).split(".");

    const intWithMinus = (isNeg ? "-" : "") + parts[0];
    const intPart = intWithMinus.padStart(intDigits, " ");
    const decPart = parts[1] || "";

    const chars = [];
    chars.push(...Array.from(intPart));
    if (decDigits > 0) {
        chars.push(".");
        chars.push(...Array.from(decPart));
    }

    updateDrumStructure(container, chars, unit);
    requestAnimationFrame(() => animateDrumWheels(container, chars));
};

// Zeichenvorrat für Text-Walzen (A-Z, 0-9, Sonderzeichen, Leerzeichen)
const TEXT_DRUM_CHARS = [
    " ", "A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
    "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z",
    "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "-", ".", "!", ":"
];

function buildTextDrumStripHTML() {
    const fullStrip = [...TEXT_DRUM_CHARS, ...TEXT_DRUM_CHARS];
    return fullStrip.map(val => `<div class="drum-digit">${val === " " ? "&nbsp;" : val}</div>`).join("");
}

// Ergänzung für schnelle Laufschrift in renderDrumText (optionaler 5. Parameter isTicker):
window.renderDrumText = function (containerOrId, text, totalLength = 12, align = "center", isTicker = false) {
    const container = (typeof containerOrId === "string")
        ? document.getElementById(containerOrId)
        : containerOrId;
    if (!container) return;

    let clean = String(text || "")
        .toUpperCase()
        .replace(/Ä/g, "AE").replace(/Ö/g, "OE").replace(/Ü/g, "UE").replace(/ß/g, "SS");

    if (align === "center") {
        clean = clean.slice(0, totalLength);
        const padTotal = Math.max(0, totalLength - clean.length);
        const padLeft = Math.floor(padTotal / 2);
        clean = " ".repeat(padLeft) + clean + " ".repeat(padTotal - padLeft);
    } else {
        clean = clean.padEnd(totalLength, " ").slice(0, totalLength);
    }

    const chars = Array.from(clean);
    const sig = `TEXT_${totalLength}`;

    if (container.dataset.drumSig !== sig) {
        container.dataset.drumSig = sig;
        let wheelsHtml = "";
        for (let i = 0; i < totalLength; i++) {
            wheelsHtml += `
                <div class="drum-wheel text-drum-wheel" data-val="-1">
                    <div class="drum-strip" style="transform: translateY(0px);">
                        ${buildTextDrumStripHTML()}
                    </div>
                </div>
            `;
        }
        container.innerHTML = `
            <div class="drum-housing" style="margin: 0 auto;">
                <div class="drum-window">${wheelsHtml}</div>
            </div>
        `;
    }

    const wheels = container.querySelectorAll(".drum-wheel");
    const totalPositions = TEXT_DRUM_CHARS.length;

    wheels.forEach((wheel, idx) => {
        const ch = chars[idx];
        let target = TEXT_DRUM_CHARS.indexOf(ch);
        if (target === -1) target = 0;

        const strip = wheel.querySelector(".drum-strip");
        const firstDigit = strip.querySelector(".drum-digit");
        const stepPx = (firstDigit && firstDigit.offsetHeight > 0)
            ? firstDigit.offsetHeight
            : (wheel.clientHeight || 32);

        const prev = parseInt(wheel.dataset.val, 10);

        if (isNaN(prev) || prev === -1) {
            strip.style.transition = "none";
            strip.style.transform = `translateY(-${target * stepPx}px)`;
            wheel.dataset.val = target;
            return;
        }

        if (prev === target) return;

        const steps = target >= prev ? (target - prev) : (totalPositions - prev + target);
        const destIndex = prev + steps;
        // Bei Laufschrift (isTicker = true) knackig ohne Zeitversatz drehen
        const duration = isTicker 
            ? 0.22 
            : Math.min(0.95, Math.max(0.35, steps * 0.035)) + (idx * 0.03);

        wheel.dataset.val = target;
        strip.style.transition = `transform ${duration.toFixed(2)}s cubic-bezier(0.22, 1, 0.36, 1)`;
        strip.style.transform = `translateY(-${destIndex * stepPx}px)`;

        if (destIndex >= totalPositions) {
            setTimeout(() => {
                if (Number(wheel.dataset.val) === target) {
                    strip.style.transition = "none";
                    strip.style.transform = `translateY(-${target * stepPx}px)`;
                }
            }, duration * 1000 + 25);
        }
    });
};


