# hirsel.ai/workbook

Shared data for spreadsheet readers. The package requires no grants. It neither opens files nor evaluates formulas.

## Coordinates

Sheet indices start at zero in file order. Table indices start at zero within each sheet. Names may repeat. Sheet visibility distinguishes visible, hidden and very hidden sheets. A grid with a table uses coordinates local to that table. A sheet grid has no table.

Rows and columns start at one. `parse_a1` accepts ASCII column letters followed by a positive decimal row without leading zeros. `a1` writes uppercase letters. Both coordinates must fit in a `u64`. A reader applies any smaller limits imposed by its format. `parse_reference` also distinguishes a canonical uppercase spelling (`Canonical`) from another spelling (`Written(String)`), while `Omitted` marks a cell whose address was not written in the file. `written_a1` recovers the original spelling as an `Option[String]`.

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
- Record only available style and format facts. Custom format codes live once in `Selection.format_codes`, and `Style.code_index` indexes into it; call `workbook.format_code(selection, cell)` to borrow a cell's custom code. Display text is separate from the raw content. `Unformatted` means no display was attempted. `ExactValue` and `ApproximateValue` mean the displayed text matches the cell's raw value text without storing a second copy; `Exact` and `Approximate` carry differing text. `Unsupported` carries a reason. Call `workbook.display_text(cell)` to borrow the rendered text of either form.

## Coordinate workload

Run `hirsel run packages/workbook/bench` to emit six tab-separated rows of A1 labels. The program checks each row's area, writes every column from A to XFD and parses every label back to its original address. The rows are 1, 9, 10, 999, 1000 and 1048576. Output uses LF with a final newline.

## Display text

```hirsel
let caps = workbook.DisplayLimits(format_bytes: 1024, result_bytes: 32767)
let shown = workbook.display(Numeric(Lexeme("7")), Custom("0000"), Some(Excel1900), caps)
```

This returns `Exact("0007")`. `display` is `compile` followed by `render`. To show many values in one style, compile its format once and render each value with it.

```hirsel
let format = workbook.compile(Custom("0000"), caps)
let shown = workbook.render(Numeric(Lexeme("7")), format, Some(Excel1900))
```

`compile` never fails. If a format cannot be used, `render` returns the reason for each value. A reader that keeps at most one compiled format per style bounds their number by its own limit on styles.

Keep the original value alongside the display. For binary values, retain the encoded bytes in the cell and pass a separate decoded decimal lexeme to the formatter.

Pass `Custom(code)` for an explicit format, `Builtin(id)` for a built-in ID, or `General`. The formatter compares conditions and rounds magnitudes from decimal digits, with halves rounded up. It handles up to four sections (positive, negative, zero, text), bracketed comparisons and colours, quoted and escaped literals, grouping, decimal places, percent, scaling commas, fractions, scientific and engineering notation, and numeric dates and times. Serial 60 in Excel1900 displays 1900-02-29, a day that never existed. Excel1904 starts on 1904-01-01. Clock fields support up to three fractional second places. Elapsed hours, minutes and seconds use brackets.

Numeric punctuation follows the invariant format syntax. A currency symbol must come from the format. Month and weekday names and AM/PM need an explicit US English tag (`[$-409]`, `[$-0409]` or `[$-en-US]`). The formatter never consults host settings. General numbers, width-dependent spacing and fill, inexact fraction fits and a clock rounded into the next day return `Approximate`. No physical column width is assumed.

The caller can lower both byte limits. The hard ceilings are 1024 UTF-8 bytes for the resolved format and 32767 for the result. A result is never truncated. `Unsupported` carries one of these fixed reasons.

| Reason | Meaning |
| --- | --- |
| `format limit`, `result limit` | Format or display exceeds the corresponding byte limit |
| `invalid number` | Invalid decimal spelling |
| `number limit` | More than 1024 input bytes or exponent magnitude above 1024. Fractions allow 15 whole and 12 fractional digits and denominators through 999 |
| `encoded number` | Decode the original binary number first |
| `date system`, `date range` | Missing epoch, negative date or date beyond 9999-12-31 |
| `date text`, `duration` | Source date strings and durations need separate conversion |
| `locale` | Unspecified or unsupported regional rules, including regional built-ins and Boolean names |
| `unknown format` | No code for this format ID |
| `format syntax` | Malformed or unsupported pattern |
| `no matching section` | No condition matched and no default section was supplied |

`revision()` names the display code. The compiler derives it from that code and
everything it calls, so it changes with them by itself. A comment or layout edit
leaves it equal. A new compiler or a faster version of the same code can change it
too. Compare the whole text.

### Display workload

Pipe a single `s` or `d` into `hirsel run packages/workbook/display-bench --locked`. Both modes print every display as a line, exiting unsuccessfully on any miss or approximation. Mode `s` compiles ten format codes once and cycles through them. Mode `d` gives each code a unique quoted prefix and calls `display`. Both use 100000 consecutive values starting at 1.25 in Excel1900.
