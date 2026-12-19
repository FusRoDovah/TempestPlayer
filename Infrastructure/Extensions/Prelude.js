// What Mangayomi extensions expect to find: MProvider, Client, Document,
// Element, SharedPreferences and a few helpers. Runs before the extension.
// "host" holds the functions from ScriptRuntime.cpp.
(function (host, source) {
    "use strict";
    const provide = (name, value) =>
        Object.defineProperty(globalThis, name, { value, writable: true, configurable: true });

    const show = value => {
        if (typeof value === "string") return value;
        if (value instanceof Error) return String(value);
        try {
            const json = JSON.stringify(value);
            if (json !== undefined) return json;
        } catch (_) {}
        return String(value);
    };
    const log = (...values) => { host.log(values.map(show).join(" ")); };
    provide("console", { log, info: log, debug: log, warn: log, error: log });

    // --- Timers ---
    const timers = new Map();
    let lastTimer = 0;
    provide("setTimeout", (action, delay = 0, ...values) => {
        const id = ++lastTimer;
        timers.set(id, () => action(...values));
        host.startTimer(id, Number(delay) || 0);
        return id;
    });
    provide("clearTimeout", id => { timers.delete(id); });
    const fireTimer = id => {
        const action = timers.get(id);
        timers.delete(id);
        if (action) action();
    };

    // --- Text helpers, named after Kotlin's ---
    const extend = (name, value) =>
        Object.defineProperty(String.prototype, name, { value, writable: true, configurable: true });
    extend("substringAfter", function (pattern) {
        const at = this.indexOf(pattern);
        return at < 0 ? String(this) : this.substring(at + pattern.length);
    });
    extend("substringAfterLast", function (pattern) { return this.split(pattern).pop(); });
    extend("substringBefore", function (pattern) {
        const at = this.indexOf(pattern);
        return at < 0 ? String(this) : this.substring(0, at);
    });
    extend("substringBeforeLast", function (pattern) {
        const at = this.lastIndexOf(pattern);
        return at < 0 ? String(this) : this.substring(0, at);
    });
    extend("substringBetween", function (left, right) {
        const start = this.indexOf(left);
        if (start < 0) return "";
        const end = this.indexOf(right, start + left.length);
        return end < 0 ? "" : this.substring(start + left.length, end);
    });

    // --- Pages. A missing element is an Element whose values are empty. ---
    const element = node => new Element(node);
    const firstMatch = (text, pattern) => pattern.exec(text)?.[1] ?? "";
    const noXPath = () => { throw new Error("XPath is not supported by TempestPlayer"); };

    class PageNode {
        #node;
        constructor(node) { this.#node = node ?? null; }
        get text() { return host.text(this.#node); }
        get outerHtml() { return host.outerHtml(this.#node); }
        get children() { return host.children(this.#node).map(element); }
        select(selector) { return host.select(this.#node, String(selector), false).map(element); }
        selectFirst(selector) { return element(host.select(this.#node, String(selector), true)[0]); }
        getElementsByTagName(name) { return this.select(name); }
        getElementsByClassName(name) { return this.select("." + String(name).trim().split(/\s+/).join(".")); }
        attr(name) { return host.attribute(this.#node, String(name)) ?? ""; }
        hasAttr(name) { return host.attribute(this.#node, String(name)) !== null; }
        xpath() { noXPath(); }
        xpathFirst() { noXPath(); }

        get innerHtml() { return host.innerHtml(this.#node); }
        get localName() { return host.name(this.#node); }
        get parent() { return element(host.relative(this.#node, "parent")); }
        get nextElementSibling() { return element(host.relative(this.#node, "next")); }
        get previousElementSibling() { return element(host.relative(this.#node, "previous")); }
    }
    class Element extends PageNode {
        get className() { return this.attr("class"); }
        get namespaceUri() { return this.localName ? "http://www.w3.org/1999/xhtml" : ""; }
        get getSrc() { return firstMatch(this.outerHtml, /src="([^"]+)"/); }
        get getImg() { return firstMatch(this.outerHtml, /img="([^"]+)"/); }
        get getHref() { return firstMatch(this.outerHtml, /href="([^"]+)"/); }
        get getDataSrc() { return firstMatch(this.outerHtml, /data-src="([^"]+)"/); }
    }
    class Document extends PageNode {
        constructor(html) { super(host.parse(String(html ?? ""))); }
        get body() { return this.selectFirst("body"); }
        get head() { return this.selectFirst("head"); }
        get documentElement() { return this.selectFirst("html"); }
        getElementById(id) { return this.selectFirst('[id="' + String(id).replace(/["\\]/g, "\\$&") + '"]'); }
    }
    provide("Document", Document);
    provide("Element", Element);

    // --- Network ---
    const encodeForm = fields => Object.entries(fields)
        .map(([key, value]) => encodeURIComponent(key) + "=" + encodeURIComponent(String(value))).join("&");
    const plainHeaders = headers => {
        const result = {};
        for (const [key, value] of Object.entries(headers ?? {}))
            if (value !== undefined && value !== null) result[key] = String(value);
        return result;
    };
    class Client {
        constructor(options) { this.reqcopyWith = options; }
        #send(method, url, given, body) {
            const headers = plainHeaders(given);
            const typeName = Object.keys(headers).find(key => key.toLowerCase() === "content-type") ?? "Content-Type";
            let type = headers[typeName] ?? "";
            const isJson = type.includes("application/json");
            let content = null;
            if (typeof body === "string") {
                content = body;
                type ||= "text/plain; charset=utf-8";
            } else if (Array.isArray(body) && !isJson) {
                content = body; // Bytes
            } else if (body !== undefined && body !== null) {
                content = isJson ? JSON.stringify(body) : encodeForm(body);
                type ||= "application/x-www-form-urlencoded; charset=utf-8";
            }
            if (content !== null && type) headers[typeName] = type;
            return host.request(method, String(url), headers, content, this.reqcopyWith?.followRedirects !== false);
        }
        async head(url, headers) { return this.#send("HEAD", url, headers); }
        async get(url, headers) { return this.#send("GET", url, headers); }
        async post(url, headers, body) { return this.#send("POST", url, headers, body); }
        async put(url, headers, body) { return this.#send("PUT", url, headers, body); }
        async delete(url, headers, body) { return this.#send("DELETE", url, headers, body); }
        async patch(url, headers, body) { return this.#send("PATCH", url, headers, body); }
    }
    provide("Client", Client);

    // --- Settings: what the user chose, or else the extension's own default ---
    // The extension's class is no property of the global object.
    const extensionClass = () => (0, eval)("DefaultExtension");
    const defaultOf = entry => {
        const list = entry.listPreference;
        if (list) return list.entryValues?.[Math.max(0, list.valueIndex ?? 0)] ?? "";
        if (entry.multiSelectListPreference) return entry.multiSelectListPreference.values ?? [];
        if (entry.editTextPreference) return entry.editTextPreference.value ?? "";
        return (entry.checkBoxPreference ?? entry.switchPreferenceCompat)?.value ?? null;
    };
    let defaults = null;
    const readDefaults = () => {
        defaults = {}; // Also while reading, should the extension ask meanwhile.
        try {
            // Works from the constructor as well, before there is an extension.
            const blank = Object.create(extensionClass().prototype);
            for (const entry of blank.getSourcePreferences()) defaults[entry.key] = defaultOf(entry);
        } catch (_) {} // Has none.
    };
    class SharedPreferences {
        get(key) {
            const chosen = host.option(String(key));
            if (chosen !== undefined) return chosen;
            if (!defaults) readDefaults();
            return defaults[key] ?? null;
        }
        getString(key, otherwise) { return host.stored(String(key)) ?? otherwise; }
        setString(key, value) { host.store(String(key), String(value)); }
    }
    provide("SharedPreferences", SharedPreferences);

    // --- Codes ---
    provide("cryptoHandler", (text, iv, key, encrypt) => host.aes(String(text), String(iv), String(key), Boolean(encrypt)));
    provide("encryptAESCryptoJS", (text, password) => host.aesWithPassword(String(text), String(password), true));
    provide("decryptAESCryptoJS", (text, password) => host.aesWithPassword(String(text), String(password), false));

    // Dean Edwards' packer: eval(function(p,a,c,k,e,d){...}('code',base,count,'words'.split('|')...
    const unpack = code => {
        const match = /}\s*\(\s*'((?:[^'\\]|\\.)*)'\s*,\s*(\d+|\[\])\s*,\s*\d+\s*,\s*'((?:[^'\\]|\\.)*)'\.split\('\|'\)/s.exec(code);
        if (!match) return "";
        const words = match[3].split("|");
        const base = match[2] === "[]" ? 62 : Number(match[2]);
        const digits = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
        const number = word => [...word].reduce((sum, digit) => sum * base + digits.indexOf(digit), 0);
        return match[1].replace(/\\(['\\])/g, "$1").replace(/\b\w+\b/g, word => words[number(word)] || word);
    };
    provide("unpackJs", code => unpack(String(code)));
    provide("unpackJsAndCombine", code =>
        String(code).split(/(?=eval\(function\(p,a,c,k,e)/).map(unpack).filter(Boolean).join(" "));

    // --- Functions of Mangayomi that TempestPlayer does not have ---
    for (const name of ["evaluateJavascriptViaWebview", "createHlsProxyUrl", "deobfuscateJsPassword", "decryptAESGCM",
                        "parseDates", "parseEpub", "parseEpubChapter",
                        "sibnetExtractor", "myTvExtractor", "okruExtractor", "voeExtractor", "vidBomExtractor",
                        "streamlareExtractor", "sendVidExtractor", "yourUploadExtractor", "gogoCdnExtractor",
                        "doodExtractor", "streamTapeExtractor", "mp4UploadExtractor", "streamWishExtractor",
                        "filemoonExtractor", "quarkVideosExtractor", "ucVideosExtractor", "quarkFilesExtractor",
                        "ucFilesExtractor"])
        provide(name, () => { throw new Error(name + " is not supported by TempestPlayer"); });

    const missing = name => { throw new Error(name + " not implemented"); };
    provide("MProvider", class MProvider {
        get source() { return source; }
        get supportsLatest() { return true; }
        getHeaders() { missing("getHeaders"); }
        async getPopular() { missing("getPopular"); }
        async getLatestUpdates() { missing("getLatestUpdates"); }
        async search() { missing("search"); }
        async getDetail() { missing("getDetail"); }
        async getPageList() { missing("getPageList"); }
        async getVideoList() { missing("getVideoList"); }
        async getDanmaku() { return []; }
        async getHtmlContent() { missing("getHtmlContent"); }
        async cleanHtmlContent() { missing("cleanHtmlContent"); }
        getFilterList() { return []; }
        getSourcePreferences() { return []; }
    });

    // --- For ScriptRuntime.cpp ---
    let extension = null;
    const call = async (id, name, values) => {
        try {
            extension ??= new (extensionClass())();
            const member = extension[name];
            const result = await (typeof member === "function" ? member.apply(extension, JSON.parse(values)) : member);
            host.done(id, JSON.stringify(result) ?? "null", "");
        } catch (error) {
            if (error?.stack) host.log(String(error.stack));
            host.done(id, "null", String(error?.message ?? error) || "Unknown error");
        }
    };
    return [call, fireTimer];
})
