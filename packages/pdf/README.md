# PDF worker frames

This package implements the request and reply bodies for the
[PDFium helper](../../pdf/README.md). It takes no grants. The helper is
currently for trusted fixtures only. There is no confined session API yet.

Use `frames.open_request` once. The result contains the request body and
an opaque `expected` value for `frames.decode(expected, reply_body)`.
For `frames.text_request`, pass the next sequential ID, the one-based page
and the actual page count from Open. The session owns the four-byte outer
length. Pass remaining payload bytes and remaining source visits on each call.
Check the reply cap before reading the body. A protocol error or a passing
answer ends the session. A visit refusal ends it too, as PDFium may have
recovered from a short read.

Open reports displayed point dimensions, rotation in clockwise quarter turns,
MediaBox and effective visible bounds in original page coordinates. No text
extraction or rendering occurs during Open. PDFium can parse page contents
while loading pages for their geometry. A text result distinguishes native
text, an empty page, missing Unicode mapping and extraction failure. Preserve
line endings and whitespace.

Run `hirsel test packages/pdf --all` from the workspace root. The laws check
the wire layout against hand-encoded fields, each cut of fixed-length replies,
trailing data, geometry, UTF-8, budget and error details. The
[replay workload](bench/main.hirsel) consumes recorded requests and actual
helper responses. See the helper instructions for the input order.
