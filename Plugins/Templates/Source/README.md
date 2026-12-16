# Source plugin template

A source plugin lets TempestPlayer search a site or server and play what it finds. This template is a small working example that uses the Internet Archive's public API.

TempestPlayer cannot load plugins yet (planned for Phase 9), and the plugin API may still change. Until then, run the plugin with Node.js:

```
node run.mjs search "san francisco"
node run.mjs streams <id from the search>
```

## Make your own

1. Copy this folder.
2. In `manifest.json`, change `id`, `name` and `description`. List every host you contact under `permissions.network`; all others are blocked.
3. In `main.js`, replace the bodies of `search`, `details` and `streams`. The comments describe what each one returns.

A plugin only gets the functions on `host`. It has no access to files, other programs, or other plugins.

Good candidates are services with an official API or your own server, such as Jellyfin, Plex, Navidrome or a podcast index. Follow the service's terms, and do not bypass DRM, logins or paywalls.
