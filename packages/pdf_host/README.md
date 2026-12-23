# PDF worker sessions

**Trusted fixtures only.** This package requires a toolchain with worker sessions in
`std.exec`. A grant named `pdf` selects the worker. An Exec grant by itself gives
no confinement. Before accepting untrusted input, require Runtime enforcement and
an installed, digest-bound policy for the worker and its libraries, with the host
interpreter pinned separately. See the [worker requirements](../../pdf/PDFIUM.md).

## One document per task

* Give `pdf.open(tasks, exec, clock, deadline_ns, input, limits)` an absolute
  monotonic deadline including startup and idle time. It starts the worker
  with no arguments, environment entries or path, in the `work` directory
  of the `pdf` profile, with three pipes. Diagnostics are drained and discarded.
* `pdf.pages(doc)` borrows the page facts read at open. Number pages from one.
  `pdf.text(mut doc, page)` returns native text, Empty or Unmappable. Extraction
  failure is a separate refusal.
* `pdf.render(mut doc, page, scale, edges)` takes pixels per displayed point
  and an `image_core.image.Region` in percent. It returns an opaque white-backed
  raster and a transform from its pixels to original page points. See the
  [geometry and frame rules](../pdf/README.md). Widget pages return Forms.
* Keep `pdf.READER` with the source identity and selection as evidence. Each
  validated reply is usable at once. `pdf.finish(take doc)` reports how the
  worker ended. Success requires an observed zero exit and no session failure.
  Always finish on normal paths, including after a refusal.
* A session or protocol failure ends the document and clears its page view.
  A refused source read also ends it. No operation retries. Unconfirmed means
  the worker's exit was not observed within the cleanup bound. Starting another
  worker for that input requires a new budget.

## Limits

Count Open in the frame total. Request and reply budgets count all frame bodies,
including headers and refusals, excluding the four-byte prefixes. Before sending,
reserve room for the possible reply, including a 38-byte limit refusal. Open
requires room for at least one page (65 bytes). Text and page counts are capped
to fit. The session bounds individual incoming frames before allocation and
the document checks remaining bytes before decoding. Text bytes count returned
UTF-8 and pixels count returned rectangles. Visited bytes count worker reads,
including repeated reads. Budget errors report the remaining allowance and
the amount requested. Invalid local selections use no frames.

## Native checks on Linux

Run from the workspace root with the worker [built as described here](../../pdf/README.md)
at `target/pdf`. The test peer speaks only the small exchange used in the laws.
Keep all test profiles and binaries outside version control.

```bash
set -euo pipefail
mkdir -p target
hirsel build packages/pdf_host/peer -o target/pdf-peer
for image in pdf pdf-peer; do
    chmod 0555 "target/$image"
    printf 'exec_v1.Policy(profiles: [("pdf", Profile(image: "%s/target/%s", argv0: "pdf", args: [[]], env: [], dirs: [("work", "%s")]))])\n' \
        "$PWD" "$image" "$PWD" > "target/$image.hdata"
done
hirsel test packages/pdf_host --all -j 4 --test-timeout 300 \
    --grant Tasks --grant Clock --grant Fs \
    --grant 'Exec=target/pdf.hdata pdf' --grant 'Exec=target/pdf-peer.hdata pdf'
```

`page_text_and_region` consumes the page facts, text, a widget refusal and a
rotated region through the public calls. Its pixel checksum comes from the
[recorded full-page comparison](../../pdf/README.md). The other laws cover
cumulative limits, malformed replies, process failure and cleanup on the
real clock.
