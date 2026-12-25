// A complete extension to start from. It shows every function TempestPlayer
// calls, and it works as it is: it lists public domain videos from the
// Internet Archive (archive.org), which allows this through its public API.
//
// Extensions are written in Mangayomi's format, so they also work there.
// TempestPlayer takes the name and the address of the site from the fields
// above the script; the script reads the address as this.source.baseUrl.

const mangayomiSources = [{
    "name": "My extension",
    "lang": "en",
    "baseUrl": "https://archive.org",
    "itemType": 1, // 1 = videos
    "version": "1.0.0"
}];

const PAGE_SIZE = 30;
const FORMATS = ["mp4", "m4v", "webm", "mkv", "ogv", "mov", "avi", "mpeg", "mpg"]; // Best first.
const formatOf = file => file.name.split(".").pop().toLowerCase();
const isVideo = file => FORMATS.includes(formatOf(file)) && file.private !== "true";

class DefaultExtension extends MProvider {
    constructor() {
        super();
        this.client = new Client();
    }

    // --- Helpers -------------------------------------------------------------

    // Asks the site for JSON. Requests may also send headers:
    //   this.client.get(url, { "Referer": this.source.baseUrl });
    //   this.client.post(url, headers, body);
    async getJson(path) {
        const answer = await this.client.get(this.source.baseUrl + path);
        if (answer.statusCode !== 200) throw new Error("The site answered with " + answer.statusCode);
        return JSON.parse(answer.body);
    }

    // For sites that only have HTML pages, read them with Document:
    //   const page = new Document((await this.client.get(url)).body);
    //   const list = page.select("div.item").map(item => ({
    //       name: item.selectFirst("h3").text,
    //       link: item.selectFirst("a").getHref,
    //       imageUrl: item.selectFirst("img").attr("src"),
    //   }));

    // What the user chose in the extension's settings, see getSourcePreferences.
    setting(key) {
        return new SharedPreferences().get(key);
    }

    // One page of titles. Each needs a name and a link; the link is what
    // getDetail gets later. imageUrl is the cover.
    async find(query, sort, page) {
        const { response } = await this.getJson("/advancedsearch.php?output=json"
            + "&fl[]=identifier&fl[]=title"
            + "&q=" + encodeURIComponent("collection:" + this.setting("collection") + " AND mediatype:movies" + query)
            + "&sort[]=" + encodeURIComponent(sort)
            + "&rows=" + PAGE_SIZE + "&page=" + page);
        return {
            list: response.docs.map(item => ({
                name: [item.title].flat()[0],
                link: item.identifier,
                imageUrl: this.source.baseUrl + "/services/img/" + encodeURIComponent(item.identifier),
            })),
            hasNextPage: response.numFound > page * PAGE_SIZE,
        };
    }

    // The files of a title, with their addresses.
    async files(id) {
        const { files } = await this.getJson("/metadata/" + encodeURIComponent(id));
        if (!files) throw new Error("This title is no longer available");
        const address = name => this.source.baseUrl + "/download/" + encodeURIComponent(id) + "/"
            + name.split("/").map(encodeURIComponent).join("/");
        return { files, address };
    }

    // --- What TempestPlayer calls --------------------------------------------

    // Whether the catalog offers "Latest".
    get supportsLatest() { return true; }

    // The first page of the catalog. page starts at 1.
    async getPopular(page) {
        return this.find("", "downloads desc", page);
    }

    async getLatestUpdates(page) {
        return this.find("", "addeddate desc", page);
    }

    // filters is always empty in TempestPlayer; use settings for choices.
    async search(query, page, filters) {
        // In quotation marks, so that it is not read as search syntax.
        return this.find(' AND title:"' + query.replace(/["\\]/g, " ") + '"', "downloads desc", page);
    }

    // One title. link is the one from the list. A title with one episode is
    // played as a film. Episode names like "Episode 3" give the number that
    // AniList, TempestTrack and Discord show.
    async getDetail(link) {
        const { metadata } = await this.getJson("/metadata/" + encodeURIComponent(link));
        if (!metadata) throw new Error("This title is no longer available");
        const { files } = await this.files(link);
        // Uploaded videos only; the site also offers smaller copies of each.
        // Some titles have the same film in several formats: one is enough.
        const uploaded = files.filter(file => file.source === "original" && isVideo(file));
        const count = format => uploaded.filter(file => formatOf(file) === format).length;
        const format = FORMATS.filter(count).sort((a, b) => count(b) - count(a))[0];
        const videos = uploaded.filter(file => formatOf(file) === format)
            .sort((a, b) => a.name.localeCompare(b.name, undefined, { numeric: true }));
        return {
            name: [metadata.title].flat()[0],
            imageUrl: this.source.baseUrl + "/services/img/" + encodeURIComponent(link),
            description: [metadata.description ?? ""].flat().join("\n").replace(/<[^>]+>/g, ""),
            author: [metadata.creator ?? ""].flat().join(", "),
            genre: [metadata.subject ?? []].flat().flatMap(subject => subject.split(/;\s*/)),
            status: 1, // 0 = ongoing, 1 = completed, 5 = unknown
            episodes: videos.map((file, index) => ({
                name: videos.length > 1 ? "Episode " + (index + 1) : [metadata.title].flat()[0],
                url: link + "/" + file.name, // What getVideoList gets.
                // dateUpload: String(Date.parse(metadata.addeddate)), // milliseconds, optional
            })),
        };
    }

    // The streams of an episode. url is the one from the episode. Each stream
    // may bring headers that the player sends, subtitles and audio tracks.
    async getVideoList(url) {
        const cut = url.indexOf("/");
        const id = url.slice(0, cut), name = url.slice(cut + 1);
        const { files, address } = await this.files(id);
        const base = name.replace(/\.[^.]+$/, "");
        const subtitles = files.filter(file => /\.(srt|vtt)$/i.test(file.name) && file.name.startsWith(base))
            // file is an address, or the subtitles themselves as SRT or WebVTT text.
            .map(file => ({ file: address(file.name), label: file.name }));
        const streams = files.filter(file => isVideo(file) && (file.name === name || file.original === name))
            .sort((a, b) => (Number(b.height) || 0) - (Number(a.height) || 0))
            .map(file => ({
                url: address(file.name),
                originalUrl: address(file.name),
                quality: Number(file.height) > 0 ? file.height + "p" : "Video",
                headers: {}, // For example { "Referer": this.source.baseUrl }
                subtitles,
                audios: [], // Separate audio tracks: { file, label }
            }));
        if (this.setting("small_first")) streams.reverse();
        return streams;
    }

    // Unused by TempestPlayer, but Mangayomi asks for it.
    getFilterList() { return []; }

    // The settings of the extension. TempestPlayer shows them at the extension.
    getSourcePreferences() {
        return [
            {
                key: "collection",
                listPreference: {
                    title: "Collection",
                    summary: "Which videos the catalog shows",
                    valueIndex: 0,
                    entries: ["Films of the Prelinger Archives", "Classic TV", "Animation and cartoons"],
                    entryValues: ["prelinger", "classic_tv", "animationandcartoons"],
                },
            },
            {
                key: "small_first",
                switchPreferenceCompat: { title: "Smallest picture first", summary: "For slow connections", value: false },
            },
        ];
    }
}
