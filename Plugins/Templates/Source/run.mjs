// Runs a plugin from the command line, without TempestPlayer:
//
//   node run.mjs search "san francisco"
//   node run.mjs details <id>
//   node run.mjs streams <id>

import { readFile } from "node:fs/promises";

const folder = new URL("./", import.meta.url);
const manifest = JSON.parse(await readFile(new URL("manifest.json", folder), "utf8"));
const plugin = await import(new URL(manifest.entry, folder));

// Applies the manifest's network permission, as TempestPlayer will.
async function get(address) {
    const url = new URL(address);
    if (url.protocol !== "https:" || !manifest.permissions.network.includes(url.hostname))
        throw new Error(`Blocked: ${url.origin} is not listed in manifest.json`);
    const response = await fetch(url, { redirect: "error", signal: AbortSignal.timeout(20_000) });
    if (!response.ok)
        throw new Error(`HTTP ${response.status} from ${url.hostname}`);
    return response;
}

const host = {
    getJson: url => get(url).then(response => response.json()),
    getText: url => get(url).then(response => response.text()),
    log: message => console.error(`[${manifest.id}] ${message}`),
};

const [command, argument, page = "1"] = process.argv.slice(2);
if (!["search", "details", "streams"].includes(command) || !argument) {
    console.error("Usage: node run.mjs search <text> [page] | details <id> | streams <id>");
    process.exit(2);
}

try {
    const result = await plugin[command](host, argument, Number(page));
    console.log(JSON.stringify(result, null, 2));
} catch (error) {
    console.error(`${command} failed: ${error.message}`);
    process.exitCode = 1;
}
