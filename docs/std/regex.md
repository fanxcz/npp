# std.regex

A pure-N++ byte-oriented regular-expression subset.

| Function | Description |
|---|---|
| regex_match(pattern, text) | True when the whole input is matched |
| regex_search(pattern, text) | First matching byte offset, or -1 |
| regex_is_match(pattern, text) | True when a match occurs anywhere |

Supported syntax: literal bytes, `.` for any byte, leading `^` and trailing
`$` anchors, backslash escaping, and `*`, `+`, `?` quantifiers on the
previous atom. Greedy quantifiers backtrack to find a later match. Matching
uses byte offsets; UTF-8 literal sequences can be matched byte-for-byte, but
dot and quantifiers operate on individual bytes, not Unicode code points.

Example:

```npp
import std.regex

fn main() {
    if regex_match("^v.+$", "v123") {
        print("version")
    }

    let at = regex_search("error+", "fatal error")
    print(str_i64(at))
}
```

This first implementation does not support groups, alternation, character
classes, captures, backreferences, lookaround or Unicode categories.
All recursive matching and backtracking branches share a 4096-step work budget; a complex or pathological
expression can return false instead of consuming unbounded time. Use a full
regex engine when PCRE/ECMAScript compatibility is required.
