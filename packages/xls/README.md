# hirsel.ai/xls

Reads the older binary Excel files (`.xls`, BIFF8) from bytes. The package requires no grants, prints nothing and never evaluates formulas or macros.

```hirsel
let mut book = xls.open(input, xls.limits())?
for s in xls.sheets(book) {
    // s.sheet.name, s.sheet.visibility, s.kind
}
let used = xls.extent(mut book, 0)?
let area = result.unwrap(workbook.area("A1:D20"))
let part = xls.read(mut book, 0, area, xls.limits())?
```

`read` returns a `Selection` of [hirsel.ai/workbook](../workbook/): cells with addresses, styles and format codes, hidden rows and columns, merges, the date system and the number of bytes visited. The first use of a sheet scans its records once. Later reads visit only the parts that hold the requested rows.

## What a cell holds

- **Numbers** keep the bytes of the file. `xls.number` gives the value as an `f64`. Dates are numbers whose format code says so.
- **Formulas** keep their cached result and their stored tokens, not a formula text. A result that the file doesn't have is `Missing`, which differs from zero, an error and empty text.
- **Merges** show the value of their first cell only. The other cells are `Follower`.
- **Formats** give the format number, and an index into `Selection.format_codes` when the file states a custom format code (read with `workbook.format_code`). Files may leave out the codes of built-in formats.
- **Display text** comes from `workbook.render`, for values and cached results. A number is formatted from the shortest decimal that gives the same double, and the cell keeps its bytes. Stored display text counts toward the text limit; value-backed displays (`ExactValue`, `ApproximateValue`) don't duplicate the value's text. Empty cells, followers and formulas without a cached result stay `Unformatted`. A cell whose style isn't in the file has `Unsupported("unknown format")`.

`xls.limits()` returns the default limits, which a caller can lower or raise.

Store `revision()` with a stored selection and read the file again when it differs.
It joins this reader's own version and `workbook.revision()`.

## Layers

- `ole2` reads the compound file: allocation tables, the directory, and large and small streams. A stream is read only when its chain has the stated length and no sector of it belongs to another chain. Damage to one stream doesn't prevent reading the others. Sector counts stated in the header are not used, and a surplus table entry that leads outside the file is ignored once the table describes the whole file. A directory entry marked unallocated names nothing, but the entries linked from it are still reached.
- `biff` reads the records of one substream. It joins continued records, passes over embedded charts and reports a substream that has no end.
- `strings` and `utf16` read text, including strings that continue in the next record.
- `layout` scans one sheet and remembers where its rows, merges and shared formulas are.
- `xls` opens workbooks and reads regions.

## Refused by name

| File | Error |
| --- | --- |
| Not a compound file and not a bare record stream | `Container(NotCompound)` |
| Excel 2 to 5 and 95 layouts | `OldVariant` |
| Password-protected workbooks | `Encrypted` |
| A compound file without a workbook | `NoWorkbook` |
| Looping, short, shared or out-of-range chains | `Container` with the sector |
| Cut or oversized records, and formulas shorter than they state | `Records` with the offset |
| A sheet position that doesn't lead to a sheet | `Records(NoStart)`, for that sheet only |
| Chart and Visual Basic sheets | `NoCells` |
| A cell with a missing or damaged shared string | `NoString` with its index |
| A cell outside the grid or with a wrong last column | `BadCell` with the offset |
| Overlapping, reversed or out-of-grid merges | `BadMerge` with the offset |
| More cells or text than allowed | `Region(CellLimit)`, `TextLimit` |

The formats are Microsoft's [MS-CFB](https://learn.microsoft.com/openspecs/windows_protocols/ms-cfb/) and [MS-XLS](https://learn.microsoft.com/openspecs/office_file_formats/ms-xls/).
