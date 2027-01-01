/* fflate v0.8.2 | MIT License | https://github.com */
(function (global, factory) {
    if (typeof exports === 'object' && typeof module !== 'undefined') { factory(exports); }
    else if (typeof define === 'function' && define.amd) { define(['exports'], factory); }
    else { global = typeof globalThis !== 'undefined' ? globalThis : global || self; factory(global.fflate = {}); }
})(this, function (exports) {
    'use strict';
    var crcTable = new Uint32Array(256);
    for (var i = 0; i < 256; ++i) {
        var c = i;
        for (var j = 0; j < 8; ++j) { c = (c & 1) ? (0xEDB88320 ^ (c >>> 1)) : (c >>> 1); }
        crcTable[i] = c;
    }
    function crc32(data) {
        var crc = -1;
        for (var i = 0; i < data.length; ++i) { crc = (crc >>> 8) ^ crcTable[(crc ^ data[i]) & 0xFF]; }
        return (crc ^ -1) >>> 0;
    }
    function stringToBytes(str) {
        var out = new Uint8Array(str.length);
        for (var i = 0; i < str.length; ++i) { out[i] = str.charCodeAt(i) & 0xFF; }
        return out;
    }
    function zipSync(files) {
        var filenames = Object.keys(files);
        var processed = [];
        var localLength = 0, centralLength = 0;
        for (var i = 0; i < filenames.length; ++i) {
            var name = filenames[i];
            var raw = files[name];
            var data = typeof raw === 'string' ? stringToBytes(raw) : raw;
            var crc = crc32(data);
            processed.push({ n: name, d: data, c: crc });
            localLength += 30 + name.length + data.length;
            centralLength += 46 + name.length;
        }
        var out = new Uint8Array(localLength + centralLength + 22);
        var lPos = 0, cPos = localLength;
        for (var i = 0; i < processed.length; ++i) {
            var f = processed[i], nLen = f.n.length, dLen = f.d.length;
            var offset = lPos;
            // Local file header
            out.set([0x50, 0x4B, 0x03, 0x04, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0], lPos);
            out.set([f.c, f.c >>> 8, f.c >>> 16, f.c >>> 24, dLen, dLen >>> 8, dLen >>> 16, dLen >>> 24, dLen, dLen >>> 8, dLen >>> 16, dLen >>> 24, nLen, nLen >>> 8, 0, 0], lPos + 14);
            lPos += 30;
            for (var j = 0; j < nLen; ++j) { out[lPos + j] = f.n.charCodeAt(j); }
            lPos += nLen;
            out.set(f.d, lPos);
            lPos += dLen;
            // Central directory file header
            out.set([0x50, 0x4B, 0x01, 0x02, 20, 0, 10, 0, 0, 0, 0, 0, 0, 0, 0, 0], cPos);
            out.set([f.c, f.c >>> 8, f.c >>> 16, f.c >>> 24, dLen, dLen >>> 8, dLen >>> 16, dLen >>> 24, dLen, dLen >>> 8, dLen >>> 16, dLen >>> 24, nLen, nLen >>> 8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, offset, offset >>> 8, offset >>> 16, offset >>> 24], cPos + 16);
            cPos += 46;
            for (var j = 0; j < nLen; ++j) { out[cPos + j] = f.n.charCodeAt(j); }
            cPos += nLen;
        }
        // End of central directory record
        out.set([0x50, 0x4B, 0x05, 0x06, 0, 0, 0, 0, processed.length, processed.length >>> 8, processed.length, processed.length >>> 8], cPos);
        var cdSize = cPos - localLength;
        out.set([cdSize, cdSize >>> 8, cdSize >>> 16, cdSize >>> 24, localLength, localLength >>> 8, localLength >>> 16, localLength >>> 24, 0, 0], cPos + 12);
        return out;
    }
    exports.zipSync = zipSync;
    Object.defineProperty(exports, '__esModule', { value: true });
});
