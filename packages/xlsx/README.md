# hirsel.ai/xlsx

Read a rectangular selection from an XLSX workbook in memory. The package
uses the shared workbook types, OPC relationships, selective ZIP directory
and streaming XML reader. It requires no file or network grants.

```hirsel
let mut book = result.unwrap(xlsx.open(take bytes, xlsx.defaults()))
let names = xlsx.sheets(book)
let area = result.unwrap(workbook.area("B2:D8"))
let cells = result.unwrap(xlsx.read(mut book, names[0].index, area, 21))
```

Check errors when handling untrusted input. Sheet indices follow workbook
order from zero. Addresses start at one. The grid ends at XFD1048576.
`OutOfRange` identifies `MissingSheet`, `OutsideGrid` or `ReversedArea`.
An unused position inside the grid is `Absent`. Explicit blanks, merged
followers, empty text and missing formula caches are separate cases.
A merge intersecting the request retains its full rectangle, even when
the anchor is outside the result. Hidden rows and columns remain selectable.

Read the raw number from `Numeric(Lexeme(s))`. The selection preserves
style indices, number format IDs and explicit custom codes. The reader calls
`workbook.display` on literals and cached formula values after resolving merges.
A missing or blank cache, an absent cell, a blank and a merged follower stay
`Unformatted`. An unsupported display leaves the original content intact.
The workbook reports Excel1900 or Excel1904. Formulas
keep their source text when present, shared index and independent cache.
The reader never evaluates a formula, expands shared formulas, runs macros
or opens an external target. Rich strings combine text runs without
phonetic annotations. The reader accepts Strict and Transitional sheet XML.
It requires an ordinary XLSX workbook and worksheet relationships.
It does not validate the full schema or all values outside the selection.

## Work and limits

Open indexes sheet names, internal targets, shared strings and number formats.
The first read streams the entire worksheet and verifies its size, checksum
and XML before exposing any cells. It retains merge and column ranges and
whether rows were strictly ascending. On this same immutable directory,
later reads of an ordered sheet can stop after the last requested row.
Unordered sheets require a complete scan. An exact repeat of the last
successful selection returns owned cells without reading a member.

`xlsx.visited(book)` counts expanded member bytes from open and subsequent
reads. `selection.visited` is the increase for that read, including the rest
of the final delivered chunk. ZIP reserves the entire member on each scan,
including a prefix. It charges repeated reads against the same archive budget.

`Limit(name, allowed, asked)` reports reader limits. The smaller of the two
cell limits applies before allocation and before cache lookup. `text_bytes`
bounds selected value and formula text, shared references and their expanded
strings, copied custom format codes, display text and refusal reasons. `index_bytes` charges sheet names
and paths plus 64 per sheet, 24 per shared string plus text, 32 per custom
format plus code, 8 per style, 32 per merge and 24 per column span.
Column spans must be ordered and disjoint. ZIP, package and XML failures
retain their source error. XML limits apply per part.

A conflicting ZIP name can appear in the directory. Reading that worksheet
returns `Archive(NameConflict(name))` before any of its bytes reach the
parser. The name is the requested central directory key. An unrelated
worksheet remains readable. If required metadata has conflicting names,
`xlsx.open` returns an error.

## Workload

Run `hirsel run packages/xlsx/bench --locked` from the workspace. Supply
one A1 range, a newline and the workbook bytes on stdin. The four JSON lines
contain the sheet list, expanded bytes visited at open and two full reads of
that range on sheet zero. The second read exercises the selection cache.
