# Dotenv syntax and expansion

Files support assignments, empty values, comments, an optional `export` prefix,
and single- or double-quoted values. Quoted values can span lines. An unquoted
`#` starts an inline comment when preceded by whitespace in the value. A
UTF-8 BOM at the start of the input is removed. LF, CRLF, and CR are accepted,
including files without a final newline.

Single quotes recognize `\\` and `\'`. Double quotes also recognize `\"`,
`\a`, `\b`, `\f`, `\n`, `\r`, `\t`, and `\v`. Unknown escapes
retain their backslash. Physical newlines inside quotes become LF.

`dotenv_values(path)` returns an owned map and leaves both the process
environment and the library's internal store untouched. A bare declaration maps
to `std::nullopt`. It is skipped when applying values. An empty assignment maps
to a present empty string. Compose maps with `insert_or_assign` for later files
to override earlier ones.

## Expansion and precedence

Statements are resolved in file order. A later declaration or assignment for
the same key replaces its earlier entry. References can use a previously
resolved assignment, including a previous value of the same key.

- `dotenv_values(path)` and loads with replacement prefer earlier file values
  over process variables.
- Loads with preservation prefer process variables over earlier file values.
- `parse_values(text)` uses earlier file values exclusively, so it can be
  used without access to process state.

`${NAME}` expands to an empty string when missing. `${NAME:-default}` uses
the default only when the name is absent. Empty assignments and bare
declarations resolve to the empty string when selected by the precedence rule.
Expansion applies inside either kind of quote. Bare `$NAME` and shell command
substitution are literal text. Defaults are literal and expansion is single pass.

## Compatibility details

The shared fixture uses the syntax and expansion rules of
[python-dotenv 1.1.1](https://github.com/theskumar/python-dotenv/tree/v1.1.1).
The C++ library has these additional rules.

- Keys accept ASCII letters, digits, underscores, periods, and hyphens, plus
  well-formed non-ASCII UTF-8. The same restrictions apply to quoted keys and
  explicit calls to `set()`. NUL bytes are rejected in values.
- In double quotes, `\$` protects the dollar from expansion. The serializer
  uses this escape for literal `${…}` sequences.
- Default byte limits are 8192 per physical line, 256 per key, and 4096 per
  decoded or expanded value. Override them with `parse_limits`,
  `load_options::limits`, or `dotenv_load_options_t`. A zero field requests
  the corresponding default. Oversized records are skipped in full.
- Malformed statements and limit violations are counted by `dotenv_load_ex`.
  It reports physical lines, valid assignments including duplicates, skipped
  records, and rejected records. Counts describe parsing before overwrite
  decisions. File and environment operation errors are reported separately.
- `find_dotenv()` searches from the current working directory through its
  ancestors. Pass a starting directory when a launcher such as `cxx_execute`
  runs the program from a different directory.
- `load_dotenv()` returns false when the file is missing or contains no valid
  assignments. `dotenv_values(path)` reports an explicit file-open failure
  with `std::system_error`.
