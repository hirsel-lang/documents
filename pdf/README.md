# PDFium page, text and rendering helper

For untrusted PDFs use the [isolated session host](../packages/pdf_host/README.md#linux-launch).
Direct invocation is for trusted inputs only. This single-threaded helper uses stdin
and stdout only for framed data, disables default font paths and does not
initialize a form environment. See [PDFIUM.md](PDFIUM.md) for static linking.
The shared-library replay below is a local, unconfined test.

## Build and replay on Linux

Run the shared-library verification and extraction in PDFIUM.md first. From the repository
root, set `lib` to the absolute directory containing the verified
`libpdfium.so` for the host. Fetch the matching public headers outside the
repository. Use Bash with the shared Hirsel kit.

```bash
set -euo pipefail
tmp=$(mktemp -d)
rev=5f9b5daac01fad24c0d6604d120922ce10a7b910
for h in fpdfview fpdf_annot fpdf_edit fpdf_formfill fpdf_progressive fpdf_text fpdf_transformpage; do
    curl -fsSL "https://pdfium.googlesource.com/pdfium/+/$rev/public/$h.h?format=TEXT" |
        base64 -d > "$tmp/$h.h"
done
cc -std=c11 -O2 -Wall -Wextra -Werror -I"$tmp" pdf/frames.c pdf/worker.c \
    -L"$lib" -lpdfium -Wl,-z,defs,--disable-new-dtags,-rpath,"$lib" -o "$tmp/pdf"
hirsel build packages/pdf/bench --release -o "$tmp/replay"
for case in facts badmap subset damaged protected xfa color; do
    xxd -r -p "pdf/records/$case.hex" > "$tmp/$case.in"
    cat "$tmp/$case.in"
    "$tmp/pdf" < "$tmp/$case.in"
done > "$tmp/transcript"
"$tmp/replay" < "$tmp/transcript"
```

The workload checks both sides of each exchange and reports total bytes
visited. All seven request streams are original synthetic fixtures. The first
uses an inherited MediaBox, negative origin, smaller CropBox, quarter turn,
a WinAnsi euro sign and an empty second page. The five text requests exercise
both pages, a missing page, a one-byte short budget and a retry at the exact
eight-byte limit. The second fixture has no mapping for the glyph. The third
uses an original one-glyph Type 3 font drawn as a rectangle, with U+1F600
encoded as two UTF-16 units. The next three cases check damaged input, standard
password protection and XFA. No external fonts or sample documents are needed.

The last case renders five pages at 1.5 pixels per point. It checks full
RGBA checksums, then compares every byte of each smaller view to the same
rectangle in the full page, with zero tolerance. Four pages have identical
bands under different rotations. A fifth rendering cuts through text and
a diagonal stroke. A widget on another page must produce `Forms`.

To independently check the bands, extract the document and use Poppler.

```bash
head -c -649 "$tmp/color.in" | tail -c +28 > "$tmp/bands.pdf"
pdftoppm -f 1 -l 4 -cropbox -r 108 -png "$tmp/bands.pdf" "$tmp/bands"
```

The first page is 450 by 300 with 150-pixel bands of red, half-opacity blue
on white and white. Each following page adds a clockwise quarter turn.
Poppler 24.02.0 and the pinned PDFium agree exactly except for the red and
green channels of the blue band. Allow one level there because the two
renderers round half opacity differently (127 versus 128).

For a negative framing check, cut the last byte of a text request. The
helper must exit unsuccessfully without replying to the partial request.
A complete refusal such as Protected is a normal reply and clean exit.

```bash
head -c -1 "$tmp/facts.in" > "$tmp/short"
if "$tmp/pdf" < "$tmp/short" > "$tmp/partial"; then exit 1; fi
head -c -35 "$tmp/facts.in" > "$tmp/complete"
"$tmp/pdf" < "$tmp/complete" > "$tmp/prior"
cmp "$tmp/prior" "$tmp/partial"
```

## Version 1

All integers and binary32 floats use big-endian byte order. Each frame has a
u32 body length, then version 1, codec, operation (one byte each) and u64 ID.

The first request is the shared hello. Codec, operation and ID are all zero
with no payload (11 bytes). The reply echoes that header with zero status,
zero visits and one byte (21 bytes total). On Linux the helper answers 1
only when both core dump limits are one byte and the call filter refuses
both setting those same limits and creating a TCP socket. Both launcher
modes enforce these conditions. Otherwise it answers 0. No other answer
is valid. The helper reserves exit codes 120 through 122 for launch failures.

Document requests use codec 1 and IDs starting at 1. Send one request and read one reply at a time. Close stdin
at a frame boundary to finish. A truncated frame, invalid length, repeated
Open, invalid ID or unsupported operation terminates the helper with failure.

* Requests add a u64 remaining source-read budget. Each successful PDFium
  block read counts, including rereads. Open (1) adds a u32 page limit and
  the PDF bytes. Text (2) adds a u32 page and u64 UTF-8 byte limit. The body
  encoder caps input at 25 MiB, pages at 65,536 and text at 16 MiB per call.
  Render (3) adds seven u32 values (page, displayed width and height, x, y,
  width, height) and a u64 pixel allowance. The displayed axes are at most
  65,535 each. The requested rectangle must fit and contain 1 to 16,777,216
  pixels. These ceilings also bound the helper's frame allocations. PDFium's internal
  resource use needs separate enforcement.
* Replies echo the header, then u8 status and u64 bytes visited. Success (0)
  contains a u32 count and 41 bytes per page for Open. Each page has two
  displayed dimensions, a u8 rotation, then media and visible rectangles
  (left, bottom, right, top). Text has tag 0 and nonempty UTF-8, tag 1 alone
  for empty, or tag 2 alone if mapping is unavailable. A zero character count
  with text objects is treated as unmappable. Nested form objects are checked
  to depth 64, beyond which extraction fails. Render returns tightly packed,
  opaque top-down RGBA8 on white. A page with a widget returns `Forms`.
* Final (1) and passing (2) errors carry the reason and any details defined
  in [frames.h](frames.h) and checked by the [decoder](../packages/pdf/frames.hirsel).
  Limit details give the budget, allowance and first amount that would exceed
  it. A missing page includes the requested number and actual count.
  Encrypted documents, including ones opening with an empty password, and
  XFA are refused at Open. Ordinary AcroForm permits geometry and native text.

## Rendering

Both views use the same grid anchored to the displayed page. Cutting a glyph
at a different device boundary can change the pixels PDFium paints. Each
256 by 256 tile has a 16-pixel guard on each side so the rasterizer sees the
same neighbours for a given pixel. The helper visits only tiles intersecting
the requested half-open rectangle. It uses one fixed 324 KiB scratch buffer
and allocates four output bytes per requested pixel, with no full-page
intermediate. PDFium uses its default screen settings with `FPDF_ANNOT`,
no additional rotation, the document CropBox and its intrinsic rotation.
