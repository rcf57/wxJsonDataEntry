# Developer Guide

## Overview

This guide describes how to integrate and extend **wxJsonDataEntry** from C++ applications.

While the *JSON Schema Reference* focuses on schema definitions and their interpretation, this document covers the programmatic interfaces provided by the library.

The main extension points are:

- **MacroRegistry** — dynamically generate schema values through registered C++ callbacks.
- **PropertyTypeRegistry** — introduce custom property types and integrate them into the property grid.
- **DataEntryController** — implement application-specific initialization, validation, and event handling.
- **IItemManager** — access and manipulate configuration properties independently of the underlying UI implementation.
- **Dual-Schema Mode** — combine common configuration settings with component-specific settings.
- **DataEntryWizard** — build multi-step configuration workflows combining custom pages and JSON-defined pages.

---

## 1. Dynamic Macros (`MacroRegistry`)

### 1.1 Purpose

`MacroRegistry` provides a mechanism for dynamically expanding placeholders embedded in JSON schemas.

It allows developers to register C++ callbacks that generate values at UI creation time, rather than hardcoding all configuration options in the JSON document.

Macros can be used in:

- `items` — dynamically generate available choices for selection-based properties.
- `default` — dynamically determine initial property values.
- `target` — dynamically determine alternative initial values.

This is particularly useful when configuration options depend on the execution environment, operating system, application state, or currently selected component.

### 1.2 Supported Placeholder Syntax

The following placeholder formats are supported:

| Syntax | Description |
|---|---|
| `${MACRO_NAME}` | Expands a macro without an explicit argument. |
| `${MACRO_NAME:arg}` | Expands a macro with an argument. |

The macro name identifies the registered callback, while the optional argument provides additional context to the callback.

### 1.3 Example: Dynamic Serial Port Selection

Consider a configuration schema that defines a serial port selector:

```json
{
  "name": "port",
  "type": "CHOICE",
  "prompt": "Serial port",
  "items": "${SERIALPORT}",
  "required": true
}
```

Instead of explicitly listing the available ports in the JSON document, the `SERIALPORT` macro can retrieve them dynamically.

**Registering a choices macro:**

```cpp
#include <wxjde/macroregistry.h>

wxJDE::MacroRegistry::Get().RegisterChoices(
    wxS("SERIALPORT"),
    [](const wxString& arg, void* userContext) -> wxArrayString
    {
        wxArrayString ports;

        // Scan available operating system serial ports.
        // Example values:
        ports.Add(wxS("COM1"));
        ports.Add(wxS("COM3"));
        ports.Add(wxS("COM4"));

        return ports;
    });
```

`RegisterChoices()` automatically joins the returned `wxArrayString` using the pipe (`|`) separator.

The resulting expansion is:

```text
COM1|COM3|COM4
```

The property grid then uses these values to populate the `CHOICE` property.

### 1.4 Registering Raw String Macros

When a macro needs to generate a single string rather than a list of choices, use `Register()`.

This is useful for dynamically generating default paths, filenames, environment-dependent values, or other textual settings.

**Example: Application data directory**

```cpp
wxJDE::MacroRegistry::Get().Register(
    wxS("APP_DATA_DIR"),
    [](const wxString& arg, void* userContext) -> wxString
    {
        return wxStandardPaths::Get().GetUserDataDir();
    });
```

The macro can then be referenced in a schema:

```json
{
  "name": "data_directory",
  "type": "DIR",
  "prompt": "Data directory",
  "default": "${APP_DATA_DIR}"
}
```

### 1.5 User Context

Both `Register()` and `RegisterChoices()` callbacks receive an optional `void* userContext` parameter.

This context is supplied when creating a `DataEntryDialog` or `DataEntryWizard` and is forwarded directly to the registered macro callbacks.

It provides a convenient way to access application-specific information without introducing global variables or additional singleton dependencies.

For example, a multi-document application can pass a pointer to the current project or session.

**Typical use cases:**

- Retrieve configuration values belonging to the current project.
- Populate choices according to the selected device or driver.
- Generate paths relative to the active document.
- Access application-specific runtime information.

