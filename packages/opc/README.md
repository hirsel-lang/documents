# hirsel.ai/opc

Discover Office parts from ECMA-376 Part 2 content types and relationships.
The module has no file, process or network authority.

1. Open a validated `archive.zip.Directory` with the job's archive limits.
2. Call `opc.content_types(mut dir, caps)` once and
   `opc.relationships(mut dir, None, caps)` for the package root.
3. Select an officeDocument relationship by its full `kind`. Match both
   `http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument`
   (Transitional) and
   `http://purl.oclc.org/ooxml/officeDocument/relationships/officeDocument`
   (Strict). The same two prefixes apply to worksheet, styles and other
   Office relationship kinds. IDs are local to each source and case-sensitive.
4. For `Internal(path, fragment)`, use `opc.content_type(types, path)`
   and check that the required ZIP member exists. Pass `Some(path)` as the
   source to read that part's relationships. To read a payload, pass the
   UTF-8 bytes of the path alone to the same directory. With streaming
   reads, wait for the ZIP member's final integrity result before publishing.
   `External(uri)` preserves the XML attribute value and is never fetched.

A path is relative to the ZIP root. A leading slash in a target starts at
that root. Other paths resolve against the source directory. Parent steps
can reach the root and cannot cross it. An internal fragment alone points
back to its source. Part names and extensions compare without regard to
ASCII case. An explicit override wins over the extension default. Matching
ZIP entries supply the exact spelling used for reads. An unresolved
internal name stays available for diagnosis. Missing relationship parts
return an empty list. Missing content types fail.

Percent triplets remain encoded in both part names and relationship paths.
For example, `a%20b.xml` matches that ZIP spelling. Malformed escapes and
escaped unreserved characters, slashes or backslashes are invalid.
Case-equivalent ZIP names, duplicate overrides, defaults and IDs are errors.
The reader checks the metadata structure and required fields. It does
not validate the full schema or guess a document type from a filename.

The archive charges every metadata read, including repeats. XML limits
apply per metadata member. `max_bytes` bounds its declared expanded size
before inflation and separately bounds the sum of resolved internal path
lengths in that relationship list. `MetadataLimit(allowed, asked)` reports
either excess. `opc.visited(types)` and `relationships.visited` count
expanded metadata bytes. Missing relationship parts count zero.
Directory name indexing reads no member bodies.

## Checks

Run `hirsel test packages/opc --all`. These original cases exercise
ECMA-376 Part 2 and RFC 3986 section 5 resolution with synthetic ZIPs.
They include a stored member crossing a 32 KiB chunk boundary and an
altered body with the original checksum.

Run `hirsel run packages/opc/bench < sample.xlsx` on a valid fixture up to
8 MiB with a content type for every internal target. The workload prints
expanded sizes, IDs, kind URIs, content types and targets for the package
and each directly linked internal part in relationship order. The tabular
output assumes fields without tabs or newlines.
