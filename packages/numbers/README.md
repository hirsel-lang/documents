# Numbers tables and containers

`numbers.open(Single(take input), numbers.defaults())` reads a single ZIP file
from bytes. It needs no grants. It returns an owned container only after all
selected members pass ZIP, Snappy and wire validation. Use `PackageFolder`
when the source is a directory. The reader never follows paths.

Both the container and the book carry the original `version` and a
`version_verified` flag. The following file versions have been checked.

* 11.0.3, 11.1.2, 11.2.9, 12.0.8, 12.1.1, 12.2.8
* 13.0.2, 13.1.2, 13.2.1, 14.1.1, 14.2.2, 14.4.1
* 26.0.0, 26.1.0, 26.3.1, 26.4.0, 27.0.1

Other modern versions report `version_verified == false` (not verified).
The reader checks the records it uses. `UnsupportedRecord(kind)` and
`UnsupportedField(kind, field)` identify unsupported structures that
affect the selection. Unrelated metadata is ignored. File versions before
5 and invalid major numbers return `UnknownVersion(value)`. Pre-BNC
tiles return `LegacyTile`.

Missing metadata, a missing document, iWork protection markers and
package folders have distinct errors. A single embedded `Index.zip` is
supported with outer metadata. Both directories spend the same entry
and expanded-byte caps, and nesting consumes one depth level. When the
input contains the name `Index.zip`, half the step allowance is reserved
for the inner directory. Mixed inline and embedded indexes are refused.
No other nested ZIP is opened. ZIP and property list errors retain their
library categories.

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

## Reading tables

`numbers.tables(Single(take input), numbers.defaults())` opens a sparse
index. Enumerate `book.sheets` and `book.tables`. Each table has a grid,
row count and column count. Use the zero-based sheet index and the table
index within that sheet, in file order. Names can repeat. The sheet has
no shared cell grid. For example, read the first table with
`numbers.read(mut book, 0, 0, workbook.area("A1:C3")?)`, handling the
address error separately.

The returned workbook selection includes every address in row-major
order. A missing slot is absent, a stored empty cell is blank and a merged
follower carries no copy of its anchor. Merges intersecting the selection
retain their full bounds. Hidden row and column numbers are one-based
and clipped to the selected area. The table index reads version 5 cells
from narrow and wide rows. An offset past the last column must be an
unused slot. Empty rows can be omitted. Tile positions and references
must be unique and agree with any populated row tree. The row count
counts stored rows. A nonzero tile cell total must match their sum.
Merges come from the packed region map or the table merge owner, using
absolute ranges or pairs of absolute endpoints. No expression is run.
A form view does not add another worksheet. Charts are skipped, including
charts with updates. Missing structural objects, broken offsets and
invalid tables fail at open. Malformed coordinates, a missing table and
a rectangle past the table edge are distinct errors.

Formatted strings return plain text, including line breaks, link labels
and list items in order. Decorations and link destinations are omitted.
Unknown cell layouts and missing string keys produce a local
`Literal(ErrorValue(reason))` paired with `Unsupported(reason)` at the
cell address. The reason includes the storage version, kind and flags
or the missing key. Workbook errors retain their own formula-error label.
A read reserves 160 value bytes for both copies of each diagnostic.

Numeric and currency cells preserve their original 16 bytes as
`Encoded("numbers.decimal128", data)`. Use `numbers.decimal(number)`
for exact decimal text. Durations use `numbers.seconds.f64le`, an
eight-byte binary count of seconds. Dates count seconds from 2001-01-01
and yield ISO civil text rounded to nanoseconds, without a zone.
Formula IDs are table-local shared indices. The cached result can be
missing, blank or a value, including an error with its stored ID when
available. No evaluation or formula reconstruction occurs. Style and
format IDs are local to the table. Where several are present, the cell
type selects the applicable ID. They have no Excel built-in meaning.
Explicit formats report `Unsupported("Numbers format")`. For general
values and formula caches the reader uses `workbook.render`, passing
a separate decimal lexeme for numeric cells. The encoded original is
unchanged. Missing caches, blanks, absent cells and merged followers
are unformatted.

`book.visited` charges expanded ZIP input once. Indexed reads report zero
additional visited bytes. Nested wire fields share the container field
limit. Four further limits apply cumulatively:

* `index_entries` counts indexed records, sheets, tables, strings, tiles,
  rows, stored cells, hidden indices and merges.
* `value_bytes` covers names, strings, displays, reasons and binary payloads in the index
  and returned copies. Reserve 30 bytes per date and 24 per error label.
* `selected_cells` counts every selected address, including empty ones.
* `work` covers referenced fields, row slots, merge comparisons and
  selection visits to cells, metadata and intersecting merged positions.

A read checks the whole request before reserving output. A refused read
leaves the book unchanged.

Store `revision()` with a stored selection and read the file again when it differs.
It joins this reader's own version and `workbook.revision()`.

## Checking the reader

Run `hirsel test packages/numbers --all` in the workspace.
`hirsel run packages/numbers/bench < input.numbers > records.bin` consumes
one complete file. It writes the version and usage counters followed by
every member name, chunk directory, decoded byte, record, message and field.
All integers are little-endian. Lengths, offsets, identifiers and counts
are 64 bits, message type, version components and field numbers are 32 bits,
and merge flags and wire types are single bytes. Field values use their
fixed width, a 64-bit unsigned value for varints or a pair of span offsets.

From the workspace root, `hirsel run packages/numbers/tables_bench <
input.numbers > selections.bin` opens the book once and reads each table
twice. The output is the sequence of complete `std.codec` encodings of
`workbook.Selection` in table order. To read only the first table, pass
`-- whole`, `-- region A1:B3` or `-- repeat A1:B3`. The last mode reads
the same region twice, checks the complete encodings and writes the
second answer. It measures the second read and encoding separately.
The index is reused. There is no result cache. Selected runs write a
single work record to stderr.

Credit for IWA framing, package metadata, table objects, cell layout
and rich text facts goes to Jon Connell's MIT-licensed format research.