---

## 2. Custom Property Types (`PropertyTypeRegistry`)

### 2.1 Purpose

`PropertyTypeRegistry` allows developers to extend the built-in property types by registering custom `wxPGProperty` implementations.

This makes it possible to introduce specialized controls without modifying the wxJsonDataEntry library itself.

A custom property type can define its own:

- wxWidgets property-grid control.
- Value conversion and serialization.
- Initialization behavior.
- Validation rules.
- Integration with the JSON configuration model.

Custom types are particularly useful when the standard property types are insufficient for application-specific configuration requirements.

### 2.2 Custom Property Lifecycle

Custom property behavior is implemented through a `CustomPropertyHandler`.

The handler provides a collection of configuration flags and lifecycle callbacks that control how the property interacts with the property grid and the JSON data model.

### 2.3 Handler Configuration

The following members define the general behavior of a custom property.

| Member | Purpose |
|---|---|
| `hasValue` | Indicates whether the property persists a value to JSON. Defaults to `true`. |
| `isNumeric` / `isFloat` | Controls whether `min` and `max` values from JSON are interpreted as integers or floating-point values. |
| `isOptions` | Controls whether the JSON `items` field is split using `\|` and stored in `DataEntryItem::Items`. |
| `isString` | Controls whether `max` is interpreted as the maximum string length and applied through `SetMaxLength`. |

These flags allow the library to apply common property configuration rules without requiring every custom handler to implement them independently.

### 2.4 Lifecycle Callbacks

The following callbacks define the interaction between the custom property, the property grid, and the JSON data model.

| Callback | Purpose |
|---|---|
| `onCreate` | Creates and returns the custom `wxPGProperty*`. |
| `onPostAppend` | Optional setup executed after the property has been appended to the grid. Useful for applying additional attributes such as read-only flags. |
| `onSetValue` | Applies a `wxVariant` value to `item.Property`. |
| `onGetValue` | Retrieves the current `wxVariant` value from `item.Property`. |
| `onToJson` | Converts a `wxVariant` into a `Json::Value` for `GetJsonSettings()`. |
| `onFromJson` | Converts a `Json::Value` into a `wxVariant` for `SetJsonSettings()`. Returns `false` and sets `errMsg` when the value has an incompatible type. |
| `onValidate` | Performs property-specific validation during `EVT_PG_CHANGING` and when confirming the dialog or wizard. |

### 2.5 Example: Custom COLOR Property

A typical application-specific extension could introduce a `COLOR` property backed by wxWidgets' `wxColourProperty`.

Conceptually, the custom handler would:

1. Create a `wxColourProperty` instance in `onCreate`.
2. Initialize the property from the JSON value in `onFromJson`.
3. Update the property when a new value is assigned through `onSetValue`.
4. Retrieve the selected color through `onGetValue`.
5. Convert the selected color into the corresponding JSON representation through `onToJson`.
6. Validate the value when required through `onValidate`.

This approach keeps the custom control implementation independent of the dialog and wizard infrastructure.

The exact registration code depends on the `PropertyTypeRegistry` registration interface and the associated `CustomPropertyHandler` definition.

---

## 3. Application Logic (`DataEntryController`)

### 3.1 Purpose

`DataEntryController` separates application-specific business logic from the user interface generated by wxJsonDataEntry.

It provides lifecycle hooks for:

- Initializing configuration values.
- Applying application-specific validation.
- Handling property changes.
- Enforcing relationships between configuration fields.

**A `DataEntryController` is completely optional.** The library can operate normally without a custom controller, simply by passing `nullptr` during dialog or wizard construction.

Even without a controller, all built-in property validators continue to operate automatically. This includes validation for:

- `required`
- `min` / `max`
- `HEX`
- `DATE`
- `MAIL`
- `NETADDR`
- `NETADDRP`
- `FILE` / `DIR`

These validators run both during property editing (`EVT_PG_CHANGING`) and when confirming the configuration through OK, Next, or Finish.

