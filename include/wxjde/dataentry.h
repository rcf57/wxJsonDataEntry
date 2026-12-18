/**
 * @file dataentry.h
 * @brief Core data-entry model, property-grid views and dialog interfaces.
 * @details Defines the item and page model, the common item-manager interface,
 *          panel and wizard-page hosts, and the modal dialog facade. Settings
 *          schemas are supplied as JSON and values can be serialized back to JSON.
 * 
 * Copyright:   (c) Claudio Fabiano Rossato
 * License:     MIT
*/
#pragma once

#include <functional>
#include <memory>
#include <unordered_map>
#include <vector>

#include <wx/arrstr.h>
#include <wx/clntdata.h>
#include <wx/dialog.h>
#include <wx/panel.h>
#include <wx/propgrid/propgrid.h>
#include <wx/string.h>
#include <wx/treebook.h>
#include <wx/variant.h>
#include <wx/wizard.h>

#include "wxjde/export.h"
#include "wxjde/controller.h"
#include "wxjde/propfactory.h"

class wxPropertyGridEvent;
class wxTreebookEvent;

namespace wxJDE
{
	class DataEntryItem;
	class DataEntryPage;
	class DataEntryPanel;
	class DataEntryWizardPage;

	/**
	 * @brief Common interface for managing data entry items, values, states, and JSON serialization
	 *        across dialogs and wizards.
	 */
	class WXJDE_API IItemManager
	{
	public:
		/**
		 * @brief Callback used to perform application-defined validation.
		 * @param manager Item manager whose current values are to be checked.
		 * @return @c true when validation succeeds; otherwise @c false.
		 */
		using ValidationCallback = std::function<bool(IItemManager*)>;

		/**
		 * @brief Manager container types.
		 */
		enum ManagerType
		{
			IM_UNKNOWN = -1, ///< Unknown manager type.
			IM_DIALOG = 1,   ///< Dialog-based item manager.
			IM_WIZARD = 2    ///< Wizard-based item manager.
		};

		/**
		 * @brief Constructs an IItemManager with an optional opaque user context pointer.
		 * @param userContext Optional user-defined pointer forwarded to macro expanders.
		 */
		explicit IItemManager(void* userContext = nullptr);

		/**
		 * @brief Virtual destructor.
		 */
		virtual ~IItemManager() = default;

		/**
		 * @brief Serializes managed settings to a JSON string.
		 * @param pageName Optional page name to serialize; if empty, serializes target pages.
		 * @return JSON string representation of the selected settings.
		 */
		virtual wxString GetJsonSettings(const wxString& pageName = wxEmptyString) const = 0;

		/**
		 * @brief Returns the type identifier of this manager (IM_DIALOG or IM_WIZARD).
		 */
		virtual int GetType() const = 0;

		/**
		 * @brief Retrieves the current value of an item by name ("item" or "page/item").
		 * @param itemName Name or full path of the item.
		 * @return The item's value, or a null wxVariant if not found.
		 */
		wxVariant GetItemValue(const wxString& itemName) const;

		/**
		 * @brief Retrieves the underlying wxPGProperty associated with an item.
		 * @param itemName Name or full path of the item.
		 * @return Pointer to wxPGProperty, or nullptr if not found.
		 */
		wxPGProperty* GetItemProperty(const wxString& itemName) const;

		/**
		 * @brief Enables or disables an item in the property grid.
		 * @param itemName Name or full path of the item.
		 * @param dis true to disable, false to enable.
		 * @param unspecified If true, clears the property value to unspecified.
		 */
		void DisableItem(const wxString& itemName, bool dis = true, bool unspecified = false);

		/**
		 * @brief Sets an item's value and updates dependent enabled states.
		 * @param itemName Name or full path of the item.
		 * @param value New value to assign.
		 * @return @c true if the item was found and updated; otherwise @c false.
		 */
		bool SetItemValue(const wxString& itemName, const wxVariant& value) const;

		/**
		 * @brief Sets the read-only state of a single item.
		 * @param itemName Name or full path of the item.
		 * @param ro true for read-only, false for editable.
		 */
		void SetItemReadOnly(const wxString& itemName, bool ro = true);

