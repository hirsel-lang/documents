# Parts inventory

```bash
cd examples/parts_inventory && hirsel run
```

This reads the weights of three spare parts from a PDF, checks them in a workbook, prints the inventory
with the source of every amount, and exits. It needs `hirsel` and nothing else to build or set up. The
first run fetches the locked packages from GitHub; after that it uses no network.

```text
Parts inventory, weights in kg

Recorded: the model's two replies, cases/reply-1.json and cases/reply-2.json. They were written
          by hand for this example. No model was asked, then or now.
Computed: everything else, just now, from cases/parts.pdf and cases/stock.xlsx.
Not done: no page was drawn. The words and their places come from the PDF's drawing commands, read
          by code that knows only this file. The tests use the real, isolated PDF reader.

What the first recorded reply asks to see
  c1  parts.pdf page 3, 55-100 % across, 10-50 % down: 18.60, 7.25, 0.90
  c2  stock.xlsx Count!C41:M43: 11 cells with content
  c3  parts.pdf page 4: refused, the file has 3 pages

The inventory
  Brass hinge: 18.60, confirmed
      parts.pdf page 3, 71 % across, 18 % down, in the region of c1
      stock.xlsx Count!F42 = 18.6, named in C42, hidden row, in the block of c2
  Steel bracket: 7.25, not confirmed
      parts.pdf page 3, 71 % across, 28 % down
      stock.xlsx: named in Count!C43, but F43 holds a formula, not an entered weight
  Rubber washer: 0.90, not confirmed
      parts.pdf page 3, 71 % across, 38 % down
      stock.xlsx: not named in Count!C41:M43

The second recorded reply names 1 part. Both files bear it out.
```

## What is recorded and what is computed

- **Recorded:** the two replies of the model, `cases/reply-1.json` and `cases/reply-2.json`. The first
  asks for regions of pages and blocks of cells, the second gives the answer. They were written by hand
  for this example. No model was asked, then or now.
- **Computed on every run:** the words of `cases/parts.pdf` and their places, the cells of
  `cases/stock.xlsx`, what each call shows, and whether the files bear the answer out. The program
  accepts an amount only if it stands behind the evidence that the reply names.
- **Not done:** no page is drawn and no PDF library runs. [`inventory/pages.hirsel`](inventory/pages.hirsel)
  reads the drawing commands of this one file, which was composed to be that simple.

Everything here is made up.

## Your own files

`hirsel run` accepts only the four files in `cases/` exactly as they are checked in. It compares their
SHA-256, not their names, and refuses anything else: files from elsewhere belong in an isolated reader,
and this command starts none. There is no switch to turn that off.

[The whole job](../parts_job/) does use the real readers, PDFium behind Hirsel's isolation launcher.
Start there for files of your own: [`read`](../parts_job/read/) connects the readers to the job, and
[pdf_host](../../packages/pdf_host/README.md) says what they promise.

## Test it

The two laws of the demo itself need no setup either. In this folder:

```bash
hirsel test inventory --all --grant Fs
```

[The whole job](../parts_job/) uses the same files with the real readers. Its tests cover a photo, a
restart after every step, broken readers and missing isolation. They need Linux, and the first run
compiles PDFium. From the repository's root:

```bash
make -C examples/parts_job check
```

## Where the expected values come from

Each law, here and in the job, names the bug it is for and its oracle. The inputs in `cases/` were made
for this example. No reader of the job had a part in the expected values, except that PDFium also drew
the picture of page 3:

| File | Made how | What it proves |
| --- | --- | --- |
| `parts.pdf` | composed without a PDF library: three pages, Helvetica, no metadata | page 3 holds the three weights, page 2 has no text |
| `page-3-part.png` | page 3 drawn at 3 pixels per point by PDFium through pypdfium2 5.16.0, then cut to 55–100 % across and 10–50 % down | the region that the model sees |
| `stock.xlsx` | composed without a spreadsheet library: cells, formulas, a hidden row, a merge | what stands in each cell |
| `label.jpg` | drawn with Pillow 12 in its built-in font, stored turned with EXIF orientation 6 | where the dark pixels of one amount lie upright |
| `reply-1.json`, `reply-2.json` | composed for the example, no model was asked | the calls and the answer of the model |
| `request-chat.json`, `request-messages.json` | composed after the two public API formats, with the picture left out | the request that follows the calls |

`inventory` takes `workbook` and `xlsx` from a pinned commit of this repository, not from `packages/`.
