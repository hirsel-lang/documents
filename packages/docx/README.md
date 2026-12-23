# hirsel.ai/docx

Facts from Word documents (ECMA-376 Part 1, WordprocessingML) in reading
order. The module has no file, process or network authority. This version
defines the types and two helpers over them. The reader that fills them
from a package is not included yet.

A `Story` is one flow of text: the body, a header, a footer, a note or a
comment. Its `blocks` are paragraphs and tables in document order, and
table cells hold blocks again.

- **Position.** `at` is the zero-based ordinal of an element's start tag
  in the story's part, with the root element at 0.
- **Tracked changes.** The story holds the text of the chosen version.
  `changes` lists every insertion, deletion and move for either choice.
- **Hidden text** stays in its run, marked `hidden`. `docx.text` leaves
  it out unless asked.
- **Merged cells.** An `Anchor` covers rows and columns. Each `Follower`
  names its anchor. `docx.cell_at` returns the cell that fills a position.
- **Fields** keep the stored result and the instruction. Nothing is
  evaluated.
- **Links** are reported and never fetched.
- **List labels** are given as list, level, format and pattern. The
  number itself is not counted out.
- **Anything not read**, such as a picture, an embedded object or an
  equation, has an entry in `omissions` at its position.

Run `hirsel test packages/docx --all`.