		/**
		 * @brief Sets the read-only state for all value-bearing items managed by this instance.
		 * @param ro true for read-only, false for editable.
		 */
		void SetAllItemsReadOnly(bool ro = true);

		/**
		 * @brief Returns the optional user context pointer passed at construction.
		 */
		void* GetUserContext() const
		{
			return m_userContext;
		}

		/**
		 * @brief Updates the optional user context pointer.
		 */
		void SetUserContext(void* userContext)
		{
			m_userContext = userContext;
		}

		/**
		 * @brief Sets the application-defined validation callback.
		 * @details The callback is invoked by @ref ValidateItem(). Passing an empty
		 *          callback clears the previously registered callback.
		 * @param callback Callback to install.
		 */
		void SetValidationCallback(ValidationCallback callback)
		{
			m_validationCallback = std::move(callback);
		}

		/**
		 * @brief Runs the custom validation callback if set.
		 * @return true if validation passes or no callback is registered.
		 */
		bool ValidateItem()
		{
			if (!m_validationCallback)
				return true;
			return m_validationCallback(this);
		}

		/**
		 * @brief Looks up a DataEntryItem by its full map key.
		 * @param itemName Full item path in the form @c "page/item".
		 * @return Pointer to the item, or @c nullptr if the key is not present.
		 */
		DataEntryItem* GetDataEntryItem(const wxString& itemName) const;

		/// @brief Map from full property path ("page/item") to DataEntryItem pointer.
		DataEntryItemMap ItemMap;

		/**
		 * @brief Attempts to cast this manager to a derived manager type.
		 * @tparam T Requested derived manager type.
		 * @return Pointer to the requested type, or @c nullptr if the cast fails.
		 */
		template <typename T>
		T* As()
		{
			return dynamic_cast<T*>(this);
		}

		/**
		 * @brief Const overload of As().
		 * @tparam T Requested derived manager type.
		 * @return Const pointer to the requested type, or @c nullptr if the cast fails.
		 */
		template <typename T>
		const T* As() const
		{
			return dynamic_cast<const T*>(this);
		}

	protected:
		/**
		 * @brief Iterates over the pages managed by this instance.
		 * @details Iteration stops when the callback returns @c false.
		 * @param fn Function invoked for each page; return @c false to stop iteration.
		 */
		virtual void ForEachPage(const std::function<bool(DataEntryPage&)>& fn) const = 0;

		/**
		 * @brief Searches for an item by full path or unqualified name.
		 * @param itemName Full @c "page/item" path or bare item name.
		 * @param requireValue If @c true, decorative items without values are excluded.
		 * @param outPage Optional output receiving the page that owns the item.
		 * @return Matching item, or @c nullptr if no match is found.
		 */
		DataEntryItem* FindItem(const wxString& itemName, bool requireValue = false,
			DataEntryPage** outPage = nullptr) const;

	private:
		ValidationCallback m_validationCallback;
		void* m_userContext = nullptr;
	};

	/**
	 * @brief Represents a single configurable property parsed from a JSON settings schema.
	 */
	class WXJDE_API DataEntryItem : public wxClientDataContainer
	{
	public:
		/**
		 * @brief Default constructor.
		 */
		DataEntryItem();

		/**
		 * @brief Constructs a DataEntryItem from parsed metadata.
		 * @param name Property identifier within its page.
		 * @param type Resolved ItemType enum value.
		 * @param typeName Canonical normalized type name (used for custom types).
		 * @param defaultValue Default value (string or null).
		 * @param prompt Display label in the property grid.
		 * @param help Tooltip/description help text.
		 * @param required Whether the property must be non-empty.
		 */
		DataEntryItem(const wxString& name, ItemType type, const wxString& typeName,
			const wxString& defaultValue, const wxString& prompt, const wxString& help,
			bool required = false);

		/**
		 * @brief Copies an item definition and its runtime metadata.
		 * @param other Item to copy.
		 */
		DataEntryItem(const DataEntryItem& other);

		/**
		 * @brief Copies another item's definition and runtime metadata into this item.
		 * @param other Source item.
		 * @return Reference to this item.
		 */
		DataEntryItem& operator=(const DataEntryItem& other);

