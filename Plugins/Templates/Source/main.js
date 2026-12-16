// TempestPlayer source plugin template.
//
// Export three functions: search, details and streams. Each receives `host`
// first and returns a Promise. Use .then() rather than async/await, because
// TempestPlayer's JavaScript engine may not support async functions.
//
// host.getJson(url)   fetches JSON from a host listed in manifest.json
// host.getText(url)   the same, but returns text
// host.log(message)   writes to the TempestPlayer log

const SITE = "https://archive.org";
const PAGE_SIZE = 20;

// Two collections of public-domain material.
const COLLECTIONS = "collection:(prelinger OR librivoxaudio)";

/** Resolves to { items: [{ id, title, kind, artworkUrl }], hasMore }. */
export function search(host, query, page) {
    // Quoting the text keeps it from being read as search syntax.
    const text = '"' + query.replace(/["\\]/g, " ") + '"';
    const url = SITE + "/advancedsearch.php?output=json"
        + "&q=" + encodeURIComponent(COLLECTIONS + " AND title:" + text)
        + "&fl[]=identifier&fl[]=title&fl[]=mediatype"
        + "&sort[]=" + encodeURIComponent("downloads desc")
        + "&rows=" + PAGE_SIZE + "&page=" + page;

    return host.getJson(url).then(result => ({
        items: result.response.docs.map(doc => ({
            id: doc.identifier,
            title: doc.title,
            kind: doc.mediatype === "audio" ? "audio" : "video",
            artworkUrl: SITE + "/services/img/" + encodeURIComponent(doc.identifier),
        })),
        hasMore: result.response.numFound > page * PAGE_SIZE,
    }));
}

/** Resolves to { id, title, description, year }. Unknown fields are null. */
export function details(host, id) {
    return getItem(host, id).then(item => ({
        id,
        title: item.metadata.title,
        description: stripHtml(first(item.metadata.description)),
        year: Number(String(first(item.metadata.date) || "").slice(0, 4)) || null,
    }));
}

/**
 * Resolves to a list of { type, url, label }, best choice first.
 *   type "direct": a media file or HLS/DASH stream that the player opens itself
 *   type "embed":  a page with the site's own player, shown in a web view
 */
export function streams(host, id) {
    return getItem(host, id).then(item => item.files
        .filter(file => /\.(mp4|mp3|ogv|flac)$/i.test(file.name) && file.private !== "true")
        .map(file => ({
            type: "direct",
            url: SITE + "/download/" + encodeURIComponent(id) + "/"
                + file.name.split("/").map(encodeURIComponent).join("/"),
            label: [file.title || file.name, Number(file.height) > 0 && file.height + "p", file.format]
                .filter(Boolean).join(" · "),
        })));
}

function getItem(host, id) {
    return host.getJson(SITE + "/metadata/" + encodeURIComponent(id)).then(item => {
        if (!item.metadata)
            throw new Error("Item not found: " + id);
        return item;
    });
}

// Archive fields hold either one value or a list.
function first(value) {
    return Array.isArray(value) ? value[0] : value;
}

function stripHtml(text) {
    return text ? text.replace(/<[^>]*>/g, " ").replace(/\s+/g, " ").trim() : null;
}
