# Documents

Hirsel libraries for reading documents. Each directory under `packages/` contains a separate package.

| Package | Purpose |
| --- | --- |
| [hirsel.ai/docx](packages/docx/) | Word document blocks, runs, tables and tracked changes (types so far, no reader yet) |
| [hirsel.ai/numbers](packages/numbers/) | Single-file Numbers archives, IWA records and Protobuf fields |
| [hirsel.ai/opc](packages/opc/) | Office package content types and relationships |
| [hirsel.ai/workbook](packages/workbook/) | Spreadsheet cell facts, A1 addresses and bounded selections |
| [hirsel.ai/xls](packages/xls/) | Older binary Excel workbooks (`.xls`) |
| [hirsel.ai/xlsx](packages/xlsx/) | Streaming Office Open XML worksheet selections |

Run `hirsel test packages/<name> --all` from the workspace root.
