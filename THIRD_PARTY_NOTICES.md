# Third-Party Notices

This project includes or depends on third-party software.

## FFmpeg
- Website: https://ffmpeg.org/
- License: FFmpeg is distributed under LGPL or GPL terms depending on how the binaries are built.

### Distribution note
When distributing packaged builds that include `ffmpeg.exe` and `ffprobe.exe`, you must comply with the license terms of the specific FFmpeg binaries you bundle.

At minimum:
- Include the applicable FFmpeg license text(s) with your distribution.
- Preserve required copyright and notice information.
- If your FFmpeg build is GPL-licensed, comply with GPL obligations for redistribution.
- If your FFmpeg build is LGPL-licensed, comply with LGPL obligations for redistribution.

The build script attempts to copy nearby FFmpeg license files into:
- `dist\BZPSP_Extractor\THIRD_PARTY\ffmpeg\`

If no license files are detected automatically, add them manually before redistributing.

## DragonFF
- Source location in this repo: `vendor/DragonFF`
- License file: `vendor/DragonFF/LICENSE`

## PortableKit
- Website: https://github.com/TeamGDB/PortableKit
- License: MIT
- Used by: `reverse_engineering/native`. PortableKit itself is not in this repository. The patches in `reverse_engineering/native/patches` change it and quote parts of its source, under this license:

```text
MIT License

Copyright (c) 2026 PSPRecomp contributors
Copyright (c) 2026 PortableKit contributors

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
```

Building `reverse_engineering/native` also fetches or uses SDL3 (zlib license), the Vulkan headers and loader (Apache 2.0) and FFmpeg (LGPL). None of them is in this repository. PortableKit's `docs/SOURCE_PROVENANCE.md` lists what goes into a finished program and under which licenses.