		/**
		 * @brief Destructor.
		 */
		~DataEntryItem() override = default;

		/**
		 * @brief Checks whether this item represents a value-bearing property.
		 * @return @c false for structural/decorative types such as Void and Category.
		 */
		bool HasValue() const;

		/**
		 * @brief Checks whether this item uses a numeric value type.
		 * @return @c true for numeric item types.
		 */
		bool IsNumber() const;

		/**
		 * @brief Checks whether this item uses a floating-point value type.
		 * @return @c true for floating-point item types.
		 */
		bool IsFloat() const;

		/**
		 * @brief Checks whether this item is populated from a list of options.
		 * @return @c true for option-based item types.
		 */
		bool IsOptions() const;

		/**
		 * @brief Checks whether this item is string-based and supports a maximum length.
		 * @return @c true when the item's @c Max metadata represents a string length.
		 */
		bool IsString() const;

		/**
		 * @brief Evaluates this item's enabled-state condition.
		 * @param restoreDefault If @c true, restores the schema default when the
		 *        condition disables the item, according to the implementation policy.
		 */
		void EvaluateDisableCondition(bool restoreDefault = true);

		/**
		 * @brief Sets the value of the bound wxPGProperty.
		 * @param value Value to assign.
		 * @param updateInitial If true, updates the baseline used by HasValueChanged().
		 * @return true if the value was applied successfully.
		 */
		bool SetItemValue(const wxVariant& value, bool updateInitial = true);

		/**
		 * @brief Synchronizes the baseline value used for dirty-tracking with the current property value.
		 */
		void SyncInitialValue();

		/**
		 * @brief Returns the current value from the bound wxPropertyGrid property.
		 * @return Current property value, or a null @c wxVariant when no value is available.
		 */
		wxVariant GetItemValue() const;

		/**
		 * @brief Enables or disables the bound wxPGProperty.
		 * @param dis true to disable, false to enable.
		 * @param unspecified If true, resets the property value to unspecified.
		 */
		void DisableItem(bool dis = true, bool unspecified = false);

		/**
		 * @brief Sets the read-only state and visual styling of the bound property.
		 * @param ro @c true to make the property read-only; @c false to make it editable.
		 */
		void SetReadOnly(bool ro = true);

		/**
		 * @brief Checks whether the current property value differs from its baseline.
		 * @return @c true if the value has changed since initialization or the last
		 *         baseline synchronization.
		 */
		bool HasValueChanged() const;

		/// @brief Property identifier within its page.
		wxString Name;
		/// @brief Help / description text.
		wxString Help;
		/// @brief Resolved property item type.
		ItemType Type = ItemType::Void;
		/// @brief Normalized uppercase type name (e.g. "INT", "CRONTIME").
		wxString TypeName;
		/// @brief Formatted display prompt.
		wxString Prompt;
		/// @brief Default value defined by the JSON schema.
		wxVariant DefaultValue;
		/// @brief Unit of measurement displayed in the property grid.
		wxString Um;
		/// @brief Minimum numeric bound.
		wxVariant Min;
		/// @brief Maximum numeric bound or maximum string length.
		wxVariant Max;
		/// @brief Decimal precision for floating-point properties.
		wxVariant Precision;
		/// @brief Available options for Choice, ChoiceIndex, Enum, Flags, and MultiChoice items.
		wxArrayString Items;
		/// @brief True if the property must be filled before validation succeeds.
		bool Required = false;
		/// @brief Declarative boolean/comparison expression controlling enabled state.
		wxString DisableCondition;
		/// @brief True if the property is read-only.
		bool Readonly = false;
		/// @brief Optional file dialog wildcard for File / FileFullPath items.
		wxString FileWildcard;
		/// @brief Optional display caption for Hyperlink items.
		wxString Caption;
		/// @brief Bound wxPropertyGrid property pointer (non-owning).
		wxPGProperty* Property = nullptr;
		/// @brief Owning item manager pointer (non-owning).
		IItemManager* ParentItemManager = nullptr;

	private:
		wxVariant m_initialValue;
	};

