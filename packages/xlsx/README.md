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

For a single operation pass one argument to the executable. `metadata`
returns only the first two lines, `read` returns the complete first selection
and `cached` primes the selection and returns the complete second selection.
Use the same input in every mode. The work record on stderr counts expanded
member bytes, including open for a cold operation. On a hit it measures
only the second call and output. Process counters include the priming call.

## Text and interoperability

Each shared or inline text run and each cached string decodes the Office
`_xHHHH_` UTF-16 escapes once. Escaping the underscore protects a literal
sequence. A lone surrogate is invalid. The reader keeps rich text spacing,
trims surrounding whitespace on number and index tokens and treats an empty
style attribute as unspecified. The number token keeps its sign, zeroes,
exponent and precision. No declared worksheet dimension drives allocation.

The following independently written tests exercise behavior from the
[Calamine reader suite](https://github.com/tafia/calamine/blob/b42945c9723513867e1242ab371db36a312ea0cf/tests/test.rs)
(MIT, © 2016 Johann Tuffe) and the
[Apache POI formatter suite](https://github.com/apache/poi/blob/668a641caf900fb1ffc5d435a74beef78e9d216e/poi/src/test/java/org/apache/poi/ss/usermodel/TestDataFormatter.java)
(Apache-2.0, © 2003–2026 The Apache Software Foundation).
No upstream workbook, test source or implementation is included.

| Source cases | Native tests |
| --- | --- |
| test_xlsx_unescape_excel_xml, test_xlsx_rich_text_shared_strings, test_xlsx_skip_phonetic_text | escaped_runs_and_cached_text, sparse_renamed_parts |
| test_xlsx_v_whitespace, test_xlsx_empty_s_attribute, test_xlsx_bool_cell_values | padded_tokens_and_invalid_indices |
| test_xlsx_worksheet_range_does_not_overflow, test_xlsx_oversized_sparse_range | dimensions_are_advisory, range_before_scan |
| test_xlsx_formula_cell_values, test_xlsx_error_cell_values, test_xlsx_cell_reader_reports_excel_resaved_shared_formula_metadata | formula_cache_states |
| testNegativeZero, testCurrencyStringWithoutLanguageInfo, testDateWindowing | workbook decimal_ties_and_quoted_symbols, serial_display |

The worksheet reader preserves source formula text and shared indices.
Expansion, evaluation, charts, pivot tables, drawings, theme colors and
deserialization into application records are outside this API.
