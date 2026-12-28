# Logging

[All guidelines](../index.md)

Use `BRC_ERR`, `BRC_WARN`, `BRC_INFO` and `BRC_TRACE` at the appropriate level. Include the relevant path, resource or error details. The [logger](../../../breach_core/src/brc/core/io/log.hpp) supplies the caller's namespace and function name, so omit those from the message.

```cpp
BRC_ERR("failed to open {0}", path);
```

When a function returns `false`, `nullptr` or an invalid handle, distinguish expected outcomes from unexpected failures.

- Expected outcomes such as an optional lookup miss need no error log.
- For unexpected failures, prefer `BRC_ERR` where the failure is detected, even if the caller handles the error. Skip the local log when the error is trivial and the caller already reports enough context.