	/**
	 * @brief Represents a logical page of DataEntryItem definitions and its JSON serialization.
	 */
	class WXJDE_API DataEntryPage
	{
	public:
		/**
		 * @brief Default constructor.
		 */
		DataEntryPage() = default;

		/**
		 * @brief Constructs a page from its metadata and item definitions.
		 * @param itemManager Non-owning pointer to the manager that owns this page.
		 * @param name Page identifier used in the JSON document.
		 * @param title Human-readable page title.
		 * @param help Optional descriptive text for the page.
		 * @param items Item definitions belonging to the page.
		 */
		DataEntryPage(IItemManager* itemManager, const wxString& name, const wxString& title,
			const wxString& help, const DataEntryItems& items);

		/**
		 * @brief Destructor.
		 */
		virtual ~DataEntryPage() = default;

		/**
		 * @brief Gets the current value of an item on this page.
		 * @param itemName Item identifier within the page.
		 * @return Current value, or a null @c wxVariant if the item is not found.
		 */
		wxVariant GetItemValue(const wxString& itemName) const;

		/**
		 * @brief Sets an item's value and refreshes dependent item states.
		 * @param itemName Item identifier within the page.
		 * @param value New value to assign.
		 */
		void SetItemValue(const wxString& itemName, const wxVariant& value);

		/**
		 * @brief Enables or disables an item on this page.
		 * @param itemName Item identifier within the page.
		 * @param dis @c true to disable the item; @c false to enable it.
		 */
		void DisableItem(const wxString& itemName, bool dis = true);

		/**
		 * @brief Associates a wxClientData object with an item.
		 * @param itemName Item identifier within the page.
		 * @param cdata Client-data object to associate with the item.
		 */
		void SetItemClientData(const wxString& itemName, wxClientData* cdata);

		/**
		 * @brief Associates an opaque pointer with an item.
		 * @param itemName Item identifier within the page.
		 * @param cdata Application-defined pointer; ownership is not transferred by this overload.
		 */
		void SetItemClientData(const wxString& itemName, void* cdata);

		/**
		 * @brief Serializes all value-bearing items on this page into a JSON object string
		 *        wrapped under the page's Name key.
		 */
		wxString GetJsonSettings() const;

		/**
		 * @brief Populates items on this page from a JSON settings string.
		 * @param jsonSettings JSON object containing a member matching this page's Name.
		 * @return @c true if the JSON was parsed and applied without structural errors;
		 *         otherwise @c false.
		 */
		bool SetJsonSettings(const wxString& jsonSettings);

		/**
		 * @brief Checks whether the page contains at least one item.
		 * @return @c true when the page has one or more items.
		 */
		bool IsOk() const
		{
			return !Items.empty();
		}

		/**
		 * @brief Checks whether any item on this page has changed.
		 * @return @c true if at least one item differs from its initial value.
		 */
		bool HasValueChanged() const;

		/**
		 * @brief Re-evaluates the enabled state of all items on this page.
		 * @param restoreDefaults Controls whether defaults are restored when an item
		 *        becomes disabled.
		 */
		void UpdateItemsState(bool restoreDefaults = true);

		/// @brief Page identifier used as top-level key in serialized JSON.
		wxString Name;
		/// @brief Human-readable page title (shown in headers and treebook navigation).
		wxString Title;
		/// @brief Optional descriptive text displayed at the top of the page.
		wxString Help;
		/// @brief Items belonging to this page.
		DataEntryItems Items;
		/// @brief Owning item manager pointer (non-owning).
		IItemManager* ItemManager = nullptr;
	};

	/**
	 * @brief wxPanel hosting one property grid (single page) or a wxTreebook of property grids (multi-page).
	 */
	class WXJDE_API DataEntryPanel : public wxPanel
	{
		DECLARE_EVENT_TABLE()

	public:
		/**
		 * @brief Constructs a DataEntryPanel for the supplied pages.
		 */
		DataEntryPanel(IItemManager* itemManager, DataEntryPages* pages,
			DataEntryControllerHandle interaction, wxWindow* parent, wxWindowID id = wxID_ANY,
			const wxPoint& pos = wxDefaultPosition, const wxSize& sz = wxDefaultSize);

