// Films from the Prelinger Archives on the Internet Archive, which are in the
// public domain. An example of an extension in Mangayomi's format.

const mangayomiSources = [{
    "name": "Internet Archive",
    "lang": "en",
    "baseUrl": "https://archive.org",
    "itemType": 1,
    "version": "1.0.0"
}];

const COLLECTION = "collection:prelinger AND mediatype:movies";
const PAGE_SIZE = 30;

class DefaultExtension extends MProvider {
    constructor() {
        super();
        this.client = new Client();
    }

    async getJson(path) {
        const response = await this.client.get(this.source.baseUrl + path);
        if (response.statusCode !== 200) throw new Error("archive.org answered with " + response.statusCode);
        return JSON.parse(response.body);
    }

    async find(query, sort, page) {
        const { response } = await this.getJson("/advancedsearch.php?output=json&fl[]=identifier&fl[]=title"
            + "&q=" + encodeURIComponent(query) + "&sort[]=" + encodeURIComponent(sort)
            + "&rows=" + PAGE_SIZE + "&page=" + page);
        return {
            list: response.docs.map(film => ({
                name: film.title,
                link: film.identifier,
                imageUrl: this.source.baseUrl + "/services/img/" + encodeURIComponent(film.identifier),
            })),
            hasNextPage: response.numFound > page * PAGE_SIZE,
        };
    }

    async getPopular(page) { return this.find(COLLECTION, "downloads desc", page); }
    async getLatestUpdates(page) { return this.find(COLLECTION, "addeddate desc", page); }
    async search(query, page, filters) {
        // In quotation marks, so that it is not read as search syntax.
        return this.find(COLLECTION + ' AND title:"' + query.replace(/["\\]/g, " ") + '"', "downloads desc", page);
    }

    async getDetail(id) {
        const { metadata } = await this.getJson("/metadata/" + encodeURIComponent(id));
        if (!metadata) throw new Error("This film is no longer available");
        const description = [metadata.description ?? ""].flat().join("\n");
        return {
            name: metadata.title,
            description: new Document(description.replace(/<br\s*\/?>/gi, "\n")).body.text.trim(),
            author: [metadata.creator ?? ""].flat().join(", "),
            genre: [metadata.subject ?? []].flat().flatMap(subject => subject.split(/;\s*/)),
            status: 1,
            episodes: [{ name: metadata.title, url: id }],
        };
    }

    async getVideoList(id) {
        const { files } = await this.getJson("/metadata/" + encodeURIComponent(id));
        const address = name => this.source.baseUrl + "/download/" + encodeURIComponent(id) + "/"
            + name.split("/").map(encodeURIComponent).join("/");
        const subtitles = files.filter(file => /\.(srt|vtt)$/i.test(file.name) && Number(file.size) > 0)
            .map(file => ({ file: address(file.name), label: file.name }));
        const videos = files.filter(file => /\.(mp4|ogv|mpe?g|mkv)$/i.test(file.name) && file.private !== "true")
            .sort((a, b) => (Number(b.height) || 0) - (Number(a.height) || 0))
            .map(file => ({
                url: address(file.name),
                originalUrl: address(file.name),
                quality: [Number(file.height) > 0 ? file.height + "p" : "", file.format].filter(Boolean).join(" "),
                subtitles,
            }));
        if (new SharedPreferences().get("small_first")) videos.reverse();
        return videos;
    }

    getSourcePreferences() {
        return [{
            key: "small_first",
            switchPreferenceCompat: { title: "Smallest picture first", summary: "For slow connections.", value: false },
        }];
    }
}
