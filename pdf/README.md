# PDFium page and text helper

For trusted test inputs only. The test binary runs without confinement.
No production host API or renderer is included. This single-threaded helper
uses stdin and stdout only for framed data, disables default font paths and
does not initialize a form environment. It uses the library in
[PDFIUM.md](PDFIUM.md). An installed confined profile will require Linux 6.2
or newer, a separate host interpreter pin and the complete library closure
under the installation directory. The test path below is only for local use.

## Build and replay on Linux

Run the verification and extraction in PDFIUM.md first. From the repository
root, set `lib` to the absolute directory containing the verified
`libpdfium.so` for the host. Fetch the matching public headers outside the
repository. Use Bash with the shared Hirsel kit.

```bash
set -euo pipefail
tmp=$(mktemp -d)
rev=5f9b5daac01fad24c0d6604d120922ce10a7b910
for h in fpdfview fpdf_edit fpdf_formfill fpdf_text fpdf_transformpage; do
    curl -fsSL "https://pdfium.googlesource.com/pdfium/+/$rev/public/$h.h?format=TEXT" |
        base64 -d > "$tmp/$h.h"
done
cc -std=c11 -O2 -Wall -Wextra -Werror -I"$tmp" pdf/frames.c pdf/worker.c \
    -L"$lib" -lpdfium -Wl,-z,defs,--disable-new-dtags,-rpath,"$lib" -o "$tmp/pdf"
hirsel build packages/pdf/bench --release -o "$tmp/replay"
for case in facts badmap subset damaged protected xfa; do
    xxd -r -p "pdf/records/$case.hex" > "$tmp/$case.in"
    cat "$tmp/$case.in"
    "$tmp/pdf" < "$tmp/$case.in"
done > "$tmp/transcript"
"$tmp/replay" < "$tmp/transcript"
```

The workload checks both sides of each exchange and reports total bytes
visited. All six request streams are original synthetic fixtures. The first
uses an inherited MediaBox, negative origin, smaller CropBox, quarter turn,
a WinAnsi euro sign and an empty second page. The five text requests exercise
both pages, a missing page, a one-byte short budget and a retry at the exact
eight-byte limit. The second fixture has no mapping for the glyph. The third
uses an original one-glyph Type 3 font drawn as a rectangle, with U+1F600
encoded as two UTF-16 units. Remaining cases check damaged input, standard
password protection and XFA. No external fonts or sample documents are needed.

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
u32 body length, then version 1, codec 1, operation (one byte each) and u64
ID starting at 1. Send one request and read one reply at a time. Close stdin
at a frame boundary to finish. A truncated frame, invalid length, repeated
Open, invalid ID or unsupported operation terminates the helper with failure.

* Requests add a u64 remaining source-read budget. Each successful PDFium
  block read counts, including rereads. Open (1) adds a u32 page limit and
  the PDF bytes. Text (2) adds a u32 page and u64 UTF-8 byte limit. The body
  encoder caps input at 25 MiB, pages at 65,536 and text at 16 MiB per call.
  These ceilings also bound the helper's frame allocations. PDFium's internal
  resource use needs separate enforcement.
* Replies echo the header, then u8 status and u64 bytes visited. Success (0)
  contains a u32 count and 41 bytes per page for Open. Each page has two
  displayed dimensions, a u8 rotation, then media and visible rectangles
  (left, bottom, right, top). Text has tag 0 and nonempty UTF-8, tag 1 alone
  for empty, or tag 2 alone if mapping is unavailable. A zero character count
  with text objects is treated as unmappable. Nested form objects are checked
  to depth 64, beyond which extraction fails.
* Final (1) and passing (2) errors carry the reason and any details defined
  in [frames.h](frames.h) and checked by the [decoder](../packages/pdf/frames.hirsel).
  Limit details give the budget, allowance and first amount that would exceed
  it. A missing page includes the requested number and actual count.
  Encrypted documents, including ones opening with an empty password, and
  XFA are refused at Open. Ordinary AcroForm permits geometry and native text.
