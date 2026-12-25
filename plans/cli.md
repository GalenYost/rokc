# Command-Line Interface — Core Tooling Plan

Status: Planned for 0.1.0

The compiler accepts explicit source paths rather than relying on a hardcoded entry file.

```text
tuff check source.tuff       # lex, parse, and semantically validate one file
tuff dump-ast source.tuff    # print the formatted AST for debugging
tuff help
tuff version
```

`check` returns success only when the front end accepts the input. `dump-ast` is a diagnostic
developer command and does not imply code generation. Build, project, and executable commands are
deferred to 0.2.0.
