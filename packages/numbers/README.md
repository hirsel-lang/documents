# Numbers containers

`numbers.open(Single(take input), numbers.defaults())` reads a single ZIP file
from bytes. It needs no grants. It returns an owned container only after all
selected members pass ZIP, Snappy and wire validation. Use `PackageFolder`
when the source is a directory. The reader never follows paths.

The supported `fileFormatVersion` is `14.1.1`. A different value returns
`UnknownVersion(value)`. Missing metadata, a missing document, iWork
protection markers and package folders (including nested `Index.zip`)
have distinct errors. ZIP and property list errors retain their library
categories. This layer exposes records and does no calculation or rendering.

Members appear in ZIP order. Each chunk has its original offset at the
four-byte header, compressed size excluding the header, and decoded range.
All decoded ranges, including message bodies and length-delimited fields,
are half-open offsets into that member's `raw`. A record can cross any
number of chunks. Messages retain order, the type number, three version
components, and every top-level field in wire order. A span may contain
text, packed values, a nested message or opaque bytes. Unknown header
fields are skipped within the declared header. Duplicate object identifiers
and ambiguous required header fields are errors.

## Limits

Set ZIP and property list limits on `defaults().zip` and `defaults().metadata`.
The ZIP directory validates all declarations. Only the property list and
`Index/*.iwa` members are expanded. `usage.visited` counts the bytes returned
by these ZIP reads. `usage.raw_bytes` counts decoded IWA bytes separately.
The decoder charges chunks, declared raw bytes, messages and wire fields
across the entire file before allocating their results. Field counts include
archive and message headers. A packed version counts as one wire field.
The four IWA limits return `Limit(kind, allowed, asked)`.

## Checking the reader

Run `hirsel test packages/numbers --all` in the workspace.
`hirsel run packages/numbers/bench < input.numbers > records.bin` consumes
one complete file. It writes the version and usage counters followed by
every member name, chunk directory, decoded byte, record, message and field.
All integers are little-endian. Lengths, offsets, identifiers and counts
are 64 bits, message type, version components and field numbers are 32 bits,
and merge flags and wire types are single bytes. Field values use their
fixed width, a 64-bit unsigned value for varints or a pair of span offsets.

IWA framing and package metadata facts are credited to Jon Connell's
MIT-licensed format research.
