# hirsel.ai/workbook

Shared data for spreadsheet readers. The package requires no grants. It neither opens files nor evaluates formulas.

## Coordinates

Sheet indices start at zero in file order. Table indices start at zero within each sheet. Names may repeat. Sheet visibility distinguishes visible, hidden and very hidden sheets. A grid with a table uses coordinates local to that table. A sheet grid has no table.

Rows and columns start at one. `parse_a1` accepts ASCII column letters followed by a positive decimal row without leading zeros. `a1` writes uppercase letters. Both coordinates must fit in a `u64`. A reader applies any smaller limits imposed by its format. Keep the original address spelling separately when the file supplies it.

```hirsel
let area = result.unwrap(workbook.area("z4:ab5"))
assert(workbook.area_a1(area) == Ok("Z4:AB5"))
assert(workbook.cell_count(area, 6) == Ok(6))
assert(workbook.cell_count(area, 5) == Error(CellLimit))
```

`area` also accepts one address. `area_a1` writes a single address for a one-cell region. Both reject reversed ranges.

Check the inclusive area against the remaining cell budget before allocating. A selection contains only the requested rectangle in row-major order. Include the hidden row and column indices in that rectangle and the full extents of intersecting merges. The first address of each merge is its anchor, even when outside the selection.

`cell_at` borrows a cell in constant time. It returns `None` outside the rectangle, on mismatched dimensions or if the slot holds another address. An in-range position without a stored cell returns a cell with `Absent` content.

## Read results

A selection owns its cells and metadata and supports `send` and `codec`. Its `date_system` is `Some(Excel1900)` or `Some(Excel1904)` for Excel serial dates. Use `None` when neither system applies. A serial stays numeric even when its style requests a date.

`visited` counts input bytes visited during this read, including rescans. An index hit that touches no input bytes reports zero. Charge each read to the job once, independently of the size of the returned selection.

## Cell facts

- Keep an explicit `Blank` separate from `Absent`, a merged `Follower` and a literal empty string. A follower does not repeat the anchor value.
- Keep numeric text verbatim in `Lexeme`. For binary numbers use `Encoded` with a format identifier and the original bytes in file order. Keep source date text in `DateTime`. Numeric serial dates retain their original number.
- A formula can have source text, binary tokens or a shared formula index. Its cache can be missing, explicitly blank or a typed value, including zero, false, an empty string or an error. Cached values can be stale.
- Record only available style and format facts. Display text is separate from the raw content. `Unformatted` means no display was attempted. `Exact` and `Approximate` carry text. `Unsupported` carries a reason.

## Coordinate workload

Run `hirsel run packages/workbook/bench` to emit six tab-separated rows of A1 labels. The program checks each row's area, writes every column from A to XFD and parses every label back to its original address. The rows are 1, 9, 10, 999, 1000 and 1048576. Output uses LF with a final newline.
