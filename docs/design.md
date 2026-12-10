# Implementation and compatibility

The parser reads bindings into owned configuration or into records backed by
the input buffer. It resolves references in source order when expansion is
needed. Loading applies only the selected file's assignments. Isolated reads
return an owned map. On process loads, the library mutex covers environment
lookups for expansion and writes made by the library. Applications must
coordinate direct environment changes with other readers and writers.

The library's environment writes are checked individually. If a write fails,
the load reports an error. Earlier successful writes in that load can remain
applied. A subsequent lookup of a process-backed key reads its current
process value. On Windows the library uses the Win32 Unicode environment
for lookup, including empty values. The C runtime's environment storage can
treat an empty assignment as removal, so use dotenv or the Win32 API to
distinguish empty and missing values on Windows.

Prefer the owned C++ getters and the C buffer getter when retaining a value.
The borrowed getters return a thread-local copy of a found value. Its
lifetime ends on the next successful call to the same getter on that thread
or at thread exit. A fallback supplied by the caller retains its original
lifetime. Enumeration callbacks receive a snapshot and may call back into
dotenv.

The binary uses C++20. The C++23 adapters return `std::expected` from inline
code compiled by the consumer. C++ clients should recompile when updating
from an older header, particularly because the `load_options` structure now
includes parsing limits and the string getters have updated lifetime
semantics. Use a matching compiler ABI and standard-library family for the
compiled library and its C++ consumers.

## Command-line scope

The existing demo executable remains optional. A dedicated CLI is deferred
to a separate goal. The parser and owned configuration APIs are available
for a future `get` command. A future `run` command would forward argument
vectors and exit status through native process APIs. File editing needs a
format-preserving representation before exposing `set` and `unset` commands.
