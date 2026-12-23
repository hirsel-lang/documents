# PDF worker frames

This package implements the request and reply bodies for the
[PDFium helper](../../pdf/README.md). It takes no grants. The helper is
currently for trusted fixtures only. See the [session API](../pdf_host/README.md).

Send `frames.hello_request()` first and check `frames.hello_answer(body)`.
Only an explicit trusted session may proceed on a valid false.
Use `frames.open_request` once after that. The result contains the request body and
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

For `frames.render_request`, pass the pages from Open, a positive scale
in pixels per point and an `image_core.image.Region` in displayed percent.
Use (0, 0, 100, 100) for the full page. Full dimensions round up. Starts
round down and ends round up. The pixel budget applies to the selected
rectangle. Pass remaining request and reply bytes excluding the outer lengths.
The request needs 55 bytes and a successful reply needs 20 plus four bytes
per pixel. The session must still bound error replies before allocation.

`Painted` contains an `image_core.image.Rendered`. Use
`image_core.image.source_area` with its transform and a rectangle in raster
pixels to recover edges in original page points (y increases upwards).
A widget on the requested page refuses that render as `Forms`.

Run `hirsel test packages/pdf --all` from the workspace root. The laws check
the wire layout against hand-encoded fields, each cut of fixed-length replies,
trailing data, geometry, UTF-8, budget and error details. The
[replay workload](bench/main.hirsel) consumes recorded requests and actual
helper responses. See the helper instructions for the input order.
