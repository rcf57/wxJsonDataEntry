# wxJsonDataEntry

A lightweight, cross-platform C++17 library for **wxWidgets** that creates native configuration interfaces directly from declarative JSON schemas.

The idea is simple: define the structure of your settings in JSON, and let the library take care of generating the user interface, managing input fields, validating values, and producing the resulting JSON configuration.

The library supports single-page panels, multi-page configuration dialogs, and multi-step wizards, using `wxPropertyGrid` and `JsonCpp`.

## Origin & Acknowledgments

wxJsonDataEntry was originally developed as an internal component of **DataHubX**, an industrial data gateway and automation project.

It has since been extracted, generalized, and refactored into a standalone, cross-platform library, making its configuration UI capabilities available to other wxWidgets applications.

The library is an independent development effort, shared in the hope that it might be useful to other developers. It is not intended to be a universal solution, but rather a practical tool that has evolved from real-world requirements.

AI assistance was used during architectural review, platform-specific implementation work, testing, and documentation.

**Comments, suggestions, ideas, and contributions are always welcome!**

## Screenshots

### Windows 11 – Configuration Dialog

The configuration dialog provides a multi-page interface based on `wxTreebook`, with native wxWidgets controls and built-in property validation.

![wxJsonDataEntry Configuration Dialog - Windows 11](docs/images/windows-settings-dialog.png)

### Linux (Ubuntu under WSL) – Configuration Wizard

The multi-step wizard guides users through the configuration process, presenting one page at a time.

![wxJsonDataEntry Configuration Wizard - Linux](docs/images/linux-setup-wizard.png)

## How it works

The library follows a declarative approach:

1. **Define the schema** – Describe configuration pages, properties, data types, default values, validation rules, and dependencies using JSON.
2. **Generate the interface** – The library automatically builds the corresponding native wxWidgets controls.
3. **Edit and validate** – Users interact with the generated interface, while the library handles input validation and field dependencies.
4. **Retrieve the configuration** – The resulting values can be exported as JSON and saved by the application.

This approach separates the definition of configuration settings from their visual presentation and management.

## Features

- **Declarative JSON UI**: Build single-page panels (`DataEntryPanel`), single/multi-page `wxTreebook` dialogs (`DataEntryDialog`), and multi-step wizards (`DataEntryWizard`) from JSON strings, external files, or compile-time schemas (`REG_JSON_SETTINGS`).
- **Two-way JSON Data Binding**: Populate controls with `SetJsonSettings(json)` and export validated configuration data with `GetJsonSettings()`.
- **Rich Built-in Property Types**: `BOOL`, `INT`, `UINT`, `FLOAT`, `HEX`, `STRING`, `LONGSTRING`, `PASSWORD`, `LABEL`, `MAIL`, `NETADDR`, `NETADDRP`, `DIR`, `FILE`, `FILE_FULL_PATH`, `DATE`, `CHOICE`, `CHOICE_INDEX`, `ENUM`, `FLAGS`, `MULTICHOICE`, `HYPERLINK` (alias `DOC_VIEWER`), `CATEGORY`, `VOID`.
- **Declarative `disable_if` Expressions**: Dynamically enable or disable fields based on other properties (`=`, `<>`, `<`, `>`, `<=`, `>=`, `&&`, `||`, `!`, parentheses, `null`).
- **Validation & Dirty Tracking**: Real-time (`EVT_PG_CHANGING`) and submit-time validation, with automatic focus navigation to invalid fields across pages. `HasValueChanged()` allows applications to detect modifications and handle Cancel/Close confirmation.
- **Extensible Architecture**:
  - `MacroRegistry`: Dynamically expand macros (e.g. `SERIALPORT` → `"COM1|COM3"`) in `items` or `default` fields.
  - `PropertyTypeRegistry`: Register custom `wxPGProperty` types with custom UI, JSON serialization, and validation.
  - `DataEntryController`: Subclass for custom field initialization, cross-field validation, and change notifications.
- **Internationalization (i18n)**: `REG_JSON_SETTINGS` supports `@1`, `@2`, ... placeholders for `wxGetTranslation` / `_()` extraction via `xgettext`.
- **Cross-Platform**: Developed with cross-platform compatibility in mind. Tested on Windows 11 and Linux (Ubuntu under WSL). macOS compatibility is expected but has not been tested.