Other built-in mechanisms, such as `disable_if` expressions and `HasValueChanged()` dirty tracking, also work normally without a controller.

Subclass `DataEntryController` only when the configuration process requires additional application-specific behavior beyond what can be expressed through the JSON schema and the built-in mechanisms.

### 3.2 Initialization: `InitializeEntryFields()`

```cpp
InitializeEntryFields(IItemManager* mgr) const
```

Called once all configuration controls have been created.

The supplied `IItemManager` interface allows the controller to access and modify the generated properties.

Typical operations include:

- Pre-filling computed values.
- Initializing fields according to the current application state.
- Setting individual properties to read-only.
- Making all properties read-only.
- Disabling properties that are not currently applicable.

For example:

```cpp
void MyController::InitializeEntryFields(IItemManager* mgr) const
{
    mgr->SetItemValue("general/device_name", "Device01");

    mgr->SetItemReadOnly("general/device_id", true);

    mgr->DisableItem("network/advanced_settings", true);
}
```

**Important — Initial value synchronization**

Values assigned inside `InitializeEntryFields()` also update the dirty-tracking baseline through `SyncInitialValue()`.

Consequently, these initialization changes do not cause:

```cpp
HasValueChanged() == true
```

This ensures that programmatically initialized values are treated as the original configuration state rather than as user modifications.

### 3.3 Real-Time and Final Validation: `ValidateItem()`

```cpp
ValidateItem(const DataEntryItem& item, const wxVariant& optValue) const
```

Called during two different stages:

- Real-time validation when a property is modified (`EVT_PG_CHANGING`).
- Final validation when the user confirms a dialog or proceeds through a wizard using OK, Next, or Finish.

The controller can use this method to enforce application-specific rules that cannot be expressed through standard schema keywords.

**Recommended implementation pattern:**

Always invoke the base implementation first, then perform additional domain-specific validation.

```cpp
bool MyController::ValidateItem(
    const DataEntryItem& item,
    const wxVariant& optValue) const
{
    if (!DataEntryController::ValidateItem(item, optValue))
        return false;

    // Perform application-specific validation here.

    // On failure:
    // SetValidationError(...);

    return true;
}
```

This preserves the library's built-in validation behavior while allowing additional checks.

Examples of application-specific validation include:

- Verifying that a selected device is available.
- Checking whether a network address is reachable.
- Ensuring that a configuration value is compatible with the selected driver.
- Enforcing application-specific naming conventions.

### 3.4 Cross-Field and Cross-Page Validation

```cpp
ValidateItem(DataEntryPages* pages) const
```

This overload is called during final confirmation (OK / Finish), after individual properties have passed validation.

It is intended for validation rules involving multiple fields or pages.

Typical examples include:

- Minimum port must be less than or equal to maximum port.
- A username and password must be supplied together.
- At least one communication interface must be enabled.
- Settings across different configuration pages must be mutually consistent.

Unlike individual property validation, this method allows the controller to evaluate the configuration as a whole.

### 3.5 Property Change Notifications: `OnItemUpdated()`

```cpp
OnItemUpdated(
    const DataEntryItem& item,
    const wxVariant& newValue) const
```

Called after a property value has been accepted.

At this point, the library has also refreshed the states of properties controlled by `disable_if`.

This callback is useful when an accepted property change requires additional application-level processing.

Examples include:

- Updating dependent application state.
- Refreshing external configuration information.
- Updating related values.
- Triggering application-specific calculations.

It should be used for handling accepted changes rather than replacing the standard property validation mechanism.

---

## 4. Property Access (`IItemManager`)

### 4.1 Purpose

`IItemManager` provides a common interface for accessing and manipulating configuration properties independently of the underlying UI implementation.

Both `DataEntryDialog` and `DataEntryWizard` inherit from this interface.

This allows application code and controllers to work with configuration values without directly depending on the internal property-grid structure.

Importantly, `IItemManager` also makes it possible to use wxJsonDataEntry without relying on JSON for reading or writing individual property values. Applications can populate controls directly from C++ objects and retrieve the edited values through `wxVariant`.

