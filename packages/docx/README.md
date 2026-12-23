# hirsel.ai/docx

Facts from Word documents (ECMA-376 Part 1, WordprocessingML) in reading
order, in the Strict and the Transitional form. The module has no file,
process or network authority.

```hirsel
let dir = archive.zip.directory(take bytes, archive.limits.defaults(), 0)?
let mut doc = docx.open(take dir, docx.defaults())?
for source in docx.sources(doc) {
    let reading = docx.read(mut doc, source, Final)?
    for story in reading.stories {
        // paragraphs and tables in document order
    }
}
```

`open` follows the package relationships to the main part, styles and list
definitions. File names carry no meaning. `sources` lists the body first,
then headers, footers, notes and comments. `read` goes through one of
them, plus the notes parts when it has marks to check. `unread` lists the
parts and targets that no read opens, such as media, macros, themes and
settings. `docx.visited` and `Reading.visited` count expanded bytes.
A read returns facts only after the whole part passed its size, checksum
and XML checks.

A `Story` is one flow of text: the body, a header, a footer, a note or a
comment. Its `blocks` are paragraphs and tables in document order, and
table cells hold blocks again.

- **Position.** `at` is the zero-based ordinal of an element's start tag
  in the story's part, with the root element at 0.
- **Text** is kept as stored, with every space.
- **Headings** come from the outline level or the built-in heading name,
  through the chain of base styles.
- **Tracked changes.** The story holds the text of the chosen version,
  `Final` or `Original`. `changes` lists every insertion, deletion and
  move for either choice. Paragraphs join where that version has no
  paragraph mark between them.
- **Alternative content** gives its text once. The branch not taken has an
  `Alternative` entry in `omissions`.
- **Hidden text** stays in its run, marked `hidden`. `docx.text` leaves
  it out unless asked.
- **Merged cells.** An `Anchor` covers rows and columns. Each `Follower`
  names its anchor. `docx.cell_at` returns the cell that fills a position.
- **Fields** keep the stored result and the instruction. Nothing is
  evaluated. A `HYPERLINK` field is a field, not a link.
- **Links** are reported and never fetched. The link of a picture is in
  `links` at the position of its `a:hlinkClick`.
- **List labels** come with list, level, format and pattern. `label` is
  the counted text: `decimal`, `decimalZero`, Roman numerals to 32767,
  letters to 780 and `none`, with restarts and start values as in Part 1,
  17.9. A bullet is the stored character. `Uncounted` names any other
  number style, such as `ordinal` or a `custom` picture. A level that no
  paragraph has used yet shows its start value and keeps it for its first
  paragraph.
- **Anything not read**, such as a picture, an embedded object or an
  equation, has an entry in `omissions` at its position. So has a style,
  list or note reference that leads to nothing.

## Errors and limits

`NotWord` means there is no main Word part. `Invalid` names the part and
the element that breaks the format. `StyleLoop` names a style based on
itself. `Unsupported` names a namespace that the part says a reader must
know. Package, ZIP and XML failures keep their source error.

`Exceeded` names the limit. `xml` and `elements` apply to each part.
`blocks`, `text_bytes`, `nesting` and `facts` apply to each read. The ZIP
budget adds up over all reads of one document.

## Workload

`hirsel run packages/docx/bench --locked` reads a document on stdin and
prints every block of its body. The work line on stderr has the expanded
bytes visited.

Run `hirsel test packages/docx --all`.
