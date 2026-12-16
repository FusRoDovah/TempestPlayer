# Third-party components

| Component | Version | Licence | Used as |
|---|---|---|---|
| Qt | 6.12.1 | LGPL-3.0 | DLLs |
| libmpv | git 9880c3f7a5 (after 0.42.0) | LGPL-2.1-or-later | DLL |
| FFmpeg and other libraries inside the libmpv DLL | see below | LGPL-3.0 and compatible | part of the libmpv DLL |
| SQLite | 3.53.4 | Public domain | DLL |
| TagLib | 2.3.1 | LGPL-2.1 or MPL-1.1 | DLL |

`third_party/mpv/render_d3d11.h` is copied from mpv and is under the ISC licence included in the file.

**Before any public release:** the libmpv package comes from <https://github.com/zhongfly/mpv-winbuild>, whose author does not guarantee the licensing. Build libmpv ourselves, list every library it contains, and include the full licence texts.