		/**
		 * @brief Destroys the panel and its owned DataEntryPages collection.
		 * @note The collection pointer supplied to the constructor is treated as owned
		 *       by the panel and is released when the panel is destroyed.
		 */
		~DataEntryPanel() override;

		/**
		 * @brief Returns the managed DataEntryPages vector.
		 */
		DataEntryPages* GetDataEntryPages() const
		{
			return m_pages;
		}

		/**
		 * @brief Returns the attached controller handle.
		 */
		const DataEntryControllerHandle& GetController() const
		{
			return m_interaction;
		}

		/**
		 * @brief Validates all enabled, editable items across the panel's pages.
		 * @details On failure, focuses the first invalid field and displays its
		 *          validation message.
		 * @return @c true if all applicable items pass validation.
		 */
		bool ValidateItem() const;

		/**
		 * @brief Re-evaluates conditional enabled states across all pages.
		 * @param restoreDefault Controls whether defaults are restored when an item
		 *        becomes disabled.
		 */
		void UpdateItemsState(bool restoreDefault);

		/**
		 * @brief Commits pending in-place editor changes to the underlying properties.
		 */
		void CommitChanges() const;

		/**
		 * @brief Switches to the page containing a property and gives it focus.
		 * @param prop Property to focus.
		 * @param pageIdx Index of the page containing the property.
		 */
		void FocusProperty(wxPGProperty* prop, size_t pageIdx);

	private:
		void OnPropertyChanging(wxPropertyGridEvent& event);
		void OnPropertyChanged(wxPropertyGridEvent& event);

		IItemManager* m_itemManager = nullptr;
		DataEntryPages* m_pages = nullptr;
		DataEntryControllerHandle m_interaction;
		wxTreebook* m_treeBook = nullptr;
	};

	/**
	 * @brief wxWizardPageSimple hosting a single DataEntryPage inside a DataEntryWizard.
	 */
	class WXJDE_API DataEntryWizardPage : public wxWizardPageSimple
	{
		DECLARE_EVENT_TABLE()

	public:
		/**
		 * @brief Constructs a DataEntryWizardPage.
		 */
		DataEntryWizardPage(IItemManager* itemManager, DataEntryPages* pages,
			DataEntryControllerHandle interaction, wxWindow* parent,
			wxWindowID id = wxID_ANY, const wxPoint& pos = wxDefaultPosition,
			const wxSize& sz = wxDefaultSize);

		/**
		 * @brief Destructor. Frees the owned DataEntryPages collection.
		 */
		~DataEntryWizardPage() override;

		/**
		 * @brief Returns the managed DataEntryPages vector.
		 */
		DataEntryPages* GetDataEntryPages() const
		{
			return m_pages;
		}

		/**
		 * @brief Returns the attached controller handle.
		 */
		const DataEntryControllerHandle& GetController() const
		{
			return m_interaction;
		}

		/**
		 * @brief Validates all enabled, editable items on this wizard page.
		 * @param showError If @c true, focuses the invalid property and displays an
		 *        error tooltip or dialog.
		 * @return @c true if all applicable items pass validation.
		 */
		bool ValidateItem(bool showError = true) const;

		/**
		 * @brief Re-evaluates the enabled state of all items on this wizard page.
		 * @param restoreDefault Controls whether defaults are restored when an item
		 *        becomes disabled.
		 */
		void UpdateItemsState(bool restoreDefault = true);

		/**
		 * @brief Commits pending in-place editor changes on this page.
		 */
		void CommitChanges() const;

	private:
		void OnPropertyChanging(wxPropertyGridEvent& event);
		void OnPropertyChanged(wxPropertyGridEvent& event);

		IItemManager* m_itemManager = nullptr;
		DataEntryPages* m_pages = nullptr;
		DataEntryControllerHandle m_interaction;
	};

	/**
	 * @brief Creates wizard pages from a JSON settings schema.
	 * @param itemManager Manager that will own and expose the generated items.
	 * @param parent Parent wizard receiving the generated pages.
	 * @param settingsDefinition JSON schema string describing the pages and items.
	 * @param itemInteract Optional controller for initialization, validation and change notifications.
	 * @return Vector containing the created wizard page pointers.
	 */
	WXJDE_API wxVector<DataEntryWizardPage*> CreatePropertiesWizardPages(
		IItemManager* itemManager, wxWizard* parent,
		const wxString& settingsDefinition,
		DataEntryControllerHandle itemInteract = DataEntryControllerHandle());