## Documentation

- **[JSON Schema Reference](docs/schema_reference.md)** — Pages and `wxTreebook`, schema keywords, built-in property types, `disable_if` expressions, and internationalization.
- **[Developer Guide](docs/developer_guide.md)** — `DataEntryController`, `IItemManager`, dynamic macros (`MacroRegistry`), custom property types (`PropertyTypeRegistry`), and `DataEntryWizard`.

API documentation can be generated locally using [Doxygen](https://www.doxygen.nl/) (`>= 1.9` recommended):

```bash
# Via CMake (requires Doxygen installed)
cmake -B build
cmake --build build --target hostinfo_docs
```
Or directly from the repository root:
```bash
doxygen
```

The generated HTML documentation will be available at docs/doxy/html/index.html.

## Requirements

- C++17-compatible compiler (MSVC, MinGW, GCC, Clang).
- CMake >= 3.16.
- wxWidgets >= 3.2 (`core`, `base`, `adv`, `propgrid`).
- JsonCpp (system-installed, vcpkg, or fetched automatically by CMake via `WXJDE_FETCH_JSONCPP=ON`).

## Building

```bash
cmake -B build -DWXJDE_BUILD_EXAMPLES=ON
cmake --build build --config Release
```

### CMake Options

| Option | Values | Default | Description |
|---|---|---|---|
| `BUILD_SHARED_LIBS` | ON / OFF | OFF | Build as a shared or static library. |
| `WXJDE_BUILD_EXAMPLES` | ON / OFF | ON | Build example applications. |
| `WXJDE_FETCH_JSONCPP` | ON / OFF | ON | Fetch JsonCpp using CMake FetchContent if not found locally. |

## Quick Start

The following example creates a configuration dialog from a JSON schema.

```cpp
#include <wxjde/dataentry.h>

const wxString schema = R"({
  "settings": [
    {
      "name": "network",
      "title": "Network",
      "help": "Configure network interface parameters.",
      "properties": [
        {
          "name": "enabled",
          "type": "BOOL",
          "prompt": "Enable",
          "default": true
        },
        {
          "name": "host",
          "type": "NETADDR",
          "prompt": "Host",
          "required": true,
          "disable_if": "network/enabled=false"
        },
        {
          "name": "port",
          "type": "UINT",
          "prompt": "Port",
          "default": 8080,
          "min": 1,
          "max": 65535,
          "disable_if": "network/enabled=false"
        }
      ]
    }
  ]
})";

wxJDE::DataEntryDialog dlg(
    schema,
    nullptr,
    parentFrame,
    "Network Configuration"
);

dlg.SetJsonSettings(savedJson);

if (dlg.ShowModal() == wxID_OK && dlg.HasValueChanged())
{
    savedJson = dlg.GetJsonSettings();
}
```

### Direct C++ Binding (No Controller & No Data JSON Required)

Both `DataEntryController` and data JSON (`SetJsonSettings` / `GetJsonSettings`) are **optional**:

- Pass `nullptr` as the controller: all built-in validation (`required`, `min`/`max`, `MAIL`, `NETADDR`, `disable_if`, etc.) still works automatically.
- Read and write fields directly with `SetItemValue()` / `GetItemValue()`. If property names are unique across pages, you can omit the `page/` prefix:

```cpp
wxJDE::DataEntryDialog dlg(
    basicSchema,
    specificSchema,
    nullptr,
    parentFrame,
    _("Edit action")
);

dlg.SetItemValue(wxS("name"), action->GetName());
dlg.SetItemValue(wxS("description"), action->GetDescription());
dlg.SetItemValue(wxS("disable"), action->IsDisabled());
dlg.SetItemValue(wxS("log_level"), action->GetLogLevel());

if (dlg.ShowModal() == wxID_OK && dlg.HasValueChanged())
{
    action->SetName(dlg.GetItemValue(wxS("name")).GetString());
    action->SetDescription(dlg.GetItemValue(wxS("description")).GetString());
    action->SetDisabled(dlg.GetItemValue(wxS("disable")).GetBool());
    action->SetLogLevel(dlg.GetItemValue(wxS("log_level")).GetLong());
}
```

## License

MIT License — Copyright (c) 2020–2026 Claudio Fabiano Rossato.

See <a href="LICENSE">LICENSE</a>.
