# File I/O and serialization

[Project guidelines](../index.md)

Use the installed SDK's public file and stream APIs for game data. Check existing game storage policy before choosing paths. Keep user saves in a writable location outside generated project files and installed assets. Perform disk access and parsing outside simulation, render and UI loops.

## Choose the API by data

| Task | Breach API |
| --- | --- |
| Paths and directories | `brc::file_system_t` from `<brc/core/io/file_system.hpp>`. Use `get_directory_of_file`, `get_relative`, `exists`, `ensure_directory` and `get_files_recursive`. Normalize once at input with `fix_path` or `fix_path_end_slash`. |
| Plain text or bytes | `read_file_as_string` for text when empty and missing can be treated alike. Use `read_file(path, bytes)` with `brc::vector_t<u8>` and check its result for binary reads. |
| Text saves | `brc::serializer_t::write_to_file_atomic` from `<brc/core/serialization/serialization.hpp>`. Use `write_files_transactional` for coordinated updates. |
| Binary saves | `brc::ostream_t` and `brc::istream_t` from `<brc/core/data/ostream.hpp>` and `<brc/core/data/istream.hpp>`. Use `brc::serializer_t::save_to_file_atomic` and `load_from_file`. |
| Engine assets | Follow [assets and formats](../guides/assets_and_formats.md) and [custom importers](../guides/editor_extensions_and_assets.md). Use the editor importer, reflection, resource handles and runtime resource APIs. Preserve GUIDs. |

Avoid parallel `std::filesystem` wrappers, `fstream`, C file APIs and hand-written JSON parsers where Breach provides the operation. Check failure results before publishing state. For example, with a caller-provided path and UTF-8 settings text:

```cpp
bool save_settings(const char* path, brc::string_view_t text)
{
    const bool saved = brc::serializer_t::write_to_file_atomic(path, text);

    if (!saved)
        BRC_GAME_ERR("failed to save settings to {0}", path);

    return saved;
}
```

## Document boundaries

- Use the SDK's `nlohmann::json` from `<brc/core/vendor/nhlohmann/json.hpp>` for game JSON. Parse external text with `nlohmann::json::parse(text, nullptr, false)` and reject discarded results.
- Keep `to_json` and `from_json` focused on conversion, one field per line. Use `j.at("name").get_to(item.name)` for required fields and `j.value<f32>("weight", 1.0f)` for optional fields. Default only missing keys. Propagate malformed supplied values to the document loader.
- Convert into temporary state. Catch `const nlohmann::json::exception&` at the document boundary and report the path and exception. Check reflection failure results, ranges, enum values and references. Publish only after validation. Test that a failed read leaves the current state intact.
- For binary formats write explicit fields in a known order using the stream operators or the type's `serialize` and `deserialize` methods. Avoid dumping struct padding, pointers, runtime entity slots or GPU handles. Persist durable references.
- Check external binary sizes and counts before reads or allocations. Breach input streams assert on overread. Check `tellg()` against `get_size()` before subtracting to compute remaining bytes. Keep any backing buffer alive for a borrowed stream.