	/**
	 * @brief Creates a data-entry panel from a JSON settings schema.
	 * @param itemManager Manager associated with the generated items.
	 * @param parent Parent window for the panel.
	 * @param id Window identifier.
	 * @param settingsDefinition JSON schema string describing the page and item layout.
	 * @param itemInteract Optional controller for initialization, validation and change notifications.
	 * @return Newly created panel, or @c nullptr if creation fails.
	 */
	WXJDE_API DataEntryPanel* CreatePropertiesPanel(
		IItemManager* itemManager, wxWindow* parent, wxWindowID id,
		const wxString& settingsDefinition,
		DataEntryControllerHandle itemInteract = DataEntryControllerHandle());

	/**
	 * @brief Modal dialog presenting one or more JSON-defined property pages with OK/Cancel validation,
	 *        dirty-checking, and window geometry persistence.
	 */
	class WXJDE_API DataEntryDialog : public wxDialog, public IItemManager
	{
		DECLARE_EVENT_TABLE()

	public:
		/**
		 * @brief Constructs a DataEntryDialog from a single JSON schema definition.
		 * @param jsonDefinition JSON settings schema string.
		 * @param controller Optional controller for validation and custom behavior.
		 * @param parent Parent window.
		 * @param title Dialog title.
		 * @param pos Initial window position.
		 * @param size Initial window size.
		 * @param style wxDialog window style flags.
		 * @param userContext Optional user context pointer passed to MacroRegistry callbacks.
		 */
		DataEntryDialog(const wxString& jsonDefinition,
			DataEntryControllerHandle controller,
			wxWindow* parent,
			const wxString& title = _("Property data entry"),
			const wxPoint& pos = wxDefaultPosition,
			const wxSize& size = wxDefaultSize,
			long style = wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER,
			void* userContext = nullptr);

		/**
		 * @brief Constructs a DataEntryDialog merging basic and component-specific JSON schemas.
		 *        When GetJsonSettings() is called without a pageName, only specific pages are serialized.
		 * @param jsonBasicDefinition Basic JSON settings schema string.
		 * @param jsonSettingsDefinition Specific JSON settings schema string (may be empty).
		 * @param controller Optional controller for validation and custom behavior.
		 * @param parent Parent window.
		 * @param title Dialog title.
		 * @param pos Initial window position.
		 * @param size Initial window size.
		 * @param style wxDialog window style flags.
		 * @param userContext Optional user context pointer passed to MacroRegistry callbacks.
		 */
		DataEntryDialog(const wxString& jsonBasicDefinition,
			const wxString& jsonSettingsDefinition,
			DataEntryControllerHandle controller,
			wxWindow* parent,
			const wxString& title = _("Property data entry"),
			const wxPoint& pos = wxDefaultPosition,
			const wxSize& size = wxDefaultSize,
			long style = wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER,
			void* userContext = nullptr);

		/**
		 * @brief Destructor.
		 */
		virtual ~DataEntryDialog() override = default;

		/**
		 * @brief Creates a dialog using a schema registered in SettingsRegistry.
		 * @param registryName Name of the registered settings definition.
		 * @param controller Optional controller for initialization and validation.
		 * @param parent Parent window.
		 * @param title Dialog title.
		 * @param pos Initial position.
		 * @param size Initial size.
		 * @param style Dialog style flags.
		 * @param userContext Opaque context forwarded to macro callbacks.
		 * @return Owning pointer to the dialog, or an empty pointer if creation fails.
		 */
		static std::unique_ptr<DataEntryDialog> FromRegistry(
			const wxString& registryName,
			DataEntryControllerHandle controller,
			wxWindow* parent,
			const wxString& title = _("Property data entry"),
			const wxPoint& pos = wxDefaultPosition,
			const wxSize& size = wxDefaultSize,
			long style = wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER,
			void* userContext = nullptr);