### 4.2 Property Identification

Properties can be referenced using either a fully qualified path or a property name.

The recommended format is:

```text
<page_name>/<property_name>
```

For example:

```text
network/server_address
```

Fully qualified paths are preferable when different pages contain properties with the same name.

**Page prefix tip**

For `IItemManager` methods, the page prefix is optional when property names are unique across all pages of the dialog or wizard.

For example, if only one page contains a property named `server_address`, it can be referenced directly as:

```cpp
mgr->GetItemValue("server_address");
```

There is no need to specify:

```cpp
mgr->GetItemValue("network/server_address");
```

This applies to:

- `GetItemValue()`
- `SetItemValue()`
- `DisableItem()`
- `SetItemReadOnly()`
- `GetItemProperty()`

When names are not unique, use the fully qualified path to identify the intended property unambiguously.

### 4.3 Available Operations

| Method | Description |
|---|---|
| `GetItemValue("page/item")` | Retrieves the current property value as a `wxVariant`. |
| `GetItemValue("item")` | Retrieves a property using its name, provided it is unambiguous. |
| `SetItemValue("page/item", value)` | Sets a property value and refreshes `disable_if` states and the dirty-tracking baseline. |
| `SetItemValue("item", value)` | Sets a property using its unique name. |
| `DisableItem("page/item", true)` | Disables the specified property. |
| `SetItemReadOnly("page/item", true)` | Makes the specified property read-only. |
| `SetAllItemsReadOnly(true)` | Makes all properties read-only. |
| `GetItemProperty("page/item")` | Returns the underlying `wxPGProperty*` for direct property-grid access. |
| `GetJsonSettings(pageName)` | Serializes configuration data, optionally selecting a specific page. |

### 4.4 Using the Library Without JSON for Value Management

JSON schemas define the structure and appearance of the configuration interface, but JSON serialization is not mandatory for populating or retrieving property values.

Both `DataEntryDialog` and `DataEntryWizard` expose the `IItemManager` interface, allowing application code to bind configuration fields directly to C++ objects.

The typical workflow is:

1. Create the dialog using the required JSON schema or schemas.
2. Initialize the controls using `SetItemValue()`, passing values obtained from the application objects.
3. Display the dialog and let the user edit the values.
4. After successful confirmation, retrieve the edited values through `GetItemValue()`.
5. Apply the values directly to the corresponding C++ object using its setters.

This approach is particularly useful when the application already has its own configuration model and does not need to store or exchange the configuration as JSON.

For example, JSON can still define the dialog layout and property types, while the application remains responsible for reading and writing the actual configuration data.

**Example: Direct C++ property binding**

```cpp
wxJDE::DataEntryDialog actDlg(
    basicJson,
    specificJson,
    nullptr,
    this,
    _("Edit action"),
    wxDefaultPosition,
    wxSize(500, 400));

// Initialize the dialog directly from the application object.
// Page prefixes are not required if property names are unique.
actDlg.SetItemValue(wxS("name"), act->GetName());
actDlg.SetItemValue(wxS("description"), act->GetDescription());
actDlg.SetItemValue(wxS("disable"), act->IsDisabled());
actDlg.SetItemValue(wxS("log_level"), act->GetLogLevel());

if (actDlg.ShowModal() == wxID_OK && actDlg.HasValueChanged())
{
    // Apply the edited values directly to the application object.
    act->SetName(actDlg.GetItemValue(wxS("name")).GetString());
    act->SetDescription(actDlg.GetItemValue(wxS("description")).GetString());
    act->SetDisabled(actDlg.GetItemValue(wxS("disable")).GetBool());
    act->SetLogLevel(actDlg.GetItemValue(wxS("log_level")).GetLong());
}
```

In this example:

- The controller is omitted by passing `nullptr`.
- The JSON schemas are used only to define the configuration interface.
- Initial values are supplied directly by the C++ object.
- Edited values are retrieved through `GetItemValue()`.
- `HasValueChanged()` avoids updating the application object when no changes have been made.

