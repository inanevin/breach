# Editor and UI

[All guidelines](../index.md)

## Panels and widgets

Find a similar [panel](../../../breach_editor/src/brc/editor/ui/panels) or [widget](../../../breach_editor/src/brc/editor/ui/widgets) before introducing new UI. Follow its lifetime, event and selection patterns. Use the existing [commands](../../../breach_editor/src/brc/editor/commands) for undoable edits.

Keep children at their parent's draw order by default. Unnecessary `parent_draw_order + 1` offsets split batches and increase draw calls. Use a separate order only when the visual layering requires it. Follow the [frame allocation rules](performance.md#choose-storage-by-lifetime) in layout, painting and input callbacks.

## Check the workflow in the editor

| Change | Exercise |
| --- | --- |
| Property edit | Undo, redo, switch selection, save and reopen the asset. |
| Panel | Resize, dock, close and reopen the panel. |
| Editor plugin | Unload and reload the plugin with the panel open. |