		/**
		 * @brief Creates a dialog by merging two registered settings definitions.
		 * @param basicRegistryName Name of the registered basic-settings definition.
		 * @param specificRegistryName Name of the registered specific-settings definition.
		 * @param controller Optional controller for initialization and validation.
		 * @param parent Parent window.
		 * @param title Dialog title.
		 * @param pos Initial position.
		 * @param size Initial size.
		 * @param style Dialog style flags.
		 * @param userContext Opaque context forwarded to macro callbacks.
		 * @return Owning pointer to the dialog, or an empty pointer if creation fails.
		 */
		static std::unique_ptr<DataEntryDialog> FromRegistry(
			const wxString& basicRegistryName,
			const wxString& specificRegistryName,
			DataEntryControllerHandle controller,
			wxWindow* parent,
			const wxString& title = _("Property data entry"),
			const wxPoint& pos = wxDefaultPosition,
			const wxSize& size = wxDefaultSize,
			long style = wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER,
			void* userContext = nullptr);

		/**
		 * @brief Creates a dialog by loading a JSON schema from a file.
		 * @param jsonFilePath Path to the JSON settings schema.
		 * @param controller Optional controller for initialization and validation.
		 * @param parent Parent window.
		 * @param title Dialog title.
		 * @param pos Initial position.
		 * @param size Initial size.
		 * @param style Dialog style flags.
		 * @param userContext Opaque context forwarded to macro callbacks.
		 * @return Owning pointer to the dialog, or an empty pointer if creation fails.
		 */
		static std::unique_ptr<DataEntryDialog> FromFile(
			const wxString& jsonFilePath,
			DataEntryControllerHandle controller,
			wxWindow* parent,
			const wxString& title = _("Property data entry"),
			const wxPoint& pos = wxDefaultPosition,
			const wxSize& size = wxDefaultSize,
			long style = wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER,
			void* userContext = nullptr);

		/**
		 * @brief Returns IM_DIALOG.
		 */
		int GetType() const override
		{
			return IM_DIALOG;
		}

		/**
		 * @brief Returns the pages managed by the dialog.
		 * @return Page collection, or @c nullptr if initialization failed.
		 */
		DataEntryPages* GetDataEntryPages() const
		{
			return m_panel ? m_panel->GetDataEntryPages() : nullptr;
		}

		/**
		 * @brief Checks whether the dialog panel was created successfully.
		 * @return @c true when the dialog has a valid data-entry panel.
		 */
		bool IsOk() const
		{
			return m_panel != nullptr;
		}

		/**
		 * @brief Serializes dialog settings to a JSON string.
		 * @param pageName Optional specific page name; if empty, serializes all target pages.
		 */
		wxString GetJsonSettings(const wxString& pageName = wxEmptyString) const override;

		/**
		 * @brief Populates dialog fields from a JSON settings string.
		 * @param settings JSON object containing saved settings.
		 * @param pageName Optional specific page name; if empty, populates all target pages.
		 * @return @c true if the settings were parsed and applied successfully;
		 *         otherwise @c false.
		 */
		bool SetJsonSettings(const wxString& settings, const wxString& pageName = wxEmptyString);

		/**
		 * @brief Checks whether any managed property differs from its initial value.
		 * @return @c true if at least one value has changed; otherwise @c false.
		 */
		bool HasValueChanged();

	protected:
		void ForEachPage(const std::function<bool(DataEntryPage&)>& fn) const override;

		void OnTreebookPageChanged(wxTreebookEvent& event);
		void OnTreebookPageChanging(wxTreebookEvent& event);
		void OnCancelButtonClick(wxCommandEvent& event);
		void OnCloseWindow(wxCloseEvent& event);

	private:
		void InitDialogUi(const wxString& jsonBasicDefinition,
			const wxString& jsonSettingsDefinition,
			bool singleSchemaMode,
			DataEntryControllerHandle controller,
			const wxSize& size);

		void OnOkButtonClick(wxCommandEvent& event);
		void OnResize(wxSizeEvent& event);

		int m_specificSettingsBasePageIdx = wxNOT_FOUND;
		DataEntryPanel* m_panel = nullptr;
	};
}