`SetItemValue()` also updates the relevant `disable_if` states, ensuring that dependencies remain consistent when values are initialized programmatically.

It also synchronizes the dirty-tracking baseline, so programmatically assigned initial values are not incorrectly treated as user modifications.

### 4.5 Direct Property-Grid Access

Although `IItemManager` provides a higher-level abstraction, `GetItemProperty()` allows direct access to the underlying `wxPGProperty`.

This is useful when application-specific behavior requires access to wxPropertyGrid functionality not exposed by the standard interface.

Direct access should be reserved for cases where the higher-level methods are insufficient, keeping application code as independent as possible from the internal UI implementation.

---

## 5. Interactive Hyperlinks & Action Triggers (`HYPERLINK`)

The built-in `HYPERLINK` type creates a read-only, underlined link inside the property grid (`HyperlinkProperty`). It is intentionally **excluded from `GetJsonSettings()`** output so it never pollutes saved user configuration files, while remaining accessible via `SetItemValue()`, `GetItemValue()`, `GetItemProperty()`, and `disable_if`.

There are two main ways to use it:

### A. External Documentation or Local Resource
Define `target` (and optionally a shorter `caption`) directly in the JSON schema. Environment variables (e.g. `%APP_DIR%`), `~`, and relative paths are resolved automatically:

```json
{
  "name": "manual_link",
  "type": "HYPERLINK",
  "prompt": "Documentation",
  "target": "https://example.com/docs/modbus-guide",
  "caption": "Open Modbus manual",
  "help": "Double-click or press Enter to open the online documentation."
}
```

### B. Custom Action Trigger (`SetActivateCallback`)
Leave `target` empty (or set an informational caption) and attach a C++ callback via `HyperlinkProperty::SetActivateCallback()`. When the user double-clicks the cell or presses Enter/Space, the callback is invoked instead of opening a URL or file:

```cpp
if (auto* hp = dynamic_cast<wxJDE::HyperlinkProperty*>(
        dlg.GetItemProperty(wxS("smtp_server/verify_email"))))
{
    hp->SetActivateCallback([&dlg](const wxJDE::HyperlinkProperty&)
    {
        // Trigger a test or custom action using current dialog values.
    });
}
```

---

## 6. Dual-Schema Mode

### 6.1 Purpose

In component-oriented applications, configuration settings often consist of two distinct parts:

1. **Basic settings** — common properties shared by all components.
2. **Specific settings** — properties depending on the selected driver, plugin, device, or component type.

For example, different communication drivers may share common identification settings but require completely different connection parameters.

Dual-Schema Mode allows these two configuration definitions to be combined while maintaining their logical separation.

### 6.2 Using Dual-Schema Mode in `DataEntryDialog`

`DataEntryDialog` supports a constructor that accepts two JSON schemas:

```cpp
wxJDE::DataEntryDialog dlg(
    basicSchemaJson,
    specificSchemaJson,
    controller,
    parent,
    "Edit Device");
```

The two schemas represent:

- `basicSchemaJson`: common configuration properties.
- `specificSchemaJson`: component-specific configuration properties.

Both schemas participate in the generated configuration interface.

### 6.3 Serialization and Deserialization

The `GetJsonSettings()` method supports selective serialization.

| Call | Result |
|---|---|
| `dlg.GetJsonSettings()` | Serializes only the specific schema pages. |
| `dlg.GetJsonSettings("basic_page_name")` | Serializes the specified basic schema page. |

The same behavior applies to `SetJsonSettings()`, allowing basic and specific configuration data to be loaded independently.

This separation is particularly useful when the application stores common component information independently of driver-specific parameters.

---

## 7. Multi-Step Configuration (`DataEntryWizard`)

### 7.1 Purpose

`DataEntryWizard` extends the configuration model to support multi-step workflows.

Unlike a conventional wizard where all pages are defined in advance, wxJsonDataEntry allows custom pages and JSON-defined pages to be combined.

Specific configuration pages can also be added dynamically according to user selections.

This makes it possible to create flexible configuration workflows for component-oriented applications.

### 7.2 Supported Page Types

