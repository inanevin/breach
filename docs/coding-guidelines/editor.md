# Editor and UI

[All guidelines](index.md) · [Memory, contracts and errors](runtime.md)

## Panels and widgets

Find a similar [panel](../../breach_editor/src/brc/editor/ui/panels) or [widget](../../breach_editor/src/brc/editor/ui/widgets) before introducing new UI. Follow its lifetime, event and selection patterns. Use the existing [commands](../../breach_editor/src/brc/editor/commands) for undoable edits.

Keep children at their parent's draw order by default. An unnecessary increment splits batches and increases draw calls. Use a separate order only when the visual layering requires it. Apply the same frame allocation rules as the runtime to layout, painting and input callbacks.

Exercise the workflow in the editor. For a property edit, try undo, redo, switching selection and reopening the asset. For a panel, check resizing, docking, closing and reopening. For an editor plugin, check unloading and reloading with the panel open.

## Document boundaries

Keep `to_json` and `from_json` focused on conversion. Use one field per line and let nested types and vectors use their own converters.

```cpp
j.at("name").get_to(item.name);
item.weight = j.value<f32>("weight", 1.0f);
```

Here, a missing name is an error. A missing weight defaults to one. A supplied null or incompatible weight must reach the document loader as a conversion failure.

1. Parse external JSON in non-throwing mode and reject discarded input.
2. Convert into temporary state. Catch `const nlohmann::json::exception&` at the document boundary, log the path and exception message, and return failure. Avoid per-field catches.
3. Check reflection deserialization results explicitly. Use a switch to write enum names and return the invalid sentinel for unknown names when reading. Validate ranges, enum values and other domain constraints before committing.
4. Publish the temporary state only after validation succeeds. Verify that a failed load leaves the prior state unchanged.

Write fields with direct subscript assignments or a brace-initialized JSON object. Avoid legacy keys, migrations and old-format fallbacks unless explicitly requested.
