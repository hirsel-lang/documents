# PDF worker sessions

This package requires worker sessions in `std.exec`. A grant named `pdf`
selects the image. An Exec grant alone gives no confinement.

## Linux launch

Use Linux x86-64 with kernel 6.2 or newer for untrusted PDFs. Refuse them
on macOS and older Linux. ARM64 qualification is still open. On Linux
x86-64 both modes passed page, text and render checks. An external observer
confirmed that cancellation, deadline expiry and host death stopped the
worker and launcher and left the work directory empty.

Use `pdf.launcher(Run, helper_path, digest)` with Landlock enabled.
Use `pdf.launcher(Verify, helper_path, digest)` when the operator supplies
the isolation. The operator must start the launcher inside the container
with the session pipes connected. Changing the mode alone provides no
isolation. The tested container ran the launcher as PID 1 in a new session
with no capabilities, a system call filter and a read-only root containing
only the execute-only launcher and the static helper.

Pass the absolute path and 32 raw SHA-256 bytes of the read-only
[static helper](../../pdf/PDFIUM.md). Pin the launcher as the profile image
and fix the arguments to the same literals at build and execution. For example,
with the trusted digest in `$digest` as 64 lowercase hex characters, generate
the host policy for `run` as follows. For `verify`, pin the operator's
container entry point, use the literal `verify` and name the helper by its
absolute path inside the container.

```bash
printf 'exec_v1.Policy(profiles: [("pdf", Profile(image: "/opt/pdf/hirsel-confine", argv0: "hirsel-confine", args: [[Lit("run"), Lit("--memory=268435456"), Lit("--cpu=10"), Lit("--files=16"), Lit("--sha256=%s"), Lit("--"), Lit("/opt/pdf/pdf")]], env: [], dirs: [("work", "/opt/pdf")]))])\n' "$digest" > target/launcher.hdata
```

The read list is empty. The defaults in `Launcher` are 256 MiB of address
space (`memory_bytes`), 10 CPU seconds across the entire session
(`cpu_seconds`) and 16 file descriptors (`files`). Change the settings and
profile together. These leave room over a measured 100.07 MiB peak and
0.245 CPU seconds for a 25 MiB fixture with two 4096 × 4096 renders.
That sample is not a worst case.

Every session starts with a [hello](../../pdf/README.md#version-1).
Only a valid yes permits sending a document to the normal entry point.
A no returns `NotConfined`. A missing or malformed answer, wrong version,
timeout or early exit ends the session. Before the first answer only,
exits 120, 121 and 122 mean `LauncherArguments`, `IsolationUnavailable`
and `HelperStart`. The helper checks the core dump limits and call filter
to detect a misconfigured launch. The operator must trust the launcher
and control the profile.

For trusted files only, `pdf.open_trusted_unconfined(tasks, exec, clock,
deadline_ns, input, limits)` starts the helper directly with no arguments
and **without isolation**. It still requires a valid hello. This is the
only mode available on macOS. No failure switches to this entry point.

## One document per task

* Give `pdf.open(tasks, exec, clock, deadline_ns, input, limits, config)` an absolute
  monotonic deadline including startup and idle time. It starts the launcher
  with the fixed arguments and no environment entries or path, in the `work` directory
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

Count hello and Open in the frame total. Request and reply budgets count all frame bodies,
including headers and refusals, excluding the four-byte prefixes. Before sending,
reserve room for the possible reply, including a 38-byte limit refusal. Hello costs 11 request and 21 reply bytes. Open
requires room for at least one page (65 more reply bytes). Text and page counts are capped
to fit. The session bounds individual incoming frames before allocation and
the document checks remaining bytes before decoding. Text bytes count returned
UTF-8 and pixels count returned rectangles. Visited bytes count worker reads,
including repeated reads. Budget errors report the remaining allowance and
the amount requested. Invalid local selections use no frames.

## Native checks on Linux

Run from the workspace root with the worker [built as described here](../../pdf/PDFIUM.md)
at `target/pdf`. The test peer stands in for both the launcher and the helper. Only this test
program accepts arbitrary arguments.
Keep all test profiles and binaries outside version control.

```bash
set -euo pipefail
mkdir -p target
hirsel build packages/pdf_host/peer -o target/pdf-peer
for image in pdf pdf-peer; do
    chmod 0555 "target/$image"
    args='[[]]'
    if [[ $image == pdf-peer ]]; then args='[[], [Rest]]'; fi
    printf 'exec_v1.Policy(profiles: [("pdf", Profile(image: "%s/target/%s", argv0: "pdf", args: %s, env: [], dirs: [("work", "%s")]))])\n' \
        "$PWD" "$image" "$args" "$PWD" > "target/$image.hdata"
done
hirsel test packages/pdf_host --all -j 4 --test-timeout 300 \
    --grant Tasks --grant Clock --grant Fs \
    --grant 'Exec=target/pdf.hdata pdf' --grant 'Exec=target/pdf-peer.hdata pdf'
```

`page_text_and_region` consumes the page facts, text, a widget refusal and a
rotated region through the public calls. Its pixel checksum comes from the
[recorded full-page comparison](../../pdf/README.md). The other laws cover
cumulative limits, malformed replies, process failure and cleanup on the
real clock. The peer checks the literal arguments and probes stdin before
answering yes. On a refusal it expects EOF with no intervening bytes.

## Session workload

Use only trusted fixtures. With the same read-only worker and local test
policy as above, build and run from the workspace root on Linux x86-64.

```bash
hirsel build packages/pdf_host/bench --release --json \
    --grant Args --grant Stdin --grant Stdout --grant Stderr --grant Clock --grant Tasks \
    --grant 'Exec=target/pdf.hdata pdf' -o target/reader > target/reader.json
target/reader '--hirsel-exec=target/pdf.hdata pdf' open < sample.pdf > facts.bin
```

The benchmark takes one raw PDF on stdin (up to 512 KiB, 40 pages).
It writes complete results to stdout and work counters to stderr.
The dependency lists Net because the session receives from pipes through
the shared stream primitive. There is no network grant.

* `open` emits the count and all page facts in the Open reply format.
* `text` and `warm-text` emit the last page's mapped UTF-8. The warm
  interval starts after opening. Both expect a nonempty mapped page.
* `session` and `restart` concatenate mapped UTF-8 in page order.
  The latter closes and opens a new worker for each successive page.
* Use a 600 by 800 point page for the following selectors. `page` emits
  the first page at scale 1. `region` emits the central half of each axis
  at scale 2. `cut` produces the same rectangle from a full scale 2 render.
  `preview` emits the page then the region. `repeat` emits the region twice.
  Each result is 600 by 800 pixels of row-major RGBA.

First output records when the first complete result is ready. The operation
interval includes writing the bytes and excludes the final worker shutdown.
Whole-process counters include startup and shutdown. For comparison use
the same PDFium build and call the worker functions directly in a separate
native program with the same page selection, tile grid and output format.
