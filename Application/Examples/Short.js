// A short extension without a website: one film that is free to share.
const mangayomiSources = [{ "name": "My extension" }];

class DefaultExtension extends MProvider {
    // For loading pages:
    //   const answer = await new Client().get(this.source.baseUrl + "/list");
    //   const page = new Document(answer.body);      // for HTML
    //   const data = JSON.parse(answer.body);        // for JSON
    //   page.select("div.item a").map(a => ({ name: a.text, link: a.getHref }));

    get supportsLatest() { return false; }

    // The titles on the first page of the catalog.
    async getPopular(page) {
        return {
            list: [{ name: "Big Buck Bunny", link: "bunny", imageUrl: "" }],
            hasNextPage: false
        };
    }

    async getLatestUpdates(page) { return this.getPopular(page); }

    async search(query, page, filters) {
        const all = await this.getPopular(page);
        all.list = all.list.filter(item => item.name.toLowerCase().includes(query.toLowerCase()));
        return all;
    }

    // One title. The link is the one from the list above.
    async getDetail(link) {
        return {
            description: "A short film by the Blender Foundation (CC BY 3.0).",
            status: 1, // 0 = ongoing, 1 = completed
            genre: ["Animation"],
            chapters: [{ name: "Episode 1", url: "https://archive.org/download/BigBuckBunny_124/Content/big_buck_bunny_720p_surround.mp4" }]
        };
    }

    // The streams of an episode. The url is the one from the episode.
    async getVideoList(url) {
        return [{ url: url, originalUrl: url, quality: "720p", headers: {} }];
    }

    getFilterList() { return []; }
    getSourcePreferences() { return []; }
}
