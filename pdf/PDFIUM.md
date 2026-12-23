# PDFium for the Linux PDF worker

Use PDFium **161.0.8216.0**, [source and public headers](https://pdfium.googlesource.com/pdfium/+/5f9b5daac01fad24c0d6604d120922ce10a7b910/).
The same revision pins [DEPS](https://pdfium.googlesource.com/pdfium/+/5f9b5daac01fad24c0d6604d120922ce10a7b910/DEPS)
and the [licence](https://pdfium.googlesource.com/pdfium/+/5f9b5daac01fad24c0d6604d120922ce10a7b910/LICENSE).
Use the same build for the worker and reference renders.

## Static helper for Linux x86-64

Use the complete static archive with its own C++ runtime and linker. No
shared library, external font directory or additional read path is required.
The source revision pins the build tools and dependencies through DEPS.
Retain the source licences and all third-party notices for this
configuration. Include the C runtime and compiler runtime in any redistribution
review. This recipe is for local testing only.

[The Makefile](Makefile) fetches the sources at their pins, builds the archives
and links the worker. The recipe was checked with GCC 15.2. It needs Bash, GNU
make, Git, curl and Python 3. The sources and the build output take about 6 GB
in `target/pdfium/src`, which later links don't read. From the repository root:

```bash
make -f pdf/Makefile target/pdf
readelf -l -d target/pdf
sha256sum target/pdf
```

Check for no INTERP segment and no dynamic dependencies. Pin the verified
executable digest in the [launch settings and profile](../packages/pdf_host/README.md#linux-launch).
Builds on other systems need their own digest and checks.

## Shared-library verification for trusted replay

[The upstream builder](https://github.com/pypdfium2-team/pypdfium2/tree/36ca8c0b47893f80f827aba41713f42a3214ded4)
ships the library in the pypdfium2 5.16.0 manylinux 2.17 wheels. Only the worker
links `libpdfium.so` through the public C ABI. No Python runtime or bindings
are needed. The wheel metadata identifies `sourcebuild-toolchained` with
no optional flags. Both ELF files identify Clang and LLD 24 at
`7ba4f04e19704e79edaa8659836769fe7981c5ee`.

The recipe in `setupsrc/build_toolchained.py` syncs build 8216 with gclient.
`setupsrc/_build_helpers.py` changes the top-level GN target to a shared
library and exports the public API. GN generates a standalone release build
with component mode, PartitionAlloc, V8, XFA and Skia disabled. Ninja builds
`pdfium` for x64 or arm64. A rebuild requires fresh verification.

[The lock](pdfium.lock) has tab-separated architecture, wheel SHA-256,
library SHA-256 and wheel URL. From this directory use Bash to extract only
the library, provenance and notices to a fresh directory outside the checkout.
Keep the notices together. A failed check rejects the directory.

```bash
set -euo pipefail
out=$(mktemp -d)
while read -r arch wheel library url; do
    (
        mkdir "$out/$arch"
        cd "$out/$arch"
        curl -fsSL "$url" -o pdfium.whl
        echo "$wheel  pdfium.whl" | sha256sum -c -
        unzip -q pdfium.whl pypdfium2_raw/{libpdfium.so,version.json} \
            'pypdfium2-5.16.0.dist-info/licenses/BUILD_LICENSES/*'
        echo "$library  pypdfium2_raw/libpdfium.so" | sha256sum -c -
        cd pypdfium2-5.16.0.dist-info/licenses
        find BUILD_LICENSES -type f -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > sums
        echo '95dabc09b3193f186a8843672514ece60e448497af5706a41f7ea39b0b0b6c3b  sums' | sha256sum -c -
    )
done < pdfium.lock
printf '%s\n' "$out"
```

## Loading and confinement

Only use the shared objects for trusted tests. Both require `libpthread.so.0`,
`libm.so.6`, `libgcc_s.so.1`, `libc.so.6` and the target loader.
The launcher profile uses the static build above with an empty read list.

Allow no inherited environment, network, user files, scratch, external
fonts or subprocesses. Use only document fonts and built-in fonts.
Reject XFA at open. A document with ordinary AcroForm fields still permits
page facts and native page text. Refuse rendering a page with widgets as
`Forms` because the [page renderer](https://pdfium.googlesource.com/pdfium/+/5f9b5daac01fad24c0d6604d120922ce10a7b910/fpdfsdk/cpdfsdk_renderpage.cpp#80)
skips their appearances even with `FPDF_ANNOT`. Keep form filling, JavaScript,
XFA and extensions inactive. An exported stub such as `FPDF_LoadXFA` does
not indicate feature support.

## Redistribution

Keep the PDFium copyright, conditions and disclaimer (BSD three-clause)
and Apache 2.0 text. Retain the entire verified `BUILD_LICENSES` tree,
including shared texts referenced by `#include`, in distribution materials.
It covers multiple configurations. Symbols in both libraries identify
AGG 2.3, Abseil, Brotli, Dragonbox, fast_float, FreeType, HarfBuzz, Highway,
ICU, Little CMS, libjpeg-turbo, libyuv, OpenJPEG, zlib and LLVM libc++.
Keep the additional notices, including libpng, libtiff and simdutf, even
where the symbol table does not establish inclusion.

The 16 built-in Foxit font arrays match the [font sources](https://pdfium.googlesource.com/pdfium/+/5f9b5daac01fad24c0d6604d120922ce10a7b910/core/fxge/fontdata/chromefontdata/).
Their headers credit the PDFium Authors and Foxit Software Inc. (2014)
and refer to PDFium's BSD terms. No separate font pack is required.

Include these acknowledgments in the distribution documentation.

> This software is based in part on the work of the Independent JPEG Group.
>
> This software is based in part on the work of the FreeType Team.

Before redistribution, check the final image for additional notices and
source obligations, particularly glibc (LGPL) and libgcc (GPL with the
GCC Runtime Library Exception where applicable). The wheel's notices alone
do not establish redistribution rights for a deployment image.
