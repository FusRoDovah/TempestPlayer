# Third-party components

| Component | Version | Licence | Used as |
|---|---|---|---|
| Qt | 6.12.1 | LGPL-3.0 | DLLs |
| libmpv | git 9880c3f7a5 (after 0.42.0) | LGPL-2.1-or-later | DLL |
| FFmpeg and other libraries inside the libmpv DLL | see below | LGPL-3.0 and compatible | part of the libmpv DLL |
| SQLite | 3.53.4 | Public domain | DLL |
| Space Grotesk, Space Mono | Google Fonts, Dec 2026 | OFL-1.1 | embedded fonts |
| Ubuntu | Google Fonts, Dec 2026 | Ubuntu Font Licence 1.0 | embedded font |
| Material Symbols Outlined | Dec 2026 | Apache-2.0 | embedded icon font |
| libwebp | part of Qt Image Formats 6.12.1 | BSD-3-Clause | inside Qt's WebP plugin |
| TagLib | 2.3.1 | LGPL-2.1 or MPL-1.1 | DLL |
| zlib | 1.3.2 | Zlib | DLL, used by TagLib |
| lexbor | 3.0.1 | Apache-2.0 | DLL, reads web pages for extensions |
| QuickJS-ng | 0.16.2 | MIT, with Unicode data under Unicode-3.0 | part of the program, runs extensions |
| libavif | 1.4.2 | BSD-2-Clause, parts Apache-2.0 | DLL, reads AVIF pictures |
| dav1d | 1.5.4 | BSD-2-Clause | DLL, decodes AVIF pictures for libavif |
| libyuv | 1916 | BSD-3-Clause | DLL, used by libavif |
| libjpeg-turbo | 3.2.0 | IJG, BSD-3-Clause and Zlib | DLL, used by libyuv |

## In the app for Android

Besides Qt, SQLite, lexbor, QuickJS-ng, libwebp and the fonts Space Grotesk, Ubuntu and Material Symbols from the table above:

| Component | Version | Licence | Used as |
|---|---|---|---|
| libmpv | v0.36.0-549-g78d43740f5, built by [media-kit](https://github.com/media-kit/libmpv-android-video-build) v1.1.11, variant "full" | LGPL-2.1-or-later | shared library |
| FFmpeg and other libraries inside it | see there | LGPL and compatible | part of the libmpv library |
| OpenSSL | 3, built by [KDAB](https://github.com/KDAB/android_openssl) | Apache-2.0 | shared libraries |

The headers in `third_party/mpv/android` are copied from mpv and are under the ISC licence included in the files.

`third_party/mpv/render_d3d11.h` is copied from mpv and is under the ISC licence included in the file.

The font licences are in `Presentation/Fonts/Licenses`, the LGPL and GPL texts in `third_party/licenses`. A packaged program has all of them in its `Licenses` folder.

**Before any public release:** the libmpv package comes from <https://github.com/zhongfly/mpv-winbuild>, whose author does not guarantee the licensing. Build libmpv ourselves, list every library it contains, and include the full licence texts.
