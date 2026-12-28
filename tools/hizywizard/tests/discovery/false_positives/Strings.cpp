const char* quoted = "escaped \" /** @node fake.string */";
const char* raw = R"doc(
/** @node fake.raw
 *  This is a string.
 */
)doc";
const char slash = '/';
// /** @node fake.line */
/* @node fake.ordinary */
/** Not marked.
 *  @node fake.late
 */
/** @class NotANode
 *  Filtered out.
 */
/**
 * @node core.real
 * Real documentation.
 */
