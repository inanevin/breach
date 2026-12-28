# JSON and document loading

[All guidelines](../index.md)

## Field conversion (nlohmann)

- Keep `to_json` and `from_json` short and dense. One line per field. No iterator dances, no `find()` + `is_string()` + `get<T>()` chains, no per-field `try/catch`.
- For reading optional fields, use `j.value<T>("key", default)`. The default applies only when the key is missing. Present values with incompatible types, including null, can throw. Do not silently replace malformed supplied values with defaults.
- For required fields, `j.at("key").get_to(field)` is fine, but prefer `value<T>` with a sensible default unless absence is genuinely an error worth surfacing.
- For writing objects, prefer either direct subscript assignment `j["key"] = value;` (one line per field) or a single brace-init list `j = nlohmann::json{{"k1", v1}, {"k2", v2}};`. Both styles are accepted — pick whichever reads more naturally for the struct at hand.
- Vectors and nested types serialize automatically when their element type has `to_json`/`from_json`. Read them the same way: `m.items = j.value<vector_t<item_t>>("items", {});`.

```cpp
j.at("name").get_to(item.name);
item.weight = j.value<f32>("weight", 1.0f);
```

A missing name is an error. A missing weight defaults to one. A supplied null or incompatible weight must reach the document loader as a conversion failure.

## Document boundaries

- At document-loading boundaries, parse with the non-throwing form and reject discarded JSON. This only handles syntax errors; `get_to`, `get<T>`, and `value<T>` can still throw during conversion.
- Deserialize into temporary state and catch `const nlohmann::json::exception&` at the document boundary. Log the document path or identity and exception message, then return failure without changing the caller's state. Commit the temporary state only after conversion and any required semantic validation succeed. Keep catches out of individual field converters; do not catch unrelated failures and treat them as invalid JSON.
- Check explicit failure results from reflection deserialization as well as JSON exceptions. Keep per-type conversion in `from_json`; validate domain constraints at the input boundary before publishing state.
- Enum converters use plain `switch` (`to_json`) and a string compare chain (`from_json`) returning a sentinel `invalid` value on no match. Do not throw from enum `from_json`.
- Validate numeric ranges, enum values and other domain constraints after conversion. Verify that a failed load leaves the prior state unchanged.
