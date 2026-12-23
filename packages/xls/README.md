# hirsel.ai/xls

Reads the older binary Excel files (`.xls`, BIFF8) from bytes. The package requires no grants, prints nothing and never evaluates formulas or macros.

It currently opens a workbook and lists its sheets. Reading cells comes next.

```hirsel
let book = xls.open(input, xls.limits())?
for sheet in book.sheets {
    // sheet.name, sheet.visibility, sheet.kind, sheet.at
}
```

`xls.limits()` returns the default limits, which a caller can lower or raise.

## Layers

- `ole2` reads the compound file: allocation tables, the directory, and large and small streams. A stream is read only when its chain has the stated length and no sector of it belongs to another chain. Damage to one stream doesn't prevent reading the others.
- `biff` reads the records of one substream. It joins continued records, passes over embedded charts and reports a substream that has no end.
- `xls` finds the workbook stream and its sheet list.

## Refused by name

| File | Error |
| --- | --- |
| Not a compound file and not a bare record stream | `Container(NotCompound)` |
| Excel 2 to 5 and 95 layouts | `OldVariant` |
| Password-protected workbooks | `Encrypted` |
| A compound file without a workbook | `NoWorkbook` |
| Looping, short, shared or out-of-range chains | `Container` with the sector |
| Cut or oversized records | `Records` with the offset |

The formats are Microsoft's [MS-CFB](https://learn.microsoft.com/openspecs/windows_protocols/ms-cfb/) and [MS-XLS](https://learn.microsoft.com/openspecs/office_file_formats/ms-xls/).