A wizard can combine three types of pages.

**Custom pages**

Created directly using wxWidgets wizard classes, such as `wxWizardPageSimple`.

They are useful for implementing custom selection interfaces or other UI elements that are not naturally represented by JSON properties.

Added through:

```cpp
AddCustomPage(...)
```

**Basic settings pages**

Loaded from registered JSON schemas and used to collect common configuration information.

Added through:

```cpp
AddBasicSettingsPage(...)
```

**Specific settings pages**

Loaded dynamically from a JSON schema selected according to the user's previous choices.

Added through:

```cpp
AddSpecificSettingsPage(...)
```

### 7.3 Example: Device Configuration Wizard

Consider a wizard used to create a new device.

The user first selects a communication driver. Based on that selection, the wizard loads the corresponding configuration schema.

```cpp
wxJDE::DataEntryWizard wiz(
    controller,
    this,
    wxID_ANY,
    "New Device Wizard");

// Step 1: Driver selection.
wiz.AddCustomPage(driverSelectionPage);

// Step 2: Common device settings.
wiz.AddBasicSettingsPage("device_basic");

// The specific settings page is added dynamically
// when the user leaves the driver selection page.
```

Inside the `OnWizardPageChanging` handler, when leaving the driver selection page:

```cpp
wiz.AddSpecificSettingsPage(selectedDriverSchemaName);
```

The specific schema is therefore determined at runtime rather than being fixed when the wizard is initially created.

### 7.4 Retrieving the Configuration

After the wizard completes successfully, basic and specific settings can be retrieved independently.

```cpp
if (wiz.Run())
{
    wxString basicJson =
        wiz.GetJsonSettings("device_basic");

    wxString specificJson =
        wiz.GetJsonSettings();
}
```

The resulting configuration data can then be stored or processed independently by the application.

### 7.5 Typical Workflow

A component-oriented configuration wizard can follow this sequence:

1. Display a custom page to select the component type or communication driver.
2. Display the common configuration page.
3. Determine the selected component's schema.
4. Dynamically add the corresponding specific configuration page.
5. Collect and validate all configuration values.
6. Retrieve basic and specific JSON settings separately.
7. Pass the resulting configuration to the application or component manager.

This approach allows a single wizard implementation to support multiple component types without requiring a separate wizard class for each one.

---

## 8. Recommended Development Practices

The following guidelines help maintain a clean separation between configuration definitions, application logic, and UI implementation.

| Area | Recommendation |
|---|---|
| Dynamic values | Use `MacroRegistry` for environment-dependent choices and default values instead of hardcoding them in JSON schemas. |
| Application context | Pass project/session information through `userContext` rather than relying on global state. |
| Custom controls | Use `PropertyTypeRegistry` when a configuration field requires specialized UI or serialization behavior. |
| Business logic | Use a `DataEntryController` subclass only when application-specific initialization, validation, or event handling is required. |
| Property access | Prefer `IItemManager` methods over direct manipulation of wxPropertyGrid objects. |
| Property references | Use fully qualified page/property paths when property names are not unique. |
| Configuration binding | Use `SetItemValue()` and `GetItemValue()` to bind directly to C++ objects when JSON serialization is unnecessary. |
| Configuration separation | Use Dual-Schema Mode when common and component-specific settings have different responsibilities. |
| Dynamic workflows | Use `DataEntryWizard` when configuration depends on selections made during earlier steps. |

### Architectural Principle

The main design principle behind wxJsonDataEntry is the separation of three responsibilities:

- **Configuration definition** — describes what must be configured through JSON schemas.
- **User interface generation** — translates schemas into native wxWidgets controls.
- **Application logic** — handles initialization, validation, dependencies, and integration with the application.

The extension mechanisms described in this guide allow developers to customize each layer without having to modify the core library.

JSON serialization is an optional integration mechanism rather than a requirement for managing property values. Applications can choose between exchanging complete configuration structures through JSON or binding individual properties directly to their C++ data models.

This keeps configuration interfaces reusable, maintainable, and independent of the specific application that hosts them.